// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADodgeTurn.h"
#include "Combat/DADodgeTuning.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "DACharacterMovementComponent.generated.h"

class UAnimMontage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnVaultStarted, bool, bIsVaultOver, float, Duration);

/**
 * Walking plus sprint, predicted properly: the sprint request travels in the saved move's compressed flags, so the
 * server replays exactly what the owning client did and doesn't correct a sprint it agrees with.
 *
 * Stamina decides whether a sprint can start (MinStaminaToStartSprint) and whether it can go on (any stamina left).
 * The drain itself is paid by the server in ADAPlayerCharacter::Tick; this class only reads the stamina value.
 */
UCLASS()
class DACHARACTERS_API UDACharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UDACharacterMovementComponent();

	/** Walk speed multiplier while sprinting. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "1.0"))
	float SprintSpeedMultiplier = 1.55f;

	/** Stamina needed to begin a sprint (so you can't flicker it on at 1 point). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0.0"))
	float MinStaminaToStartSprint = 15.f;

	/** Below this ground speed (cm/s) standing still isn't "sprinting" and costs nothing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0.0"))
	float MinSprintSpeed = 50.f;

	/** The player is holding sprint. Set by input on the owning client; replicated to the server by the saved move. */
	void SetWantsToSprint(bool bWants) { bWantsToSprint = bWants; }
	bool WantsToSprint() const { return bWantsToSprint; }

	/** True while sprinting actually changes speed: wanted, active, on the ground and moving. */
	bool IsSprintingNow() const;

	/** Attempts to vault over a thin obstacle or mantle onto a ledge ahead. Returns true if traversal started. */
	UFUNCTION(BlueprintCallable, Category = "Acrobatics")
	bool TryVaultOrMantle();

	UFUNCTION(BlueprintPure, Category = "Acrobatics")
	bool IsVaulting() const { return bIsVaulting; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acrobatics", meta = (ClampMin = "40.0"))
	float VaultTraceDistance = 95.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acrobatics", meta = (ClampMin = "20.0"))
	float MinVaultHeight = 35.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acrobatics", meta = (ClampMin = "60.0"))
	float BaseMaxMantleHeight = 125.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acrobatics", meta = (ClampMin = "0.15"))
	float BaseVaultDuration = 0.36f;

	/** Optional montage played when vaulting over a thin obstacle. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acrobatics|Animation")
	TObjectPtr<UAnimMontage> VaultMontage;

	/** Optional montage played when mantling onto a ledge. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Acrobatics|Animation")
	TObjectPtr<UAnimMontage> MantleMontage;

	/** Broadcast when vault or mantle traversal begins (for anim BP / VFX / sound). */
	UPROPERTY(BlueprintAssignable, Category = "Acrobatics")
	FDAOnVaultStarted OnVaultStarted;

	/** Turns the body towards RollYaw over Seconds and keeps it there, whatever else would turn it. */
	void BeginDodgeTurn(float RollYaw, float Seconds, EDADodgeFacing AfterRoll);
	/** The roll is over: let go, or turn back to the view or to where the body faced before. */
	void EndDodgeTurn();
	/** Lets go of the body at once. */
	void StopDodgeTurn() { DodgeTurn.Stop(); }
	/** While true, neither the view nor movement turns the body. */
	bool IsDodgeTurning() const { return DodgeTurn.IsActive(); }

	virtual void PhysicsRotation(float DeltaTime) override;
	// TODO(AntiCheat): override ServerMove_PerformMovement here to count each client move, then call
	// UDAAntiCheatSubsystem::ValidateMovement once per server tick. Vaults must be known to the server first.
	// See Docs/TDD/19-AntiCheat.md.
	virtual float GetMaxSpeed() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;

private:
	float ReadStamina() const;

	FDADodgeTurn DodgeTurn;
	EDADodgeFacing FacingAfterDodge = EDADodgeFacing::HoldRollDirection;

	bool bWantsToSprint = false;
	bool bSprintActive = false;

	bool bIsVaulting = false;
	float VaultElapsed = 0.f;
	float VaultDuration = 0.36f;
	FVector VaultStartPos = FVector::ZeroVector;
	FVector VaultApexPos = FVector::ZeroVector;
	FVector VaultEndPos = FVector::ZeroVector;
	FVector VaultExitForward = FVector::ForwardVector;

	friend class FSavedMove_DA;
};

class FSavedMove_DA : public FSavedMove_Character
{
	using Super = FSavedMove_Character;

public:
	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;

	bool bSavedWantsToSprint = false;
};

class FNetworkPredictionData_Client_DA : public FNetworkPredictionData_Client_Character
{
	using Super = FNetworkPredictionData_Client_Character;

public:
	explicit FNetworkPredictionData_Client_DA(const UCharacterMovementComponent& ClientMovement) : Super(ClientMovement) {}
	virtual FSavedMovePtr AllocateNewMove() override { return MakeShared<FSavedMove_DA>(); }
};
