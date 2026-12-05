// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CSTrainingDummy.generated.h"

class UCapsuleComponent;
class UCSHealthComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 *  Blanco de pruebas: un saco en un poste. Se vence hacia donde le empuja el golpe, enseña el daño,
 *  se rompe al quedarse sin vida y al poco aparece uno entero en su sitio.
 */
UCLASS()
class CONFINESSALVAJES_API ACSTrainingDummy : public AActor
{
	GENERATED_BODY()

public:

	ACSTrainingDummy();

	virtual void Tick(float DeltaSeconds) override;

	UCSHealthComponent* GetHealth() const { return Health; }

	/** Inclinación actual (grados) */
	float GetLean() const { return Lean.Size(); }

protected:

	virtual void PostRegisterAllComponents() override;
	virtual void BeginPlay() override;

private:

	void HandleDamaged(float Damage, const FVector& Direction);
	void HandleDied(const FVector& Direction);
	void Restore();
	void ShowHealth();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCSHealthComponent> Health;

	/** Gira por el pie del poste: de él cuelga todo lo que se mueve */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Pivot;

	/** Impide arrimarse más de lo que alcanza la espada en guardia */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCapsuleComponent> Blocker;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;

	/** Inclinación en el plano del suelo y su velocidad (grados, grados/s) */
	FVector2D Lean = FVector2D::ZeroVector;
	FVector2D LeanSpeed = FVector2D::ZeroVector;
	/** Segundos desde que se rompió; negativo si está en pie */
	float Broken = -1.f;
	float LastHit = 0.f;
	float ShowHit = 0.f;
};
