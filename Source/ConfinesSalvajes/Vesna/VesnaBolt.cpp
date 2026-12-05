// Confines Salvajes

#include "Vesna/VesnaBolt.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace
{
	/** Del origen (la culata) a la punta (cm) */
	constexpr float Length = 23.5f;
}

AVesnaBolt::AVesnaBolt()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetMobility(EComponentMobility::Movable);
	RootComponent = Body;
	InitialLifeSpan = 20.f;
}

FQuat AVesnaBolt::Facing(const FVector& Direction)
{
	return FQuat::FindBetweenVectors(-FVector::XAxisVector, Direction);
}

AVesnaBolt* AVesnaBolt::Shoot(AActor& Shooter, UStaticMesh* Mesh, const FVector& From, const FVector& Velocity)
{
	FActorSpawnParameters Params;
	Params.Owner = &Shooter;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVesnaBolt* Bolt = Shooter.GetWorld()->SpawnActor<AVesnaBolt>(From, Facing(Velocity).Rotator(), Params);
	if (Bolt)
	{
		Bolt->Body->SetStaticMesh(Mesh);
		Bolt->Velocity = Velocity;
	}
	return Bolt;
}

void AVesnaBolt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Velocity.IsZero())
	{
		return;
	}

	Velocity.Z += 0.4f * GetWorld()->GetGravityZ() * DeltaSeconds;
	const FVector Direction = Velocity.GetSafeNormal();
	const FVector Next = GetActorLocation() + Velocity * DeltaSeconds;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaBolt), false, this);
	Params.AddIgnoredActor(GetOwner());
	if (GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Next + Direction * Length, ECC_Visibility, Params))
	{
		// Clavado unos centímetros
		SetActorLocationAndRotation(Hit.ImpactPoint - Direction * (Length - 4.f), Facing(Direction));
		Velocity = FVector::ZeroVector;
		return;
	}
	SetActorLocationAndRotation(Next, Facing(Direction));
}
