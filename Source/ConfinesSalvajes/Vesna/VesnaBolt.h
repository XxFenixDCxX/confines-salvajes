// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VesnaBolt.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  Virote en vuelo: cae un poco, hace daño a lo que alcanza, se queda clavado moviéndose con ello
 *  y desaparece al rato. Da en lo mismo que la espada: lo que bloquea ECC_Visibility.
 */
UCLASS(NotBlueprintable)
class CONFINESSALVAJES_API AVesnaBolt : public AActor
{
	GENERATED_BODY()

public:

	AVesnaBolt();

	static AVesnaBolt* Shoot(AActor& Shooter, UStaticMesh* Mesh, const FVector& From, const FVector& Velocity, float Damage);

	/** Uno que se le cae de los dedos: cae por su peso y queda tumbado donde dé, sin hacer daño */
	static AVesnaBolt* Drop(AActor& From, UStaticMesh* Mesh, const FTransform& At, const FVector& Velocity);

	virtual void Tick(float DeltaSeconds) override;

	/** Lo deja ya clavado en On, con la punta en Point: para lo que no tiene colisión */
	void Plant(USceneComponent& On, const FVector& Point, const FVector& Direction);

	/** Hasta dónde se oye al clavarse (cm) */
	float ImpactNoise = 0.f;

	bool IsStuck() const { return Velocity.IsZero(); }

	/** Dónde quedan la culata y la punta */
	FVector GetNock() const { return GetActorLocation(); }
	FVector GetTip() const;

	/** Si lo que lo lleva lo aplasta contra el suelo, el suelo lo hunde más en vez de dejar que lo atraviese */
	void DriveIn(float FloorZ);

private:

	/** La malla apunta por -X */
	static FQuat Facing(const FVector& Direction);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Body;

	FVector Velocity = FVector::ZeroVector;
	float Damage = 0.f;
	/** Hasta el primer fotograma de vuelo mira también por detrás: a quemarropa sale ya dentro del blanco */
	bool bLeaving = true;
	bool bLoose = false;
};
