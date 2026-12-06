// Confines Salvajes

#include "Vesna/VesnaBootComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hurgador/CSHurgador.h"
#include "Vesna/VesnaAnimInstance.h"
#include "Vesna/VesnaBoot.h"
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
	class SBootPrompt : public SCompoundWidget
	{
	public:

		SLATE_BEGIN_ARGS(SBootPrompt) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, const UVesnaBootComponent* InOwner)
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
							SNew(STextBlock).Text(FText::FromString(TEXT("B"))).ColorAndOpacity(FLinearColor(0.12f, 0.06f, 0.03f))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 0.f, 0.f)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("Ponerte la bota"))).ColorAndOpacity(FLinearColor(0.95f, 0.9f, 0.8f))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 18))
					]
				]
			];
		}

	private:

		TWeakObjectPtr<const UVesnaBootComponent> Owner;
	};
}

UVesnaBootComponent::UVesnaBootComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UVesnaBootComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		// Primero se mueve el cuerpo y después se calcula la pose del mismo instante
		Character->GetMesh()->AddTickPrerequisiteComponent(this);
	}
	if (const UVesnaStanceComponent* Stance = GetOwner()->FindComponentByClass<UVesnaStanceComponent>())
	{
		// Cargada de antemano: que no aparezca sin material al sacarla
		Stance->LooseBootMesh.LoadSynchronous();
	}
	MakeLooseBoot();
}

void UVesnaBootComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (PromptWidget && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(PromptWidget.ToSharedRef());
	}
	PromptWidget.Reset();
	Super::EndPlay(Reason);
}

float UVesnaBootComponent::GetPoseTime() const
{
	return FMath::Clamp(bPutOn ? VesnaBoot::Total - Time : Time, 0.f, VesnaBoot::Total);
}

bool UVesnaBootComponent::CanStart() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	if (!Stance || IsBusy() || Stance->IsLocked() || Stance->IsHurt() || Stance->GetCombat().IsBusy()
		|| !Character->GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	const UVesnaDragComponent* Drag = Character->FindComponentByClass<UVesnaDragComponent>();
	const UVesnaFallComponent* Fall = Character->FindComponentByClass<UVesnaFallComponent>();
	const UVesnaClimbComponent* Climb = Character->FindComponentByClass<UVesnaClimbComponent>();
	return !(Drag && Drag->IsSeized()) && !(Fall && Fall->IsDown()) && !(Climb && Climb->IsBusy());
}

bool UVesnaBootComponent::HasRoom(const FVector& Feet, float Yaw) const
{
	const FRotationMatrix Facing(FRotator(0.f, Yaw, 0.f));
	const FVector Ahead = Facing.GetUnitAxis(EAxis::X), Right = Facing.GetUnitAxis(EAxis::Y);
	const FVector From = Feet + FVector(0.f, 0.f, 35.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaBoot), false, GetOwner());
	// Detrás se sienta y apoya la mano; a la izquierda queda la bota y a la derecha la muleta
	for (const FVector& To : { -Ahead * 100.f - Right * 25.f, -Ahead * 100.f + Right * 25.f, -Right * 60.f, Right * 60.f, Ahead * 75.f })
	{
		if (GetWorld()->LineTraceTestByChannel(From, From + To, ECC_Visibility, Params)
			|| ACSHurgador::IsOverMouth(*GetWorld(), From + To))
		{
			return false;
		}
	}
	return true;
}

void UVesnaBootComponent::Say(const TCHAR* Message) const
{
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 2.5f, FColor::White, Message);
	}
}

void UVesnaBootComponent::Press()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!CanStart())
	{
		return;
	}
	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (bBare)
	{
		if (FVector::Dist2D(Feet, Spot) > PickupRange || FMath::Abs(Feet.Z - Spot.Z) > 30.f)
		{
			Say(TEXT("La bota no está a mano"));
			return;
		}
	}
	else if (!HasRoom(Feet, Character->GetActorRotation().Yaw))
	{
		Say(TEXT("Aquí no hay sitio para sentarse"));
		return;
	}
	UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>();
	Stance->SetLocked(true);
	Stance->SetWantsToAim(false);
	Stance->SetWantsToRun(false);
	Stance->SetStance(EVesnaStance::Movement);
	Stance->SetPosture(EVesnaPosture::Standing);
	bPutOn = bBare;
	Phase = EPhase::Preparing;
	Time = 0.f;
}

bool UVesnaBootComponent::Walk(const FVector& Goal, float Tolerance, float DeltaTime)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const FVector Left = FVector(Goal.X - Character->GetActorLocation().X, Goal.Y - Character->GetActorLocation().Y, 0.f);
	if (Left.Size() <= Tolerance || Time > 3.5f)
	{
		return true;
	}
	Character->AddMovementInput(Left.GetSafeNormal(), FMath::Clamp(Left.Size() / 40.f, 0.35f, 1.f));
	return false;
}

void UVesnaBootComponent::Begin()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const float Half = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Half);
	const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
	IdleClock = Anim ? Anim->GetClock() : 0.f;
	Character->GetCharacterMovement()->StopMovementImmediately();
	Character->GetCharacterMovement()->DisableMovement();
	if (bPutOn)
	{
		Slip = FVector(Feet.X - Spot.X, Feet.Y - Spot.Y, 0.f);
		SlipYaw = FRotator::NormalizeAxis(Character->GetActorRotation().Yaw - SpotYaw);
	}
	else
	{
		Spot = Feet;
		SpotYaw = Character->GetActorRotation().Yaw;
		Slip = FVector::ZeroVector;
		SlipYaw = 0.f;
	}
	Phase = EPhase::Changing;
	Time = 0.f;
}

void UVesnaBootComponent::MakeLooseBoot()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	UStaticMesh* Mesh = Stance ? Stance->LooseBootMesh.LoadSynchronous() : nullptr;
	if (LooseBoot || !Mesh)
	{
		return;
	}
	LooseBoot = NewObject<UStaticMeshComponent>(Character);
	LooseBoot->SetStaticMesh(Mesh);
	LooseBoot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LooseBoot->SetupAttachment(Character->GetRootComponent());
	// Se queda donde la deja, ande ella lo que ande
	LooseBoot->SetUsingAbsoluteLocation(true);
	LooseBoot->SetUsingAbsoluteRotation(true);
	LooseBoot->SetUsingAbsoluteScale(true);
	// Escondida pero con las texturas cargadas: al sacarla no pasa por el gris de sin cargar
	LooseBoot->bForceMipStreaming = true;
	LooseBoot->SetVisibility(true);
	LooseBoot->RegisterComponent();
}

void UVesnaBootComponent::Show(bool bNewLoose)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	if (!Stance)
	{
		return;
	}
	bLoose = bNewLoose;
	if (!LooseBoot && bLoose)
	{
		MakeLooseBoot();
	}
	if (LooseBoot)
	{
		LooseBoot->SetVisibility(bLoose);
		if (bLoose)
		{
			LooseBoot->SetWorldTransform(BootAt);
		}
	}
	Stance->SetBarefoot(bLoose);
	if (bLoose)
	{
		Character->Tags.AddUnique(ACSHurgador::BareSkinTag);
	}
	else
	{
		Character->Tags.Remove(ACSHurgador::BareSkinTag);
	}
}

void UVesnaBootComponent::Finish()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (UVesnaStanceComponent* Stance = Character->FindComponentByClass<UVesnaStanceComponent>())
	{
		Stance->SetLocked(false);
	}
	bBare = !bPutOn;
	Phase = EPhase::None;
}

void UVesnaBootComponent::Interrupt()
{
	// Quien interrumpe ya manda sobre ella: aquí solo se decide dónde se queda la bota
	if (Phase == EPhase::Changing)
	{
		bBare = bLoose;
		if (bLoose)
		{
			const ACharacter* Character = Cast<ACharacter>(GetOwner());
			const FTransform Stood(FRotator(0.f, SpotYaw, 0.f), Spot);
			const FTransform Mesh = Character->GetMesh()->GetRelativeTransform();
			const FTransform OnGround = FTransform(FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(-4.f)), VesnaBoot::RestAt)
				* FTransform(Mesh.GetRotation(), FVector(Mesh.GetLocation().X, Mesh.GetLocation().Y, 0.f)) * Stood;
			BootAt = OnGround;
			Show(true);
		}
	}
	Phase = EPhase::None;
}

void UVesnaBootComponent::Reset()
{
	Phase = EPhase::None;
	bBare = bPutOn = false;
	Show(false);
}

void UVesnaBootComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UVesnaStanceComponent* Stance = Character ? Character->FindComponentByClass<UVesnaStanceComponent>() : nullptr;
	// El aviso solo sale si pulsar ahora le pondría la bota: descalza y a su alcance
	bPrompt = false;
	if (Character && bBare && Phase == EPhase::None && CanStart())
	{
		const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		bPrompt = FVector::Dist2D(Feet, Spot) <= PickupRange && FMath::Abs(Feet.Z - Spot.Z) <= 30.f;
	}
	if (!PromptWidget && Character && Character->IsLocallyControlled() && GetWorld()->IsGameWorld() && GEngine && GEngine->GameViewport)
	{
		PromptWidget = SNew(SBootPrompt, this);
		GEngine->GameViewport->AddViewportWidgetContent(PromptWidget.ToSharedRef(), 6);
	}
	if (WarmUp > 0.f && LooseBoot && Character)
	{
		// Dibujada una vez delante de la cámara, tan pequeña que no se ve: así no sale gris al sacarla
		WarmUp -= DeltaTime;
		if (!bLoose)
		{
			LooseBoot->SetWorldTransform(FTransform(FRotator::ZeroRotator, Character->GetActorLocation(), FVector(0.01f)));
			LooseBoot->SetVisibility(WarmUp > 0.f);
		}
	}
	if (Phase == EPhase::None || !Stance)
	{
		return;
	}
	const UVesnaDragComponent* Drag = Character->FindComponentByClass<UVesnaDragComponent>();
	const UVesnaFallComponent* Fall = Character->FindComponentByClass<UVesnaFallComponent>();
	if ((Drag && Drag->IsSeized()) || (Fall && Fall->IsDown()))
	{
		Interrupt();
		return;
	}
	Time += DeltaTime;
	const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
	const float Half = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	switch (Phase)
	{
	case EPhase::Preparing:
		if (!Character->bIsCrouched && Character->GetVelocity().Size2D() < 4.f && (!Anim || (Anim->IsReadyToClimb() && Anim->IsStill())))
		{
			if (bPutOn)
			{
				const FRotationMatrix Facing(FRotator(0.f, SpotYaw, 0.f));
				const FVector Ahead = Facing.GetUnitAxis(EAxis::X), Right = Facing.GetUnitAxis(EAxis::Y);
				const FVector Here = Character->GetActorLocation() - Spot;
				// La bota está a la izquierda del sitio: se rodea por la derecha, y desde su lado, por bien atrás
				const bool bBootSide = FVector::DotProduct(Here, Right) < -20.f;
				Detour = Spot + (bBootSide ? -Ahead * 75.f - Right * 85.f : Right * 70.f);
				// Detrás o en el sitio no hace falta rodear
				const bool bClear = FVector::DotProduct(Here, Ahead) < -35.f || (Here.Size2D() < 8.f
					&& FMath::Abs(FRotator::NormalizeAxis(Character->GetActorRotation().Yaw - SpotYaw)) < 12.f);
				Phase = bClear ? EPhase::Behind : EPhase::Around;
				Time = 0.f;
			}
			else
			{
				Begin();
			}
		}
		else if (Time > 4.f)
		{
			Stance->SetLocked(false);
			Phase = EPhase::None;
		}
		break;

	case EPhase::Around:
		if (Walk(Detour, 22.f, DeltaTime))
		{
			Phase = EPhase::Behind;
			Time = 0.f;
		}
		break;

	case EPhase::Behind:
	{
		const FVector Ahead = FRotator(0.f, SpotYaw, 0.f).Vector();
		const FVector Here = Character->GetActorLocation() - Spot;
		// Si ya está en el sitio y mirando donde toca, no da la vuelta
		const bool bThere = Here.Size2D() < 8.f && FMath::Abs(FRotator::NormalizeAxis(Character->GetActorRotation().Yaw - SpotYaw)) < 12.f;
		if (bThere || Walk(Spot - Ahead * 55.f, 10.f, DeltaTime))
		{
			Phase = EPhase::Approaching;
			Time = 0.f;
		}
		break;
	}

	case EPhase::Approaching:
	{
		if (!Walk(Spot, 6.f, DeltaTime) || (Character->GetVelocity().Size2D() > 4.f) || (Anim && !Anim->IsStill()))
		{
			break;
		}
		if (FVector::Dist2D(Character->GetActorLocation(), Spot) > 40.f)
		{
			Say(TEXT("No llega hasta la bota"));
			Stance->SetLocked(false);
			Phase = EPhase::None;
			break;
		}
		Begin();
		break;
	}

	case EPhase::Changing:
	{
		const float Fix = 1.f - FMath::SmoothStep(0.f, 0.45f, Time);
		if (bPutOn)
		{
			Character->SetActorLocationAndRotation(Spot + FVector(0.f, 0.f, Half) + Slip * Fix, FRotator(0.f, SpotYaw + SlipYaw * Fix, 0.f));
		}
		const float At = GetPoseTime();
		if (At >= VesnaBoot::Detach)
		{
			// Posada no se mueve: solo la que lleva en las manos sigue al cuerpo
			if (At < VesnaBoot::Down || !bPutOn)
			{
				const FVesnaTargets Base = VesnaGait::Evaluate(FVesnaGaitState());
				BootAt = VesnaBoot::Boot(Base, At) * Character->GetMesh()->GetComponentTransform();
			}
			Show(true);
		}
		else if (bLoose)
		{
			Show(false);
		}
		if (Time >= VesnaBoot::Total)
		{
			Finish();
		}
		break;
	}

	default:
		break;
	}
}
