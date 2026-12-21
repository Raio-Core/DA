// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DATavernDiceTable.generated.h"

class APlayerState;
class UStaticMeshComponent;

/** Outcome of a single 2d6 tavern dice round. */
struct DAGAMEPLAY_API FDATavernDiceRoundResult
{
	bool bValid = false;
	int32 PlayerRoll = 0;
	int32 HouseRoll = 0;
	int64 CoinDelta = 0;
};

/** Pure deterministic 2d6 tavern dice rules. */
struct DAGAMEPLAY_API FDATavernDiceLogic
{
	static FDATavernDiceRoundResult PlayRound(int64 PlayerCoins, int64 Wager, FRandomStream& Stream);
};

/**
 * A tavern dice table where players wager coin on 2d6 rolls against the house.
 * Server-authoritative: validates player balance and per-player cooldown before mutating wallet coin.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADATavernDiceTable : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADATavernDiceTable();

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

protected:
	/** Cosmetic: fired on the server after a dice round settles (hook audio/dice VFX). */
	UFUNCTION(BlueprintImplementableEvent, Category = "World|Tavern")
	void OnDiceRoundPlayed(int32 PlayerRoll, int32 HouseRoll, int64 CoinDelta);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World|Tavern")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Tavern", meta = (ClampMin = "1"))
	int64 WagerCoin = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Tavern", meta = (ClampMin = "0.5"))
	float PerPlayerCooldownSeconds = 3.f;

private:
	uint32 RoundCounter = 0;
	TMap<TWeakObjectPtr<const APlayerState>, double> LastPlayByPlayer;
};
