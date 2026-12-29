// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Economy/DACoinPurse.h"
#include "DAWalletComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnCoinsChanged, int64, NewCoins);

/**
 * A player's coin: a thin wrapper around FDACoinPurse that the server changes and the owning client sees.
 *
 * Every change is posted to the economy journal (UDAEconomySubsystem) under the reason the caller names with an
 * FDAEconomyReasonScope; a change with no reason posts as Unspecified, which the economy audit reports.
 *
 * Authority: only the server adds or removes coin. There is no client entry point; coin moves through
 * server systems (markets, loot, rewards, NPC trade) that validate their own requests.
 * Lives on ADAPlayerState next to the inventory, so it survives death and respawn.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAWalletComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAWalletComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Authoritative on the server, replicated on the owning client. */
	const FDACoinPurse& GetPurse() const { return Purse; }

	UFUNCTION(BlueprintPure, Category = "Coin")
	int64 GetCoins() const { return Purse.GetCoins(); }

	UFUNCTION(BlueprintPure, Category = "Coin")
	bool CanAfford(int64 Amount) const { return Purse.CanAfford(Amount); }

	/** Server only. Fails, changing nothing, if Amount is negative or the purse is full. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Coin")
	bool AddCoins(int64 Amount);

	/** Server only. Fails, changing nothing, if Amount is negative or more than the purse holds. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Coin")
	bool RemoveCoins(int64 Amount);

	/** Fires on the server and the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Coin")
	FDAOnCoinsChanged OnCoinsChanged;

	/** Server only, C++ only: sets the balance from the player's saved record. Used only by UDAPersistenceSubsystem. */
	bool RestoreFromSave(int64 SavedCoins);

private:
	bool HasServerAuthority() const;
	/** Posts a change to the economy journal under the reason in force (FDAEconomyReasonScope). Not for loads. */
	void PostToJournal(int64 Delta) const;

	UFUNCTION()
	void OnRep_Purse();

	/** Owner-only: nobody else sees how much coin a player carries. */
	UPROPERTY(ReplicatedUsing = OnRep_Purse)
	FDACoinPurse Purse;
};
