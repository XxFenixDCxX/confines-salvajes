// Confines Salvajes

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CSNoise.generated.h"

/** Where: dónde ha sonado. Radius: hasta dónde se oye (cm) */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnCSNoise, const FVector& /*Where*/, float /*Radius*/, AActor* /*Source*/);

/** Los ruidos del mundo: quien suena avisa aquí y quien tiene oídos escucha */
UCLASS()
class CONFINESSALVAJES_API UCSNoiseSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Hace un ruido en el mundo de Source */
	static void Make(AActor* Source, const FVector& Where, float Radius);

	FOnCSNoise OnNoise;
};
