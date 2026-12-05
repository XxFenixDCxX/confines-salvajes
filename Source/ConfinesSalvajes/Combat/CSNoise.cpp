// Confines Salvajes

#include "Combat/CSNoise.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

void UCSNoiseSubsystem::Make(AActor* Source, const FVector& Where, float Radius)
{
	UWorld* World = Source ? Source->GetWorld() : nullptr;
	UCSNoiseSubsystem* Noise = World ? World->GetSubsystem<UCSNoiseSubsystem>() : nullptr;
	if (Noise && Radius > 0.f)
	{
		Noise->OnNoise.Broadcast(Where, Radius, Source);
	}
}
