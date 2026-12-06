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
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/CapsuleComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Combat/CSHealthComponent.h"
#include "Combat/CSNoise.h"
#include "Vesna/VesnaAnimInstance.h"
#include "Vesna/VesnaBolt.h"
#include "Vesna/VesnaBootComponent.h"
#include "Vesna/VesnaBurnComponent.h"
#include "Vesna/VesnaDragComponent.h"
#include "Vesna/VesnaSword.h"
#include "Kismet/GameplayStatics.h"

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
	BootMesh = Part(TEXT("Bota"));
	BareFootMesh = Part(TEXT("Pie"));
	const auto Prop = [](const TCHAR* Name)
	{
		return TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(
			TEXT("/Game/Vesna/Modelo/%s/SM_Vesna_%s/StaticMeshes/SM_Vesna_%s.SM_Vesna_%s"), Name, Name, Name, Name)));
	};
	SwordMesh = Prop(TEXT("Espada"));
	LooseBootMesh = Prop(TEXT("BotaSuelta"));
	CrossbowMesh = Prop(TEXT("Ballesta"));
	BoltMesh = Prop(TEXT("Virote"));
	StringMesh = Prop(TEXT("Cuerda"));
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
		UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		Movement->NavAgentProps.bCanCrouch = true;
		Movement->SetCrouchedHalfHeight(CrouchedHalfHeight);
		LastHalfHeight = Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	}
	SwordProp = CreateProp(SwordMesh, FTransform::Identity);
	CrossbowProp = CreateProp(CrossbowMesh, FTransform::Identity);
	BoltProp = CreateProp(BoltMesh, FTransform::Identity);
	if (BoltProp)
	{
		BoltProp->SetUsingAbsoluteLocation(true);
		BoltProp->SetUsingAbsoluteRotation(true);
	}
	for (int32 Side = 0; Side < 2 && CrossbowProp; ++Side)
	{
		if (UStaticMeshComponent* Piece = CreateProp(StringMesh, FTransform::Identity))
		{
			Piece->AttachToComponent(CrossbowProp, FAttachmentTransformRules::KeepRelativeTransform);
			StringProps.Add(Piece);
		}
	}

	CreateParts(GardenParts, GardenComponents);
	CreateParts(MerchantParts, MerchantComponents);
	CreateParts({ BootMesh }, BootComponents);
	CreateParts({ BareFootMesh }, BareFootComponents);
	// Escondido no carga sus texturas, y al descalzarse se vería gris un instante: que estén siempre a tope
	for (USkeletalMeshComponent* Foot : BareFootComponents)
	{
		Foot->bForceMipStreaming = true;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("VesnaHuertos")))
	{
		Look = EVesnaLook::Gardens;
	}

	UpdateProps();
	PlaceWeapons();
	ApplySpeed();
}

void UVesnaStanceComponent::UpdateNoise(float DeltaTime)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (Movement->IsFalling())
	{
		FallSpeed = FMath::Max(0.f, -static_cast<float>(Movement->Velocity.Z));
		return;
	}
	if (FallSpeed > 150.f)
	{
		UCSNoiseSubsystem::Make(Character, Feet, LandNoise);
	}
	FallSpeed = 0.f;

	StepNoiseIn = FMath::Max(StepNoiseIn - DeltaTime, 0.f);
	if (IsRunning() && Movement->Velocity.Size2D() > CrutchWalkSpeed * 1.3f && StepNoiseIn <= 0.f)
	{
		StepNoiseIn = 0.35f;
		UCSNoiseSubsystem::Make(Character, Feet, RunNoise);
	}
}

void UVesnaStanceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	PlantCrutch();
	PlaceWeapons();
	PlaceBolt();
	TraceBlade();
	UpdateHurt(DeltaTime);
	UpdateCombat(DeltaTime);
	UpdatePosture(DeltaTime);
	UpdateNoise(DeltaTime);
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
		if (!Prop || (bWeaponLoose && Each == LooseWeapon))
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

void UVesnaStanceComponent::PoseBlade(float Time, TArray<FVector>& Out)
{
	USkeletalMeshComponent* Body = CastChecked<ACharacter>(GetOwner())->GetMesh();
	Combat.Scrub(Time);
	Body->TickAnimation(0.f, false);
	Body->RefreshBoneTransforms();
	PlantCrutch();
	PlaceWeapons();
	VesnaSword::BladePoints(SwordProp->GetComponentTransform(), Out);
}

void UVesnaStanceComponent::TraceBlade()
{
	const FVesnaAttackState& State = Combat.GetState();
	const FVector2f Window = VesnaGait::BladeWindow(State.Attack);
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !SwordProp || Window.Y <= 0.f || State.Rebound >= 0.f || State.Time > Window.Y + 0.1f)
	{
		LastBlade.Reset();
		return;
	}

	const EVesnaAttack Attack = State.Attack;
	const float Now = State.Time;
	TArray<FVector> Blade;
	VesnaSword::BladePoints(SwordProp->GetComponentTransform(), Blade);
	const bool bKnown = LastBlade.Num() == Blade.Num() && LastBladeAttack == Attack && LastBladeTime < Now;
	FHitResult Hit;
	if (!(bKnown ? VesnaSword::Sweep(*GetWorld(), LastBlade, Blade, Character, Hit)
		: VesnaSword::Touches(*GetWorld(), Blade, Character, Hit)))
	{
		LastBlade = Blade;
		LastBladeAttack = Attack;
		LastBladeTime = Now;
		return;
	}

	// Entre el fotograma anterior (libre) y este (chocando), el último instante sin atravesar
	float Free = bKnown ? LastBladeTime : Now;
	float Blocked = Now;
	TArray<FVector> Clear = bKnown ? LastBlade : Blade;
	for (int32 Step = 0; Step < 7 && Blocked - Free > 0.0005f; ++Step)
	{
		const float Middle = (Free + Blocked) * 0.5f;
		TArray<FVector> There;
		PoseBlade(Middle, There);
		FHitResult Found;
		if (VesnaSword::Sweep(*GetWorld(), Clear, There, Character, Found))
		{
			Blocked = Middle;
			Hit = Found;
		}
		else
		{
			Free = Middle;
			Clear = There;
		}
	}
	TArray<FVector> There;
	PoseBlade(Free, There);

	if (Hit.GetActor() && Blocked >= Window.X && Blocked <= Window.Y)
	{
		const float Damage = Attack == EVesnaAttack::Slash ? SlashDamage
			: Attack == EVesnaAttack::Backhand ? BackhandDamage : ThrustDamage;
		// Empuja alejándose de ella
		const FVector Direction = (Hit.ImpactPoint - Character->GetActorLocation()).GetSafeNormal2D();
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage, Direction, Hit, Character->GetController(), Character, nullptr);
	}
	UCSNoiseSubsystem::Make(Character, Hit.ImpactPoint, HitNoise);
	Combat.Impact(Free);
	LastBlade.Reset();
}

void UVesnaStanceComponent::PlaceBolt()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaAnimInstance* Anim = Character ? Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
	if (!Anim || !CrossbowProp || !BoltProp)
	{
		return;
	}

	const FVesnaTargets& Targets = Anim->GetTargets();
	const FVector Nock = VesnaGait::StringNock(Targets.StringDraw);
	for (int32 Side = 0; Side < StringProps.Num(); ++Side)
	{
		const FVector Tip(VesnaGait::BowTipX, Side ? VesnaGait::BowTipY : -VesnaGait::BowTipY, VesnaGait::BowTipZ);
		const FVector Along = Nock - Tip;
		StringProps[Side]->SetRelativeTransform(FTransform(FQuat::FindBetweenVectors(FVector::ZAxisVector, Along),
			Tip, FVector(1.f, 1.f, Along.Size() / 100.f)));
		StringProps[Side]->SetVisibility(Look == EVesnaLook::Merchant);
	}

	const FTransform Bow = CrossbowProp->GetComponentTransform();
	FQuat Rotation = Bow.GetRotation();
	FVector At = Bow.TransformPosition(VesnaGait::BoltOnBow);
	if (Targets.Bolt == EVesnaBolt::InHand)
	{
		// Sale de la correa con la punta abajo y va girando hasta quedar como en la ballesta
		const USkeletalMeshComponent* Body = Character->GetMesh();
		const FTransform Hand = Body->GetSocketTransform(TEXT("hand_l"));
		const FQuat Grip = Hand.GetRotation() * UVesnaAnimInstance::HandFrame(Body->GetSkeletalMeshAsset(), false);
		const FVector Pinch = Hand.GetLocation() - Grip.RotateVector(GripOffset);
		const FQuat Down = FQuat::FindBetweenVectors(-FVector::XAxisVector, -FVector::UpVector);
		Rotation = FQuat::Slerp(Down, Bow.GetRotation(), Targets.LeftToBow);
		At = Pinch - Rotation.RotateVector(VesnaGait::BoltPinch);
	}
	BoltProp->SetWorldLocationAndRotation(At, Rotation);
	BoltProp->SetVisibility(Look == EVesnaLook::Merchant && Targets.Bolt != EVesnaBolt::None);
}

void UVesnaStanceComponent::PressCrouch()
{
	if (Combat.IsBusy() || bLocked || IsHurt())
	{
		return;
	}
	bCrouchHeld = true;
	CrouchHeldFor = 0.f;
	bCrouchUsed = Posture == EVesnaPosture::Standing;
	if (bCrouchUsed)
	{
		SetPosture(EVesnaPosture::Crouched);
	}
}

void UVesnaStanceComponent::ReleaseCrouch()
{
	if (bCrouchHeld && !bCrouchUsed)
	{
		SetPosture(Posture == EVesnaPosture::Kneeling ? EVesnaPosture::Crouched : EVesnaPosture::Standing);
	}
	bCrouchHeld = false;
}

void UVesnaStanceComponent::SetPosture(EVesnaPosture NewPosture)
{
	if (Posture == NewPosture || Combat.IsBusy())
	{
		return;
	}
	Posture = NewPosture;
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (Posture == EVesnaPosture::Standing)
		{
			Character->UnCrouch();
		}
		else
		{
			Character->Crouch();
		}
	}
	ApplySpeed();
}

void UVesnaStanceComponent::UpdatePosture(float DeltaTime)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	if (bCrouchHeld)
	{
		CrouchHeldFor += DeltaTime;
		if (CrouchHeldFor >= 0.4f && Posture == EVesnaPosture::Crouched && Character->GetVelocity().Size2D() < 5.f)
		{
			bCrouchUsed = true;
			SetPosture(EVesnaPosture::Kneeling);
		}
	}
	// Al querer andar levanta la rodilla del suelo
	if (Posture == EVesnaPosture::Kneeling && !Character->GetLastMovementInputVector().IsNearlyZero())
	{
		SetPosture(EVesnaPosture::Crouched);
	}

	const float HalfHeight = Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	CameraLift += LastHalfHeight - HalfHeight;
	LastHalfHeight = HalfHeight;
	CameraLift = FMath::FInterpTo(CameraLift, 0.f, DeltaTime, 7.f);
	if (USpringArmComponent* Boom = Character->FindComponentByClass<USpringArmComponent>())
	{
		Boom->TargetOffset.Z = CameraLift;
	}
}

void UVesnaStanceComponent::PressAttack()
{
	if (UVesnaDragComponent* Drag = GetOwner() ? GetOwner()->FindComponentByClass<UVesnaDragComponent>() : nullptr; Drag && Drag->IsSeized())
	{
		Drag->Strike();
		return;
	}
	if (Stance == EVesnaStance::Combat && !bLocked && !IsHurt())
	{
		Combat.PressAttack();
	}
}

void UVesnaStanceComponent::UpdateCombat(float DeltaTime)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaAnimInstance* Anim = Character ? Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
	if (!Anim)
	{
		return;
	}

	const bool bReady = Combat.IsBusy()
		|| (Stance == EVesnaStance::Combat && Anim->GetWeapon() == Weapon && Anim->GetDraw() >= 0.999f && Anim->IsSettled());
	if (const AController* Controller = Character->GetController())
	{
		Combat.SetAimPitch(FMath::Clamp(FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch), -30.f, 35.f));
	}
	if (Combat.Update(DeltaTime, bReady, Anim->GetWeapon()))
	{
		ShootBolt();
	}

	const bool bAiming = Combat.IsAiming();
	if (bAiming != bFacingCamera)
	{
		bFacingCamera = bAiming;
		ApplyFacing();
	}
}

void UVesnaStanceComponent::ApplyFacing()
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		Movement->bOrientRotationToMovement = !bFacingCamera && !IsHurt();
		Movement->bUseControllerDesiredRotation = bFacingCamera && !IsHurt();
	}
}

void UVesnaStanceComponent::WatchHealth(UCSHealthComponent* Health)
{
	if (Health && Watched.Get() != Health)
	{
		Watched = Health;
		Health->OnDamaged.AddUObject(this, &UVesnaStanceComponent::HandleDamaged);
	}
}

void UVesnaStanceComponent::Seized(bool bCrutchOnly)
{
	SetLocked(true);
	SetWantsToAim(false);
	bWantsToRun = false;
	Hurt.Time = -1.f;
	Combat.Stun(1000.f);
	SetPosture(EVesnaPosture::Standing);
	if (bCrutchOnly)
	{
		// Si estaba a medio sacar un arma, se queda con la muleta
		SetStance(EVesnaStance::Movement);
	}
	ApplyFacing();
}

void UVesnaStanceComponent::Freed()
{
	Combat.Stun(0.f);
	SetLocked(false);
	ApplyFacing();
	ApplySpeed();
}

void UVesnaStanceComponent::SpendBolt(USceneComponent& On, const FVector& At)
{
	AActor* Shooter = GetOwner();
	if (Shooter && CrossbowProp)
	{
		const FVector From = CrossbowProp->GetComponentTransform().TransformPosition(VesnaGait::BoltOnBow);
		if (AVesnaBolt* Bolt = AVesnaBolt::Shoot(*Shooter, BoltMesh.LoadSynchronous(), From, FVector::ZeroVector, 0.f))
		{
			// A quemarropa no hay vuelo que ver: ya está clavado
			Bolt->ImpactNoise = HitNoise;
			Bolt->Plant(On, At, (At - From).GetSafeNormal());
		}
		UCSNoiseSubsystem::Make(Shooter, From, ShotNoise);
		if (BoltProp)
		{
			BoltProp->SetVisibility(false);
		}
	}
	Combat.Spend();
}

void UVesnaStanceComponent::Collapse()
{
	SetLocked(true);
	SetWantsToAim(false);
	bWantsToRun = false;
	// Hasta que reaparezca
	Combat.Stun(1000.f);
}

UStaticMeshComponent* UVesnaStanceComponent::LetGoOfWeapon()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaAnimInstance* Anim = Character ? Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
	if (!Anim || Look != EVesnaLook::Merchant || !VesnaGait::DrawPhases(Anim->GetDraw()).bInHand)
	{
		return nullptr;
	}
	bWeaponLoose = true;
	LooseWeapon = Anim->GetWeapon();
	return LooseWeapon == EVesnaWeapon::Sword ? SwordProp : CrossbowProp;
}

bool UVesnaStanceComponent::LetGoOfCrutch(FVector& Top, FVector& Tip, FVector& Facing)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaAnimInstance* Anim = Character ? Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
	bCrutchLoose = true;
	Top = CrutchTop;
	Tip = CrutchTipAt;
	Facing = CrutchFacing;
	// De rodillas ya la tenía tumbada: ahí se queda
	return Anim && Anim->GetTargets().CrutchLay <= 0.f && CrutchProp && CrutchProp->IsVisible() && !Top.Equals(Tip, 1.f);
}

void UVesnaStanceComponent::Revive()
{
	bCrutchLoose = false;
	if (UVesnaBootComponent* Boot = GetOwner()->FindComponentByClass<UVesnaBootComponent>())
	{
		Boot->Reset();
	}
	if (UVesnaBurnComponent* Burn = GetOwner()->FindComponentByClass<UVesnaBurnComponent>())
	{
		Burn->Reset();
	}
	if (bWeaponLoose)
	{
		// Vuelve a su sitio: PlaceWeapons la engancha donde toque
		if (UStaticMeshComponent* Prop = LooseWeapon == EVesnaWeapon::Sword ? SwordProp : CrossbowProp)
		{
			Prop->AttachToComponent(CastChecked<ACharacter>(GetOwner())->GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, HandSocket);
		}
		bWeaponLoose = false;
	}
	Hurt.Time = -1.f;
	Combat = FVesnaCombat();
	LastBlade.Reset();
	bLocked = bCrouchHeld = bWantsToRun = bFacingCamera = false;
	SetPosture(EVesnaPosture::Standing);
	SetStance(EVesnaStance::Movement);
	ApplyFacing();
	ApplySpeed();
}

void UVesnaStanceComponent::Flinch(const FVector& Direction)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UVesnaDragComponent* Drag = Character ? Character->FindComponentByClass<UVesnaDragComponent>() : nullptr;
	const UVesnaBootComponent* Boot = Character ? Character->FindComponentByClass<UVesnaBootComponent>() : nullptr;
	const UVesnaBurnComponent* Burn = Character ? Character->FindComponentByClass<UVesnaBurnComponent>() : nullptr;
	// Sentada con la bota a medias o de rodillas con el hato no se encoge: la vida sí la pierde
	if (!Character || (Drag && Drag->IsSeized()) || (Boot && Boot->IsChanging()) || (Burn && Burn->IsBurning()))
	{
		return;
	}
	const FVector Push = Direction.GetSafeNormal2D(UE_SMALL_NUMBER, -Character->GetActorForwardVector());
	const FVector Local = Character->GetMesh()->GetComponentTransform().InverseTransformVectorNoScale(Push).GetSafeNormal2D();
	Hurt.Push = FVector2D(Local.X, Local.Y);
	Hurt.Time = 0.f;

	const FVesnaAttackState& State = Combat.GetState();
	if (State.Attack == EVesnaAttack::Reload && State.Cut < 0.f && BoltProp && Look == EVesnaLook::Merchant
		&& State.Time >= VesnaGait::ReloadBoltTaken && State.Time < VesnaGait::ReloadBoltSet)
	{
		AVesnaBolt::Drop(*Character, BoltMesh.LoadSynchronous(), BoltProp->GetComponentTransform(), Push * 90.f);
		BoltProp->SetVisibility(false);
	}
	Combat.Stun(VesnaGait::HurtTime);
	bCrouchHeld = false;
	// Se para en seco: así el pie y la contera se quedan donde están
	if (Character->GetCharacterMovement()->IsMovingOnGround())
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
	}
	ApplyFacing();
	ApplySpeed();
}

void UVesnaStanceComponent::UpdateHurt(float DeltaTime)
{
	if (IsHurt())
	{
		Hurt.Time += DeltaTime;
		if (Hurt.Time >= VesnaGait::HurtTime)
		{
			Hurt.Time = -1.f;
			ApplyFacing();
		}
	}
}

void UVesnaStanceComponent::ShootBolt()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !CrossbowProp)
	{
		return;
	}

	const FTransform Bow = CrossbowProp->GetComponentTransform();
	const FVector From = Bow.TransformPosition(VesnaGait::BoltOnBow);
	FVector Direction = Bow.GetRotation().RotateVector(-FVector::XAxisVector);
	if (const APlayerController* Player = Cast<APlayerController>(Character->GetController()))
	{
		// Va hacia lo que está en el centro de la pantalla, si la ballesta apunta más o menos hacia allí
		FVector Eye;
		FRotator View;
		Player->GetPlayerViewPoint(Eye, View);
		FVector Goal = Eye + View.Vector() * 5000.f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(VesnaAim), false, Character);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Goal, ECC_Visibility, Params))
		{
			Goal = Hit.ImpactPoint;
		}
		const FVector Wanted = (Goal - From).GetSafeNormal();
		if (FVector::DotProduct(Wanted, Direction) > FMath::Cos(FMath::DegreesToRadians(20.f)))
		{
			Direction = Wanted;
		}
	}
	if (AVesnaBolt* Bolt = AVesnaBolt::Shoot(*Character, BoltMesh.LoadSynchronous(), From, Direction * BoltSpeed, BoltDamage))
	{
		Bolt->ImpactNoise = HitNoise;
	}
	UCSNoiseSubsystem::Make(Character, From, ShotNoise);
	// El de la ballesta ya es el que vuela: que no se vean dos este fotograma
	if (BoltProp)
	{
		BoltProp->SetVisibility(false);
	}
}

void UVesnaStanceComponent::PlantCrutch()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!CrutchProp || !CrutchTopProp || !Character || !CrutchProp->IsVisible() || bCrutchLoose)
	{
		return;
	}

	const UVesnaAnimInstance* Anim = Cast<UVesnaAnimInstance>(Character->GetMesh()->GetAnimInstance());
	if (!Anim)
	{
		return;
	}

	// Es telescópica: la parte baja va con la contera y la alta, con el travesaño, sigue a la mano o a la axila
	const USkeletalMeshComponent* Body = Character->GetMesh();
	const FVesnaTargets& Targets = Anim->GetTargets();
	const FQuat Grip = UVesnaAnimInstance::HandFrame(Body->GetSkeletalMeshAsset(), true);
	const FVector Hand = Body->GetSocketTransform(HandSocket).TransformPosition(Grip.RotateVector(GripOffset));
	const FVector Armpit = Body->GetComponentTransform().TransformPosition(
		Body->GetSocketTransform(TEXT("upperarm_l"), RTS_Component).GetLocation() + VesnaGait::ArmpitOffset);
	const FVector Handover = Body->GetComponentTransform().TransformPosition(Targets.Handover);
	FVector Top = Targets.Transfer > 0.f ? FMath::Lerp(Handover, Armpit, Targets.Transfer) : Hand;
	// Armada y apoyando la rodilla, la izquierda la saca de la axila
	if (Targets.Transfer >= 1.f && Targets.CrutchLower > 0.f)
	{
		Top = FMath::Lerp(Top, Body->GetComponentTransform().TransformPosition(Targets.HeldTop), Targets.CrutchLower);
	}
	FVector Tip = Body->GetComponentTransform().TransformPosition(Targets.CrutchTip);
	// De rodillas la deja tumbada en el suelo
	const float Lay = Targets.CrutchLay;
	if (Lay > 0.f)
	{
		Top = FMath::Lerp(Top, Body->GetComponentTransform().TransformPosition(Targets.LaidTop), Lay);
		Tip = FMath::Lerp(Tip, Body->GetComponentTransform().TransformPosition(Targets.LaidTip), Lay);
	}
	const FVector Axis = (Top - Tip).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FVector Facing = FMath::Lerp(Character->GetActorForwardVector(), Character->GetActorRightVector(), FMath::Max(Lay, Targets.CrutchTurn));
	SetCrutch(Top, Tip, Facing);
}

void UVesnaStanceComponent::SetCrutch(const FVector& Top, const FVector& Tip, const FVector& Facing)
{
	if (!CrutchProp || !CrutchTopProp)
	{
		return;
	}
	CrutchTop = Top;
	CrutchTipAt = Tip;
	CrutchFacing = Facing;
	// En las dos piezas (Tools/muleta_telescopica.py) el mango queda a 90 cm del origen y la contera a -4.3
	constexpr float HandleZ = 90.f;
	constexpr float TipZ = -4.3f;
	// Plegada mide lo justo para la mano; las piezas nunca cambian de tamaño
	constexpr float Scale = VesnaGait::CrutchLength / (HandleZ - TipZ);
	const FVector Axis = (Top - Tip).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FQuat Rotation = FRotationMatrix::MakeFromZY(Axis, Facing).ToQuat();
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
	// Para cambiar de manos la muleta tiene que recogerla del suelo
	if (Posture == EVesnaPosture::Kneeling)
	{
		SetPosture(EVesnaPosture::Crouched);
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
	if (bLocked)
	{
		return;
	}
	SetStance(Stance == EVesnaStance::Movement ? EVesnaStance::Combat : EVesnaStance::Movement);
}

void UVesnaStanceComponent::DrawWeapon(EVesnaWeapon NewWeapon)
{
	if (Look == EVesnaLook::Gardens || bLocked)
	{
		return;
	}
	Weapon = NewWeapon;
	SetStance(EVesnaStance::Combat);
}

void UVesnaStanceComponent::SetWantsToRun(bool bNewWantsToRun)
{
	bWantsToRun = bNewWantsToRun;
	// Echar a correr la levanta
	if (bWantsToRun && CanRun() && !bLocked && Posture != EVesnaPosture::Standing)
	{
		SetPosture(EVesnaPosture::Standing);
	}
	ApplySpeed();
}

float UVesnaStanceComponent::GetTargetSpeed() const
{
	if (Combat.IsBusy() || IsHurt() || Posture == EVesnaPosture::Kneeling)
	{
		return 0.f;
	}
	if (Posture == EVesnaPosture::Crouched)
	{
		return CrouchSpeed;
	}
	if (Combat.IsAiming())
	{
		return AimWalkSpeed;
	}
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
		CrouchAction = NewObject<UInputAction>(this, TEXT("IA_VesnaCrouch"));
		AttackAction = NewObject<UInputAction>(this, TEXT("IA_VesnaAttack"));
		AimAction = NewObject<UInputAction>(this, TEXT("IA_VesnaAim"));
		BootAction = NewObject<UInputAction>(this, TEXT("IA_VesnaBoot"));
		BurnAction = NewObject<UInputAction>(this, TEXT("IA_VesnaBurn"));
		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Vesna"));

		MappingContext->MapKey(BurnAction, EKeys::E);
		MappingContext->MapKey(BurnAction, EKeys::Gamepad_FaceButton_Left);
		MappingContext->MapKey(BootAction, EKeys::B);
		MappingContext->MapKey(BootAction, EKeys::Gamepad_DPad_Down);
		MappingContext->MapKey(CrouchAction, EKeys::C);
		MappingContext->MapKey(CrouchAction, EKeys::Gamepad_FaceButton_Right);
		MappingContext->MapKey(AttackAction, EKeys::LeftMouseButton);
		MappingContext->MapKey(AttackAction, EKeys::Gamepad_RightTrigger);
		MappingContext->MapKey(AimAction, EKeys::RightMouseButton);
		MappingContext->MapKey(AimAction, EKeys::Gamepad_LeftTrigger);

		MappingContext->MapKey(RunAction, EKeys::LeftShift);
		MappingContext->MapKey(RunAction, EKeys::Gamepad_LeftThumbstick);
		MappingContext->MapKey(ToggleStanceAction, EKeys::Q);
		MappingContext->MapKey(ToggleStanceAction, EKeys::Gamepad_FaceButton_Top);
		MappingContext->MapKey(SwordAction, EKeys::One);
		MappingContext->MapKey(SwordAction, EKeys::Gamepad_DPad_Left);
		MappingContext->MapKey(CrossbowAction, EKeys::Two);
		MappingContext->MapKey(CrossbowAction, EKeys::Gamepad_DPad_Right);
	}

	Input->BindAction(BootAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::PressBoot);
	Input->BindAction(BurnAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::PressBurn);
	Input->BindAction(CrouchAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::PressCrouch);
	Input->BindAction(CrouchAction, ETriggerEvent::Completed, this, &UVesnaStanceComponent::ReleaseCrouch);
	Input->BindAction(CrouchAction, ETriggerEvent::Canceled, this, &UVesnaStanceComponent::ReleaseCrouch);
	Input->BindAction(AttackAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::PressAttack);
	Input->BindAction(AttackAction, ETriggerEvent::Completed, this, &UVesnaStanceComponent::ReleaseAttack);
	Input->BindAction(AttackAction, ETriggerEvent::Canceled, this, &UVesnaStanceComponent::ReleaseAttack);
	Input->BindAction(AimAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::StartAiming);
	Input->BindAction(AimAction, ETriggerEvent::Completed, this, &UVesnaStanceComponent::StopAiming);
	Input->BindAction(AimAction, ETriggerEvent::Canceled, this, &UVesnaStanceComponent::StopAiming);
	Input->BindAction(RunAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::StartRunning);
	Input->BindAction(RunAction, ETriggerEvent::Completed, this, &UVesnaStanceComponent::StopRunning);
	Input->BindAction(RunAction, ETriggerEvent::Canceled, this, &UVesnaStanceComponent::StopRunning);
	Input->BindAction(ToggleStanceAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::ToggleStance);
	Input->BindAction(SwordAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::DrawSword);
	Input->BindAction(CrossbowAction, ETriggerEvent::Started, this, &UVesnaStanceComponent::DrawCrossbow);
}

void UVesnaStanceComponent::PressBoot()
{
	if (UVesnaBootComponent* Boot = GetOwner()->FindComponentByClass<UVesnaBootComponent>())
	{
		Boot->Press();
	}
}

void UVesnaStanceComponent::PressBurn()
{
	if (UVesnaBurnComponent* Burn = GetOwner()->FindComponentByClass<UVesnaBurnComponent>())
	{
		Burn->Press();
	}
}

void UVesnaStanceComponent::ApplySpeed()
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = GetTargetSpeed();
		Character->GetCharacterMovement()->MaxWalkSpeedCrouched = GetTargetSpeed();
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

	for (USkeletalMeshComponent* Component : BootComponents)
	{
		Component->SetVisibility(!bBarefoot);
	}
	for (USkeletalMeshComponent* Component : BareFootComponents)
	{
		Component->SetVisibility(bBarefoot);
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
