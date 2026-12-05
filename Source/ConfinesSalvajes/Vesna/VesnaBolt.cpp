// Confines Salvajes

#include "Vesna/VesnaBolt.h"
#include "Combat/CSNoise.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	/** Del origen (la culata) a la punta (cm) */
	constexpr float Length = 23.5f;
	/** Lo que entra: el hierro entero (cm) */
	constexpr float Depth = 6.f;
	/** Lo más tumbado que se clava respecto a la perpendicular: cos 50º. De refilón, muerde y se mete */
	constexpr float Bite = 0.64f;
	/** De la culata hacia atrás, hasta cerca del cuerpo de quien dispara (cm) */
	constexpr float Behind = 35.f;
	/** Lo que abultan las plumas (cm) */
	constexpr float Vanes = 1.5f;
}

AVesnaBolt::AVesnaBolt()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetMobility(EComponentMobility::Movable);
	// Clavado en una pieza estirada no debe deformarse
	Body->SetUsingAbsoluteScale(true);
	RootComponent = Body;
	InitialLifeSpan = 20.f;
}

FQuat AVesnaBolt::Facing(const FVector& Direction)
{
	return FQuat::FindBetweenVectors(-FVector::XAxisVector, Direction);
}

AVesnaBolt* AVesnaBolt::Shoot(AActor& Shooter, UStaticMesh* Mesh, const FVector& From, const FVector& Velocity, float Damage)
{
	FActorSpawnParameters Params;
	Params.Owner = &Shooter;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVesnaBolt* Bolt = Shooter.GetWorld()->SpawnActor<AVesnaBolt>(From, Facing(Velocity).Rotator(), Params);
	if (Bolt)
	{
		Bolt->Body->SetStaticMesh(Mesh);
		Bolt->Velocity = Velocity;
		Bolt->Damage = Damage;
	}
	return Bolt;
}

AVesnaBolt* AVesnaBolt::Drop(AActor& From, UStaticMesh* Mesh, const FTransform& At, const FVector& Velocity)
{
	AVesnaBolt* Bolt = Shoot(From, Mesh, At.GetLocation(), Velocity, 0.f);
	if (Bolt)
	{
		Bolt->SetActorRotation(At.GetRotation());
		Bolt->bLoose = true;
	}
	return Bolt;
}

void AVesnaBolt::Plant(USceneComponent& On, const FVector& Point, const FVector& Direction)
{
	SetActorLocationAndRotation(Point - Direction * Length, Facing(Direction));
	Velocity = FVector::ZeroVector;
	UCSNoiseSubsystem::Make(this, Point, ImpactNoise);
	AttachToComponent(&On, FAttachmentTransformRules::KeepWorldTransform);
}

void AVesnaBolt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsStuck())
	{
		return;
	}
	if (bLoose)
	{
		Velocity.Z += GetWorld()->GetGravityZ() * DeltaSeconds;
		// Por el aire se va poniendo plano
		const FVector Pointing = GetActorQuat().RotateVector(-FVector::XAxisVector);
		const FQuat Flat = Facing(FVector(Pointing.X, Pointing.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector));
		const FQuat Turned = FMath::QInterpConstantTo(GetActorQuat(), Flat, DeltaSeconds, 5.f);
		const FVector Middle = GetActorLocation() + GetActorQuat().RotateVector(-FVector::XAxisVector) * (Length * 0.5f);
		const FVector Next = Middle + Velocity * DeltaSeconds;
		FHitResult Floor;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaDropped), false, this);
		Params.AddIgnoredActor(GetOwner());
		const FVector Along = Turned.RotateVector(-FVector::XAxisVector) * (Length * 0.5f);
		if (GetWorld()->LineTraceSingleByChannel(Floor, Middle, Next - FVector(0.f, 0.f, Vanes + FMath::Abs(Along.Z)), ECC_Visibility, Params)
			&& Floor.ImpactNormal.Z > 0.5f)
		{
			const FVector Level = Facing(FVector(Along.X, Along.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector)).RotateVector(-FVector::XAxisVector);
			SetActorLocationAndRotation(FVector(Next.X, Next.Y, Floor.ImpactPoint.Z + Vanes) - Level * (Length * 0.5f), Facing(Level));
			Velocity = FVector::ZeroVector;
			return;
		}
		SetActorLocationAndRotation(Next - Along, Turned);
		return;
	}

	Velocity.Z += 0.4f * GetWorld()->GetGravityZ() * DeltaSeconds;
	const FVector Direction = Velocity.GetSafeNormal();
	const FVector Next = GetActorLocation() + Velocity * DeltaSeconds;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaBolt), false, this);
	Params.AddIgnoredActor(GetOwner());
	const FVector From = GetActorLocation() - Direction * (bLeaving ? Behind : 0.f);
	bLeaving = false;
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, Next + Direction * Length, ECC_Visibility, Params))
	{
		// Clavado unos centímetros; si venía de refilón, quedaría apoyado en la superficie
		FVector Set = Direction;
		const FVector Into = -Hit.ImpactNormal;
		const float Square = FVector::DotProduct(Direction, Into);
		if (Square < Bite)
		{
			Set = Into * Bite + (Direction - Into * Square).GetSafeNormal() * FMath::Sqrt(1.f - Bite * Bite);
		}
		SetActorLocationAndRotation(Hit.ImpactPoint - Set * (Length - Depth), Facing(Set));
		Velocity = FVector::ZeroVector;
		UCSNoiseSubsystem::Make(this, Hit.ImpactPoint, ImpactNoise);
		if (UPrimitiveComponent* Struck = Hit.GetComponent())
		{
			AttachToComponent(Struck, FAttachmentTransformRules::KeepWorldTransform, Hit.BoneName);
		}
		if (Hit.GetActor())
		{
			const APawn* Shooter = Cast<APawn>(GetOwner());
			UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage, Direction, Hit,
				Shooter ? Shooter->GetController() : nullptr, this, nullptr);
		}
		return;
	}
	SetActorLocationAndRotation(Next, Facing(Direction));
}

FVector AVesnaBolt::GetTip() const
{
	return GetActorLocation() + GetActorQuat().RotateVector(-FVector::XAxisVector) * Length;
}

void AVesnaBolt::DriveIn(float FloorZ)
{
	const FVector Direction = (GetTip() - GetNock()) / Length;
	const float Under = FloorZ + Vanes - GetNock().Z;
	if (Under > 0.f && Direction.Z > 0.1f)
	{
		SetActorLocation(GetActorLocation() + Direction * FMath::Min(Under / Direction.Z, Length));
	}
}
