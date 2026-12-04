// Confines Salvajes

#include "Vesna/VesnaStanceComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Vesna/VesnaAnimInstance.h"

UVesnaStanceComponent::UVesnaStanceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	const auto Part = [](const TCHAR* Name)
	{
		return TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString::Printf(
			TEXT("/Game/Vesna/Modelo/%s/SKM_Vesna_%s/SkeletalMeshes/SKM_Vesna_%s.SKM_Vesna_%s"), Name, Name, Name, Name)));
	};
	BodyMesh = Part(TEXT("Cuerpo"));
	GardenParts = { Part(TEXT("Huertos")) };
	MerchantParts = { Part(TEXT("Mercader")) };
	const auto Prop = [](const TCHAR* Name)
	{
		return TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(
			TEXT("/Game/Vesna/Modelo/%s/SM_Vesna_%s/StaticMeshes/SM_Vesna_%s.SM_Vesna_%s"), Name, Name, Name, Name)));
	};
	SwordMesh = Prop(TEXT("Espada"));
	CrossbowMesh = Prop(TEXT("Ballesta"));
	const auto Crutch = [](const TCHAR* Name)
	{
		return TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(
			TEXT("/Game/Vesna/Props/Telescopica/%s/SM_Vesna_%s/StaticMeshes/SM_Vesna_%s.SM_Vesna_%s"), Name, Name, Name, Name)));
	};
	CrutchMesh = Crutch(TEXT("MuletaBaja"));
	CrutchTopMesh = Crutch(TEXT("MuletaAlta"));
}

void UVesnaStanceComponent::BeginPlay()
{
	Super::BeginPlay();

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character && Character->GetMesh()->GetSkeletalMeshAsset())
	{
		if (USkeletalMesh* Body = BodyMesh.LoadSynchronous())
		{
			// Los materiales que la plantilla puso al maniquí no valen para Vesna
			Character->GetMesh()->EmptyOverrideMaterials();
			Character->GetMesh()->SetSkeletalMeshAsset(Body);
			Character->GetMesh()->SetAnimInstanceClass(UVesnaAnimInstance::StaticClass());
		}
	}

	CrutchProp = CreateProp(CrutchMesh, FTransform::Identity);
	CrutchTopProp = CreateProp(CrutchTopMesh, FTransform::Identity);
	for (UStaticMeshComponent* Piece : { CrutchProp.Get(), CrutchTopProp.Get() })
	{
		if (Piece)
		{
			Piece->SetUsingAbsoluteLocation(true);
			Piece->SetUsingAbsoluteRotation(true);
			Piece->SetUsingAbsoluteScale(true);
		}
	}
	if (Character)
	{
		AddTickPrerequisiteComponent(Character->GetMesh());
	}
	SwordProp = CreateProp(SwordMesh, FTransform::Identity);
	CrossbowProp = CreateProp(CrossbowMesh, FTransform::Identity);

	CreateParts(GardenParts, GardenComponents);
	CreateParts(MerchantParts, MerchantComponents);
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaHuertos")))
	{
		Look = EVesnaLook::Gardens;
	}

	UpdateProps();
	PlaceWeapons();
	ApplySpeed();
}

void UVesnaStanceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	PlantCrutch();
	PlaceWeapons();
	// Hasta que no recupera la muleta no puede correr
	ApplySpeed();
}

bool UVesnaStanceComponent::IsHandlingWeapon() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaAnimInstance* Anim = Character ? Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
	return Anim && Anim->GetDraw() > 0.01f;
}

void UVesnaStanceComponent::PlaceWeapons()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	USkeletalMeshComponent* Body = Character->GetMesh();
	const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Body->GetAnimInstance());
	const USkeletalMesh* Mesh = Body->GetSkeletalMeshAsset();
	for (const EVesnaWeapon Each : { EVesnaWeapon::Sword, EVesnaWeapon::Crossbow })
	{
		UStaticMeshComponent* Prop = Each == EVesnaWeapon::Sword ? SwordProp : CrossbowProp;
		if (!Prop)
		{
			continue;
		}

		const bool bInHand = Anim && Anim->GetWeapon() == Each && VesnaGait::DrawPhases(Anim->GetDraw()).bInHand;
		const FName Socket = bInHand ? HandSocket : FName(TEXT("spine_03"));
		if (Prop->GetAttachSocketName() != Socket)
		{
			Prop->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, Socket);
		}
		const FQuat Grip = UVesnaAnimInstance::HandFrame(Mesh, true);
		Prop->SetRelativeTransform(bInHand
			? FTransform(Grip, Grip.RotateVector(GripOffset))
			: VesnaGait::Sheath(Each).GetRelativeTransform(UVesnaAnimInstance::RefTransform(Mesh, Socket)));
		Prop->SetVisibility(Look == EVesnaLook::Merchant);
	}
}

void UVesnaStanceComponent::PlantCrutch()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!CrutchProp || !CrutchTopProp || !Character || !CrutchProp->IsVisible())
	{
		return;
	}

	const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
	if (!Anim)
	{
		return;
	}

	// En las dos piezas (Tools/muleta_telescopica.py) el mango queda a 90 cm del origen y la contera a -4.3
	constexpr float HandleZ = 90.f;
	constexpr float TipZ = -4.3f;
	// Plegada mide lo justo para la mano; las piezas nunca cambian de tamaño
	constexpr float Scale = VesnaGait::CrutchLength / (HandleZ - TipZ);

	// Es telescópica: la parte baja va con la contera y la alta, con el travesaño, sigue a la mano o a la axila
	const USkeletalMeshComponent* Body = Character->GetMesh();
	const FVesnaTargets& Targets = Anim->GetTargets();
	const FQuat Grip = UVesnaAnimInstance::HandFrame(Body->GetSkeletalMeshAsset(), true);
	const FVector Hand = Body->GetSocketTransform(HandSocket).TransformPosition(Grip.RotateVector(GripOffset));
	const FVector Armpit = Body->GetComponentTransform().TransformPosition(
		Body->GetSocketTransform(TEXT("upperarm_l"), RTS_Component).GetLocation() + VesnaGait::ArmpitOffset);
	const FVector Handover = Body->GetComponentTransform().TransformPosition(Targets.Handover);
	const FVector Top = Targets.Transfer > 0.f ? FMath::Lerp(Handover, Armpit, Targets.Transfer) : Hand;
	const FVector Tip = Body->GetComponentTransform().TransformPosition(Targets.CrutchTip);
	const FVector Axis = (Top - Tip).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FQuat Rotation = FRotationMatrix::MakeFromZY(Axis, Character->GetActorForwardVector()).ToQuat();

	const FVector Size(1.f, 1.f, Scale);
	CrutchProp->SetWorldTransform(FTransform(Rotation, Tip - Axis * TipZ * Scale, Size));
	CrutchTopProp->SetWorldTransform(FTransform(Rotation, Top - Axis * HandleZ * Scale, Size));
}

void UVesnaStanceComponent::SetStance(EVesnaStance NewStance)
{
	// A los 18, en los huertos, no tiene armas
	if (Stance == NewStance || (NewStance == EVesnaStance::Combat && Look == EVesnaLook::Gardens))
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
			? (Weapon == EVesnaWeapon::Sword ? TEXT("Espada: no puedes correr") : TEXT("Ballesta: no puedes correr"))
			: TEXT("Modo movimiento: muleta en mano, puedes correr");
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 2.5f, FColor::White, Message);
	}
}

void UVesnaStanceComponent::ToggleStance()
{
	SetStance(Stance == EVesnaStance::Movement ? EVesnaStance::Combat : EVesnaStance::Movement);
}

void UVesnaStanceComponent::DrawWeapon(EVesnaWeapon NewWeapon)
{
	if (Look == EVesnaLook::Gardens)
	{
		return;
	}
	Weapon = NewWeapon;
	SetStance(EVesnaStance::Combat);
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

	return IsRunning() ? CrutchRunSpeed : CrutchWalkSpeed;
}

void UVesnaStanceComponent::BindInput(UEnhancedInputComponent* Input)
{
	check(Input);

	// Las acciones se definen en código para que el prototipo no dependa de assets de input
	if (!MappingContext)
	{
		RunAction = NewObject<UInputAction>(this, TEXT("IA_VesnaRun"));
		ToggleStanceAction = NewObject<UInputAction>(this, TEXT("IA_VesnaToggleStance"));
		SwordAction = NewObject<UInputAction>(this, TEXT("IA_VesnaSword"));
		CrossbowAction = NewObject<UInputAction>(this, TEXT("IA_VesnaCrossbow"));
		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Vesna"));

		MappingContext->MapKey(RunAction, EKeys::LeftShift);
		MappingContext->MapKey(RunAction, EKeys::Gamepad_LeftThumbstick);
		MappingContext->MapKey(ToggleStanceAction, EKeys::Q);
		MappingContext->MapKey(ToggleStanceAction, EKeys::Gamepad_FaceButton_Top);
		MappingContext->MapKey(SwordAction, EKeys::One);
		MappingContext->MapKey(SwordAction, EKeys::Gamepad_DPad_Left);
		MappingContext->MapKey(CrossbowAction, EKeys::Two);
		MappingContext->MapKey(CrossbowAction, EKeys::Gamepad_DPad_Right);
	}

	Input->BindAction(RunAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::StartRunning);
	Input->BindAction(RunAction, ETriggerEvent::Completed, this, &UVesnaStanceComponent::StopRunning);
	Input->BindAction(RunAction, ETriggerEvent::Canceled, this, &UVesnaStanceComponent::StopRunning);
	Input->BindAction(ToggleStanceAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::ToggleStance);
	Input->BindAction(SwordAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::DrawSword);
	Input->BindAction(CrossbowAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::DrawCrossbow);
}

void UVesnaStanceComponent::ApplySpeed()
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = GetTargetSpeed();
	}
}

void UVesnaStanceComponent::SetLook(EVesnaLook NewLook)
{
	Look = NewLook;
	UpdateProps();
}

void UVesnaStanceComponent::CreateParts(const TArray<TSoftObjectPtr<USkeletalMesh>>& Meshes, TArray<TObjectPtr<USkeletalMeshComponent>>& Out)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	for (const TSoftObjectPtr<USkeletalMesh>& Mesh : Meshes)
	{
		USkeletalMesh* Loaded = Mesh.LoadSynchronous();
		if (!Loaded)
		{
			continue;
		}

		USkeletalMeshComponent* Component = NewObject<USkeletalMeshComponent>(GetOwner());
		Component->SetSkeletalMeshAsset(Loaded);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetupAttachment(Character->GetMesh());
		Component->RegisterComponent();
		Component->SetLeaderPoseComponent(Character->GetMesh());
		Out.Add(Component);
	}
}

void UVesnaStanceComponent::UpdateProps()
{
	for (USkeletalMeshComponent* Component : GardenComponents)
	{
		Component->SetVisibility(Look == EVesnaLook::Gardens);
	}
	for (USkeletalMeshComponent* Component : MerchantComponents)
	{
		Component->SetVisibility(Look == EVesnaLook::Merchant);
	}

	if (Look == EVesnaLook::Gardens && Stance == EVesnaStance::Combat)
	{
		SetStance(EVesnaStance::Movement);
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
