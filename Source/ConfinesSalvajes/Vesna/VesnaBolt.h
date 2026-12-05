// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VesnaBolt.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/** Virote en vuelo: cae un poco, se queda clavado donde da y desaparece al rato. Todavía no hace daño */
UCLASS(NotBlueprintable)
class CONFINESSALVAJES_API AVesnaBolt : public AActor
{
	GENERATED_BODY()

public:

	AVesnaBolt();

	static AVesnaBolt* Shoot(AActor& Shooter, UStaticMesh* Mesh, const FVector& From, const FVector& Velocity);

	virtual void Tick(float DeltaSeconds) override;

private:

	/** La malla apunta por -X */
	static FQuat Facing(const FVector& Direction);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Body;

	FVector Velocity = FVector::ZeroVector;
};
