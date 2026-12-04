// Confines Salvajes

#include "Vesna/VesnaStanceComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"

UVesnaStanceComponent::UVesnaStanceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	CrutchMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Vesna/Props/SM_MuletaVesna.SM_MuletaVesna")));
	// Valores calculados con la pose de reposo (MM_Idle) del maniquí para que, respecto al hueso hand_r,
	// los objetos queden verticales y agarrados por la palma
	const FRotator Upright(-3.f, 86.06f, -85.9f);

	// La muleta se acorta un poco en Z para que la contera llegue justo al suelo con el mango en la mano
	CrutchOffset = FTransform(Upright, FVector(-85.8f, 4.7f, -4.2f), FVector(1.f, 1.f, 0.88f));

	// Arma provisional: un bloque alargado hasta tener la ballesta/espada
	WeaponMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
	WeaponOffset = FTransform(Upright, FVector(27.8f, -2.7f, 4.f), FVector(0.06f, 0.06f, 0.8f));
}

void UVesnaStanceComponent::BeginPlay()
{
	Super::BeginPlay();

	CrutchProp = CreateProp(CrutchMesh, CrutchOffset);
	WeaponProp = CreateProp(WeaponMesh, WeaponOffset);

	UpdateProps();
	ApplySpeed();
}

void UVesnaStanceComponent::SetStance(EVesnaStance NewStance)
{
	if (Stance == NewStance)
	{
		return;
	}

	Stance = NewStance;
	ApplySpeed();
	UpdateProps();
	OnStanceChanged.Broadcast(Stance);

	if (GEngine && HasBegunPlay())
	{
		const TCHAR* Message = Stance == EVesnaStance::Combat
			? TEXT("Modo combate: arma en mano, no puedes correr")
			: TEXT("Modo movimiento: muleta en mano, puedes correr");
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 2.5f, FColor::White, Message);
	}
}

void UVesnaStanceComponent::ToggleStance()
{
	SetStance(Stance == EVesnaStance::Movement ? EVesnaStance::Combat : EVesnaStance::Movement);
}

void UVesnaStanceComponent::SetWantsToRun(bool bNewWantsToRun)
{
	bWantsToRun = bNewWantsToRun;
	ApplySpeed();
}

float UVesnaStanceComponent::GetTargetSpeed() const
{
	if (Stance == EVesnaStance::Combat)
	{
		return CombatWalkSpeed;
	}

	return bWantsToRun ? CrutchRunSpeed : CrutchWalkSpeed;
}

void UVesnaStanceComponent::BindInput(UEnhancedInputComponent* Input)
{
	check(Input);

	// Las acciones se definen en código para que el prototipo no dependa de assets de input
	if (!MappingContext)
	{
		RunAction = NewObject<UInputAction>(this, TEXT("IA_VesnaRun"));
		ToggleStanceAction = NewObject<UInputAction>(this, TEXT("IA_VesnaToggleStance"));
		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Vesna"));

		MappingContext->MapKey(RunAction, EKeys::LeftShift);
		MappingContext->MapKey(RunAction, EKeys::Gamepad_LeftThumbstick);
		MappingContext->MapKey(ToggleStanceAction, EKeys::Q);
		MappingContext->MapKey(ToggleStanceAction, EKeys::Gamepad_FaceButton_Top);
	}

	Input->BindAction(RunAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::StartRunning);
	Input->BindAction(RunAction, ETriggerEvent::Completed, this, &UVesnaStanceComponent::StopRunning);
	Input->BindAction(RunAction, ETriggerEvent::Canceled, this, &UVesnaStanceComponent::StopRunning);
	Input->BindAction(ToggleStanceAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::ToggleStance);
}

void UVesnaStanceComponent::ApplySpeed()
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = GetTargetSpeed();
	}
}

void UVesnaStanceComponent::UpdateProps()
{
	if (CrutchProp)
	{
		CrutchProp->SetVisibility(Stance == EVesnaStance::Movement);
	}

	if (WeaponProp)
	{
		WeaponProp->SetVisibility(Stance == EVesnaStance::Combat);
	}
}

UStaticMeshComponent* UVesnaStanceComponent::CreateProp(const TSoftObjectPtr<UStaticMesh>& Mesh, const FTransform& Offset)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UStaticMesh* LoadedMesh = Mesh.LoadSynchronous();
	if (!Character || !LoadedMesh)
	{
		return nullptr;
	}

	UStaticMeshComponent* Prop = NewObject<UStaticMeshComponent>(GetOwner());
	Prop->SetStaticMesh(LoadedMesh);
	Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Prop->SetupAttachment(Character->GetMesh(), HandSocket);
	Prop->SetRelativeTransform(Offset);
	Prop->RegisterComponent();
	return Prop;
}
