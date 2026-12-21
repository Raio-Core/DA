// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DABarrowChest.generated.h"

class APlayerState;
class UStaticMeshComponent;

/** Pure deterministic lockpick & loot payout evaluation for ADABarrowChest. */
struct DAGAMEPLAY_API FDABarrowChestLogic
{
	static bool EvaluateUnlock(int32 LockDC, int32 Modifier, FRandomStream& Stream,
		int32 CoinMin, int32 CoinMax, int64& OutCoinsAwarded);
};

/**
 * A locked barrow chest placed in ruins, hills, and crypts.
 *
 * Server: checks cooldown and open state, rolls a d20 against LockDC via UDADiceSubsystem,
 * awards coin (and optional bonus item if it fits), marks itself opened, and optionally respawns.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADABarrowChest : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADABarrowChest();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Loot")
	bool IsOpened() const { return bOpened; }

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

protected:
	/** Cosmetic: chest state changed (opened/locked). Play lid animation or sound here. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Loot")
	void OnChestStateChanged(bool bIsOpened);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Loot")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "1", ClampMax = "30"))
	int32 LockDC = 14;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	int32 CoinRewardMin = 15;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	int32 CoinRewardMax = 45;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	FName BonusItemId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "1"))
	int32 BonusItemCount = 1;

	/** Seconds before the chest locks and refills again. <= 0 means one-shot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0.0"))
	float RespawnSeconds = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0.5"))
	float PerPlayerCooldownSeconds = 5.f;

private:
	UFUNCTION()
	void OnRep_Opened();

	void ResetChest();

	UPROPERTY(ReplicatedUsing = OnRep_Opened)
	bool bOpened = false;

	uint32 AttemptCounter = 0;
	TMap<TWeakObjectPtr<const APlayerState>, double> LastAttemptByPlayer;
	FTimerHandle RespawnTimer;
};
