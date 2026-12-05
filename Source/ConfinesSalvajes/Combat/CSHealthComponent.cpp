// Confines Salvajes

#include "Combat/CSHealthComponent.h"
#include "GameFramework/Actor.h"

float FCSHealth::Take(float Damage)
{
	if (Damage <= 0.f || IsDead() || ProtectedFor > 0.f)
	{
		return 0.f;
	}
	const float Done = FMath::Min(Damage, Current);
	Current -= Done;
	ProtectedFor = Grace;
	return Done;
}

UCSHealthComponent::UCSHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCSHealthComponent::OnRegister()
{
	Super::OnRegister();
	Health.Max = MaxHealth;
	Health.Grace = GraceTime;
	Health.Reset();
	if (AActor* Owner = GetOwner())
	{
		Owner->OnTakePointDamage.AddUniqueDynamic(this, &UCSHealthComponent::HandlePointDamage);
		Owner->OnTakeAnyDamage.AddUniqueDynamic(this, &UCSHealthComponent::HandleAnyDamage);
	}
}

void UCSHealthComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Health.Update(DeltaTime);
}

void UCSHealthComponent::HandlePointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy, FVector HitLocation,
	UPrimitiveComponent* HitComponent, FName BoneName, FVector ShotFromDirection, const UDamageType* DamageType, AActor* DamageCauser)
{
	Incoming = ShotFromDirection;
}

void UCSHealthComponent::HandleAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	const FVector Direction = Incoming;
	Incoming = FVector::ZeroVector;
	if (!bImmune)
	{
		Hurt(Damage, Direction);
	}
}

void UCSHealthComponent::Wound(float Damage)
{
	Health.ProtectedFor = 0.f;
	Hurt(Damage, FVector::ZeroVector);
}

void UCSHealthComponent::Hurt(float Damage, const FVector& Direction)
{
	const float Done = Health.Take(Damage);
	if (Done <= 0.f)
	{
		return;
	}
	OnDamaged.Broadcast(Done, Direction);
	if (Health.IsDead())
	{
		OnDied.Broadcast(Direction);
	}
}
