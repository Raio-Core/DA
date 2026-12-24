// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPlayerCharacter.h"
#include "NavigationInvokerComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Camera/CameraComponent.h"
#include "Character/DACharacterBodyComponent.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DALockOnComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Net/UnrealNetwork.h"
#include "DAAbilitySystemComponent.h"
#include "DACharacterMovementComponent.h"
#include "DASwimPose.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "EngineUtils.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogDANet, Log, All);

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<bool> CVarDALogMovement(
	TEXT("da.Debug.LogMovement"), false,
	TEXT("Log each player character's location and net role once a second."));

static TAutoConsoleVariable<float> CVarDAAutoWalk(
	TEXT("da.Debug.AutoWalk"), 0.f,
	TEXT("If > 0, locally controlled player characters walk forward for this many seconds once, 2s after possession (headless net tests)."));

static TAutoConsoleVariable<int32> CVarDAAutoEngage(
	TEXT("da.Debug.AutoEngage"), 0,
	TEXT("If > 0, the local player is moved (by the server) in front of the nearest other player 4s after spawn, then attacks this many times, once a second."));
#endif


ADAPlayerCharacter::ADAPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UDACharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;

	LockOnComponent = CreateDefaultSubobject<UDALockOnComponent>(TEXT("LockOnComponent"));
	BodyComponent = CreateDefaultSubobject<UDACharacterBodyComponent>(TEXT("BodyComponent"));

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
	// The nav mesh is built around players only; wider than the radius villagers get bodies in.
	CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"))->SetGenerationRadii(7000.f, 9000.f);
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

void ADAPlayerCharacter::InitAbilitySystem()
{
	Super::InitAbilitySystem();
	// Runs on every machine as soon as the pawn knows its player state, which is what the look needs too.
	if (BodyComponent)
	{
		BodyComponent->WatchPlayer(GetPlayerState());
	}
}

void ADAPlayerCharacter::UpdateSwimPose(float DeltaTime)
{
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	USkeletalMeshComponent* Body = GetMesh();
	const ACharacter* Defaults = GetClass()->GetDefaultObject<ACharacter>();
	if (GetNetMode() == NM_DedicatedServer || !Movement || !Body || !Defaults->GetMesh() || Body->IsSimulatingPhysics())
	{
		return;
	}
	const float Target = FDASwimPose::TargetLean(Movement->IsSwimming(), GetVelocity().Size2D(), Movement->MaxSwimSpeed);
	if (FMath::IsNearlyEqual(SwimLean, Target, 0.001f))
	{
		return;
	}
	SwimLean = FMath::FInterpConstantTo(SwimLean, Target, DeltaTime, 1.8f);
	const FTransform Place = FDASwimPose::MeshTransform(Defaults->GetMesh()->GetRelativeLocation(), Defaults->GetMesh()->GetRelativeRotation().Quaternion(), SwimLean);
	Body->SetRelativeLocationAndRotation(Place.GetLocation(), Place.GetRotation());
	// Other players' bodies are smoothed around this offset, which would otherwise stand them up again.
	CacheInitialMeshOffset(Place.GetLocation(), Place.Rotator());
}

void ADAPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateSwimPose(DeltaTime);

	// The guard covers an arc in front of the body, so a guarding body turns with the camera in third person too.
	// Server and owning client both have the tag (the ability runs on each); others get the rotation by replication.
	const UDAAbilitySystemComponent* GuardASC = GetDAAbilitySystemComponent();
	const bool bGuarding = GuardASC && GuardASC->HasMatchingGameplayTag(DAGameplayTags::State_Blocking);
	if (bGuarding != bFacingWithGuard)
	{
		bFacingWithGuard = bGuarding;
		ApplyFacing();
	}

	if (IsLocallyControlled() && LockOnComponent && Controller)
	{
		FVector EyeLoc = GetActorLocation();
		FRotator EyeRot = Controller->GetControlRotation();
		GetActorEyesViewPoint(EyeLoc, EyeRot);
		FRotator DesiredRot;
		if (LockOnComponent->GetLockOnAimRotation(EyeLoc, DesiredRot))
		{
			const FRotator Smoothed = FMath::RInterpTo(Controller->GetControlRotation(), DesiredRot, DeltaTime, LockOnComponent->TrackingInterpSpeed);
			Controller->SetControlRotation(FRotator(FMath::ClampAngle(Smoothed.Pitch, -65.f, 65.f), Smoothed.Yaw, 0.f));
		}
	}

	if (IsLocallyControlled())
	{
		const UDACharacterMovementComponent* LocalMovement = Cast<UDACharacterMovementComponent>(GetCharacterMovement());
		const float TargetFov = (LocalMovement && LocalMovement->IsSprintingNow()) ? SprintFieldOfView : BaseFieldOfView;
		if (FirstPersonCamera)
		{
			FirstPersonCamera->SetFieldOfView(FMath::FInterpTo(FirstPersonCamera->FieldOfView, TargetFov, DeltaTime, FovInterpSpeed));
		}
		if (ThirdPersonCamera)
		{
			ThirdPersonCamera->SetFieldOfView(FMath::FInterpTo(ThirdPersonCamera->FieldOfView, TargetFov, DeltaTime, FovInterpSpeed));
		}
	}

	if (HasAuthority())
	{
		const UDACharacterMovementComponent* Movement = Cast<UDACharacterMovementComponent>(GetCharacterMovement());
		if (Movement && Movement->IsSprintingNow())
		{
			if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
			{
				ASC->SpendStamina(SprintStaminaPerSecond * DeltaTime);
			}
		}
	}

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

	if (IsLocallyControlled() && CVarDAAutoEngage.GetValueOnGameThread() > DebugAttacksDone)
	{
		const float Previous = DebugEngageClock;
		DebugEngageClock += DeltaTime;
		if (Previous < 4.f && DebugEngageClock >= 4.f)
		{
			ServerDebugEngage();
		}
		// First swing at 5.5s, then one a second (swing lasts 0.8s).
		const float NextAttackAt = 5.5f + DebugAttacksDone;
		if (Previous < NextAttackAt && DebugEngageClock >= NextAttackAt)
		{
			++DebugAttacksDone;
			UE_LOG(LogDANet, Log, TEXT("%s debug attack %d"), *GetName(), DebugAttacksDone);
			DADebugAttack();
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
		const UDAAttributeSet* Attributes = GetAttributeSet();
		UE_LOG(LogDANet, Log, TEXT("%s NetMode=%d Role=%s Loc=%s Vel=%.0f Health=%.1f Stamina=%.1f Dead=%d"),
			*GetName(), static_cast<int32>(GetNetMode()), *UEnum::GetValueAsString(GetLocalRole()),
			*GetActorLocation().ToCompactString(), GetVelocity().Size(),
			Attributes ? Attributes->GetHealth() : -1.f, Attributes ? Attributes->GetStamina() : -1.f, IsDead() ? 1 : 0);
	}
#endif
}

void ADAPlayerCharacter::DADebugAttack()
{
#if !UE_BUILD_SHIPPING
	MeleePressed();
	MeleeReleased();
#endif
}

void ADAPlayerCharacter::DADebugDodge()
{
#if !UE_BUILD_SHIPPING
	DodgePressed();
	DodgeReleased();
#endif
}

void ADAPlayerCharacter::ServerDebugEngage_Implementation()
{
#if !UE_BUILD_SHIPPING
	APawn* Nearest = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<ADAPlayerCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == this || It->IsDead())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Nearest = *It;
		}
	}
	if (!Nearest)
	{
		return;
	}
	const FVector TargetLoc = Nearest->GetActorLocation();
	const FVector NewLoc = TargetLoc + Nearest->GetActorForwardVector() * 110.f;
	const FRotator Facing = (TargetLoc - NewLoc).Rotation();
	TeleportTo(NewLoc, FRotator(0.f, Facing.Yaw, 0.f));
	if (AController* C = GetController())
	{
		C->SetControlRotation(FRotator(0.f, Facing.Yaw, 0.f));
		C->ClientSetRotation(FRotator(0.f, Facing.Yaw, 0.f));
	}
	UE_LOG(LogDANet, Log, TEXT("%s engaged %s"), *GetName(), *Nearest->GetName());
#endif
}

void ADAPlayerCharacter::MeleePressed()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputPressed(DAGameplayTags::Input_Melee_Light);
	}
}

void ADAPlayerCharacter::MeleeReleased()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputReleased(DAGameplayTags::Input_Melee_Light);
	}
}

void ADAPlayerCharacter::HeavyMeleePressed()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputPressed(DAGameplayTags::Input_Melee_Heavy);
	}
}

void ADAPlayerCharacter::HeavyMeleeReleased()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputReleased(DAGameplayTags::Input_Melee_Heavy);
	}
}

void ADAPlayerCharacter::BlockPressed()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputPressed(DAGameplayTags::Input_Block);
	}
}

void ADAPlayerCharacter::BlockReleased()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputReleased(DAGameplayTags::Input_Block);
	}
}

void ADAPlayerCharacter::HealPressed()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputPressed(DAGameplayTags::Input_Heal);
	}
}

void ADAPlayerCharacter::HealReleased()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputReleased(DAGameplayTags::Input_Heal);
	}
}

void ADAPlayerCharacter::ToggleLockOn()
{
	if (LockOnComponent)
	{
		LockOnComponent->ToggleLockOn();
	}
}

void ADAPlayerCharacter::DodgePressed()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputPressed(DAGameplayTags::Input_Dodge);
	}
}

void ADAPlayerCharacter::DodgeReleased()
{
	if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
	{
		ASC->AbilityInputReleased(DAGameplayTags::Input_Dodge);
	}
}

void ADAPlayerCharacter::SprintOn()
{
	if (UDACharacterMovementComponent* Movement = Cast<UDACharacterMovementComponent>(GetCharacterMovement()))
	{
		Movement->SetWantsToSprint(true);
	}
}

void ADAPlayerCharacter::SprintOff()
{
	if (UDACharacterMovementComponent* Movement = Cast<UDACharacterMovementComponent>(GetCharacterMovement()))
	{
		Movement->SetWantsToSprint(false);
	}
}

bool ADAPlayerCharacter::CanJumpInternal_Implementation() const
{
	if (!Super::CanJumpInternal_Implementation())
	{
		return false;
	}
	// Each side checks the stamina it can see (the owning client sees the replicated value), so a jump you can't pay for never starts.
	const UDAAttributeSet* Attributes = GetAttributeSet();
	return !Attributes || Attributes->GetStamina() >= JumpStaminaCost;
}

void ADAPlayerCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	if (HasAuthority())
	{
		if (UDAAbilitySystemComponent* ASC = GetDAAbilitySystemComponent())
		{
			ASC->SpendStamina(JumpStaminaCost);
		}
	}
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

			if (!MeleeAction)
			{
				MeleeAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Variant_Combat/Input/Actions/IA_ComboAttack.IA_ComboAttack"));
			}
			if (!AbilityMappingContext)
			{
				// No input assets for dodge yet: a runtime digital action keeps it playable until one exists.
				if (!DodgeAction)
				{
					DodgeAction = NewObject<UInputAction>(this, TEXT("IA_Dodge_Runtime"));
				}
				AbilityMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_DAAbilities_Runtime"));
				if (MeleeAction)
				{
					AbilityMappingContext->MapKey(MeleeAction, EKeys::LeftMouseButton);
				}
				AbilityMappingContext->MapKey(DodgeAction, EKeys::LeftAlt);
				if (!SprintAction)
				{
					SprintAction = NewObject<UInputAction>(this, TEXT("IA_Sprint_Runtime"));
				}
				AbilityMappingContext->MapKey(SprintAction, EKeys::LeftShift);
				if (!HeavyMeleeAction)
				{
					HeavyMeleeAction = NewObject<UInputAction>(this, TEXT("IA_HeavyMelee_Runtime"));
				}
				AbilityMappingContext->MapKey(HeavyMeleeAction, EKeys::MiddleMouseButton);
				if (!BlockAction)
				{
					BlockAction = NewObject<UInputAction>(this, TEXT("IA_Block_Runtime"));
				}
				AbilityMappingContext->MapKey(BlockAction, EKeys::RightMouseButton);
				if (!HealAction)
				{
					HealAction = NewObject<UInputAction>(this, TEXT("IA_Heal_Runtime"));
				}
				AbilityMappingContext->MapKey(HealAction, EKeys::X);
				if (!LockOnAction)
				{
					LockOnAction = NewObject<UInputAction>(this, TEXT("IA_LockOn_Runtime"));
				}
				AbilityMappingContext->MapKey(LockOnAction, EKeys::Tab);
			}
			if (AbilityMappingContext)
			{
				Subsystem->AddMappingContext(AbilityMappingContext, 1);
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
		if (MeleeAction)
		{
			EnhancedInputComponent->BindAction(MeleeAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::MeleePressed);
			EnhancedInputComponent->BindAction(MeleeAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::MeleeReleased);
		}
		if (DodgeAction)
		{
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::DodgePressed);
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::DodgeReleased);
		}

		if (SprintAction)
		{
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::SprintOn);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::SprintOff);
		}
		if (HeavyMeleeAction)
		{
			EnhancedInputComponent->BindAction(HeavyMeleeAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::HeavyMeleePressed);
			EnhancedInputComponent->BindAction(HeavyMeleeAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::HeavyMeleeReleased);
		}
		if (BlockAction)
		{
			EnhancedInputComponent->BindAction(BlockAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::BlockPressed);
			EnhancedInputComponent->BindAction(BlockAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::BlockReleased);
		}
		if (HealAction)
		{
			EnhancedInputComponent->BindAction(HealAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::HealPressed);
			EnhancedInputComponent->BindAction(HealAction, ETriggerEvent::Completed, this, &ADAPlayerCharacter::HealReleased);
		}
		if (LockOnAction)
		{
			EnhancedInputComponent->BindAction(LockOnAction, ETriggerEvent::Started, this, &ADAPlayerCharacter::ToggleLockOn);
		}

		/* Reminder for future implementation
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
	if (UDACharacterMovementComponent* Move = Cast<UDACharacterMovementComponent>(GetCharacterMovement()))
	{
		if (Move->TryVaultOrMantle())
		{
			return;
		}
	}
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
	if (UDACharacterMovementComponent* Movement = Cast<UDACharacterMovementComponent>(GetCharacterMovement()))
	{
		Movement->StopDodgeTurn(); // The new camera may not want one.
	}
	ApplyFacing();

	if (IsLocallyControlled())
	{
		FirstPersonCamera->SetActive(bInFirstPerson);
		ThirdPersonCamera->SetActive(!bInFirstPerson);
	}
}

void ADAPlayerCharacter::ApplyFacing()
{
	const bool bFaceCamera = bInFirstPerson || bFacingWithGuard;
	bUseControllerRotationYaw = bFaceCamera;
	GetCharacterMovement()->bOrientRotationToMovement = !bFaceCamera;
	if (UDACharacterMovementComponent* Movement = bFacingWithGuard ? Cast<UDACharacterMovementComponent>(GetCharacterMovement()) : nullptr)
	{
		Movement->StopDodgeTurn(); // A guard raised right after the roll covers the front at once.
	}
}

void ADAPlayerCharacter::FaceRotation(FRotator NewControlRotation, float DeltaTime)
{
	const UDACharacterMovementComponent* Movement = Cast<UDACharacterMovementComponent>(GetCharacterMovement());
	if (!Movement || !Movement->IsDodgeTurning())
	{
		Super::FaceRotation(NewControlRotation, DeltaTime);
	}
}

void ADAPlayerCharacter::BeginDodgeTurn(const FVector& Direction, const FDACombatTuningSettings& Tuning)
{
	if (bInFirstPerson && !Tuning.bDodgeTurnsInFirstPerson)
	{
		return;
	}
	if (UDACharacterMovementComponent* Movement = Cast<UDACharacterMovementComponent>(GetCharacterMovement()))
	{
		Movement->BeginDodgeTurn(static_cast<float>(Direction.Rotation().Yaw), Tuning.DodgeTurnSeconds, Tuning.DodgeFacing);
	}
}

void ADAPlayerCharacter::EndDodgeTurn(bool bCutShort)
{
	if (UDACharacterMovementComponent* Movement = Cast<UDACharacterMovementComponent>(GetCharacterMovement()))
	{
		if (bCutShort)
		{
			Movement->StopDodgeTurn();
		}
		else
		{
			Movement->EndDodgeTurn();
		}
	}
}

void ADAPlayerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// The owner already knows (it predicted the change), so only simulated proxies need it.
	DOREPLIFETIME_CONDITION(ADAPlayerCharacter, bInFirstPerson, COND_SkipOwner);
}
