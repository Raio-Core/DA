// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Guilds/DAGuildRoster.h"
#include "Subsystems/WorldSubsystem.h"
#include "Territory/DATerritoryMap.h"
#include "Territory/DATerritoryTax.h"
#include "DAGuildSubsystem.generated.h"

class ADAPlayerState;
class ADASiegeObjective;
class ADATerritoryVolume;

DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnTerritoryEventNative, const FDATerritoryEvent& /*Event*/);

/** What the guild rules need to know about Keeps, which are buildings and live in a module above this one. */
struct DAGAMEPLAY_API FDAKeepHooks
{
	/** Does this guild have a Keep there that is big enough to claim with? */
	TFunction<bool(FName /*TerritoryId*/, const FDAGuildId& /*Guild*/)> CanClaimWith;
	/** Is there a Keep that a siege can break? */
	TFunction<bool(FName /*TerritoryId*/)> IsStanding;
};

/**
 * Guilds, territory and sieges for one world, on the server only.
 *
 * Holds the guild roster and the territory map (plain data with pure rules, see FDAGuildRoster and FDATerritoryMap)
 * and drives them: player requests arrive through UDAGuildComponent, the clock runs once a second (upkeep, siege
 * windows, capture), and the results are written to the replicated guild components, territory volumes and siege
 * objectives. Guildmates count as associated for infamy, and kills between the two sides of a running siege count
 * as sanctioned war (no infamy).
 *
 * Siege windows run on real UTC time so players can plan around them. Coins move between players and treasuries
 * only through an IDAGuildCoinBank (player wallets, installed when server saving is on) and DAGuildTreasury; with no
 * bank, deposits and withdrawals are refused. A player whose own save isn't loaded or kept can't move coin either.
 *
 * Saved: the roster and the player-made territory state are the "DAGuilds" world section (DAGuildPersistence).
 *
 * Rules: Project Settings > Game > DarkAge Guilds. Rules assets named in DefaultGame.ini replace them:
 *   [/Script/DAGameplay.DAGuildSubsystem]
 *   GuildRulesAsset=/Game/DarkAge/Guilds/DA_GuildRules.DA_GuildRules
 *   TerritoryRulesAsset=/Game/DarkAge/Guilds/DA_TerritoryRules.DA_TerritoryRules
 */
UCLASS(Config = Game)
class DAGAMEPLAY_API UDAGuildSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAGuildSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Level actors (server) ----

	void RegisterTerritoryVolume(ADATerritoryVolume* Volume);
	void UnregisterTerritoryVolume(ADATerritoryVolume* Volume);
	void RegisterSiegeObjective(ADASiegeObjective* Objective);
	void UnregisterSiegeObjective(ADASiegeObjective* Objective);

	/** The territory covering Location, or None. */
	FName GetTerritoryIdAt(const FVector& Location) const;

	// ---- Reads (server) ----

	/** The whole state, for persistence and admin tools. */
	const FDAGuildRoster& GetRoster() const { return Roster; }
	const FDATerritoryMap& GetTerritoryMap() const { return Map; }
	const FDAGuildRules& GetGuildRules() const { return GuildRules; }
	const FDATerritoryRules& GetTerritoryRules() const { return TerritoryRules; }

	/** UTC unix seconds the rules run on (plus the dev clock offset outside shipping builds). */
	int64 GetNow() const;

	/** True when Killer and Victim fight on opposite sides of a siege running where Location is. */
	bool IsSanctionedKillAt(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, const FVector& Location) const;

	/** The side Player fights on in the siege running at a territory, or None. */
	EDASiegeSide GetSideInSiege(const FDAPlayerKey& Player, FName TerritoryId) const;

	/** Living attackers inside a territory under siege, counted on the last clock pass. */
	int32 GetAttackersPresent(FName TerritoryId) const { return AttackersPresent.FindRef(TerritoryId); }

	/** The saved guilds could not be read, so who exists and who owns what is unknown. */
	bool WasSaveRefused() const { return bSaveRefused; }

	// ---- Keeps and town purses (server; set by the modules that own them) ----

	void SetKeepHooks(FDAKeepHooks InHooks) { KeepHooks = MoveTemp(InHooks); }
	void SetTaxSource(TSharedPtr<IDATaxSource> InSource) { TaxSource = MoveTemp(InSource); }

	/** A Keep's health reached 0: the attackers win the siege running there. */
	EDATerritoryResult BreakKeep(FName TerritoryId);

	/** Shows everyone the health (X) and full health (Y) of each territory's Keep. Territories not listed have none. */
	void ShowKeeps(const TMap<FName, FIntPoint>& Keeps);

	// ---- Requests (server; UDAGuildComponent calls these after its own checks) ----

	EDAGuildResult CreateGuild(ADAPlayerState* Actor, const FString& Name, const FString& Tag);
	EDAGuildResult Invite(ADAPlayerState* Actor, ADAPlayerState* Target);
	EDAGuildResult RespondToInvite(ADAPlayerState* Actor, const FDAGuildId& Guild, bool bAccept);
	EDAGuildResult Leave(ADAPlayerState* Actor);
	EDAGuildResult Kick(ADAPlayerState* Actor, const FDAPlayerKey& Target);
	EDAGuildResult SetRank(ADAPlayerState* Actor, const FDAPlayerKey& Target, EDAGuildRank NewRank);
	EDAGuildResult TransferLeadership(ADAPlayerState* Actor, const FDAPlayerKey& Target);
	EDAGuildResult Disband(ADAPlayerState* Actor);
	EDAGuildResult Deposit(ADAPlayerState* Actor, int64 Coins);
	EDAGuildResult Withdraw(ADAPlayerState* Actor, int64 Coins);

	EDATerritoryResult ClaimTerritory(ADAPlayerState* Actor, ADATerritoryVolume* Volume);
	EDATerritoryResult ReleaseTerritory(ADAPlayerState* Actor, ADATerritoryVolume* Volume);
	EDATerritoryResult DeclareSiege(ADAPlayerState* Actor, ADATerritoryVolume* Volume);
	EDATerritoryResult SetSiegeWindow(ADAPlayerState* Actor, ADATerritoryVolume* Volume, int32 HourOfWeek);

	/** Applies a saved guild section (called by the persistence layer). False and no change when it is damaged. */
	bool ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);

	/** Server, C++: where deposits come from and withdrawals go. Empty refuses both. */
	void SetCoinBank(TSharedPtr<IDAGuildCoinBank> InBank) { CoinBank = MoveTemp(InBank); }

	/** Everything the territory map reported (claims, upkeep, sieges), after it happened. */
	FDAOnTerritoryEventNative OnTerritoryEventNative;

#if !UE_BUILD_SHIPPING
	/** Dev only: adds coins to a guild's treasury out of nothing, for playtests before the economy is hooked up. */
	bool DevGrantTreasury(const FString& Tag, int64 Coins);
	/** Dev only: moves the rules' clock forward, to reach a siege window without waiting. */
	void DevAdvanceClock(int64 Seconds);
	void DevDump() const;
#endif

protected:
	/** Tuning. Unset uses Project Settings > Game > DarkAge Guilds. */
	UPROPERTY(Config)
	TSoftObjectPtr<UDAGuildRulesAsset> GuildRulesAsset;

	UPROPERTY(Config)
	TSoftObjectPtr<UDATerritoryRulesAsset> TerritoryRulesAsset;

	/** Seconds between clock passes (upkeep, windows, capture). Capture counts presence on each pass. */
	UPROPERTY(Config)
	float TickIntervalSeconds = 1.f;

	/** Guildmates count as associated for infamy, and siege kills give no infamy. */
	UPROPERTY(Config)
	bool bInstallInfamyHooks = true;

	/**
	 * Deposits and withdrawals need the player's own save loaded and kept (UDAPersistenceSubsystem::IsPlayerSaved).
	 * Leave on: turning it off lets coin move between a wallet that isn't saved and a treasury that is. Only for a
	 * custom coin bank on a server that saves both sides some other way.
	 */
	UPROPERTY(Config)
	bool bRequireSavedPlayerForCoin = true;

private:
	bool IsServerWorld() const;
	void TickGuilds();
	void FlushPendingTerritories();
	TArray<FDASiegePresence> CountPresence(const FDASiege& Siege, const TMap<FDAPlayerKey, ADAPlayerState*>& Online);
	void CollectTaxes(int64 Now, TArray<FDATerritoryEvent>& OutEvents);
	/** Every guild's treasury added up, for posting territory flows to the economy journal. */
	int64 TreasuryTotal() const;
	/** Posts the change since TreasuryBefore: guild treasuries on one side, OtherSide on the other, under Reason. */
	void PostTreasuryChange(int64 TreasuryBefore, FName Reason, FName OtherSide) const;
	void HandleEvents(const TArray<FDATerritoryEvent>& Events);
	void RefreshViews();
	TMap<FDAPlayerKey, ADAPlayerState*> GatherOnlinePlayers();
	ADATerritoryVolume* FindVolumeAt(const FVector& Location) const;
	/** Coin bank set, and the actor's own save is loaded and kept. Ok or the reason not. */
	EDAGuildResult CheckCoinMoveAllowed(const ADAPlayerState* Actor) const;
	static FDAPlayerKey KeyOf(const ADAPlayerState* PlayerState);
	static bool IsAlive(const ADAPlayerState* PlayerState);

	FDAGuildRules GuildRules;
	FDATerritoryRules TerritoryRules;
	FDAGuildRoster Roster;
	FDATerritoryMap Map;
	TSharedPtr<IDAGuildCoinBank> CoinBank;
	FDATaxRules TaxRules;
	TSharedPtr<IDATaxSource> TaxSource;
	FDAKeepHooks KeepHooks;
	TMap<FName, int32> AttackersPresent;
	/** Which collection the clock is in; -1 until the first pass, so a restart never collects at once. */
	int64 LastTaxPeriod = -1;
	bool bSaveRefused = false;

	TArray<TWeakObjectPtr<ADATerritoryVolume>> TerritoryVolumes;
	TArray<TWeakObjectPtr<ADATerritoryVolume>> PendingVolumes;
	TArray<TWeakObjectPtr<ADASiegeObjective>> Objectives;

	/** Last name each player was seen with this session, for the member list. Not saved. */
	TMap<FDAPlayerKey, FString> LastKnownNames;
	/** Sieges already warned about for a missing objective actor, so the log says it once. */
	TSet<int64> WarnedMissingObjectives;

	FTimerHandle TickHandle;
	double LastTickTime = 0.0;
	int64 DevClockOffsetSeconds = 0;
};
