// Confines Salvajes

#include "Vesna/VesnaFallComponent.h"
#include "Hurgador/CSHurgador.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/CSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Vesna/VesnaAnimInstance.h"
#include "Vesna/VesnaDragComponent.h"
#include "Vesna/VesnaFall.h"
#include "Vesna/VesnaStanceComponent.h"

UVesnaFallComponent::UVesnaFallComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UVesnaFallComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		SetCheckpoint(Character->GetActorLocation(), Character->GetActorRotation().Yaw);
		// Primero se mueve el cuerpo y después se calcula la pose del mismo instante
		Character->GetMesh()->AddTickPrerequisiteComponent(this);
	}
}

void UVesnaFallComponent::SetCheckpoint(const FVector& Location, float Yaw)
{
	Checkpoint = Location;
	CheckpointYaw = Yaw;
}

void UVesnaFallComponent::WatchHealth(UCSHealthComponent* Health)
{
	if (Health && Watched.Get() != Health)
	{
		Watched = Health;
		Health->OnDied.AddUObject(this, &UVesnaFallComponent::HandleDied);
	}
}

void UVesnaFallComponent::HandleDied(const FVector& Direction)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	// Enganchada, quien la arrastra se la lleva: reaparece al tragársela
	const UVesnaDragComponent* Drag = Character ? Character->FindComponentByClass<UVesnaDragComponent>() : nullptr;
	if (bDown || !Stance || (Drag && Drag->IsSeized()))
	{
		return;
	}
	bDown = true;
	Time = -1.f;
	bWeaponReleased = bCrutchReleased = bFading = false;
	Weapon = FLoose();
	Crutch = FToppling();
	Push = Stance->GetHurt().Push;
	Stance->Collapse();
}

float UVesnaFallComponent::FindTurn() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UWorld* World = GetWorld();
	const FTransform Mesh = Character->GetMesh()->GetComponentTransform();
	const float Floor = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaFall), false, Character);

	// Por dónde queda la muleta: la tumbada ya está en su sitio; la de la mano vuelca hacia delante desde la contera
	const UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>();
	const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
	const bool bLaid = Anim && Anim->GetTargets().CrutchLay > 0.5f;
	const bool bArmed = Stance && Stance->GetStance() == EVesnaStance::Combat;
	const FVector CrutchTip = Anim ? Mesh.TransformPosition(bLaid ? Anim->GetTargets().LaidTip : Anim->GetTargets().CrutchTip) : Pivot;

	float Best = 0.f;
	int32 BestScore = MAX_int32;
	for (const float Degrees : { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f, 120.f, -120.f, 150.f, -150.f, 180.f })
	{
		const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(Degrees));
		const auto At = [&](const FVector& Local)
		{
			const FVector World3 = Pivot + Spin.RotateVector(Mesh.TransformPosition(Local) - Pivot);
			return FVector(World3.X, World3.Y, Floor + Local.Z);
		};
		int32 Score = 0;
		const FQuat Box = Spin * Mesh.GetRotation();
		if (World->OverlapBlockingTestByChannel(At(VesnaFall::LyingCenter), Box, ECC_Visibility,
			FCollisionShape::MakeBox(VesnaFall::LyingExtent), Params))
		{
			Score += 4;
		}
		if (World->OverlapBlockingTestByChannel(At(VesnaFall::ArmCenter), Box, ECC_Visibility,
			FCollisionShape::MakeBox(VesnaFall::ArmExtent), Params))
		{
			Score += 4;
		}
		// Mejor sin tumbarse encima de la muleta
		if (Anim)
		{
			const FVector CrutchEnd = bLaid ? Mesh.TransformPosition(Anim->GetTargets().LaidTop)
				: CrutchTip + Spin.RotateVector(Mesh.TransformVectorNoScale(FVector(bArmed ? 0.22f : -0.5f, 1.f, 0.f))).GetSafeNormal2D() * 100.f;
			const FVector Lying[] = { At(FVector(-8.f, -6.f, 0.f)), At(FVector(44.f, -24.f, 0.f)), At(FVector(125.f, -27.f, 0.f)) };
			for (int32 Part = 0; Part < 2; ++Part)
			{
				FVector OnCrutch, OnBody;
				FMath::SegmentDistToSegment(FVector(CrutchTip.X, CrutchTip.Y, 0.f), FVector(CrutchEnd.X, CrutchEnd.Y, 0.f),
					FVector(Lying[Part].X, Lying[Part].Y, 0.f), FVector(Lying[Part + 1].X, Lying[Part + 1].Y, 0.f), OnCrutch, OnBody);
				if (FVector::Dist(OnCrutch, OnBody) < 14.f)
				{
					Score += 1;
					break;
				}
			}
		}
		// Sin pared por medio y con suelo debajo de todo el cuerpo
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, At(FVector(0.f, -22.f, 45.f)), At(FVector(135.f, -22.f, 25.f)), ECC_Visibility, Params))
		{
			Score += 4;
		}
		for (const float Along : { 45.f, 90.f, 125.f })
		{
			if (!World->LineTraceSingleByChannel(Hit, At(FVector(Along, -22.f, 40.f)), At(FVector(Along, -22.f, -15.f)), ECC_Visibility, Params))
			{
				Score += 2;
			}
		}
		// Ni tendida sobre la boca de una madriguera
		for (const float Along : { 0.f, 60.f, 120.f })
		{
			if (ACSHurgador::IsOverMouth(*World, At(FVector(Along, -22.f, 0.f))))
			{
				Score += 3;
				break;
			}
		}
		if (Score < BestScore)
		{
			Best = Degrees;
			BestScore = Score;
		}
		if (Score == 0)
		{
			break;
		}
	}
	return Best;
}

void UVesnaFallComponent::PlaceBody()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (FMath::IsNearlyZero(Turn))
	{
		return;
	}
	const float Angle = Turn * FMath::SmoothStep(VesnaFall::TurnFrom, VesnaFall::TurnTo, Time);
	const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(Angle));
	Character->SetActorLocationAndRotation(Pivot + Spin.RotateVector(StartLocation - Pivot), FRotator(0.f, StartYaw + Angle, 0.f));
}

void UVesnaFallComponent::ReleaseWeapon()
{
	bWeaponReleased = true;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>();
	UStaticMeshComponent* Prop = Stance->LetGoOfWeapon();
	if (!Prop || !Prop->GetStaticMesh())
	{
		return;
	}
	const FTransform At = Prop->GetComponentTransform();
	Prop->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	const FBoxSphereBounds Bounds = Prop->GetStaticMesh()->GetBounds();
	Weapon.Prop = Prop;
	Weapon.Offset = Bounds.Origin;
	Weapon.Extent = Bounds.BoxExtent;
	Weapon.Center = At.TransformPosition(Bounds.Origin);
	Weapon.Rotation = At.GetRotation();
	// Se le va hacia delante y hacia su derecha, lejos de donde cae ella
	const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(Turn * (1.f - FMath::SmoothStep(VesnaFall::TurnFrom, VesnaFall::TurnTo, Time))));
	const FTransform Mesh = Character->GetMesh()->GetComponentTransform();
	Weapon.Velocity = Spin.RotateVector(Mesh.TransformVectorNoScale(FVector(-90.f, 75.f, 20.f)));

	// Queda tumbada sobre su cara más ancha, girando lo menos posible
	const int32 Thin = Weapon.Extent.X <= Weapon.Extent.Y ? (Weapon.Extent.X <= Weapon.Extent.Z ? 0 : 2) : (Weapon.Extent.Y <= Weapon.Extent.Z ? 1 : 2);
	FVector Axis = FVector::ZeroVector;
	Axis[Thin] = 1.f;
	const FVector Now = Weapon.Rotation.RotateVector(Axis);
	Weapon.Flat = FQuat::FindBetweenNormals(Now, Now.Z >= 0.f ? FVector::UpVector : -FVector::UpVector) * Weapon.Rotation;
}

void UVesnaFallComponent::UpdateLoose(float DeltaTime)
{
	UStaticMeshComponent* Prop = Weapon.Prop.Get();
	if (!Prop || Weapon.bResting)
	{
		return;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaLoose), false, GetOwner());
	Weapon.Velocity.Z += GetWorld()->GetGravityZ() * DeltaTime;
	Weapon.Rotation = FMath::QInterpConstantTo(Weapon.Rotation, Weapon.Flat, DeltaTime, 5.f);
	FVector Next = Weapon.Center + Weapon.Velocity * DeltaTime;

	// Contra una pared se queda corta
	const FVector Level(Weapon.Velocity.X, Weapon.Velocity.Y, 0.f);
	FHitResult Hit;
	if (!Level.IsNearlyZero() && GetWorld()->LineTraceSingleByChannel(Hit, Weapon.Center,
		FVector(Next.X, Next.Y, Weapon.Center.Z) + Level.GetSafeNormal() * Weapon.Extent.GetMax(), ECC_Visibility, Params))
	{
		Next.X = Weapon.Center.X;
		Next.Y = Weapon.Center.Y;
		Weapon.Velocity.X = Weapon.Velocity.Y = 0.f;
	}

	// Ninguna esquina por debajo del suelo
	float Reach = 0.f;
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		const FVector Local((Corner & 1) ? Weapon.Extent.X : -Weapon.Extent.X, (Corner & 2) ? Weapon.Extent.Y : -Weapon.Extent.Y,
			(Corner & 4) ? Weapon.Extent.Z : -Weapon.Extent.Z);
		Reach = FMath::Max(Reach, static_cast<float>(-Weapon.Rotation.RotateVector(Local).Z));
	}
	if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(Next.X, Next.Y, Weapon.Center.Z + 5.f), FVector(Next.X, Next.Y, Next.Z - Reach - 1.f), ECC_Visibility, Params)
		&& Next.Z - Reach <= Hit.ImpactPoint.Z)
	{
		// En cuanto toca el suelo deja de avanzar: no resbala
		Next = FVector(Weapon.Center.X, Weapon.Center.Y, Hit.ImpactPoint.Z + Reach);
		Weapon.Velocity = FVector::ZeroVector;
		Weapon.bResting = Weapon.Rotation.AngularDistance(Weapon.Flat) < 0.02f;
	}
	Weapon.Center = Next;
	Prop->SetWorldLocationAndRotation(Weapon.Center - Weapon.Rotation.RotateVector(Weapon.Offset), Weapon.Rotation);
}

void UVesnaFallComponent::ReleaseCrutch()
{
	bCrutchReleased = true;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>();
	FVector Top, Tip, Facing;
	if (!Stance->LetGoOfCrutch(Top, Tip, Facing))
	{
		return;
	}
	const FTransform Mesh = Character->GetMesh()->GetComponentTransform();
	const bool bArmed = Stance->GetStance() == EVesnaStance::Combat;
	// Vuelca hacia delante: en la mano, algo hacia su derecha; en la axila, algo hacia su izquierda
	const float Left = Turn * (1.f - FMath::SmoothStep(VesnaFall::TurnFrom, VesnaFall::TurnTo, Time));
	const FVector Way = FQuat(FVector::UpVector, FMath::DegreesToRadians(Left))
		.RotateVector(Mesh.TransformVectorNoScale(FVector(bArmed ? 0.22f : -0.5f, 1.f, 0.f))).GetSafeNormal2D();

	Crutch.bActive = true;
	Crutch.Tip = Tip;
	Crutch.Length = FVector::Dist(Top, Tip);
	Crutch.Axis = (Top - Tip).GetSafeNormal();
	// Cuánto baja hasta apoyar el extremo en el suelo
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaCrutch), false, Character);
	const FVector End = Tip + Way * Crutch.Length;
	FHitResult Hit;
	const float Floor = GetWorld()->LineTraceSingleByChannel(Hit, End + FVector(0.f, 0.f, 40.f), End - FVector(0.f, 0.f, 150.f), ECC_Visibility, Params)
		? Hit.ImpactPoint.Z : Tip.Z;
	const float Rise = FMath::Clamp((Floor + 3.f - Tip.Z) / Crutch.Length, -0.9f, 0.9f);
	Crutch.Goal = Way * FMath::Sqrt(1.f - Rise * Rise) + FVector(0.f, 0.f, Rise);
	Crutch.Total = FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(Crutch.Axis, Crutch.Goal)), -1.f, 1.f));
	Crutch.Facing = Facing;
	const FVector Across = FVector::CrossProduct(FVector::UpVector, Way);
	Crutch.FacingGoal = FVector::DotProduct(Across, Facing) >= 0.f ? Across : -Across;
	// El empujón de soltarla
	Crutch.Speed = 0.9f;
}

void UVesnaFallComponent::UpdateCrutch(float DeltaTime)
{
	if (!Crutch.bActive || Crutch.bResting)
	{
		return;
	}
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaCrutch), false, Character);

	// Como una vara que cae: cuanto más tumbada, más deprisa
	const auto Direction = [this](float Angle)
	{
		const float Alpha = Crutch.Total > UE_SMALL_NUMBER ? Angle / Crutch.Total : 1.f;
		return FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Crutch.Axis, Crutch.Goal), Alpha).RotateVector(Crutch.Axis);
	};
	const float Lean = FMath::Acos(FMath::Clamp(static_cast<float>(Direction(Crutch.Angle).Z), -1.f, 1.f));
	Crutch.Speed += 14.f * FMath::Sin(FMath::Max(Lean, 0.15f)) * DeltaTime;
	float Next = FMath::Min(Crutch.Angle + Crutch.Speed * DeltaTime, Crutch.Total);
	FHitResult Hit;
	const FVector From = Crutch.Tip + FVector(0.f, 0.f, 2.f);
	const auto Blocked = [&](float Angle)
	{
		const FVector Along = Direction(Angle);
		return GetWorld()->LineTraceSingleByChannel(Hit, From, Crutch.Tip + Along * Crutch.Length + Along.GetSafeNormal2D() * 3.f, ECC_Visibility, Params);
	};
	if (Next < Crutch.Total - 0.05f && Blocked(Next))
	{
		// Algo la para: se busca dónde toca y queda apoyada ahí
		float Free = Crutch.Angle;
		for (int32 Half = 0; Half < 8; ++Half)
		{
			const float Middle = 0.5f * (Free + Next);
			(Blocked(Middle) ? Next : Free) = Middle;
		}
		Next = Free;
		Crutch.bResting = true;
	}
	Crutch.Angle = Next;
	Crutch.bResting |= Crutch.Angle >= Crutch.Total;
	const float Alpha = Crutch.Total > UE_SMALL_NUMBER ? Crutch.Angle / Crutch.Total : 1.f;
	const FVector Axis = Direction(Crutch.Angle);
	const FVector Facing = FMath::Lerp(Crutch.Facing, Crutch.FacingGoal, Alpha).GetSafeNormal(UE_SMALL_NUMBER, Crutch.FacingGoal);
	// La contera, que no se desplaza, se asienta de canto al final
	const FVector Tip = Crutch.Tip + FVector(0.f, 0.f, FMath::Max(3.f - static_cast<float>(Crutch.Tip.Z - GetOwner()->GetActorLocation().Z
		+ Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), 0.f) * FMath::SmoothStep(0.7f, 1.f, Alpha));
	Stance->SetCrutch(Tip + Axis * Crutch.Length, Tip, Facing);
}

bool UVesnaFallComponent::GetCrutchRest(FVector& Tip, FVector& Top) const
{
	Tip = Crutch.Tip;
	const FVector Axis = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Crutch.Axis, Crutch.Goal),
		Crutch.Total > UE_SMALL_NUMBER ? Crutch.Angle / Crutch.Total : 1.f).RotateVector(Crutch.Axis);
	Top = Tip + Axis * Crutch.Length;
	return Crutch.bActive && Crutch.bResting;
}

bool UVesnaFallComponent::GetWeaponRest(FVector& Center) const
{
	Center = Weapon.Center;
	return Weapon.Prop.IsValid() && Weapon.bResting;
}

void UVesnaFallComponent::Fade(float From, float To, float Seconds, bool bHold) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const APlayerController* Player = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (Player && Player->PlayerCameraManager)
	{
		Player->PlayerCameraManager->StartCameraFade(From, To, Seconds, FLinearColor::Black, false, bHold);
	}
}

void UVesnaFallComponent::Respawn()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>();
	bDown = false;
	Time = -1.f;
	Weapon = FLoose();
	Crutch = FToppling();
	Character->GetCharacterMovement()->StopMovementImmediately();
	Character->SetActorLocationAndRotation(Checkpoint, FRotator(0.f, CheckpointYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Stance->Revive();
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance()))
	{
		Anim->Restart();
	}
	if (AController* Controller = Character->GetController())
	{
		Controller->SetControlRotation(FRotator(-10.f, CheckpointYaw, 0.f));
	}
	if (Watched.IsValid())
	{
		Watched->Restore();
	}
	Fade(1.f, 0.f, FadeInTime, false);
}

void UVesnaFallComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!bDown || !Character)
	{
		return;
	}
	if (Time < 0.f)
	{
		// En el aire, primero llega al suelo y apoya el pie
		const UVesnaAnimInstance* Landing = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
		if (Character->GetCharacterMovement()->IsFalling() || (Landing && !Landing->IsGrounded()))
		{
			return;
		}
		Time = 0.f;
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->GetCharacterMovement()->DisableMovement();
		StartLocation = Character->GetActorLocation();
		StartYaw = Character->GetActorRotation().Yaw;
		const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
		const FVector Foot = Anim ? Anim->GetTargets().Ankle : FVector(9.f, 0.f, 0.f);
		Pivot = Character->GetMesh()->GetComponentTransform().TransformPosition(FVector(Foot.X, Foot.Y, 0.f));
		Turn = FindTurn();
		return;
	}
	Time += DeltaTime;
	PlaceBody();
	if (!bWeaponReleased && Time >= VesnaFall::WeaponLoose)
	{
		ReleaseWeapon();
	}
	if (!bCrutchReleased && Time >= VesnaFall::CrutchLoose)
	{
		ReleaseCrutch();
	}
	UpdateLoose(DeltaTime);
	UpdateCrutch(DeltaTime);
	if (!bFading && Time >= FadeAt)
	{
		bFading = true;
		Fade(0.f, 1.f, FadeOutTime, true);
	}
	if (Time >= RespawnAt)
	{
		Respawn();
	}
}
