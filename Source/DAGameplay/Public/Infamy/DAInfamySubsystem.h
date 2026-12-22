// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Infamy/DABountyPayouts.h"
#include "Infamy/DAInfamyLedger.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAInfamySubsystem.generated.h"

class ADAPlayerState;
class APlayerState;
struct FDAPlayerDeathEvent;

/** Answers "was this kill part of a sanctioned war at this spot?" (a guild siege). May be empty. */
using FDASanctionedKillQuery = TFunction<bool(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, const FVector& Location)>;

DECLARE_MULTICAST_DELEGATE_TwoParams(FDAOnBountyClaimedNative, const FDABountyClaim& /*Claim*/, int64 /*TotalCoinsPaid*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnBountyPostedNative, const FDABounty& /*Bounty*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnInfamyTierChangedNative, const FDAPlayerKey& /*Player*/, EDAInfamyTier /*OldTier*/, EDAInfamyTier /*NewTier*/);

/**
 * Infamy and bounties for one world, on the server only.
 *
 * Listens to UDAZoneRiskSubsystem's death event: every player kill goes through FDAInfamyLedger, which gives the
 * killer infamy for preying on a meaningfully weaker player (scaled by zone tier and the season rule), posts
 * automatic bounties as infamy crosses tiers and claims bounties when an eligible hunter kills the target. Coins move
 * only through an IDABountyCoinBank set by the economy; until one is set, rewards are kept owed and paid later.
 * Clients only ever see each player's tier and bounty flag, through UDAInfamyComponent.
 *
 * Config (DefaultGame.ini):
 *   [/Script/DAGameplay.DAInfamySubsystem]
 *   RulesAsset=/Game/DarkAge/Infamy/DA_InfamyRules.DA_InfamyRules
 *   SeasonRule=/Game/DarkAge/Infamy/Seasons/DA_Season_S1.DA_Season_S1
 */
UCLASS(Config = Game)
class DAGAMEPLAY_API UDAInfamySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAInfamySubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Reads (server) ----

	const FDAInfamyRules& GetRules() const { return Rules; }
	const FDAPvPSeasonModifiers& GetSeasonModifiers() const { return Season; }

	/** The whole state, for persistence and admin tools. */
	const FDAInfamyLedger& GetLedger() const { return Ledger; }

	/** Bounty payments the bank couldn't take yet, kept owed and retried every tick. Saved with the ledger. */
	const FDABountyPayouts& GetPayouts() const { return Payouts; }

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infamy")
	float GetInfamy(const APlayerState* Player) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infamy")
	EDAInfamyTier GetInfamyTier(const APlayerState* Player) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infamy")
	TArray<FDABounty> GetBountiesOn(const APlayerState* Player) const;

	// ---- Changes (server) ----

	/**
	 * Server: Funder puts Coins on Target's head. Coins are escrowed through the coin bank first and the bounty goes
	 * up only if that worked. Clients reach it only through UDAInfamyComponent::RequestPostBounty, which rate-limits and passes intent only.
	 */
	EDAPostBountyResult PostPlayerBounty(ADAPlayerState* Funder, const FDAPlayerKey& Target, int64 Coins);

	/** Server: switch the season rule (the season rotation calls this). Null goes back to neutral. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infamy")
	void SetSeasonRule(const UDAPvPSeasonRule* NewRule);

	/** Server, C++: where bounty coins come from and go to. Pays anything owed right away. */
	void SetCoinBank(TSharedPtr<IDABountyCoinBank> InBank);

	/** Server, C++: alt and guildmate detection. Empty means no two players count as associated. */
	void SetAssociationProvider(FDAPlayerAssociationQuery InProvider) { AssociationProvider = MoveTemp(InProvider); }

	/**
	 * Server, C++: another association source beside the main one (parties), filed by name so systems don't replace
	 * each other. Two players count as associated when any source says so. An empty query removes that source.
	 */
	void SetExtraAssociationProvider(FName Source, FDAPlayerAssociationQuery InProvider);

	/** Server, C++: siege detection. A kill it approves gives no infamy (bounties can still be claimed). Empty means none. */
	void SetSanctionedKillProvider(FDASanctionedKillQuery InProvider) { SanctionedKillProvider = MoveTemp(InProvider); }

	/**
	 * Server only: Attacker landed a hostile hit on Defender. GAS damage reports itself through the attribute set;
	 * call this for any other kind of hostile act (a trap, a push off a ledge) so self-defence sees who started a fight.
	 */
	void ReportHostileHit(const ADAPlayerState* Attacker, const ADAPlayerState* Defender);

#if !UE_BUILD_SHIPPING
	/** Dev only (server): sets a player's infamy to NewInfamy (0 clears the record). For the admin "da infamy" command. */
	bool DevSetInfamy(const APlayerState* Player, float NewInfamy);
#endif

	/** Coins owed per player because no bank was set or a payment failed. Paid on the next tick a bank accepts them. */
	int64 GetOwedCoins(const FDAPlayerKey& Player) const;

	FDAOnBountyClaimedNative OnBountyClaimedNative;
	FDAOnBountyPostedNative OnBountyPostedNative;
	FDAOnInfamyTierChangedNative OnInfamyTierChangedNative;

protected:
	/** Tuning. Unset uses the built-in defaults. */
	UPROPERTY(Config)
	TSoftObjectPtr<UDAInfamyRulesAsset> RulesAsset;

	/** This season's PvP rule. Unset means neutral (no modifiers). */
	UPROPERTY(Config)
	TSoftObjectPtr<UDAPvPSeasonRule> SeasonRule;

	/** Seconds between decay, expiry and nameplate passes. */
	UPROPERTY(Config)
	float TickIntervalSeconds = 5.f;

	/**
	 * Sets the power rating (gear plus combat skill, tuned by the rules' PowerRating) on the zone subsystem so death
	 * events carry a power gap. The name is kept from the gear-only rating so existing config still applies.
	 */
	UPROPERTY(Config)
	bool bInstallGearScorePowerRating = true;

private:
	bool IsServerWorld() const;
	/** Replaces the ledger and owed payments with a saved world section (see DAInfamyPersistence). */
	bool ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);
	void HandlePlayerDied(const FDAPlayerDeathEvent& Event);
	void HandleDamageTaken(AActor* Victim, AActor* InstigatorActor, float Damage);
	void TickInfamy();
	void RefreshNameplate(const FDAPlayerKey& Player);
	void RefreshNameplate(ADAPlayerState& PlayerState, const FDAPlayerKey& Key);
	ADAPlayerState* FindOnlinePlayer(const FDAPlayerKey& Player) const;
	/** The main provider and every extra one, combined; empty when there are none. */
	FDAPlayerAssociationQuery MakeAssociationQuery() const;

	FDAInfamyRules Rules;
	FDAPvPSeasonModifiers Season;
	FDAInfamyLedger Ledger;

	TSharedPtr<IDABountyCoinBank> CoinBank;
	FDAPlayerAssociationQuery AssociationProvider;
	TMap<FName, FDAPlayerAssociationQuery> ExtraAssociationProviders;
	FDASanctionedKillQuery SanctionedKillProvider;
	FDABountyPayouts Payouts;

	FTimerHandle TickHandle;
	FDelegateHandle DeathHandle;
	FDelegateHandle DamageHandle;
	double LastTickTime = 0.0;
};
