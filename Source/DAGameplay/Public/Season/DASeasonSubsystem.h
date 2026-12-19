// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Season/DASeasonTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DASeasonSubsystem.generated.h"

class ADASeasonState;
class UDAPvPSeasonRule;

DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnSeasonChangedNative, const FDASeasonSnapshot& /*Season*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnSeasonChanged, const FDASeasonSnapshot&, Season);

/**
 * The seasonal PvP rule for one world.
 *
 * Server: reads the season calendar from config, works out which season is in force from the UTC clock (checked
 * every CheckIntervalSeconds), and switches the one active PvP rule:
 *  - infamy and bounty numbers go to UDAInfamySubsystem (as a copy of the rule, through SetSeasonRule),
 *  - death-loot numbers are applied to the zone's drop rules before each death drop (UDAZoneRiskSubsystem hook),
 *  - player-versus-player damage numbers are read by UDAExecCalc_Damage through GetPvPDamageMultiplier.
 * Nothing a client sends is read. An admin can force a season or a built-in preset (DA.Season.Force) until cleared.
 *
 * Clients: read the season, read only, through GetActiveSeason (replicated by ADASeasonState) and OnSeasonChanged.
 *
 * Without a calendar and with nothing forced, the subsystem leaves UDAInfamySubsystem's own SeasonRule config in
 * place and loot and damage stay neutral, so adding this changes nothing until a calendar is set.
 *
 * Config (DefaultGame.ini):
 *   [/Script/DAGameplay.DASeasonSubsystem]
 *   Calendar=/Game/DarkAge/Seasons/DA_SeasonCalendar.DA_SeasonCalendar
 *   CheckIntervalSeconds=30
 *   StartupForcedSeason=          ; a season ID or preset name, for test servers
 */
UCLASS(Config = Game)
class DAGAMEPLAY_API UDASeasonSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDASeasonSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Reads (server and clients) ----

	/** The season and PvP rule in force. On a client, what the server last sent (empty until it arrives). */
	UFUNCTION(BlueprintPure, Category = "Season")
	FDASeasonSnapshot GetActiveSeason() const;

	/** False on a client until the server's season has arrived. */
	UFUNCTION(BlueprintPure, Category = "Season")
	bool HasSeasonInfo() const;

	/** Fires on the server when the season or rule changes, and on clients when the change arrives. */
	FDAOnSeasonChangedNative OnSeasonChangedNative;

	UPROPERTY(BlueprintAssignable, Category = "Season")
	FDAOnSeasonChanged OnSeasonChanged;

	// ---- Rule reads (server) ----

	const FDASeasonRuleSet& GetActiveRule() const { return Active.Rule; }

	/**
	 * Server: multiplier for damage from Source to Target. Not 1 only when both are players (their pawns, player
	 * states or controllers), they are different players, and the active rule scales PvP damage in the zone tier
	 * the target stands in. Always 1 on clients and when there is no season subsystem.
	 */
	static float GetPvPDamageMultiplier(AActor* Source, AActor* Target);

	// ---- Changes (server, admin) ----

	/**
	 * Server: force a season from the calendar by ID, or a built-in preset by name (FDASeasonPresets), until
	 * ClearForcedSeason. Calendar IDs win over preset names. False (and nothing changes) for an unknown name or on a client.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Season")
	bool ForceSeason(FName SeasonIdOrPreset);

	/** Server: hand the season back to the calendar. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Season")
	void ClearForcedSeason();

	/** Server clock the calendar is read against: UTC now plus any dev offset, in Unix seconds. */
	int64 GetServerUnixNow() const;

	/** Dev: moves the season clock (not the world clock) by Seconds and re-checks the season. */
	void DevAdvanceClock(int64 Seconds);

	/** Dev: logs the calendar, the clock and the active rule. */
	void DevDump() const;

	// ---- ADASeasonState ----

	void RegisterState(ADASeasonState* InState);
	void UnregisterState(ADASeasonState* InState);
	/** Client: the replicated snapshot changed. */
	void HandleReplicatedSnapshot(const FDASeasonSnapshot& Snapshot);

protected:
	/** The season calendar. Unset means no seasons (see the class comment). */
	UPROPERTY(Config)
	TSoftObjectPtr<UDASeasonCalendar> Calendar;

	/** Seconds between clock checks. A season starts at most this late. */
	UPROPERTY(Config)
	float CheckIntervalSeconds = 30.f;

	/** Season ID or preset name forced at startup, for test servers. Empty for live servers. */
	UPROPERTY(Config)
	FString StartupForcedSeason;

private:
	bool IsServerWorld() const;

	/** Server: works out the season now and applies it when anything changed (or always, with bApplyAlways). */
	void Refresh(bool bApplyAlways);

	/** Server: the snapshot for right now, from the calendar, the forced season and the clock. */
	FDASeasonSnapshot BuildSnapshot() const;

	/** Server: push the rule to infamy, publish to clients and broadcast. */
	void Apply(const FDASeasonSnapshot& Snapshot);

	void SpawnStateIfNeeded(UWorld& InWorld);

	UPROPERTY(Transient)
	TObjectPtr<UDASeasonCalendar> LoadedCalendar;

	/** Scratch rule for UDAInfamySubsystem::SetSeasonRule, which copies the numbers out of it. */
	UPROPERTY(Transient)
	TObjectPtr<UDAPvPSeasonRule> InfamyRuleCopy;

	TWeakObjectPtr<ADASeasonState> State;

	/** Server: what is in force. Client: what arrived. */
	FDASeasonSnapshot Active;
	bool bHasActive = false;

	/** Calendar ID or preset name forced by an admin. None when the calendar decides. */
	FName ForcedKey;

	/** UDAInfamySubsystem's own config rule, put back when neither a calendar nor a force is in charge. */
	FDAPvPSeasonModifiers InfamyConfigModifiers;

	int64 DevClockOffsetSeconds = 0;
	FTimerHandle CheckHandle;
};
