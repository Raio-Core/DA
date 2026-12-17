// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPlayerCharacter.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Net/UnrealNetwork.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogDANet, Log, All);

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<bool> CVarDALogMovement(
	TEXT("da.Debug.LogMovement"), false,
	TEXT("Log each player character's location and net role once a second."));

static TAutoConsoleVariable<float> CVarDAAutoWalk(
	TEXT("da.Debug.AutoWalk"), 0.f,
	TEXT("If > 0, locally controlled player characters walk forward for this many seconds once, 2s after possession (headless net tests)."));
#endif


ADAPlayerCharacter::ADAPlayerCharacter()
{

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
	// Starts in first person: body follows controller yaw, camera handles pitch.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	GetCharacterMovement()->JumpZVelocity = 700.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;
	ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	ThirdPersonCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	ThirdPersonCamera->bUsePawnControlRotation = false;
	ThirdPersonCamera->Deactivate();
	ThirdPersonCamera->bAutoActivate = false;
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCamera->SetupAttachment(GetMesh(), "head");
	FirstPersonCamera->SetRelativeRotation(FRotator(0, -90, 90));
	FirstPersonCamera->SetRelativeLocation (FVector(15, 20, 2.5));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->Activate();

	
}


void ADAPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	
}

void ADAPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

#if !UE_BUILD_SHIPPING
	if (!bDebugAutoWalkDone && IsLocallyControlled() && CVarDAAutoWalk.GetValueOnGameThread() > 0.f)
	{
		DebugAutoWalkDelay += DeltaTime;
		if (DebugAutoWalkDelay >= 2.f)
		{
			bDebugAutoWalkDone = true;
			DebugWalkTimeRemaining = CVarDAAutoWalk.GetValueOnGameThread();
			UE_LOG(LogDANet, Log, TEXT("%s auto-walk for %.1fs"), *GetName(), DebugWalkTimeRemaining);
		}
	}

	if (DebugWalkTimeRemaining > 0.f && IsLocallyControlled())
	{
		DebugWalkTimeRemaining -= DeltaTime;
		AddMovementInput(GetActorForwardVector(), 1.f);
	}

	DebugLogAccumulator += DeltaTime;
	if (CVarDALogMovement.GetValueOnGameThread() && DebugLogAccumulator >= 1.f)
	{
		DebugLogAccumulator = 0.f;
		UE_LOG(LogDANet, Log, TEXT("%s NetMode=%d Role=%s Loc=%s Vel=%.0f"),
			*GetName(), static_cast<int32>(GetNetMode()), *UEnum::GetValueAsString(GetLocalRole()),
			*GetActorLocation().ToCompactString(), GetVelocity().Size());
	}
#endif
}

void ADAPlayerCharacter::DADebugWalk(float Seconds)
{
#if !UE_BUILD_SHIPPING
	DebugWalkTimeRemaining = Seconds;
#endif
}


void ADAPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	
	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			if (DefaultMappingContext)
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
		}
	}
	
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::PlayerJump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::StopJumping);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ADAPlayerCharacter::Move);
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADAPlayerCharacter::Look);
		EnhancedInputComponent->BindAction(ToggleCameraPerspective, ETriggerEvent::Completed, this, &ADAPlayerCharacter::TogglePerspective);
		
		/* Reminder for future implementation
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::SprintOn);
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::SprintOff);
		EnhancedInputComponent->BindAction(SneakAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::SneakOn);
		EnhancedInputComponent->BindAction(SneakAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::SneakOff);
		EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::OnInteract);
		EnhancedInputComponent->BindAction(InventoryAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::TogglePlayerInventory_Implementation);
		EnhancedInputComponent->BindAction(LeanAction, ETriggerEvent::Triggered, this, &ADAPlayerCharacter::Lean);
		EnhancedInputComponent->BindAction(LeanAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::Lean);
		*/
	}
}

void ADAPlayerCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();
	if (Controller != nullptr)
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		AddMovementInput(ForwardDirection, MovementVector.Y);
		AddMovementInput(RightDirection, MovementVector.X);
	}
}

void ADAPlayerCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();
	if (Controller != nullptr)
	{
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

void ADAPlayerCharacter::PlayerJump()
{
	if (CanCharacterJump())
	{
		Jump();
		HasJumped();
	}
}

void ADAPlayerCharacter::TogglePerspective()
{
	bInFirstPerson = !bInFirstPerson;
	ApplyPerspective();
	if (!HasAuthority())
	{
		ServerSetFirstPerson(bInFirstPerson);
	}
}

void ADAPlayerCharacter::ServerSetFirstPerson_Implementation(bool bNewInFirstPerson)
{
	bInFirstPerson = bNewInFirstPerson;
	ApplyPerspective();
}

void ADAPlayerCharacter::OnRep_InFirstPerson()
{
	ApplyPerspective();
}

void ADAPlayerCharacter::ApplyPerspective()
{
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	bUseControllerRotationYaw = bInFirstPerson;
	GetCharacterMovement()->bOrientRotationToMovement = !bInFirstPerson;

	if (IsLocallyControlled())
	{
		FirstPersonCamera->SetActive(bInFirstPerson);
		ThirdPersonCamera->SetActive(!bInFirstPerson);
	}
}

void ADAPlayerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// The owner already knows (it predicted the change), so only simulated proxies need it.
	DOREPLIFETIME_CONDITION(ADAPlayerCharacter, bInFirstPerson, COND_SkipOwner);
}
