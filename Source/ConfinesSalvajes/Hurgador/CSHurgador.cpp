// Confines Salvajes

#include "Hurgador/CSHurgador.h"
#include "Combat/CSHealthComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"

using namespace HurgadorShape;

const FName ACSHurgador::BareSkinTag(TEXT("PielDesnuda"));

namespace
{
	constexpr int32 ClodCount = 54;

	/** Un valor fijo entre 0 y 1 para cada terrón */
	float Scatter(int32 Index, float Salt)
	{
		return FMath::Frac(FMath::Sin(Index * 12.9898f + Salt * 78.233f) * 43758.5453f);
	}

	UStaticMesh* Part(const TCHAR* Name)
	{
		const FString Path = FString::Printf(
			TEXT("/Game/Hurgador/Modelo/%s/SM_Hurgador_%s/StaticMeshes/SM_Hurgador_%s.SM_Hurgador_%s"), Name, Name, Name, Name);
		return LoadObject<UStaticMesh>(nullptr, *Path);
	}
}

ACSHurgador::ACSHurgador()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	struct FMeshes
	{
		UStaticMesh* Upper = Part(TEXT("Brazo"));
		UStaticMesh* Fore = Part(TEXT("Antebrazo"));
		UStaticMesh* Hook = Part(TEXT("Garfio"));
		UStaticMesh* Pincer = Part(TEXT("Pinza"));
		UStaticMesh* Head = Part(TEXT("Cabeza"));
		UStaticMesh* Jaw = Part(TEXT("Mandibula"));
		UStaticMesh* Neck = Part(TEXT("Cuello"));
		UStaticMesh* Den = Part(TEXT("Madriguera"));
		UStaticMesh* Clod = Part(TEXT("Terron"));
	};
	static const FMeshes Meshes;

	const auto Piece = [this](const FString& Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(*Name);
		Component->SetupAttachment(RootComponent);
		Component->SetStaticMesh(Mesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Component;
	};
	Den = Piece(TEXT("Den"), Meshes.Den);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		ArmPieces.Add(Piece(FString::Printf(TEXT("Upper%d"), Index), Meshes.Upper));
		ArmPieces.Add(Piece(FString::Printf(TEXT("Fore%d"), Index), Meshes.Fore));
		ArmPieces.Add(Piece(FString::Printf(TEXT("Hook%d"), Index), Meshes.Hook));
		ArmPieces.Add(Piece(FString::Printf(TEXT("Pincer%d"), Index), Meshes.Pincer));
	}
	for (int32 Index = 0; Index < HurgadorShape::NeckPieces; ++Index)
	{
		NeckPieces.Add(Piece(FString::Printf(TEXT("Neck%d"), Index), Meshes.Neck));
	}
	HeadPiece = Piece(TEXT("Head"), Meshes.Head);
	JawPiece = Piece(TEXT("Jaw"), Meshes.Jaw);

	// Terrones por fuera del aro y a los lados de los surcos
	for (int32 Index = 0; Index < ClodCount; ++Index)
	{
		FVector Home;
		if (Index < 34)
		{
			const float Around = FMath::Lerp(0.5f, 2.f * PI - 0.5f, (Index + 0.8f * Scatter(Index, 1.f)) / 34.f);
			Home = Teardrop(Around, 1.f) + Teardrop(Around, 1.f).GetSafeNormal() * (24.f + 26.f * Scatter(Index, 2.f));
		}
		else
		{
			const float Along = 120.f + 250.f * Scatter(Index, 3.f);
			Home = FVector(Along, (Scatter(Index, 4.f) - 0.5f) * (50.f + 0.55f * Along), 0.f);
		}
		const float Size = 0.6f + 0.9f * Scatter(Index, 5.f);
		Home.Z = 2.f * Size;
		UStaticMeshComponent* Clod = Piece(FString::Printf(TEXT("Clod%d"), Index), Meshes.Clod);
		Clod->SetRelativeLocationAndRotation(Home, FRotator(0.f, 360.f * Scatter(Index, 6.f), 0.f));
		Clod->SetRelativeScale3D(FVector(Size));
		Clods.Add(Clod);
		ClodHomes.Add(Home);
	}
	ApplyPose();
}

bool ACSHurgador::HasModel() const
{
	TInlineComponentArray<UStaticMeshComponent*> All(this);
	for (const UStaticMeshComponent* Component : All)
	{
		if (!Component->GetStaticMesh())
		{
			return false;
		}
	}
	return All.Num() > 0;
}

const APawn* ACSHurgador::Sensed() const
{
	const APawn* Nearest = nullptr;
	float Best = NoticeRange;
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		const UCSHealthComponent* Health = It->FindComponentByClass<UCSHealthComponent>();
		if ((Health && Health->IsDead()) || !(It->ActorHasTag(BareSkinTag) || (bSensesAnyone && It->IsPlayerControlled())))
		{
			continue;
		}
		const float Distance = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (Distance <= Best)
		{
			Best = Distance;
			Nearest = *It;
		}
	}
	return Nearest;
}

void ACSHurgador::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Prey = Sensed();
	Mind.Tick(DeltaSeconds, Prey != nullptr,
		Prey ? GetActorTransform().InverseTransformPosition(Prey->GetActorLocation()) : FVector::ZeroVector);
	ShakeClock += DeltaSeconds;
	ApplyPose();
	ShakeGround();
}

void ACSHurgador::ApplyPose()
{
	const FHurgadorPose& Pose = Mind.GetPose();
	const bool bOut = Mind.GetState() != EHurgadorState::Hidden && Mind.GetState() != EHurgadorState::Tremor;
	const auto Set = [bOut](UStaticMeshComponent* Component, const FVector& At, const FQuat& Turn, const FVector& Size = FVector::OneVector)
	{
		Component->SetRelativeTransform(FTransform(Turn, At, Size));
		Component->SetVisibility(bOut);
	};
	const auto Along = [](const FVector& Forward, const FVector& Up)
	{
		return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat();
	};

	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FHurgadorArm& Arm = Pose.Arm[Index];
		FVector Elbow, Wrist;
		Arm.Solve(Elbow, Wrist);
		Set(ArmPieces[Index * 4], Arm.Shoulder, Along(Elbow - Arm.Shoulder, Arm.Pole));
		Set(ArmPieces[Index * 4 + 1], Elbow, Along(Wrist - Elbow, Arm.Pole));
		const FQuat Hand = Along(Arm.Aim, Arm.Up);
		Set(ArmPieces[Index * 4 + 2], Wrist, Hand);
		// La pinza, abierta: aún no agarra
		Set(ArmPieces[Index * 4 + 3], Wrist + Hand.RotateVector(PincerAt), Hand * FQuat(FVector::RightVector, FMath::DegreesToRadians(40.f)));
	}

	const FHurgadorHead& Head = Pose.Head;
	for (int32 Index = 0; Index < NeckPieces.Num(); ++Index)
	{
		const FVector From = Head.NeckPoint(float(Index) / NeckPieces.Num());
		const FVector To = Head.NeckPoint(float(Index + 1) / NeckPieces.Num());
		const float Girth = 1.f - 0.02f * Index;
		Set(NeckPieces[Index], From, Along(To - From, Head.Up), FVector(FVector::Dist(From, To) / NeckLength, Girth, Girth));
	}
	const FQuat Face = Along(Head.Look, Head.Up);
	Set(HeadPiece, Head.At, Face);
	Set(JawPiece, Head.At + Face.RotateVector(JawAt), Face * FQuat(FVector::RightVector, FMath::DegreesToRadians(Head.Gape)));
}

void ACSHurgador::ShakeGround()
{
	const float Shake = Mind.GetShake();
	for (int32 Index = 0; Index < Clods.Num(); ++Index)
	{
		// Cada uno salta a su aire; cuanto más fuerte el temblor, más son y más alto
		const float Rate = 3.f + 3.f * Scatter(Index, 7.f);
		const float Beat = ShakeClock * Rate + Scatter(Index, 8.f);
		const float Joins = FMath::SmoothStep(0.f, 0.15f, Shake - 0.7f * Scatter(Index, 9.f));
		const float Hop = Joins * Shake * (4.f + 9.f * Scatter(Index, 10.f)) * FMath::Abs(FMath::Sin(PI * Beat));
		const float Jitter = Shake * 0.9f * FMath::Sin(ShakeClock * (40.f + 25.f * Scatter(Index, 11.f)));
		Clods[Index]->SetRelativeLocation(ClodHomes[Index] + FVector(Jitter * Joins, -Jitter * Joins, Hop));
	}
	// El aro entero se estremece
	Den->SetRelativeLocation(FVector(0.5f * Shake * FMath::Sin(ShakeClock * 53.f), 0.5f * Shake * FMath::Sin(ShakeClock * 47.f),
		0.7f * Shake * FMath::Max(0.f, FMath::Sin(ShakeClock * 29.f))));
}
