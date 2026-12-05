// Confines Salvajes

#include "Vesna/VesnaBolt.h"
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

void AVesnaBolt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsStuck())
	{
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
