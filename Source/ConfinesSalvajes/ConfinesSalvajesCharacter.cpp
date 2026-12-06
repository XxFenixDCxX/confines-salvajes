// Copyright Epic Games, Inc. All Rights Reserved.

#include "ConfinesSalvajesCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "ConfinesSalvajes.h"
#include "Combat/CSHealthBarComponent.h"
#include "Combat/CSHealthComponent.h"
#include "Vesna/VesnaBootComponent.h"
#include "Vesna/VesnaBurnComponent.h"
#include "Vesna/VesnaClimbComponent.h"
#include "Vesna/VesnaFallComponent.h"
#include "Vesna/VesnaStanceComponent.h"
#include "Vesna/VesnaDragComponent.h"

AConfinesSalvajesCharacter::AConfinesSalvajesCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Vesna: la velocidad real la decide el modo actual
	StanceComponent = CreateDefaultSubobject<UVesnaStanceComponent>(TEXT("StanceComponent"));
	ClimbComponent = CreateDefaultSubobject<UVesnaClimbComponent>(TEXT("ClimbComponent"));
	HealthComponent = CreateDefaultSubobject<UCSHealthComponent>(TEXT("HealthComponent"));
	HealthComponent->GraceTime = 0.8f;
	FallComponent = CreateDefaultSubobject<UVesnaFallComponent>(TEXT("FallComponent"));
	DragComponent = CreateDefaultSubobject<UVesnaDragComponent>(TEXT("DragComponent"));
	BootComponent = CreateDefaultSubobject<UVesnaBootComponent>(TEXT("BootComponent"));
	BurnComponent = CreateDefaultSubobject<UVesnaBurnComponent>(TEXT("BurnComponent"));
	HealthBarComponent = CreateDefaultSubobject<UCSHealthBarComponent>(TEXT("HealthBarComponent"));

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void AConfinesSalvajesCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AConfinesSalvajesCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AConfinesSalvajesCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AConfinesSalvajesCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AConfinesSalvajesCharacter::Look);

		// Correr y cambiar de modo
		StanceComponent->BindInput(EnhancedInputComponent);
		if (const APlayerController* PlayerController = Cast<APlayerController>(GetController()))
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
			{
				Subsystem->AddMappingContext(StanceComponent->GetMappingContext(), 1);
			}
		}
	}
	else
	{
		UE_LOG(LogConfinesSalvajes, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AConfinesSalvajesCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AConfinesSalvajesCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AConfinesSalvajesCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	StanceComponent->WatchHealth(HealthComponent);
	// Después: la caída parte del golpe ya encajado
	FallComponent->WatchHealth(HealthComponent);
}

bool AConfinesSalvajesCharacter::CanJumpInternal_Implementation() const
{
	return !DragComponent->IsSeized() && !FallComponent->IsDown() && !StanceComponent->IsHurt() && !ClimbComponent->IsBusy() && !StanceComponent->GetCombat().IsBusy() && StanceComponent->GetPosture() == EVesnaPosture::Standing
		&& Super::CanJumpInternal_Implementation();
}

void AConfinesSalvajesCharacter::DoMove(float Right, float Forward)
{
	// Mientras golpea o recarga no se mueve; apuntando solo avanza, hacia donde apunta
	if (StanceComponent->GetCombat().IsBusy() || StanceComponent->IsHurt() || ClimbComponent->IsBusy() || FallComponent->IsDown() || DragComponent->IsSeized())
	{
		return;
	}
	if (StanceComponent->GetCombat().IsAiming())
	{
		Right = 0.f;
		Forward = FMath::Max(Forward, 0.f);
	}

	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AConfinesSalvajesCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AConfinesSalvajesCharacter::DoJumpStart()
{
	// Ante un borde trepable, trepa; si no, salta
	if (!DragComponent->IsSeized() && !FallComponent->IsDown() && !ClimbComponent->IsBusy() && !ClimbComponent->TryClimb())
	{
		Jump();
	}
}

void AConfinesSalvajesCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}
