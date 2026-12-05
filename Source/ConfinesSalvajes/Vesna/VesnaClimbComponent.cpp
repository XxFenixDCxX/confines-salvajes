// Confines Salvajes

#include "Vesna/VesnaClimbComponent.h"
#include "Combat/CSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Vesna/VesnaAnimInstance.h"
#include "Vesna/VesnaBootComponent.h"
#include "Vesna/VesnaStanceComponent.h"

const FName UVesnaClimbComponent::LedgeTag(TEXT("Trepable"));

UVesnaClimbComponent::UVesnaClimbComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UVesnaClimbComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		// Primero se mueve el cuerpo y después se calcula la pose del mismo instante
		Character->GetMesh()->AddTickPrerequisiteComponent(this);
	}
}

bool UVesnaClimbComponent::FindLedge(FVesnaLedge& Out) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UWorld* World = GetWorld();
	if (!Character || !World)
	{
		return false;
	}

	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight());
	const FVector Ahead = Character->GetActorForwardVector().GetSafeNormal2D();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaLedge), false, Character);

	// La pared, a media pierna
	FHitResult Wall;
	const FVector Low = Feet + FVector(0.f, 0.f, VesnaClimb::MinHeight - 8.f);
	if (!World->LineTraceSingleByChannel(Wall, Low, Low + Ahead * (Radius + 90.f), ECC_Visibility, Params)
		|| !Wall.GetActor() || !Wall.GetActor()->ActorHasTag(LedgeTag))
	{
		return false;
	}
	const FVector Inwards = -Wall.ImpactNormal.GetSafeNormal2D();
	if (FVector::DotProduct(Inwards, Ahead) < FMath::Cos(FMath::DegreesToRadians(50.f)))
	{
		return false;
	}

	FVesnaLedge Found;
	Found.Yaw = Inwards.Rotation().Yaw;
	Found.Origin = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Feet.Z);

	// Lo de arriba: a la misma altura en el canto, bajo las manos, y hasta el fondo
	const auto Top = [&](float X, float Y, float& Height)
	{
		const FVector Above = Found.ToWorld(FVector(X, Y, VesnaClimb::MaxHeight + 30.f));
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Above, Found.ToWorld(FVector(X, Y, 5.f)), ECC_Visibility, Params)
			|| Hit.bStartPenetrating || Hit.ImpactNormal.Z < 0.95f)
		{
			return false;
		}
		Height = Hit.ImpactPoint.Z - Feet.Z;
		return true;
	};
	if (!Top(0.f, 4.f, Found.Height) || Found.Height < VesnaClimb::MinHeight || Found.Height > VesnaClimb::MaxHeight)
	{
		return false;
	}
	for (const FVector2f& Point : { FVector2f(30.f, 4.f), FVector2f(-45.f, 4.f), FVector2f(0.f, 80.f), FVector2f(-38.f, VesnaClimb::Depth) })
	{
		float Height;
		if (!Top(Point.X, Point.Y, Height) || !FMath::IsNearlyEqual(Height, Found.Height, 3.f))
		{
			return false;
		}
	}

	// Sitio para ponerse en pie arriba y para arrimarse abajo
	const float Half = Capsule->GetScaledCapsuleHalfHeight();
	const auto Free = [&](const FVector& At)
	{
		return !World->OverlapBlockingTestByChannel(Found.ToWorld(At) + FVector(0.f, 0.f, Half + 3.f), FQuat::Identity,
			Capsule->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Radius - 1.f, Half), Params);
	};
	if (!Free(FVector(0.f, VesnaClimb::EndDistance, Found.Height)) || !Free(FVector(0.f, -VesnaClimb::StartDistance - 1.f, 0.f)))
	{
		return false;
	}

	Out = Found;
	return true;
}

bool UVesnaClimbComponent::TryClimb()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	const UVesnaBootComponent* Boot = Character ? Character->FindComponentByClass<UVesnaBootComponent>() : nullptr;
	if ((Boot && Boot->IsBusy()) || IsBusy() || !Stance || Stance->GetCombat().IsBusy() || Stance->IsHurt() || !Character->GetCharacterMovement()->IsMovingOnGround()
		|| !FindLedge(Ledge))
	{
		return false;
	}

	Stance->SetLocked(true);
	Stance->SetWantsToAim(false);
	Stance->SetStance(EVesnaStance::Movement);
	Stance->SetPosture(EVesnaPosture::Standing);
	SetPhase(EPhase::Preparing);
	return true;
}

void UVesnaClimbComponent::SetPhase(EPhase NewPhase)
{
	Phase = NewPhase;
	Time = 0.f;
	// Desde que va a por el borde hasta que está en pie arriba, nada le hace daño
	if (UCSHealthComponent* Health = GetOwner()->FindComponentByClass<UCSHealthComponent>())
	{
		Health->SetImmune(IsBusy());
	}
}

void UVesnaClimbComponent::PlaceBody()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const float Half = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Fix = 1.f - FMath::SmoothStep(0.f, 0.35f, Time);
	Character->SetActorLocationAndRotation(Ledge.ToWorld(Frame.Root) + FVector(0.f, 0.f, Half) + Slip * Fix,
		FRotator(0.f, Ledge.Yaw + Frame.Yaw + SlipYaw * Fix, 0.f));
}

void UVesnaClimbComponent::Finish()
{
	if (UVesnaStanceComponent* Stance = GetOwner()->FindComponentByClass<UVesnaStanceComponent>())
	{
		Stance->SetLocked(false);
	}
	SetPhase(EPhase::None);
}

void UVesnaClimbComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	const UVesnaAnimInstance* Anim = Character ? Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
	if (Phase == EPhase::None || !Stance || !Anim)
	{
		return;
	}
	Time += DeltaTime;

	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	switch (Phase)
	{
	case EPhase::Preparing:
		if (Anim->IsReadyToClimb() && !Character->bIsCrouched)
		{
			SetPhase(EPhase::Approaching);
		}
		else if (Time > 4.f)
		{
			Finish();
		}
		break;

	case EPhase::Approaching:
	{
		const FVector Goal = Ledge.ToWorld(FVector(0.f, -VesnaClimb::StartDistance, 0.f));
		const FVector Left = FVector(Goal.X - Feet.X, Goal.Y - Feet.Y, 0.f);
		if (Left.Size() > 6.f && Time < 2.5f)
		{
			Character->AddMovementInput(Left.GetSafeNormal(), FMath::Clamp(Left.Size() / 40.f, 0.35f, 1.f));
			break;
		}
		if (Left.Size() > 40.f)
		{
			Finish();
			break;
		}
		// Quieta del todo antes de soltar la postura de andar
		if (Character->GetVelocity().Size2D() > 4.f || !Anim->IsStill())
		{
			break;
		}
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->GetCharacterMovement()->DisableMovement();
		IdleTime = Anim->GetClock();
		Slip = FVector(Feet.X - Goal.X, Feet.Y - Goal.Y, 0.f);
		SlipYaw = FRotator::NormalizeAxis(Character->GetActorRotation().Yaw - Ledge.Yaw);
		SetPhase(EPhase::Climbing);
		Frame = VesnaClimb::Evaluate(Ledge.Height, 0.f, IdleTime);
		PlaceBody();
		break;
	}

	case EPhase::Climbing:
		if (Time < VesnaClimb::Duration(Ledge.Height))
		{
			Frame = VesnaClimb::Evaluate(Ledge.Height, Time, IdleTime);
			PlaceBody();
			break;
		}
		Frame = VesnaClimb::Evaluate(Ledge.Height, VesnaClimb::Duration(Ledge.Height), IdleTime);
		PlaceBody();
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Stance->SetPosture(EVesnaPosture::Kneeling);
		SetPhase(EPhase::Picking);
		break;

	case EPhase::Picking:
		// Un instante quieta, rodilla en tierra, y coge la muleta
		if (Time > 0.35f && Stance->GetPosture() == EVesnaPosture::Kneeling)
		{
			Stance->SetPosture(EVesnaPosture::Crouched);
		}
		else if (Time > 0.35f + VesnaGait::KneelTime)
		{
			Stance->SetPosture(EVesnaPosture::Standing);
			SetPhase(EPhase::Rising);
		}
		break;

	case EPhase::Rising:
		if (Time > VesnaGait::CrouchTime)
		{
			Finish();
		}
		break;

	default:
		break;
	}
}
