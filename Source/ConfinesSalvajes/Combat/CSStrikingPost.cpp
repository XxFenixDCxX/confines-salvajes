// Confines Salvajes

#include "Combat/CSStrikingPost.h"
#include "Combat/CSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** A qué distancia y en qué abanico frente a él se da por aludido (cm, grados) */
	constexpr float Near = 175.f;
	constexpr float Fan = 85.f;
	constexpr float SwingSpeed = 520.f;
	constexpr float ReturnAfter = 0.45f;
	constexpr float ReturnTime = 0.9f;
	/** Descanso mínimo entre brazadas (s) */
	constexpr float Pause = 0.8f;
	/** De dónde arranca la parte del brazo que golpea (cm del eje) */
	constexpr float Inner = 20.f;
}

ACSStrikingPost::ACSStrikingPost()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(RootComponent);
	Pivot->SetRelativeLocation(FVector(0.f, 0.f, ArmHeight));
	Pivot->SetRelativeRotation(FRotator(0.f, RestAngle, 0.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// Las formas básicas miden 100 cm: la escala son metros
	const auto Piece = [this](const TCHAR* Name, USceneComponent* Parent, const FVector& At, const FRotator& Turn, const FVector& Size)
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(Parent);
		Component->SetStaticMesh(Cylinder.Object);
		Component->SetMaterial(0, Plain.Object);
		Component->SetRelativeLocationAndRotation(At, Turn);
		Component->SetRelativeScale3D(Size);
		Component->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Component->SetCollisionResponseToAllChannels(ECR_Ignore);
		// Lo que detecta la espada y los virotes
		Component->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Pieces.Add(Component);
		return Component;
	};
	Piece(TEXT("Base"), RootComponent, FVector(0.f, 0.f, 3.f), FRotator::ZeroRotator, FVector(0.55f, 0.55f, 0.06f));
	Piece(TEXT("Post"), RootComponent, FVector(0.f, 0.f, 65.f), FRotator::ZeroRotator, FVector(0.18f, 0.18f, 1.3f));
	const FRotator Level(90.f, 0.f, 0.f);
	Piece(TEXT("Arm"), Pivot, FVector(ArmReach * 0.5f, 0.f, 0.f), Level, FVector(0.07f, 0.07f, ArmReach / 100.f));
	Piece(TEXT("Pad"), Pivot, FVector(ArmReach - 18.f, 0.f, 0.f), Level, FVector(ArmRadius * 0.02f, ArmRadius * 0.02f, 0.36f));

	Blocker = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(RootComponent);
	Blocker->InitCapsuleSize(30.f, 90.f);
	Blocker->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

void ACSStrikingPost::BeginPlay()
{
	Super::BeginPlay();
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		if (UMaterialInstanceDynamic* Material = Pieces[Index]->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.07f, 0.04f, 0.02f));
			if (Index >= 2)
			{
				ArmMaterials.Add(Material);
			}
		}
	}
	ShowWarning(0.f);
}

void ACSStrikingPost::ShowWarning(float Amount)
{
	for (int32 Index = 0; Index < ArmMaterials.Num(); ++Index)
	{
		const FLinearColor Calm = Index ? FLinearColor(0.28f, 0.19f, 0.09f) : FLinearColor(0.07f, 0.04f, 0.02f);
		ArmMaterials[Index]->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Calm, FLinearColor(0.8f, 0.04f, 0.01f), Amount));
	}
}

void ACSStrikingPost::ArmSegment(float Degrees, FVector& Start, FVector& End) const
{
	const FVector Along = GetActorQuat().RotateVector(FRotator(0.f, Degrees, 0.f).Vector());
	const FVector Axis = GetActorLocation() + FVector(0.f, 0.f, ArmHeight);
	Start = Axis + Along * Inner;
	End = Axis + Along * ArmReach;
}

AActor* ACSStrikingPost::Touching(float Degrees) const
{
	FVector Start, End;
	ArmSegment(Degrees, Start, End);
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const ACharacter* Character = *It;
		const auto Near_ = [&Start, &End](const FVector& A, const FVector& B, float Radius)
		{
			FVector OnArm, OnBody;
			FMath::SegmentDistToSegment(Start, End, A, B, OnArm, OnBody);
			return FVector::Dist(OnArm, OnBody) <= Radius + ArmRadius;
		};
		const USkeletalMeshComponent* Body = Character->GetMesh();
		if (Body->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE)
		{
			// Contra su silueta, no contra la cápsula: así el brazo llega a tocarla sin meterse en ella
			const auto Limb = [&](const TCHAR* A, const TCHAR* B, float Radius)
			{
				return Near_(Body->GetSocketLocation(A), Body->GetSocketLocation(B), Radius);
			};
			if (Limb(TEXT("pelvis"), TEXT("neck_01"), 15.f) || Limb(TEXT("neck_01"), TEXT("head"), 11.f)
				|| Limb(TEXT("upperarm_r"), TEXT("lowerarm_r"), 6.f) || Limb(TEXT("lowerarm_r"), TEXT("hand_r"), 5.f)
				|| Limb(TEXT("upperarm_l"), TEXT("lowerarm_l"), 6.f) || Limb(TEXT("lowerarm_l"), TEXT("hand_l"), 5.f)
				|| Limb(TEXT("thigh_l"), TEXT("calf_l"), 8.f) || Limb(TEXT("thigh_r"), TEXT("calf_r"), 8.f))
			{
				return *It;
			}
			// La mochila, a la espalda
			const FVector Back = -Character->GetActorForwardVector() * 19.f;
			if (Near_(Body->GetSocketLocation(TEXT("spine_02")) + Back, Body->GetSocketLocation(TEXT("neck_01")) + Back, 14.f))
			{
				return *It;
			}
			// Los dedos, más allá de las muñecas
			for (const TCHAR* Side : { TEXT("r"), TEXT("l") })
			{
				const FVector Wrist = Body->GetSocketLocation(*FString::Printf(TEXT("hand_%s"), Side));
				const FVector Elbow = Body->GetSocketLocation(*FString::Printf(TEXT("lowerarm_%s"), Side));
				if (Near_(Wrist, Wrist + (Wrist - Elbow).GetSafeNormal() * 9.f, 4.f))
				{
					return *It;
				}
			}
			// Y lo que lleva en las manos y a la espalda: muleta y armas, contra la caja de cada una
			TInlineComponentArray<UStaticMeshComponent*> Held(Character);
			for (const UStaticMeshComponent* Prop : Held)
			{
				if (!Prop->IsVisible() || !Prop->GetStaticMesh())
				{
					continue;
				}
				const FBox Box = Prop->GetStaticMesh()->GetBoundingBox();
				const FTransform& At = Prop->GetComponentTransform();
				for (int32 Step = 0; Step <= 40; ++Step)
				{
					const FVector Point = FMath::Lerp(Start, End, Step / 40.f);
					const FVector Local = At.InverseTransformPosition(Point);
					if (FVector::Dist(At.TransformPosition(Box.GetClosestPointTo(Local)), Point) <= ArmRadius)
					{
						return *It;
					}
				}
			}
			continue;
		}
		const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		const FVector Up(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() - Capsule->GetScaledCapsuleRadius());
		if (Near_(Character->GetActorLocation() - Up, Character->GetActorLocation() + Up, Capsule->GetScaledCapsuleRadius() * 0.6f))
		{
			return *It;
		}
	}
	return nullptr;
}

void ACSStrikingPost::SetState(EState NewState)
{
	State = NewState;
	Time = 0.f;
}

void ACSStrikingPost::Provoke()
{
	if (State == EState::Waiting)
	{
		SetState(EState::Warning);
	}
}

void ACSStrikingPost::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;

	switch (State)
	{
	case EState::Waiting:
		Angle = RestAngle;
		if (Time >= Pause)
		{
			for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
			{
				const FVector Local = GetActorTransform().InverseTransformPosition(It->GetActorLocation());
				const UCSHealthComponent* Health = It->FindComponentByClass<UCSHealthComponent>();
				if (It->IsPlayerControlled() && !(Health && Health->IsDead()) && Local.Size2D() <= Near
					&& FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X))) <= Fan)
				{
					SetState(EState::Warning);
					break;
				}
			}
		}
		break;

	case EState::Warning:
		Angle = FMath::Lerp(RestAngle, BackAngle, FMath::SmoothStep(0.f, 0.75f * WarnTime, Time));
		// Tiembla antes de soltarse
		Angle += 2.5f * FMath::Sin(Time * 45.f) * FMath::SmoothStep(0.6f * WarnTime, WarnTime, Time);
		ShowWarning(FMath::SmoothStep(0.f, 0.4f * WarnTime, Time));
		if (Time >= WarnTime)
		{
			Angle = BackAngle;
			SetState(EState::Swinging);
		}
		break;

	case EState::Swinging:
	{
		// A tramos cortos, para que no se salte a nadie y quede justo donde toca
		float Goal = FMath::Min(Angle + SwingSpeed * FMath::SmoothStep(0.f, 0.12f, Time + 0.02f) * DeltaSeconds, EndAngle);
		while (Angle < Goal)
		{
			const float Next = FMath::Min(Angle + 1.f, Goal);
			if (AActor* Struck = Touching(Next))
			{
				FVector Start, End;
				ArmSegment(Next, Start, End);
				// Empuja en el sentido en que barre
				const FVector Way = FVector::CrossProduct(FVector::UpVector, (End - Start).GetSafeNormal());
				FHitResult Hit;
				Hit.ImpactPoint = Hit.Location = Struck->GetActorLocation();
				UGameplayStatics::ApplyPointDamage(Struck, Damage, Way, Hit, nullptr, this, nullptr);
				Bounce = 22.f;
				From = Angle;
				SetState(EState::Returning);
				break;
			}
			Angle = Next;
		}
		if (State == EState::Swinging && Angle >= EndAngle)
		{
			From = Angle;
			Bounce = 0.f;
			SetState(EState::Returning);
		}
		break;
	}

	case EState::Returning:
	{
		ShowWarning(1.f - FMath::SmoothStep(0.f, 0.3f, Time));
		const float Recoil = From - Bounce * FMath::SmoothStep(0.f, 0.22f, Time);
		Angle = FMath::Lerp(Recoil, RestAngle, FMath::SmoothStep(ReturnAfter, ReturnAfter + ReturnTime, Time));
		if (Time >= ReturnAfter + ReturnTime)
		{
			SetState(EState::Waiting);
		}
		break;
	}
	}
	Pivot->SetRelativeRotation(FRotator(0.f, Angle, 0.f));
}
