// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADodgeTurn.h"
#include "DACharacterBase.h"
#include "DAPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UDACharacterBodyComponent;
class UDALockOnComponent;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS()
class DACHARACTERS_API ADAPlayerCharacter : public ADACharacterBase, public IDADodgeTurner
{
	GENERATED_BODY()


private:

#pragma region Camera

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> ThirdPersonCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	/** Replicated so the server simulates the same rotation mode as the owning client (avoids movement corrections). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_InFirstPerson, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	bool bInFirstPerson = true;

#pragma endregion

#pragma region Input

	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> ToggleCameraPerspective;

	/** Light melee attack. If unset, IA_ComboAttack from the Combat pack is used. */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> MeleeAction;

	/** Heavy melee attack. If unset (and AbilityMappingContext is unset), mapped to MiddleMouseButton at runtime. */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> HeavyMeleeAction;

	/** Block & timed parry. If unset (and AbilityMappingContext is unset), mapped to RightMouseButton at runtime. */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> BlockAction;

	/** Out-of-combat bandage/remedy heal. If unset (and AbilityMappingContext is unset), mapped to X at runtime. */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> HealAction;

	/** Soft-target / lock-on toggle. If unset (and AbilityMappingContext is unset), mapped to Tab at runtime. */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> LockOnAction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDALockOnComponent> LockOnComponent;

	/** Shows the player's created character: body, height and clothes. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDACharacterBodyComponent> BodyComponent;

	/** Dodge. If unset (and AbilityMappingContext is unset), a runtime action is mapped to Left Alt. */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> DodgeAction;

	/** Hold to sprint. If unset (and AbilityMappingContext is unset), a runtime action is mapped to Left Shift. */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> SprintAction;

	/** Mapping for ability inputs. If unset, a runtime context maps MeleeAction to the left mouse button and DodgeAction to Left Alt. */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputMappingContext> AbilityMappingContext;

#pragma endregion

protected:

	virtual void BeginPlay() override;
	virtual void InitAbilitySystem() override;

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void PlayerJump();
	void TogglePerspective();

	UFUNCTION(Server, Reliable)
	void ServerSetFirstPerson(bool bNewInFirstPerson);

	UFUNCTION()
	void OnRep_InFirstPerson();

	/** Lays the body forward while it swims. Picture only: the capsule stays upright. */
	void UpdateSwimPose(float DeltaTime);

	/** How far the body lies forward now, 0..1. */
	float SwimLean = 0.f;

	/** Applies rotation settings (all machines) and active camera (local only) for bInFirstPerson. */
	void ApplyPerspective();

	/** Body turns with the camera (first person, or guard up) or with movement. */
	void ApplyFacing();
	bool bFacingWithGuard = false;

	void MeleePressed();
	void MeleeReleased();
	void HeavyMeleePressed();
	void HeavyMeleeReleased();
	void BlockPressed();
	void BlockReleased();
	void HealPressed();
	void HealReleased();
	void ToggleLockOn();
	void DodgePressed();
	void DodgeReleased();
	void SprintOn();
	void SprintOff();

	/** Debug (non-Shipping): server moves this pawn in front of the nearest other player, facing it. */
	UFUNCTION(Server, Reliable)
	void ServerDebugEngage();

#if !UE_BUILD_SHIPPING
	float DebugWalkTimeRemaining = 0.f;
	float DebugLogAccumulator = 0.f;
	float DebugAutoWalkDelay = 0.f;
	bool bDebugAutoWalkDone = false;
	float DebugEngageClock = 0.f;
	int32 DebugAttacksDone = 0;
#endif

public:

	ADAPlayerCharacter(const FObjectInitializer& ObjectInitializer);

	/** Stamina paid on the server each time the player jumps. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0"))
	float JumpStaminaCost = 12.f;

	/** Stamina paid on the server every second of sprinting (moving fast on the ground). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0"))
	float SprintStaminaPerSecond = 10.f;

	/** Default camera field of view (degrees). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "60.0", ClampMax = "120.0"))
	float BaseFieldOfView = 90.f;

	/** Camera field of view (degrees) while sprinting. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "60.0", ClampMax = "120.0"))
	float SprintFieldOfView = 97.f;

	/** Interpolation speed for sprint FOV transitions. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "1.0"))
	float FovInterpSpeed = 8.f;

	/** The body follows the view here in first person or with the guard up; a dodge that turns the body goes first. */
	virtual void FaceRotation(FRotator NewControlRotation, float DeltaTime = 0.f) override;

	// IDADodgeTurner
	virtual void BeginDodgeTurn(const FVector& Direction, const FDACombatTuningSettings& Tuning) override;
	virtual void EndDodgeTurn(bool bCutShort) override;

	virtual bool CanJumpInternal_Implementation() const override;
	virtual void OnJumped_Implementation() override;

	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Debug: walk forward for Seconds using normal (predicted) movement input. Console: DADebugWalk 2. No-op in Shipping. */
	UFUNCTION(Exec)
	void DADebugWalk(float Seconds = 2.f);

	/** Debug: press the light melee input once. Console: DADebugAttack */
	UFUNCTION(Exec)
	void DADebugAttack();

	/** Debug: press the dodge input once. Console: DADebugDodge */
	UFUNCTION(Exec)
	void DADebugDodge();

	FORCEINLINE USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	FORCEINLINE UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	FORCEINLINE UCameraComponent* GetThirdPersonCamera() const { return ThirdPersonCamera; }

};
