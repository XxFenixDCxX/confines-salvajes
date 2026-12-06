// Confines Salvajes

#include "Vesna/VesnaBurnComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Hurgador/CSHurgador.h"
#include "Hurgador/HurgadorPose.h"
#include "Vesna/VesnaAnimInstance.h"
#include "Vesna/VesnaBootComponent.h"
#include "Vesna/VesnaBurn.h"
#include "Vesna/VesnaClimbComponent.h"
#include "Vesna/VesnaDragComponent.h"
#include "Vesna/VesnaFallComponent.h"
#include "Vesna/VesnaStanceComponent.h"
#include "Engine/GameViewportClient.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** El aviso de abajo en el centro: la tecla en un recuadro y lo que hace */
	class SBurnPrompt : public SCompoundWidget
	{
	public:

		SLATE_BEGIN_ARGS(SBurnPrompt) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, const UVesnaBurnComponent* InOwner)
		{
			Owner = InOwner;
			SetVisibility(TAttribute<EVisibility>::CreateLambda([this]()
			{
				return Owner.IsValid() && Owner->IsPromptShown() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			}));
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 120.f)
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f)).Padding(FMargin(14.f, 8.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.85f, 0.7f, 0.5f, 1.f)).Padding(FMargin(11.f, 3.f))
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("E"))).ColorAndOpacity(FLinearColor(0.12f, 0.06f, 0.03f))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 0.f, 0.f)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("Quemar la madriguera"))).ColorAndOpacity(FLinearColor(0.95f, 0.9f, 0.8f))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 18))
					]
				]
			];
		}

	private:

		TWeakObjectPtr<const UVesnaBurnComponent> Owner;
	};

	/** Por dónde rodea la boca, a cuánto del contorno (cm) */
	constexpr float BurnRound = 112.f;
	/** Cuántos grados a cada lado de la punta son de los surcos: ahí no se pone */
	constexpr float FurrowArc = 65.f;
	constexpr int32 BurnSamples = 64;
}

UVesnaBurnComponent::UVesnaBurnComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	const auto Model = [](const TCHAR* Part)
	{
		return TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(
			TEXT("/Game/Hurgador/Quema/%s/SM_Quema_%s/StaticMeshes/SM_Quema_%s.SM_Quema_%s"), Part, Part, Part, Part)));
	};
	BundleMesh = Model(TEXT("Hato"));
	CordMesh = Model(TEXT("Cabo"));
	EmbersMesh = Model(TEXT("Brasas"));
	FlintMesh = Model(TEXT("Pedernal"));
	SteelMesh = Model(TEXT("Eslabon"));
	FlameMesh = Model(TEXT("Llama"));
	ShortFlameMesh = Model(TEXT("LlamaCorta"));
	InnerFlameMesh = Model(TEXT("LlamaDentro"));
	SparkMesh = Model(TEXT("Chispa"));
	SmokeMesh = Model(TEXT("Humo"));
}

UStaticMeshComponent* UVesnaBurnComponent::CreatePiece(const TSoftObjectPtr<UStaticMesh>& Mesh, bool bWorld)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UStaticMesh* Loaded = Mesh.LoadSynchronous();
	if (!Character || !Loaded)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Character);
	Piece->SetStaticMesh(Loaded);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetVisibility(false);
	if (bWorld)
	{
		Piece->SetupAttachment(Character->GetRootComponent());
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetUsingAbsoluteScale(true);
	}
	else
	{
		Piece->SetupAttachment(Character->GetMesh(), TEXT("spine_03"));
	}
	Piece->RegisterComponent();
	return Piece;
}

void UVesnaBurnComponent::BeginPlay()
{
	Super::BeginPlay();
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	// Primero se mueve el cuerpo y después se calcula la pose del mismo instante
	Character->GetMesh()->AddTickPrerequisiteComponent(this);

	// Todo cargado de antemano: que no aparezca sin material al sacarlo
	PackBundle = CreatePiece(BundleMesh, false);
	PackCord = CreatePiece(CordMesh, false);
	const USkeletalMesh* Body = Character->GetMesh()->GetSkeletalMeshAsset();
	const FTransform Spine = UVesnaAnimInstance::RefTransform(Body, TEXT("spine_03"));
	if (PackBundle && PackCord)
	{
		PackBundle->SetRelativeTransform(VesnaBurn::HungBundle().GetRelativeTransform(Spine));
		PackCord->SetRelativeTransform(VesnaBurn::HungCord().GetRelativeTransform(Spine));
	}
	Bundle = CreatePiece(BundleMesh, true);
	Cord = CreatePiece(CordMesh, true);
	Embers = CreatePiece(EmbersMesh, true);
	Flint = CreatePiece(FlintMesh, true);
	Steel = CreatePiece(SteelMesh, true);
	for (const TSoftObjectPtr<UStaticMesh>* Mesh : { &FlameMesh, &InnerFlameMesh, &ShortFlameMesh, &ShortFlameMesh, &FlameMesh, &InnerFlameMesh })
	{
		Flames.Add(CreatePiece(*Mesh, true));
	}
	for (int32 Index = 0; Index < 16; ++Index)
	{
		UStaticMeshComponent* Spark = CreatePiece(SparkMesh, true);
		Sparks.Add(Spark);
		if (Spark)
		{
			// Naranjas: a pleno brillo se ven blancas
			if (UMaterialInstanceDynamic* Hot = Spark->CreateAndSetMaterialInstanceDynamic(0))
			{
				Hot->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.42f, 0.04f));
				Hot->SetScalarParameterValue(TEXT("Brillo"), 3.f);
			}
		}
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Smoke.Add(CreatePiece(SmokeMesh, true));
	}
	Glow = NewObject<UPointLightComponent>(Character);
	Glow->SetupAttachment(Character->GetRootComponent());
	Glow->SetUsingAbsoluteLocation(true);
	Glow->SetLightColor(FLinearColor(1.f, 0.42f, 0.1f));
	Glow->SetAttenuationRadius(450.f);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);
	Glow->SetVisibility(false);
	Glow->RegisterComponent();
}

void UVesnaBurnComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (PromptWidget && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(PromptWidget.ToSharedRef());
	}
	PromptWidget.Reset();
	Super::EndPlay(Reason);
}

void UVesnaBurnComponent::Say(const TCHAR* Message) const
{
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 2.5f, FColor::White, Message);
	}
	UE_LOG(LogTemp, Display, TEXT("VESNA QUEMA %s"), Message);
}

bool UVesnaBurnComponent::CanStart() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	if (!Stance || IsBusy() || Stance->IsLocked() || Stance->IsHurt() || Stance->GetCombat().IsBusy()
		|| Stance->GetLook() != EVesnaLook::Merchant || !Character->GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	const UVesnaDragComponent* Drag = Character->FindComponentByClass<UVesnaDragComponent>();
	const UVesnaFallComponent* Fall = Character->FindComponentByClass<UVesnaFallComponent>();
	const UVesnaClimbComponent* Climb = Character->FindComponentByClass<UVesnaClimbComponent>();
	const UVesnaBootComponent* Boot = Character->FindComponentByClass<UVesnaBootComponent>();
	return !(Drag && Drag->IsSeized()) && !(Fall && Fall->IsDown()) && !(Climb && Climb->IsBusy()) && !(Boot && Boot->IsBusy());
}

ACSHurgador* UVesnaBurnComponent::Nearest() const
{
	ACSHurgador* Best = nullptr;
	float Closest = StartRange;
	for (TActorIterator<ACSHurgador> It(GetWorld()); It; ++It)
	{
		const FVector Local = It->GetActorTransform().InverseTransformPosition(GetOwner()->GetActorLocation());
		const float Away = HurgadorShape::Outside(FVector2D(Local));
		if (Away <= Closest && FMath::Abs(Local.Z) < 150.f)
		{
			Closest = Away;
			Best = *It;
		}
	}
	return Best;
}

bool UVesnaBurnComponent::Plan(const ACSHurgador& Den)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const float Half = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Half);
	const FTransform At = Den.GetActorTransform();
	const FVector2D Here(At.InverseTransformPosition(Feet));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaBurn), false, GetOwner());
	Params.AddIgnoredActor(&Den);

	const auto Ring = [](int32 Index, float Beyond) { return HurgadorShape::Around(2.f * PI * Index / BurnSamples, Beyond); };
	const auto World = [&At](const FVector2D& Local) { return At.TransformPosition(FVector(Local.X, Local.Y, 0.f)); };
	// El punto del rodeo más a mano
	int32 Start = 0;
	for (int32 Index = 1; Index < BurnSamples; ++Index)
	{
		if (FVector2D::Distance(Ring(Index, BurnRound), Here) < FVector2D::Distance(Ring(Start, BurnRound), Here))
		{
			Start = Index;
		}
	}

	float Shortest = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < BurnSamples; ++Index)
	{
		const FVector2D Edge = Ring(Index, 0.f);
		if (FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Edge.Y, Edge.X))) < FurrowArc)
		{
			continue;
		}
		const FVector2D Stand = Ring(Index, VesnaBurn::StandOff), Off = Ring(Index, BurnRound);
		const FVector Place = World(Stand);
		const FVector Ahead = (World(Edge) - Place).GetSafeNormal2D();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Ahead);
		// Suelo al mismo nivel y sitio detrás y a la derecha, donde queda la muleta
		const FVector From = Place + FVector(0.f, 0.f, 35.f);
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByChannel(Floor, From, From - FVector(0.f, 0.f, 60.f), ECC_Visibility, Params)
			|| FMath::Abs(Floor.ImpactPoint.Z - Place.Z) > 8.f)
		{
			continue;
		}
		bool bBlocked = false;
		for (const FVector& To : { -Ahead * 100.f, Right * 90.f, -Right * 70.f, -Ahead * 80.f + Right * 60.f, Ahead * 45.f })
		{
			bBlocked |= GetWorld()->LineTraceTestByChannel(From, From + To, ECC_Visibility, Params);
		}
		if (bBlocked)
		{
			continue;
		}

		// En línea recta si no pisa la boca; si no, rodeándola por el lado corto
		TArray<FVector> Way;
		float Walked = 0.f;
		bool bStraight = true;
		for (int32 Step = 1; Step < 12; ++Step)
		{
			bStraight &= HurgadorShape::Outside(FMath::Lerp(Here, Off, Step / 12.f)) > 78.f;
		}
		if (!bStraight)
		{
			const int32 Forward = (Index - Start + BurnSamples) % BurnSamples;
			const int32 Direction = Forward <= BurnSamples / 2 ? 1 : -1;
			for (int32 Step = Start; Step != Index; Step = (Step + Direction + BurnSamples) % BurnSamples)
			{
				if (((Step - Start + BurnSamples) % BurnSamples) % 4 == 0)
				{
					Way.Add(World(Ring(Step, BurnRound)));
				}
			}
		}
		Way.Add(World(Off));
		Way.Add(Place);
		FVector Last = Feet;
		for (const FVector& Point : Way)
		{
			Walked += FVector::Dist2D(Last, Point);
			Last = Point;
		}
		if (Walked < Shortest)
		{
			Shortest = Walked;
			Route = MoveTemp(Way);
			Spot = Place;
			SpotYaw = Ahead.Rotation().Yaw;
		}
	}
	return Shortest < TNumericLimits<float>::Max();
}

void UVesnaBurnComponent::Press()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!CanStart())
	{
		return;
	}
	ACSHurgador* Den = Nearest();
	if (!Den)
	{
		Say(TEXT("No hay ninguna madriguera a mano"));
		return;
	}
	if (!bHasBundle)
	{
		Say(TEXT("No le queda ningún hato"));
		return;
	}
	if (!Den->IsWounded())
	{
		Say(TEXT("No puede acercarse: primero tiene que librarse de él y que se esconda herido"));
		return;
	}
	if (!Plan(*Den))
	{
		Say(TEXT("Aquí no hay sitio para arrodillarse"));
		return;
	}
	Target = Den;
	Den->HoldStill(true);
	UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>();
	Stance->SetLocked(true);
	Stance->SetWantsToAim(false);
	Stance->SetWantsToRun(false);
	Stance->SetStance(EVesnaStance::Movement);
	Stance->SetPosture(EVesnaPosture::Standing);
	Phase = EPhase::Preparing;
	Time = 0.f;
}

bool UVesnaBurnComponent::Walk(const FVector& Goal, float Tolerance)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const FVector Left = FVector(Goal.X - Character->GetActorLocation().X, Goal.Y - Character->GetActorLocation().Y, 0.f);
	if (Left.Size() <= Tolerance)
	{
		return true;
	}
	Character->AddMovementInput(Left.GetSafeNormal(), FMath::Clamp(Left.Size() / 40.f, 0.35f, 1.f));
	return false;
}

void UVesnaBurnComponent::Begin()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const float Half = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Half);
	Character->GetCharacterMovement()->StopMovementImmediately();
	Character->GetCharacterMovement()->DisableMovement();
	Slip = FVector(Feet.X - Spot.X, Feet.Y - Spot.Y, 0.f);
	SlipYaw = FRotator::NormalizeAxis(Character->GetActorRotation().Yaw - SpotYaw);
	Spot.Z = Feet.Z;
	Phase = EPhase::Gesture;
	Time = 0.f;
	FireClock = 0.f;
	bTaken = false;
}

void UVesnaBurnComponent::Finish()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>())
	{
		Stance->SetLocked(false);
	}
	Phase = EPhase::None;
}

void UVesnaBurnComponent::Abort()
{
	// El hato que no ha llegado a la boca vuelve a la mochila
	if (bHasBundle && Target.IsValid())
	{
		Target->HoldStill(false);
	}
	Phase = EPhase::None;
	bTaken = false;
	HideEffects();
}

void UVesnaBurnComponent::Reset()
{
	Abort();
	bHasBundle = true;
}

FTransform UVesnaBurnComponent::GetBundleTransform() const
{
	const UStaticMeshComponent* Seen = bTaken ? Bundle : PackBundle;
	return Seen ? Seen->GetComponentTransform() : FTransform::Identity;
}

void UVesnaBurnComponent::ShowBundle()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	const bool bHung = bHasBundle && !bTaken && Stance && Stance->GetLook() == EVesnaLook::Merchant;
	for (UStaticMeshComponent* Piece : { PackBundle.Get(), PackCord.Get() })
	{
		if (Piece && Piece->IsVisible() != bHung)
		{
			Piece->SetVisibility(bHung);
		}
	}
	for (UStaticMeshComponent* Piece : { Bundle.Get(), Cord.Get() })
	{
		if (Piece)
		{
			Piece->SetVisibility(bHasBundle && bTaken);
		}
	}
}

void UVesnaBurnComponent::HideEffects()
{
	for (UStaticMeshComponent* Piece : { Bundle.Get(), Cord.Get(), Embers.Get(), Flint.Get(), Steel.Get() })
	{
		if (Piece)
		{
			Piece->SetVisibility(false);
		}
	}
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* Group : { &Flames, &Sparks, &Smoke })
	{
		for (UStaticMeshComponent* Piece : *Group)
		{
			if (Piece)
			{
				Piece->SetVisibility(false);
			}
		}
	}
	if (Glow)
	{
		Glow->SetVisibility(false);
	}
}

void UVesnaBurnComponent::ShowEffects(float DeltaTime)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const FTransform Mesh = Character->GetMesh()->GetComponentTransform();
	const auto Place = [](UStaticMeshComponent* Piece, bool bShow, const FTransform& At)
	{
		if (Piece)
		{
			Piece->SetVisibility(bShow);
			if (bShow)
			{
				Piece->SetWorldTransform(At);
			}
		}
	};

	// El hato, desde que lo coge hasta que se cuela
	const bool bOut = bTaken && bHasBundle;
	FTransform Body = FTransform::Identity, Tail = FTransform::Identity;
	if (bOut)
	{
		VesnaBurn::Bundle(Time, Body, Tail);
		Body *= Mesh;
		Tail *= Mesh;
		// Al cogerlo pasa de donde colgaba a la mano sin saltar
		const float Taking = FMath::SmoothStep(VesnaBurn::Reached, VesnaBurn::Unhooked, Time);
		if (Taking < 1.f)
		{
			FTransform From = TakenBundle, FromTail = TakenCord;
			From.BlendWith(Body, Taking);
			FromTail.BlendWith(Tail, Taking);
			Body = From;
			Tail = FromTail;
		}
	}
	Place(Bundle, bOut, Body);
	Place(Cord, bOut, Tail);

	// Pedernal y eslabón, mientras los tiene en las manos
	const bool bTools = Time >= VesnaBurn::ToolsOut && Time < VesnaBurn::ToolsAway;
	FTransform Stone = FTransform::Identity, Iron = FTransform::Identity;
	if (bTools)
	{
		VesnaBurn::Tools(VesnaBurn::Pose(FVesnaGaitState(), Time), Stone, Iron);
		Stone *= Mesh;
		Iron *= Mesh;
	}
	Place(Flint, bTools, Stone);
	Place(Steel, bTools, Iron);

	// Las chispas de cada golpe: salen del filo, caen y se apagan
	for (int32 Index = 0; Index < Sparks.Num(); ++Index)
	{
		const float Hit = Index < Sparks.Num() / 2 ? VesnaBurn::Strike1 : VesnaBurn::Strike2;
		const int32 Each = Index % (Sparks.Num() / 2);
		const float Age = Time - Hit;
		const float Life = 0.2f + 0.035f * (Each % 5);
		// Saltan del filo hacia el hato
		const FVector Speed(-50.f + 15.f * Each + 9.f * (Each % 3), 28.f - 14.f * (Each % 4), -45.f + 22.f * ((Each * 3) % 5));
		const FVector At = VesnaBurn::SparkPoint() + Speed * Age + FVector(0.f, 0.f, -490.f * Age * Age);
		const bool bShow = Age >= 0.f && Age < Life && At.Z > 7.f;
		const FVector Way = Speed + FVector(0.f, 0.f, -980.f * Age);
		Place(Sparks[Index], bShow, FTransform(FRotationMatrix::MakeFromX(Way).ToQuat(), At, FVector(2.4f, 1.8f, 1.8f) * (1.f - 0.6f * FMath::Clamp(Age / Life, 0.f, 1.f))) * Mesh);
	}

	const float Fire = bOut ? VesnaBurn::Fire(Time) : 0.f;
	FireClock += DeltaTime;
	Place(Embers, Fire > 0.f, Body);
	// Llamas a lo largo del hato, siempre hacia arriba
	static const FVector Seats[] = { { 4.f, 0.f, 3.f }, { 4.5f, 0.5f, 4.f }, { -2.f, 3.f, 3.f }, { 11.f, -3.f, 3.f }, { 12.f, 1.f, 3.f }, { 0.f, -1.f, 4.f } };
	for (int32 Index = 0; Index < Flames.Num(); ++Index)
	{
		// Prende primero donde caen las chispas y se va extendiendo
		const float Grown = FMath::Clamp(Fire * 2.2f - 0.22f * Index, 0.f, 1.f);
		const float Lick = 1.f + 0.22f * FMath::Sin(FireClock * (17.f + 3.f * Index) + 2.1f * Index) + 0.12f * FMath::Sin(FireClock * 31.f + Index);
		const FVector Size(Grown * (0.9f + 0.1f * Lick), Grown * (0.9f + 0.1f * Lick), Grown * Lick);
		const FQuat Sway = FRotator(7.f * FMath::Sin(FireClock * 9.f + Index), 67.f * Index, 6.f * FMath::Sin(FireClock * 11.f + 2.f * Index)).Quaternion();
		Place(Flames[Index], Grown > 0.02f, FTransform(Sway, Body.TransformPosition(Seats[Index]), Size));
	}
	// Tragado el hato, el humo y el resplandor se quedan un momento en la boca y se apagan
	const float After = bTaken && !bHasBundle ? 1.f - FMath::SmoothStep(VesnaBurn::Swallowed, VesnaBurn::Total, Time) : 0.f;
	FVector Source = Body.GetLocation();
	if (Time > VesnaBurn::Pushed)
	{
		FTransform Last, LastCord;
		VesnaBurn::Bundle(VesnaBurn::Pushed, Last, LastCord);
		Source = Mesh.TransformPosition(Last.GetLocation() + FVector(0.f, 14.f, -8.f));
	}
	const FVector Away = Mesh.TransformVectorNoScale(FVector::YAxisVector);
	const float Strength = FMath::Max(Fire, After);
	for (int32 Index = 0; Index < Smoke.Num(); ++Index)
	{
		const float Rise = FMath::Frac(FireClock * 0.8f + 0.25f * Index);
		const float Size = Strength * (0.22f + 0.5f * Rise) * (1.f - FMath::SmoothStep(0.75f, 1.f, Rise));
		// Sube apartándose de ella
		const FVector At = Source + Away * (4.f + 30.f * Rise) + FVector(7.f * FMath::Sin(4.f * Rise + Index), 0.f, 22.f + 85.f * Rise);
		Place(Smoke[Index], Time > VesnaBurn::Strike2 + 0.3f && Size > 0.03f, FTransform(FRotator(0.f, 90.f * Index + 60.f * Rise, 0.f), At, FVector(Size)));
	}
	if (Glow)
	{
		const bool bLit = Strength > 0.f;
		Glow->SetVisibility(bLit);
		if (bLit)
		{
			const float Flicker = 1.f + 0.18f * FMath::Sin(FireClock * 23.f) + 0.12f * FMath::Sin(FireClock * 37.f + 1.f);
			Glow->SetWorldLocation(Source + FVector(0.f, 0.f, 24.f));
			Glow->SetIntensity(14.f * (0.25f + Strength) * Flicker * (After > 0.f ? After : 1.f));
		}
	}
}

void UVesnaBurnComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	if (!Stance)
	{
		return;
	}
	// El aviso solo sale si pulsar ahora lo empezaría: hay hato, está cerca y el Hurgador se ha escondido herido
	const ACSHurgador* Near = Phase == EPhase::None && bHasBundle && CanStart() ? Nearest() : nullptr;
	bPrompt = Near && Near->IsWounded();
	if (!PromptWidget && Character->IsLocallyControlled() && GetWorld()->IsGameWorld() && GEngine && GEngine->GameViewport)
	{
		PromptWidget = SNew(SBurnPrompt, this);
		GEngine->GameViewport->AddViewportWidgetContent(PromptWidget.ToSharedRef(), 6);
	}
	if (Phase == EPhase::None)
	{
		ShowBundle();
		return;
	}
	const UVesnaDragComponent* Drag = Character->FindComponentByClass<UVesnaDragComponent>();
	const UVesnaFallComponent* Fall = Character->FindComponentByClass<UVesnaFallComponent>();
	if ((Drag && Drag->IsSeized()) || (Fall && Fall->IsDown()))
	{
		// Quien interrumpe ya manda sobre ella
		Abort();
		ShowBundle();
		return;
	}
	Time += DeltaTime;
	const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
	const float Half = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const bool bStill = !Character->bIsCrouched && Character->GetVelocity().Size2D() < 4.f && (!Anim || (Anim->IsReadyToClimb() && Anim->IsStill()));

	switch (Phase)
	{
	case EPhase::Preparing:
		if (bStill)
		{
			Phase = EPhase::Walking;
			Time = 0.f;
			Leg = 0;
		}
		else if (Time > 4.f)
		{
			Abort();
			Finish();
		}
		break;

	case EPhase::Walking:
	{
		if (!Target.IsValid() || Time > 12.f)
		{
			Say(TEXT("No consigue llegar a la boca"));
			Abort();
			Finish();
			break;
		}
		const bool bLast = Leg >= Route.Num() - 1;
		if (!bLast)
		{
			if (Walk(Route[Leg], Leg == Route.Num() - 2 ? 8.f : 28.f))
			{
				++Leg;
			}
		}
		else if (Walk(Route.Last(), 5.f) && bStill)
		{
			Begin();
		}
		break;
	}

	case EPhase::Gesture:
	{
		const float Fix = 1.f - FMath::SmoothStep(0.f, 0.3f, Time);
		const FRotator Facing(0.f, SpotYaw + SlipYaw * Fix, 0.f);
		Character->SetActorLocationAndRotation(Spot + FVector(0.f, 0.f, Half) + Slip * Fix
			+ FRotator(0.f, SpotYaw, 0.f).Vector() * VesnaBurn::Lean * VesnaBurn::Forward(Time), Facing);
		if (!bTaken && bHasBundle && Time >= VesnaBurn::Reached && PackBundle && PackCord)
		{
			TakenBundle = PackBundle->GetComponentTransform();
			TakenCord = PackCord->GetComponentTransform();
			bTaken = true;
		}
		if (bHasBundle && Time >= VesnaBurn::Swallowed)
		{
			bHasBundle = false;
			if (Target.IsValid())
			{
				Target->Ignite();
			}
		}
		if (Time >= VesnaBurn::Total)
		{
			HideEffects();
			Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			// Se aparta del borde
			Route = { Spot - FRotator(0.f, SpotYaw, 0.f).Vector() * 85.f };
			Phase = EPhase::Leaving;
			Time = 0.f;
		}
		break;
	}

	case EPhase::Leaving:
		if (Walk(Route[0], 12.f) || Time > 3.f)
		{
			Finish();
		}
		break;

	default:
		break;
	}
	ShowBundle();
	if (Phase == EPhase::Gesture)
	{
		ShowEffects(DeltaTime);
	}
}
