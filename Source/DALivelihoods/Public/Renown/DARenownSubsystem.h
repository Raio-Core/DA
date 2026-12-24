// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Engine/TimerHandle.h"
#include "Infamy/DAInfamyTypes.h"
#include "Renown/DARenownTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DARenownSubsystem.generated.h"

class ADAPlayerState;
class AGameModeBase;
class APlayerController;
class APlayerState;
class UDARenownComponent;
class UDARenownSettings;
struct FDABountyClaim;
struct FDACrimeReportResult;
struct FDAQuest;

/**
 * Renown and morality on the server. Renown with a power is the standing UDABattleSubsystem already keeps (-100..100, saved
 * as DAFactions), so battles, hunting and deeds all move one number. This adds deeds, what people know, reactions,
 * titles and amnesty, and keeps morality and hidden crimes (saved as DARenown).
 *
 * Witnesses: player kills follow UDAInfamySubsystem's law, so renown drops when infamy does and not before. Killings of
 * townspeople are checked against NPC memory: too few believers and the crime stays hidden until gossip carries it, or
 * for good.
 */
UCLASS()
class DALIVELIHOODS_API UDARenownSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDARenownSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Reads ----

	UFUNCTION(BlueprintPure, Category = "DA|Renown")
	float GetRenown(const APlayerState* Player, FName Faction) const;

	UFUNCTION(BlueprintPure, Category = "DA|Renown")
	float GetMorality(const APlayerState* Player) const;

	UFUNCTION(BlueprintPure, Category = "DA|Renown")
	EDARenownAttitude GetAttitude(const APlayerState* Player, FName Faction) const;

	/** Percent off Faction's merchants' prices; below 0 is a surcharge. */
	UFUNCTION(BlueprintPure, Category = "DA|Renown")
	int32 GetShopPercent(const APlayerState* Player, FName Faction) const;

	UFUNCTION(BlueprintPure, Category = "DA|Renown")
	bool IsRefusedTrade(const APlayerState* Player, FName Faction) const;

	/** True if Faction's watch would attack Player: hostile renown, a killing in one of its towns lately, or infamy. */
	UFUNCTION(BlueprintPure, Category = "DA|Renown")
	bool IsWantedBy(const APlayerState* Player, FName Faction) const;

	// ---- Changes ----

	/** Player did Deed and Faction knows: moves renown (scaled by Share) and tells the player. Does not touch morality. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Renown")
	void ApplyKnownDeed(const APlayerState* Player, FName Faction, EDARenownDeed Deed, float Share = 1.f);

	/** Moves Player's morality by what Deed is worth. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Renown")
	void ApplyMorality(const APlayerState* Player, EDARenownDeed Deed);

	/**
	 * Player killed Victim, who is already dead in the simulation. Morality falls now; renown falls now if enough people
	 * believe it, later if word gets round, or never. Location is where it happened, for the watch.
	 */
	void HandleNpcKilling(const ADAPlayerState& Killer, FDANpcId Victim, EDARenownDeed Deed, const FVector& Location);

	/** Player pays the power whose land they stand on. False, taking nothing, if it can't be done; the player is told why. */
	bool PayAmnesty(ADAPlayerState& Player, int64 MaxCoins);

	const FDARenownLedger& GetLedger() const { return Ledger; }

private:
	const UDARenownSettings& GetSettings() const;
	UDARenownComponent* EnsureComponent(APlayerState* PlayerState) const;
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);
	void HandleQuestCompleted(ADAPlayerState& Player, const FDAQuest& Quest, FName GiverFaction);
	void HandleMurder(const ADAPlayerState& Killer, FDANpcId Victim, const FVector& Location);
	void HandleCrimeCommitted(const FDAPlayerKey& Killer, const FDALawContext& Law, bool bKnown);
	void HandleCrimeReported(const FDACrimeReportResult& Report);
	void HandleTownCrime(const FDAPlayerKey& Killer, const FDALawContext& Law, const FVector& Location);
	void HandleBountyClaimed(const FDABountyClaim& Claim, int64 CoinsPaid);

	/** Renown by key, for players who may have left since. Tells Online if there is one. */
	void MoveRenown(FName PlayerKey, const APlayerState* Online, FName Faction, float Delta);
	float DeedRenown(EDARenownDeed Deed) const;

	/** The livelihood key for an infamy key. None for a player who left and had no lasting ID. */
	FName ToPlayerKey(const FDAPlayerKey& Key, const APlayerState** OutOnline = nullptr) const;
	const APlayerState* FindOnline(FName PlayerKey) const;

	/** Faction's watch hunts the player for TownCrimeWantedSeconds from now. */
	void MarkWanted(FName PlayerKey, FName Faction);

	/** The power that would take a fine from Player here, and its price. None if nobody would. */
	FName FindAmnesty(const APlayerState& Player, int64& OutCoins) const;
	void RefreshAll();
	void RefreshPlayer(APlayerState& Player);
	void CheckRumours();
	int32 CountBelievers(FName Region, int64 KillerPersonId, int64 FactId) const;

	FDARenownLedger Ledger;
	/** World seconds until which a player is hunted by a power's watch, by (player key, faction). Not saved. */
	TMap<TPair<FName, FName>, double> WantedUntil;
	/** Players refreshed once already, so a title they came back with isn't announced as new. */
	TSet<TWeakObjectPtr<const APlayerState>> Greeted;

	FTimerHandle RefreshTimer;
	FTimerHandle RumourTimer;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle QuestHandle;
	FDelegateHandle MurderHandle;
	FDelegateHandle CrimeHandle;
	FDelegateHandle ReportHandle;
	FDelegateHandle TownCrimeHandle;
	FDelegateHandle ClaimHandle;
};
