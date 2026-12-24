// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/DAGameplayAbility.h"
#include "DAGA_Dodge.generated.h"

class UDACombatTuningDataAsset;
struct FDADodgePlan;

/**
 * Dodge: a short predicted roll with an invulnerability window and a cooldown, paid for with stamina.
 * Every number, the montage and the sound are in the combat tuning (Combat|Dodge), scaled by the armour worn.
 * Movement uses a GAS root motion source, so the character movement component predicts it on the
 * owning client and corrects it from the server. I-frames are the State.Invulnerable tag; only the
 * server's copy decides damage (see UDAExecCalc_Damage).
 * The body turns to face the roll if the avatar is an IDADodgeTurner and the tuning asks for it.
 * Cancels an in-progress light melee swing (dodge-cancel) by default.
 */
UCLASS()
class DAGAMEPLAY_API UDAGA_Dodge : public UDAGameplayAbility
{
	GENERATED_BODY()

public:
	UDAGA_Dodge();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	/** Checks the cost for the armour worn right now, not the one the last dodge was made in. */
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	/**
	 * Client and server each time the cooldown from their own copy of the dodge. A cooldown effect would only leave the
	 * client once the server's copy ran out, making the wait longer the worse the connection.
	 */
	virtual bool CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/**
	 * Horizontal unit direction for a dodge: along the movement input (acceleration) if there is any,
	 * otherwise straight back from Forward. Pure, so it is testable without a world.
	 */
	static FVector ResolveDodgeDirection(const FVector& Acceleration, const FVector& Forward);

	/** Seconds until this fighter may dodge again, as this machine sees it. */
	float GetDodgeCooldownRemaining() const;

	/** Cosmetic: the dodge sound, where Dodger stands. */
	void PlayDodgeSound(const AActor* Dodger) const;

protected:
	/**
	 * Optional tuning asset. If unset, Project Settings > Game > DarkAge Combat is used. The stamina cost comes from there
	 * too: StaminaCost on this ability is overwritten by every dodge.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge")
	TObjectPtr<UDACombatTuningDataAsset> CombatTuning;

private:
	UFUNCTION()
	void OnInvulnerabilityStart();

	UFUNCTION()
	void OnInvulnerabilityEnd();

	UFUNCTION()
	void OnDodgeFinished();

	void SetInvulnerable(bool bInvulnerable);

	/** The dodge ActorInfo's fighter would make now. */
	FDADodgePlan MakePlan(const FGameplayAbilityActorInfo* ActorInfo) const;

	bool bInvulnerableApplied = false;
	bool bTurnedIntoRoll = false;

	double LastDodgeTime = -1.0e9;
	float LastCooldownSeconds = 0.f;
};
