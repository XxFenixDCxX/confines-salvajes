// Confines Salvajes

#include "Vesna/VesnaDragComponent.h"
#include "Combat/CSHealthComponent.h"
#include "Combat/CSNoise.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hurgador/CSHurgador.h"
#include "Vesna/VesnaAnimInstance.h"
#include "Vesna/VesnaClimbComponent.h"
#include "Vesna/VesnaFallComponent.h"
#include "Vesna/VesnaStanceComponent.h"

namespace
{
	/** Fundido al tragársela y cuándo reaparece (s) */
	constexpr float DevourFade = 0.5f;
	constexpr float DevourRespawn = 1.8f;
	/** Ya suelta, hasta dónde se aparta de la madriguera antes de levantarse (cm) y en cuánto */
	constexpr float SafeDistance = 175.f;
	constexpr float ScootTime = 0.9f;
}

UVesnaDragComponent::UVesnaDragComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UVesnaDragComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		// Primero se mueve el cuerpo y después se calcula la pose del mismo instante
		Character->GetMesh()->AddTickPrerequisiteComponent(this);
	}
}

bool UVesnaDragComponent::CanBeSeized() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || bSeized)
	{
		return false;
	}
	const UVesnaFallComponent* Fall = Character->FindComponentByClass<UVesnaFallComponent>();
	const UVesnaClimbComponent* Climb = Character->FindComponentByClass<UVesnaClimbComponent>();
	return !(Fall && Fall->IsDown()) && !(Climb && Climb->IsBusy()) && !Character->GetCharacterMovement()->IsFalling();
}

FVector UVesnaDragComponent::GetFootLocation() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Body = Character->GetMesh();
	if (Body->GetBoneIndex(TEXT("foot_l")) != INDEX_NONE)
	{
		const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Body->GetAnimInstance());
		if (Anim)
		{
			return Body->GetComponentTransform().TransformPosition(Anim->GetTargets().Ankle);
		}
	}
	return Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - VesnaDrag::HookedAnkle);
}

void UVesnaDragComponent::Seize(ACSHurgador& Captor)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	if (!Stance || !CanBeSeized())
	{
		return;
	}
	FootAtStart = Foot = GetFootLocation();
	HeightAtStart = Character->GetActorLocation().Z;
	HookAtMouth = FootAtStart.Z;
	bSeized = true;
	Hurgador = &Captor;
	State = VesnaDrag::FState();
	const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
	const bool bArmed = Stance->GetStance() == EVesnaStance::Combat && Anim && VesnaGait::DrawPhases(Anim->GetDraw()).bInHand;
	State.Tool = !bArmed ? VesnaDrag::ETool::Crutch
		: Anim->GetWeapon() == EVesnaWeapon::Sword ? VesnaDrag::ETool::Sword : VesnaDrag::ETool::Crossbow;
	bBlowLanded = bAnotherBlow = false;
	Gone = -1.f;
	YawAtStart = Character->GetActorRotation().Yaw;
	Yaw = (Captor.GetActorLocation() - FootAtStart).Rotation().Yaw;
	Stance->Seized(State.Tool == VesnaDrag::ETool::Crutch);
	Character->GetCharacterMovement()->StopMovementImmediately();
	Character->GetCharacterMovement()->DisableMovement();
	if (UCSHealthComponent* Health = Character->FindComponentByClass<UCSHealthComponent>())
	{
		Health->SetImmune(true);
	}
	// Antes se mueve quien tira
	AddTickPrerequisiteActor(&Captor);
	// El garfio entra en la carne
	Wound(Captor.BiteDamage);
}

void UVesnaDragComponent::Wound(float Damage)
{
	UCSHealthComponent* Health = GetOwner()->FindComponentByClass<UCSHealthComponent>();
	if (!Health || Damage <= 0.f)
	{
		return;
	}
	Health->Wound(Damage);
	State.Pain = 0.f;
	GiveUpIfDead();
}

void UVesnaDragComponent::GiveUpIfDead()
{
	const UCSHealthComponent* Health = GetOwner()->FindComponentByClass<UCSHealthComponent>();
	if (Health && Health->IsDead() && State.Limp < 0.f)
	{
		// Ya no se defiende: se la lleva. El golpe a medias acaba sin fuerza
		State.Limp = 0.f;
		bBlowLanded = true;
		bAnotherBlow = false;
	}
}

void UVesnaDragComponent::Strike()
{
	if (!bSeized || State.Limp >= 0.f || State.Rise >= 0.f || Gone >= 0.f || State.Time < VesnaDrag::FallTime)
	{
		return;
	}
	if (State.Swing >= 0.f)
	{
		bAnotherBlow = true;
		return;
	}
	const UVesnaStanceComponent* Stance = GetOwner()->FindComponentByClass<UVesnaStanceComponent>();
	if (State.Tool == VesnaDrag::ETool::Crossbow && !Stance->GetCombat().GetState().bLoaded)
	{
		return;
	}
	State.Swing = 0.f;
	bBlowLanded = false;
}

void UVesnaDragComponent::PlaceByFoot(const FVector& At)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const float Turn = Smooth(State.Time);
	Character->SetActorRotation(FRotator(0.f, YawAtStart + FMath::FindDeltaAngleDegrees(YawAtStart, Yaw) * Turn, 0.f));
	const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
	const FVector Local = Anim ? Anim->GetTargets().Ankle : FVector(9.f, 0.f, VesnaDrag::HookedAnkle);
	const FVector Offset = Character->GetMesh()->GetComponentTransform().TransformPosition(Local) - Character->GetActorLocation();
	Character->SetActorLocation(FVector(At.X - Offset.X, At.Y - Offset.Y, Character->GetActorLocation().Z));
}

float UVesnaDragComponent::Smooth(float Time)
{
	return FMath::SmoothStep(0.f, VesnaDrag::FallTime * 0.9f, Time);
}

void UVesnaDragComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!bSeized || !Character)
	{
		return;
	}
	State.Time += DeltaTime;
	if (State.Pain >= 0.f)
	{
		State.Pain = State.Pain + DeltaTime < VesnaDrag::PainTime ? State.Pain + DeltaTime : -1.f;
	}
	GiveUpIfDead();
	if (State.Limp >= 0.f)
	{
		State.Limp += DeltaTime;
	}
	if (Gone >= 0.f)
	{
		Devoured(DeltaTime);
		return;
	}
	if (State.Rise >= 0.f)
	{
		Rise(DeltaTime);
		return;
	}
	const ACSHurgador* Captor = Hurgador.Get();
	if (Captor && Captor->GetMind().HasSwallowed())
	{
		Gone = 0.f;
		return;
	}
	if (!Captor || Captor->GetMind().GetState() != EHurgadorState::Dragging)
	{
		if (State.Limp >= 0.f)
		{
			// Sin vida no se levanta
			Gone = 0.f;
			return;
		}
		State.Rise = 0.f;
		State.Swing = -1.f;
		RiseFrom = Foot;
		const FVector Den = Captor ? Captor->GetActorLocation() : Foot - Character->GetActorForwardVector() * SafeDistance;
		const FVector Away = (Foot - Den).GetSafeNormal2D();
		RiseTo = FVector(Den.X, Den.Y, FootAtStart.Z) + Away * FMath::Max(SafeDistance, static_cast<float>(FVector::Dist2D(Foot, Den)));
		return;
	}

	if (Captor->GetMind().HasTugged())
	{
		Wound(Captor->TugDamage);
	}

	const FVector Hook = Captor->GetHookLocation();
	Foot = FMath::Lerp(FootAtStart, Hook, Smooth(State.Time));
	const float Floor = HeightAtStart - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	// Tragándosela baja ella entera; antes solo sube el pie al pasar el aro
	if (Captor->GetMind().GetStateTime() < FHurgadorMind::DragTime)
	{
		State.Lift = Smooth(State.Time) * (static_cast<float>(Hook.Z) - Floor - VesnaDrag::HookedAnkle);
		HookAtMouth = static_cast<float>(Hook.Z);
	}
	else
	{
		FVector Sunk = Character->GetActorLocation();
		Sunk.Z = HeightAtStart + static_cast<float>(Hook.Z) - HookAtMouth;
		Character->SetActorLocation(Sunk);
	}
	PlaceByFoot(Foot);
	// Dónde dar; mientras golpea no cambia de idea
	if (State.Swing < 0.f)
	{
		State.Mark = Character->GetMesh()->GetComponentTransform().InverseTransformPosition(Captor->GetForearmLocation());
	}

	if (State.Swing < 0.f)
	{
		return;
	}
	const bool bShot = State.Tool == VesnaDrag::ETool::Crossbow;
	State.Swing += DeltaTime;
	if (!bBlowLanded && State.Swing >= (bShot ? VesnaDrag::ShotHit : VesnaDrag::SwingHit))
	{
		bBlowLanded = true;
		UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>();
		if (bShot)
		{
			Stance->SpendBolt(*Hurgador->GetForearmPiece(), Hurgador->GetForearmLocation());
		}
		Hurgador->HitArm(bShot ? FHurgadorMind::HitsToRelease : 1);
	}
	if (State.Swing >= (bShot ? VesnaDrag::ShotTime : VesnaDrag::SwingTime))
	{
		State.Swing = -1.f;
		if (bAnotherBlow)
		{
			bAnotherBlow = false;
			Strike();
		}
	}
}

void UVesnaDragComponent::Rise(float DeltaTime)
{
	State.Rise += DeltaTime;
	State.Lift = FMath::FInterpTo(State.Lift, 0.f, DeltaTime, 10.f);
	// Primero se aparta empujándose y después se pone en pie sin mover ya el pie
	Foot = FMath::Lerp(RiseFrom, RiseTo, FMath::SmoothStep(0.f, ScootTime, State.Rise));
	PlaceByFoot(Foot);
	if (State.Rise >= VesnaDrag::RiseTime)
	{
		Finish();
	}
}

void UVesnaDragComponent::Finish()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	bSeized = false;
	if (Hurgador.IsValid())
	{
		RemoveTickPrerequisiteActor(Hurgador.Get());
	}
	Hurgador.Reset();
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Character->FindComponentByClass<UVesnaStanceComponent>()->Freed();
	if (UCSHealthComponent* Health = Character->FindComponentByClass<UCSHealthComponent>())
	{
		Health->SetImmune(false);
	}
}

void UVesnaDragComponent::Devoured(float DeltaTime)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaFallComponent* Fall = Character->FindComponentByClass<UVesnaFallComponent>();
	const float Before = Gone;
	Gone += DeltaTime;
	if (Fall && Before <= 0.f)
	{
		Fall->Fade(0.f, 1.f, DevourFade, true);
	}
	if (Gone >= DevourRespawn)
	{
		bSeized = false;
		Hurgador.Reset();
		if (UCSHealthComponent* Health = Character->FindComponentByClass<UCSHealthComponent>())
		{
			Health->SetImmune(false);
		}
		if (Fall)
		{
			Fall->Respawn();
		}
	}
}
