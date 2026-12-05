// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CSCheckpoint.generated.h"

class UBoxComponent;

/** Punto de control: al pasar por él, Vesna reaparece aquí mirando hacia donde mira el actor. No se ve */
UCLASS()
class CONFINESSALVAJES_API ACSCheckpoint : public AActor
{
	GENERATED_BODY()

public:

	ACSCheckpoint();

	/** Vesna ha llegado */
	void Reach(AActor* Who);

	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

private:

	UPROPERTY(VisibleAnywhere, Category = "Punto de control")
	TObjectPtr<UBoxComponent> Area;
};
