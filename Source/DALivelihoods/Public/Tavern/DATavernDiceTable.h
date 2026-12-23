// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DATavernDiceTable.generated.h"

class APlayerState;
class UStaticMeshComponent;

/**
 * A tavern table where a player and an NPC each stake the same coin on 2d6 (FDADndWorldLogic::PlayTavernDiceRound).
 * The other side is a real, living NPC who lives nearby and pays out of their own purse, above what their trade keeps
 * back: no coin is made or lost. When nobody nearby can cover the stake, there is no game.
 *
 * It lives in DALivelihoods because DAGameplay can't see NPC purses.
 */
UCLASS(Blueprintable, meta = (DisplayName = "DA Tavern Dice Table"))
class DALIVELIHOODS_API ADATavernDiceTable : public AActor, public IDAInteractable, public IDAServerInteractable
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
	/**
	 * Cosmetic, on every machine near the table: throw the dice, play the sound. CoinDelta is what the player won
	 * (below 0: lost, 0: a tie). The player who rolled also gets the result as a line on their screen.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "World|Tavern")
	void OnDiceRoundPlayed(int32 PlayerRoll, int32 HouseRoll, int64 CoinDelta);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World|Tavern")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** What each side stakes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Tavern", meta = (ClampMin = "1", ClampMax = "100000"))
	int64 WagerCoin = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Tavern", meta = (ClampMin = "0.5", Units = "s"))
	float PerPlayerCooldownSeconds = 3.f;

	/** The role that keeps this table and plays first (Carpenter, Smith, Tanner, Cook, Soldier, Labourer, Farmer). None = whoever is nearest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Tavern")
	FName HostRole = TEXT("Cook");

	/** When no host can cover the stake, any neighbour who can sits down instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Tavern")
	bool bNeighboursPlay = true;

	/** NPCs whose home is within this distance come to this table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Tavern", meta = (ClampMin = "100.0", Units = "cm"))
	float NeighbourhoodRadius = 6000.f;

private:
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_RoundPlayed(int32 PlayerRoll, int32 HouseRoll, int64 CoinDelta);

	/** The nearest NPC who will play Player and can cover the stake; the host's role first. Invalid if nobody. */
	FDANpcId FindOpponent(const ADAPlayerState& Player) const;

	uint32 RoundCounter = 0;
	TMap<TWeakObjectPtr<const APlayerState>, double> LastPlayByPlayer;
};
