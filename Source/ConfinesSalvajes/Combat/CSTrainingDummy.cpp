// Confines Salvajes

#include "Combat/CSTrainingDummy.h"
#include "Combat/CSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Vesna/VesnaBolt.h"

namespace
{
	/** Tumbado del todo, el saco toca el suelo (grados) */
	constexpr float FullyDown = 76.f;
	/** Lo que tarda en aparecer uno nuevo (s) */
	constexpr float NewAfter = 3.f;
}

ACSTrainingDummy::ACSTrainingDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Health = CreateDefaultSubobject<UCSHealthComponent>(TEXT("Health"));
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(RootComponent);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// Las formas básicas miden 100 cm: la escala son metros
	const auto Piece = [this](const TCHAR* Name, UStaticMesh* Mesh, USceneComponent* Parent, const FVector& At, const FVector& Size)
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(Parent);
		Component->SetStaticMesh(Mesh);
		Component->SetMaterial(0, Plain.Object);
		Component->SetRelativeLocation(At);
		Component->SetRelativeScale3D(Size);
		Component->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Component->SetCollisionResponseToAllChannels(ECR_Ignore);
		// Lo que detecta la espada y los virotes
		Component->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Pieces.Add(Component);
		return Component;
	};
	Piece(TEXT("Base"), Cylinder.Object, RootComponent, FVector(0.f, 0.f, 3.f), FVector(0.6f, 0.6f, 0.06f));
	Piece(TEXT("Post"), Cylinder.Object, Pivot, FVector(0.f, 0.f, 45.f), FVector(0.12f, 0.12f, 0.9f));
	Piece(TEXT("Sack"), Cylinder.Object, Pivot, FVector(0.f, 0.f, 118.f), FVector(0.4f, 0.4f, 0.65f));
	Piece(TEXT("Head"), Sphere.Object, Pivot, FVector(0.f, 0.f, 166.f), FVector(0.29f));

	Blocker = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(RootComponent);
	Blocker->InitCapsuleSize(45.f, 90.f);
	Blocker->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 205.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(18.f);
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ACSTrainingDummy::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	// Se puede registrar más de una vez
	Health->OnDamaged.RemoveAll(this);
	Health->OnDied.RemoveAll(this);
	Health->OnDamaged.AddUObject(this, &ACSTrainingDummy::HandleDamaged);
	Health->OnDied.AddUObject(this, &ACSTrainingDummy::HandleDied);
}

void ACSTrainingDummy::BeginPlay()
{
	Super::BeginPlay();

	const FLinearColor Wood(0.07f, 0.04f, 0.02f), Cloth(0.28f, 0.19f, 0.09f);
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		if (UMaterialInstanceDynamic* Material = Pieces[Index]->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Index < 2 ? Wood : Cloth);
		}
	}
	ShowHealth();
}

void ACSTrainingDummy::HandleDamaged(float Damage, const FVector& Direction)
{
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(Direction).GetSafeNormal2D();
	LeanSpeed += FVector2D(Local.X, Local.Y) * Damage * 2.6f;
	LastHit = Damage;
	ShowHit = 1.2f;
	ShowHealth();
}

void ACSTrainingDummy::HandleDied(const FVector& Direction)
{
	Broken = 0.f;
	if (LeanSpeed.IsNearlyZero())
	{
		LeanSpeed = FVector2D(1.f, 0.f);
	}
}

void ACSTrainingDummy::Restore()
{
	Broken = -1.f;
	// Lo que llevaba clavado se va con el roto
	TArray<AActor*> Stuck;
	GetAttachedActors(Stuck);
	for (AActor* Each : Stuck)
	{
		Each->Destroy();
	}
	Lean = LeanSpeed = FVector2D::ZeroVector;
	ShowHit = 0.f;
	Health->Restore();
	ShowHealth();
}

void ACSTrainingDummy::ShowHealth()
{
	const FString Total = FString::Printf(TEXT("%.0f / %.0f"), Health->GetHealth(), Health->MaxHealth);
	Label->SetText(FText::FromString(ShowHit > 0.f ? FString::Printf(TEXT("%s   -%.0f"), *Total, LastHit) : Total));
	Label->SetTextRenderColor(ShowHit > 0.f ? FColor(255, 120, 60) : FColor::White);
}

void ACSTrainingDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ShowHit > 0.f)
	{
		ShowHit -= DeltaSeconds;
		if (ShowHit <= 0.f)
		{
			ShowHealth();
		}
	}

	// En pasos cortos, para que el muelle no dependa de los fotogramas
	for (float Left = FMath::Min(DeltaSeconds, 0.1f); Left > 0.f; Left -= 0.005f)
	{
		const float Step = FMath::Min(Left, 0.005f);
		if (Broken < 0.f)
		{
			LeanSpeed += (-140.f * Lean - 5.f * LeanSpeed) * Step;
			Lean += LeanSpeed * Step;
		}
		else if (Lean.Size() < FullyDown)
		{
			// Roto: cae por su peso hacia donde iba y se queda en el suelo
			const FVector2D Way = (Lean + LeanSpeed * 0.05f).GetSafeNormal();
			LeanSpeed += Way * (60.f + 420.f * FMath::Sin(FMath::DegreesToRadians(Lean.Size()))) * Step;
			Lean += LeanSpeed * Step;
			if (Lean.Size() >= FullyDown)
			{
				Lean = Lean.GetSafeNormal() * FullyDown;
				LeanSpeed = FVector2D::ZeroVector;
			}
		}
	}
	const FVector Way(Lean.X, Lean.Y, 0.f);
	Pivot->SetRelativeRotation(Way.IsNearlyZero() ? FQuat::Identity
		: FQuat(FVector::CrossProduct(FVector::UpVector, Way.GetSafeNormal()), FMath::DegreesToRadians(Way.Size())));
	TArray<AActor*> Stuck;
	GetAttachedActors(Stuck);
	for (AActor* Each : Stuck)
	{
		if (AVesnaBolt* Bolt = Cast<AVesnaBolt>(Each))
		{
			Bolt->DriveIn(GetActorLocation().Z);
		}
	}

	if (Broken >= 0.f)
	{
		Broken += DeltaSeconds;
		if (Broken >= NewAfter)
		{
			Restore();
		}
	}

	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FVector Eye;
		FRotator View;
		Player->GetPlayerViewPoint(Eye, View);
		Label->SetWorldRotation(FRotator(0.f, (Eye - Label->GetComponentLocation()).Rotation().Yaw, 0.f));
	}
}
