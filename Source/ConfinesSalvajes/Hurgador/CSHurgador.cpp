// Confines Salvajes

#include "Hurgador/CSHurgador.h"
#include "Combat/CSHealthComponent.h"
#include "Combat/CSNoise.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Vesna/VesnaDragComponent.h"
#include "Vesna/VesnaFallComponent.h"
#include "UObject/ConstructorHelpers.h"

const FName ACSHurgador::BareSkinTag(TEXT("PielDesnuda"));

namespace
{
	constexpr int32 ClodCount = 54;
	/** Dos ruidos con menos de esto entre medias son del mismo movimiento (s) */
	constexpr float SameStride = 0.45f;
	/** Lo más deprisa que supone que se mueve lo que oye (cm/s) */
	constexpr float FastestPrey = 400.f;
	/** Tramos del cerco de la boca, medio grosor y media altura (cm): tan alto que no se salta */
	constexpr int32 WallPieces = 32;
	constexpr float WallThick = 6.f;
	constexpr float WallHalfHeight = 160.f;
	/** Lo más deprisa que aparta a quien le estorba (cm/s) */
	constexpr float ShoveSpeed = 350.f;

	/** El contorno del cerco: la lágrima ensanchada Beyond hacia fuera */
	TArray<FVector2D> MouthOutline(int32 Count, float Beyond)
	{
		TArray<FVector2D> Out;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Out.Add(HurgadorShape::Around(2.f * PI * Index / Count, Beyond));
		}
		return Out;
	}

	/** Para que algo no sirva de peldaño ni de suelo */
	void Unclimbable(UPrimitiveComponent& Component)
	{
		Component.SetCollisionObjectType(ECC_WorldDynamic);
		Component.SetCollisionResponseToAllChannels(ECR_Ignore);
		Component.SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Component.CanCharacterStepUpOn = ECB_No;
		Component.SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0.f));
	}

	/** Un valor fijo entre 0 y 1 para cada terrón */
	float Scatter(int32 Index, float Salt)
	{
		return FMath::Frac(FMath::Sin(Index * 12.9898f + Salt * 78.233f) * 43758.5453f);
	}

	UStaticMesh* Burn(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Hurgador/Quema/%s/SM_Quema_%s/StaticMeshes/SM_Quema_%s.SM_Quema_%s"), Name, Name, Name, Name);
		return LoadObject<UStaticMesh>(nullptr, *Path);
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
			Home = HurgadorShape::Teardrop(Around, 1.f) + HurgadorShape::Teardrop(Around, 1.f).GetSafeNormal() * (24.f + 26.f * Scatter(Index, 2.f));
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

	// La boca no se pisa: un cerco por fuera del aro
	const TArray<FVector2D> Outline = MouthOutline(WallPieces, MouthMargin - WallThick);
	for (int32 Index = 0; Index < WallPieces; ++Index)
	{
		const FVector2D From = Outline[Index], To = Outline[(Index + 1) % WallPieces];
		const FVector2D Along = To - From;
		UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Mouth%d"), Index));
		Box->SetupAttachment(RootComponent);
		Box->SetBoxExtent(FVector(Along.Size() * 0.5f + WallThick * 0.5f, WallThick, WallHalfHeight));
		Box->SetRelativeLocationAndRotation(FVector((From.X + To.X) * 0.5f, (From.Y + To.Y) * 0.5f, WallHalfHeight),
			FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X)), 0.f));
		Unclimbable(*Box);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		MouthWall.Add(Box);
	}

	// El cuerpo. Las armas chocan con la propia malla; a la gente la paran unos tramos redondeados
	const auto Solid = [this](const UStaticMeshComponent* On, const FVector& From, const FVector& To, float Radius, int32 Arm)
	{
		UCapsuleComponent* Body = CreateDefaultSubobject<UCapsuleComponent>(*FString::Printf(TEXT("Body%d"), Solids.Num()));
		Body->SetupAttachment(RootComponent);
		Unclimbable(*Body);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bodies.Add(Body);
		Solids.Add({ On, From, To, Radius, Arm });
	};
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Solid(ArmPieces[Index * 4], FVector::ZeroVector, FVector(HurgadorShape::Upper, 0.f, 0.f), 10.f, Index);
		Solid(ArmPieces[Index * 4 + 1], FVector::ZeroVector, FVector(HurgadorShape::Fore, 0.f, 0.f), 8.f, Index);
		Solid(ArmPieces[Index * 4 + 2], FVector::ZeroVector, FVector(30.f, 0.f, -12.f), 9.f, Index);
	}
	for (const UStaticMeshComponent* Neck : NeckPieces)
	{
		Solid(Neck, FVector::ZeroVector, FVector(HurgadorShape::NeckLength, 0.f, 0.f), 16.f, -1);
	}
	Solid(HeadPiece, FVector(10.f, 0.f, 0.f), FVector(32.f, 0.f, 0.f), 19.f, -1);
	Solid(HeadPiece, FVector(38.f, 0.f, -2.f), FVector(64.f, 0.f, -2.f), 10.f, -1);
	TArray<UStaticMeshComponent*> Shell = { HeadPiece, JawPiece };
	Shell.Append(ArmPieces);
	Shell.Append(NeckPieces);
	for (UStaticMeshComponent* Part3D : Shell)
	{
		Part3D->SetCollisionResponseToAllChannels(ECR_Ignore);
		Part3D->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	// Cuando muere arde por fuera: llamas sobre la cabeza, el cuello y los brazos
	const auto Flame = [this](const TCHAR* Mesh, const UStaticMeshComponent* On, const FVector& Offset, float Size)
	{
		UStaticMeshComponent* Piece = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Flame%d"), Flames.Num()));
		Piece->SetupAttachment(RootComponent);
		Piece->SetStaticMesh(Burn(Mesh));
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCastShadow(false);
		Piece->SetVisibility(false);
		Flames.Add(Piece);
		FlameSeats.Add({ On, Offset, Size });
	};
	Flame(TEXT("Llama"), HeadPiece, FVector(20.f, 0.f, 12.f), 3.2f);
	Flame(TEXT("LlamaCorta"), HeadPiece, FVector(46.f, 4.f, 6.f), 2.6f);
	Flame(TEXT("LlamaDentro"), HeadPiece, FVector(30.f, -4.f, 10.f), 2.2f);
	Flame(TEXT("LlamaCorta"), JawPiece, FVector(22.f, 0.f, 4.f), 2.2f);
	Flame(TEXT("Llama"), NeckPieces[1], FVector(16.f, 0.f, 8.f), 2.8f);
	Flame(TEXT("LlamaCorta"), NeckPieces[2], FVector(18.f, 0.f, 8.f), 2.4f);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Flame(TEXT("Llama"), ArmPieces[Index * 4], FVector(60.f, 0.f, 6.f), 3.f);
		Flame(TEXT("LlamaCorta"), ArmPieces[Index * 4 + 1], FVector(40.f, 0.f, 6.f), 2.6f);
		Flame(TEXT("LlamaDentro"), ArmPieces[Index * 4 + 1], FVector(80.f, 0.f, 6.f), 2.2f);
		Flame(TEXT("Llama"), ArmPieces[Index * 4 + 2], FVector(12.f, 0.f, 0.f), 2.4f);
	}
	// El hervor de dentro, que se ve por la boca antes de que salga
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UStaticMeshComponent* Tongue = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("MouthFlame%d"), Index));
		Tongue->SetupAttachment(RootComponent);
		Tongue->SetStaticMesh(Burn(Index == 1 ? TEXT("LlamaCorta") : TEXT("Llama")));
		Tongue->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tongue->SetCastShadow(false);
		Tongue->SetVisibility(false);
		MouthFlames.Add(Tongue);
	}
	for (int32 Index = 0; Index < 7; ++Index)
	{
		UStaticMeshComponent* Puff = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Smoke%d"), Index));
		Puff->SetupAttachment(RootComponent);
		Puff->SetStaticMesh(Burn(TEXT("Humo")));
		Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Puff->SetCastShadow(false);
		Puff->SetVisibility(false);
		Smoke.Add(Puff);
	}
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	Glow->SetLightColor(FLinearColor(1.f, 0.42f, 0.1f));
	Glow->SetAttenuationRadius(600.f);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);
	Glow->SetVisibility(false);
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

void ACSHurgador::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	if (UCSNoiseSubsystem* Noise = GetWorld() ? GetWorld()->GetSubsystem<UCSNoiseSubsystem>() : nullptr)
	{
		Noise->OnNoise.RemoveAll(this);
		Noise->OnNoise.AddUObject(this, &ACSHurgador::Hear);
	}
}

void ACSHurgador::Hear(const FVector& Where, float Radius, AActor* Source)
{
	if (Source != this && FVector::Dist2D(Where, GetActorLocation()) <= Radius)
	{
		const bool bFollows = HeardFor > 0.f && HeardFrom == Source && HeardAge > 0.05f && HeardAge <= SameStride;
		HeardDrift = bFollows ? ((Where - HeardAt) / HeardAge).GetClampedToMaxSize2D(FastestPrey) : FVector::ZeroVector;
		HeardDrift.Z = 0.f;
		HeardAt = Where;
		HeardFrom = Source;
		HeardAge = 0.f;
		HeardFor = NoiseMemory;
	}
}

FVector ACSHurgador::HeardSpot() const
{
	// Mientras siga sonando, apunta adonde estará cuando llegue el garfio; si calla, adonde sonó por última vez
	constexpr float Lead = FHurgadorMind::WindTime - FHurgadorMind::AimLock + FHurgadorMind::StrikeTime;
	return HeardAge <= SameStride ? HeardAt + HeardDrift * (HeardAge + Lead) : HeardAt;
}

void ACSHurgador::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// La piel la sigue; un ruido solo le dice dónde sonó
	const APawn* Prey = Sensed();
	HeardFor = FMath::Max(HeardFor - DeltaSeconds, 0.f);
	HeardAge += DeltaSeconds;
	const bool bNotices = Prey || HeardFor > 0.f;
	Mind.Tick(DeltaSeconds, bNotices,
		bNotices ? GetActorTransform().InverseTransformPosition(Prey ? Prey->GetActorLocation() : HeardSpot()) : FVector::ZeroVector);
	if (Mind.HasStruck())
	{
		Catch();
	}
	ShakeClock += DeltaSeconds;
	ApplyPose();
	Shove(DeltaSeconds);
	ShakeGround();
	ShowFire(DeltaSeconds);
}

FVector ACSHurgador::GetForearmLocation() const
{
	FVector Elbow, Wrist;
	Mind.GetPose().Arm[Mind.GetStrikingArm()].Solve(Elbow, Wrist);
	return GetActorTransform().TransformPosition(FMath::Lerp(Wrist, Elbow, 0.28f));
}

USceneComponent* ACSHurgador::GetForearmPiece() const
{
	return ArmPieces[Mind.GetStrikingArm() * 4 + 1];
}

void ACSHurgador::Catch()
{
	const FVector Hook = GetHookLocation();
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		UVesnaDragComponent* Prey = It->FindComponentByClass<UVesnaDragComponent>();
		if (Prey && Prey->CanBeSeized() && FVector::Dist2D(Prey->GetFootLocation(), Hook) <= CatchRadius
			&& FMath::Abs(Prey->GetFootLocation().Z - Hook.Z) <= 30.f)
		{
			Mind.Seize();
			Prey->Seize(*this);
			return;
		}
	}
}

void ACSHurgador::ApplyPose()
{
	const FHurgadorPose& Pose = Mind.GetPose();
	const bool bOut = Mind.GetState() != EHurgadorState::Hidden && Mind.GetState() != EHurgadorState::Tremor
		&& !(Mind.GetState() == EHurgadorState::Burning && Mind.GetStateTime() < FHurgadorMind::BurnSilence);
	const auto Set = [bOut](UStaticMeshComponent* Component, const FVector& At, const FQuat& Turn, const FVector& Size = FVector::OneVector)
	{
		Component->SetRelativeTransform(FTransform(Turn, At, Size));
		// Escondido, ni se ve ni estorba; lo que lleve clavado se esconde con él
		Component->SetVisibility(bOut, true);
		Component->SetCollisionEnabled(bOut ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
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
		// La pinza se cierra sobre lo que sujeta
		const float Gap = Index == Mind.GetStrikingArm() ? FMath::Lerp(40.f, 4.f, Mind.GetGrip()) : 40.f;
		Set(ArmPieces[Index * 4 + 3], Wrist + Hand.RotateVector(HurgadorShape::PincerAt), Hand * FQuat(FVector::RightVector, FMath::DegreesToRadians(Gap)));
	}

	const FHurgadorHead& Head = Pose.Head;
	for (int32 Index = 0; Index < NeckPieces.Num(); ++Index)
	{
		const FVector From = Head.NeckPoint(float(Index) / NeckPieces.Num());
		const FVector To = Head.NeckPoint(float(Index + 1) / NeckPieces.Num());
		const float Girth = 1.f - 0.02f * Index;
		Set(NeckPieces[Index], From, Along(To - From, Head.Up), FVector(FVector::Dist(From, To) / HurgadorShape::NeckLength, Girth, Girth));
	}
	const FQuat Face = Along(Head.Look, Head.Up);
	Set(HeadPiece, Head.At, Face);
	Set(JawPiece, Head.At + Face.RotateVector(HurgadorShape::JawAt), Face * FQuat(FVector::RightVector, FMath::DegreesToRadians(Head.Gape)));

	// El brazo que lanza tiene que poder rodear el tobillo: mientras lo hace no para a nadie
	const EHurgadorState State = Mind.GetState();
	const bool bHooking = State == EHurgadorState::Winding || State == EHurgadorState::Striking
		|| State == EHurgadorState::Dragging || State == EHurgadorState::Releasing;
	for (int32 Index = 0; Index < Solids.Num(); ++Index)
	{
		const FSolid& Solid = Solids[Index];
		const FTransform On = Solid.Piece->GetRelativeTransform();
		const FVector From = On.TransformPosition(Solid.From), To = On.TransformPosition(Solid.To);
		UCapsuleComponent* Body = Bodies[Index];
		Body->SetCapsuleSize(Solid.Radius, (To - From).Size() * 0.5f + Solid.Radius);
		Body->SetRelativeLocationAndRotation((From + To) * 0.5f, FRotationMatrix::MakeFromZ(To - From).ToQuat());
		const bool bStops = bOut && !(bHooking && Solid.Arm == Mind.GetStrikingArm());
		Body->SetCollisionEnabled(bStops ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
}

void ACSHurgador::Shove(float DeltaSeconds)
{
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const UVesnaDragComponent* Drag = It->FindComponentByClass<UVesnaDragComponent>();
		const UVesnaFallComponent* Fall = It->FindComponentByClass<UVesnaFallComponent>();
		if ((Drag && Drag->IsSeized()) || (Fall && Fall->IsDown()))
		{
			continue;
		}
		UCapsuleComponent* Capsule = It->GetCapsuleComponent();
		const float Radius = Capsule->GetScaledCapsuleRadius();
		const FVector Spine(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() - Radius);
		// Lo que más se le meta dentro, hacia fuera
		FVector Push = FVector::ZeroVector;
		float Deepest = 0.f;
		for (const UCapsuleComponent* Body : Bodies)
		{
			if (Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
			{
				continue;
			}
			const FVector Axis = Body->GetComponentQuat().GetUpVector() * (Body->GetScaledCapsuleHalfHeight() - Body->GetScaledCapsuleRadius());
			FVector OnBody, OnHer;
			FMath::SegmentDistToSegmentSafe(Body->GetComponentLocation() - Axis, Body->GetComponentLocation() + Axis,
				It->GetActorLocation() - Spine, It->GetActorLocation() + Spine, OnBody, OnHer);
			const float Depth = Radius + Body->GetScaledCapsuleRadius() - FVector::Dist(OnBody, OnHer);
			if (Depth > Deepest)
			{
				Deepest = Depth;
				FVector Away = (OnHer - OnBody).GetSafeNormal2D();
				if (Away.IsNearlyZero())
				{
					Away = (It->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
				}
				Push = Away * FMath::Min(Depth, ShoveSpeed * DeltaSeconds);
			}
		}
		if (Deepest > 0.f)
		{
			// Con barrido, para no meterla en una pared ni en la boca; contra él mismo no tropieza
			Capsule->IgnoreActorWhenMoving(this, true);
			It->AddActorWorldOffset(Push, true);
			Capsule->IgnoreActorWhenMoving(this, false);
		}
	}
}

bool ACSHurgador::IsOverMouth(const UWorld& World, const FVector& Point)
{
	static const TArray<FVector2D> Outline = MouthOutline(WallPieces, MouthMargin);
	for (TActorIterator<ACSHurgador> It(&World); It; ++It)
	{
		const FVector2D At(It->GetActorTransform().InverseTransformPosition(Point));
		bool bInside = false;
		for (int32 Index = 0; Index < Outline.Num(); ++Index)
		{
			const FVector2D A = Outline[Index], B = Outline[(Index + 1) % Outline.Num()];
			if ((A.Y > At.Y) != (B.Y > At.Y) && At.X < A.X + (B.X - A.X) * (At.Y - A.Y) / (B.Y - A.Y))
			{
				bInside = !bInside;
			}
		}
		if (bInside)
		{
			return true;
		}
	}
	return false;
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

void ACSHurgador::Scorch(float Amount)
{
	if (Scorches.Num() == 0)
	{
		// La primera vez: cada hueco pasa a un material mate propio con el color que tenía
		UMaterialInterface* Coal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Hurgador/Modelo/M_Hurgador_Carbon.M_Hurgador_Carbon"));
		TArray<UStaticMeshComponent*> Shell = { HeadPiece, JawPiece };
		Shell.Append(ArmPieces);
		Shell.Append(NeckPieces);
		for (UStaticMeshComponent* Piece : Shell)
		{
			for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Source = Piece->GetMaterial(Slot);
				FLinearColor Base = FLinearColor::Gray;
				if (Source)
				{
					Source->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(TEXT("BaseColorFactor"))), Base);
				}
				if (Coal)
				{
					UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Coal, this);
					Piece->SetMaterial(Slot, Own);
					Scorches.Add({ Own, FName(TEXT("Color")), Base });
				}
			}
		}
		if (Scorches.Num() == 0)
		{
			Scorches.Add({ nullptr, NAME_None, FLinearColor::Black });
		}
	}
	// Del color de siempre al negro del carbón, conservando algo para que se distingan las piezas
	const FLinearColor Char(0.006f, 0.005f, 0.004f, 1.f);
	for (const FScorch& Each : Scorches)
	{
		if (Each.Material)
		{
			Each.Material->SetVectorParameterValue(Each.Name, FMath::Lerp(Each.Base, Each.Base * 0.08f + Char, Amount));
			Each.Material->SetScalarParameterValue(TEXT("Rugosidad"), FMath::Lerp(0.55f, 0.95f, Amount));
		}
	}
}

void ACSHurgador::ShowFire(float DeltaSeconds)
{
	FireClock += DeltaSeconds;
	const float Fire = Mind.GetFire(), Inner = Mind.GetInnerGlow(), Smoking = Mind.GetSmoke(), Charred = Mind.GetChar();
	if (!FMath::IsNearlyEqual(Charred, Scorched, 0.004f))
	{
		Scorched = Charred;
		Scorch(Charred);
	}
	const FTransform Local = GetActorTransform();
	const auto Place = [this](UStaticMeshComponent* Piece, bool bShow, const FTransform& World)
	{
		Piece->SetVisibility(bShow);
		if (bShow)
		{
			Piece->SetWorldTransform(World);
		}
	};

	// Las llamas, siempre hacia arriba, prenden una tras otra
	for (int32 Index = 0; Index < Flames.Num(); ++Index)
	{
		const FFlameSeat& Seat = FlameSeats[Index];
		const float Grown = FMath::Clamp(Fire * 2.4f - 0.09f * Index, 0.f, 1.f);
		const float Lick = 1.f + 0.24f * FMath::Sin(FireClock * (15.f + 2.f * Index) + 2.1f * Index) + 0.14f * FMath::Sin(FireClock * 29.f + Index);
		const FVector Size = FVector(0.85f + 0.15f * Lick, 0.85f + 0.15f * Lick, Lick) * Grown * Seat.Size * 0.62f;
		const FQuat Sway = FRotator(8.f * FMath::Sin(FireClock * 9.f + Index), 53.f * Index, 7.f * FMath::Sin(FireClock * 11.f + 2.f * Index)).Quaternion();
		Place(Flames[Index], Grown > 0.02f && Seat.Piece, FTransform(Sway, Seat.Piece->GetComponentTransform().TransformPosition(Seat.Offset), Size));
	}

	// El hervor de dentro de la boca
	static const FVector Inside[] = { { 0.f, 0.f, 4.f }, { -28.f, 14.f, 4.f }, { 22.f, -16.f, 4.f } };
	for (int32 Index = 0; Index < MouthFlames.Num(); ++Index)
	{
		const float Lick = 1.f + 0.3f * FMath::Sin(FireClock * (13.f + 4.f * Index) + 1.7f * Index) + 0.15f * FMath::Sin(FireClock * 31.f);
		const float Grown = FMath::Clamp(Inner * 2.f - 0.4f * Index, 0.f, 1.f);
		Place(MouthFlames[Index], Grown > 0.02f, FTransform(FRotator(0.f, 120.f * Index, 0.f).Quaternion(), Local.TransformPosition(Inside[Index]),
			FVector(0.7f, 0.7f, Lick) * Grown * (1.5f + 0.9f * Index)));
	}

	// El humo sale de la boca y de la cabeza, y se queda en los restos
	const FVector Head = Local.TransformPosition(Mind.GetPose().Head.At);
	const FVector Mouth = Local.TransformPosition(FVector(0.f, 0.f, 10.f));
	for (int32 Index = 0; Index < Smoke.Num(); ++Index)
	{
		const float Rise = FMath::Frac(FireClock * 0.45f + 0.143f * Index);
		const bool bFromHead = Mind.GetState() != EHurgadorState::Hidden && (Index % 2 == 0 || Mind.IsDead());
		const FVector From = bFromHead ? Head : Mouth;
		const float Size = Smoking * (0.9f + 2.4f * Rise) * (1.f - FMath::SmoothStep(0.7f, 1.f, Rise));
		const FVector At = From + FVector(20.f * FMath::Sin(3.f * Rise + Index), 14.f * FMath::Cos(2.f * Rise + 1.3f * Index), 12.f + 190.f * Rise);
		Place(Smoke[Index], Size > 0.08f, FTransform(FRotator(0.f, 70.f * Index + 50.f * Rise, 0.f), At, FVector(Size)));
	}

	if (Glow)
	{
		const float Strength = FMath::Max(Fire, 0.5f * Inner);
		Glow->SetVisibility(Strength > 0.f);
		const float Flicker = 1.f + 0.2f * FMath::Sin(FireClock * 23.f) + 0.12f * FMath::Sin(FireClock * 37.f + 1.f);
		Glow->SetIntensity(60.f * Strength * Flicker);
	}
}
