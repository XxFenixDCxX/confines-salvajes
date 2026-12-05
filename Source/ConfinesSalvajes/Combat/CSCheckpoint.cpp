// Confines Salvajes

#include "Combat/CSCheckpoint.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Vesna/VesnaFallComponent.h"

ACSCheckpoint::ACSCheckpoint()
{
	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetBoxExtent(FVector(100.f, 100.f, 120.f));
	// Solo avisa: ni se choca con ella ni paran en ella la espada o los virotes
	Area->SetCollisionProfileName(TEXT("Trigger"));
	Area->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	RootComponent = Area;
}

void ACSCheckpoint::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);
	Reach(OtherActor);
}

void ACSCheckpoint::Reach(AActor* Who)
{
	ACharacter* Character = Cast<ACharacter>(Who);
	UVesnaFallComponent* Fall = Character ? Character->FindComponentByClass<UVesnaFallComponent>() : nullptr;
	if (!Fall || Fall->IsDown())
	{
		return;
	}
	// De pie sobre el suelo que haya debajo
	const float Half = Character->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	FVector At = GetActorLocation();
	FHitResult Floor;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CSCheckpoint), false, this);
	Params.AddIgnoredActor(Character);
	if (GetWorld()->LineTraceSingleByChannel(Floor, At, At - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params))
	{
		At.Z = Floor.ImpactPoint.Z + Half + 2.f;
	}
	else
	{
		At.Z += Half;
	}
	Fall->SetCheckpoint(At, GetActorRotation().Yaw);
}
