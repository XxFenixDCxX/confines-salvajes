// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CSHealthComponent.generated.h"

/** Las cuentas de la vida, sin actor: para Vesna, los blancos y los monstruos */
struct CONFINESSALVAJES_API FCSHealth
{
	float Max = 100.f;
	float Current = 100.f;
	/** Segundos sin poder recibir daño tras un golpe */
	float Grace = 0.f;
	float ProtectedFor = 0.f;

	/** Devuelve el daño que de verdad ha hecho */
	float Take(float Damage);
	void Update(float DeltaSeconds) { ProtectedFor = FMath::Max(ProtectedFor - DeltaSeconds, 0.f); }
	void Reset() { Current = Max; ProtectedFor = 0.f; }
	bool IsDead() const { return Current <= 0.f; }
};

/** Direction: hacia dónde empuja el golpe (cero si no se sabe) */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnCSDamaged, float /*Damage*/, const FVector& /*Direction*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCSDied, const FVector& /*Direction*/);

/** Vida de un actor, sobre el daño de Unreal (UGameplayStatics::ApplyPointDamage y compañía) */
UCLASS(ClassGroup = (Confines), meta = (BlueprintSpawnableComponent))
class CONFINESSALVAJES_API UCSHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCSHealthComponent();

	UPROPERTY(EditAnywhere, Category = "Vida", meta = (ClampMin = 1))
	float MaxHealth = 100.f;

	/** Invulnerabilidad tras recibir un golpe (s) */
	UPROPERTY(EditAnywhere, Category = "Vida", meta = (ClampMin = 0))
	float GraceTime = 0.f;

	UFUNCTION(BlueprintPure, Category = "Vida")
	float GetHealth() const { return Health.Current; }

	UFUNCTION(BlueprintPure, Category = "Vida")
	bool IsDead() const { return Health.IsDead(); }

	/** Vuelve a tenerla entera */
	UFUNCTION(BlueprintCallable, Category = "Vida")
	void Restore() { Health.Reset(); }

	/** Mientras esté inmune, los golpes no le hacen nada */
	void SetImmune(bool bNewImmune) { bImmune = bNewImmune; }

	/** Una herida de quien ya la tiene cogida: no la paran la inmunidad ni la gracia del golpe anterior */
	void Wound(float Damage);

	FOnCSDamaged OnDamaged;
	FOnCSDied OnDied;

protected:

	virtual void OnRegister() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	UFUNCTION()
	void HandlePointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy, FVector HitLocation,
		UPrimitiveComponent* HitComponent, FName BoneName, FVector ShotFromDirection, const UDamageType* DamageType, AActor* DamageCauser);

	UFUNCTION()
	void HandleAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	void Hurt(float Damage, const FVector& Direction);

	FCSHealth Health;
	bool bImmune = false;
	/** De dónde venía el golpe que se está recibiendo: el aviso con dirección llega antes que el general */
	FVector Incoming = FVector::ZeroVector;
};
