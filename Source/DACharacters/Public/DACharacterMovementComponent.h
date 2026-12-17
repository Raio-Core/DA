// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "DACharacterMovementComponent.generated.h"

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

	virtual float GetMaxSpeed() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;

private:
	float ReadStamina() const;

	bool bWantsToSprint = false;
	bool bSprintActive = false;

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
