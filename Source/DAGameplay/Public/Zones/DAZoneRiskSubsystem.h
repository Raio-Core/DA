// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/Function.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DAZoneRiskSubsystem.generated.h"

class ADALootContainer;
class ADAPlayerState;
class ADAZoneRiskVolume;

/**
 * Server event for every player death, after drops are done. The hook for infamy bounties and kill feeds.
 * Killer is null when no other player made the kill (creatures, falls, suicide).
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPlayerDeathEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	TObjectPtr<ADAPlayerState> Victim = nullptr;

	/** The player who made the kill, or null. Never the victim. */
	UPROPERTY(BlueprintReadOnly, Category = "Death")
	TObjectPtr<ADAPlayerState> Killer = nullptr;

	/** Whatever the damage said caused it (a player state, pawn, creature or hazard), or null. */
	UPROPERTY(BlueprintReadOnly, Category = "Death")
	TObjectPtr<AActor> InstigatorActor = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	EDAZoneRiskTier ZoneTier = EDAZoneRiskTier::Safe;

	/** True when a power rating provider is set and there is a killer, so the three power fields mean something. */
	UPROPERTY(BlueprintReadOnly, Category = "Death")
	bool bHasPowerGap = false;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	float KillerPower = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	float VictimPower = 0.f;

	/** KillerPower - VictimPower: positive when the killer was the stronger player. Infamy will read this. */
	UPROPERTY(BlueprintReadOnly, Category = "Death")
	float PowerGap = 0.f;

	/** Remains holding the drops, or null when nothing dropped. */
	UPROPERTY(BlueprintReadOnly, Category = "Death")
	TObjectPtr<ADALootContainer> LootContainer = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	int32 ItemsDropped = 0;

	/** Seed the drop roll used. Logged, so a disputed death can be replayed exactly. */
	UPROPERTY(BlueprintReadOnly, Category = "Death")
	int64 DropSeed = 0;

	bool IsPlayerKill() const { return Killer != nullptr; }
};

DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnPlayerDiedNative, const FDAPlayerDeathEvent&);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnPlayerDied, const FDAPlayerDeathEvent&, Event);

/**
 * Zone risk for one world: which tier applies where, and what a player drops on death there.
 *
 * Lookup works on server and clients (for UI): volumes register themselves, and a point outside every volume
 * gets the configured default. Death drops run on the server only, from the character's death handling:
 * the drop is computed from the actor-free inventory and equipment, the items are taken out of the player,
 * and they go into a server-owned ADALootContainer. No client input is involved at any point.
 *
 * Config (DefaultGame.ini):
 *   [/Script/DAGameplay.DAZoneRiskSubsystem]
 *   DefaultTier=Safe
 *   DefaultProfile=/Game/DarkAge/Zones/DA_ZoneRisk_Heartland.DA_ZoneRisk_Heartland
 *   LootContainerClass=/Game/DarkAge/Loot/BP_LootRemains.BP_LootRemains_C
 */
UCLASS(Config = Game)
class DAGAMEPLAY_API UDAZoneRiskSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAZoneRiskSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void RegisterVolume(ADAZoneRiskVolume* Volume);
	void UnregisterVolume(ADAZoneRiskVolume* Volume);

	// ---- Lookup (server and clients) ----

	/** The zone that covers Location, or the world default when none does. */
	UFUNCTION(BlueprintPure, Category = "Zone Risk")
	FDAZoneRiskInfo GetZoneAt(const FVector& Location) const;

	UFUNCTION(BlueprintPure, Category = "Zone Risk")
	EDAZoneRiskTier GetTierAt(const FVector& Location) const { return GetZoneAt(Location).Tier; }

	/** What applies where no volume does. */
	UFUNCTION(BlueprintPure, Category = "Zone Risk")
	FDAZoneRiskInfo GetDefaultZone() const;

	/** Server: the region ID of the settlement at Location, or None in the wild or while nothing provides one. For maker's marks. */
	FName GetSettlementAt(const FVector& Location) const { return SettlementProvider ? SettlementProvider(Location) : FName(); }

	/** Server, C++: how GetSettlementAt finds out. Settlements live in DALivelihoods, which this module can't see. */
	void SetSettlementProvider(TFunction<FName(const FVector&)> Provider) { SettlementProvider = MoveTemp(Provider); }

	// ---- Death (server) ----

	/**
	 * Server: a player died at DeathLocation. Drops items by the zone's tier into a loot container, then fires
	 * OnPlayerDied. InstigatorActor is whatever the damage named (player state, pawn, controller or nothing).
	 * Returns the container, or null when nothing dropped.
	 */
	ADALootContainer* HandlePlayerDeath(ADAPlayerState* Victim, AActor* InstigatorActor, const FVector& DeathLocation);

	/** The player state behind an instigator (itself, a pawn's, a controller's), or null. */
	static ADAPlayerState* ResolvePlayerState(AActor* Actor);

	/**
	 * Server, C++: how strong a player is, for the power gap on death events. Unset by default, so events report
	 * bHasPowerGap false. The infamy system sets this once there is a rating (gear score, skill totals).
	 */
	void SetPowerRatingProvider(TFunction<float(const ADAPlayerState&)> Provider) { PowerRatingProvider = MoveTemp(Provider); }

	/**
	 * Server, C++: changes a copy of the zone's drop rules before each death drop (the seasonal PvP rule sets this).
	 * The tier itself is never changed. Empty by default; pass nullptr to remove.
	 */
	void SetDeathDropRulesModifier(TFunction<void(EDAZoneRiskTier, FDADeathDropRules&)> Modifier) { DeathDropRulesModifier = MoveTemp(Modifier); }

#if !UE_BUILD_SHIPPING
	/** Dev only (server): every lookup reports Tier, with that tier's default drop rules, until turned off. For "da zonetier". */
	void DevSetTierOverride(bool bEnable, EDAZoneRiskTier Tier);
	/** Dev only: true and the tier while an override is on. */
	bool DevGetTierOverride(EDAZoneRiskTier& OutTier) const;
#endif

	/** Server: fires after every player death, drops done. */
	FDAOnPlayerDiedNative OnPlayerDiedNative;

	UPROPERTY(BlueprintAssignable, Category = "Zone Risk")
	FDAOnPlayerDied OnPlayerDied;

protected:
	/** Tier where no volume applies, when DefaultProfile is not set. Safe, so an unmapped corner never costs anyone. */
	UPROPERTY(Config)
	EDAZoneRiskTier DefaultTier = EDAZoneRiskTier::Safe;

	/** Optional tuning where no volume applies. Overrides DefaultTier. */
	UPROPERTY(Config)
	TSoftObjectPtr<UDAZoneRiskProfile> DefaultProfile;

	/** Remains actor to spawn. Unset means the bare ADALootContainer. */
	UPROPERTY(Config)
	TSoftClassPtr<ADALootContainer> LootContainerClass;

private:
	/** Server: takes the drops out of Victim and spawns the container. Returns null when nothing dropped. */
	ADALootContainer* DropLoot(ADAPlayerState& Victim, ADAPlayerState* Killer, const FDAZoneRiskInfo& Zone, const FVector& Location, uint64 Seed, int32& OutItemsDropped);

	uint64 MakeDropSeed(const ADAPlayerState& Victim);

	TArray<TWeakObjectPtr<ADAZoneRiskVolume>> Volumes;

	UPROPERTY(Transient)
	TObjectPtr<UDAZoneRiskProfile> LoadedDefaultProfile;

	UPROPERTY(Transient)
	TSubclassOf<ADALootContainer> LoadedContainerClass;

	TFunction<FName(const FVector&)> SettlementProvider;
	TFunction<float(const ADAPlayerState&)> PowerRatingProvider;
	TFunction<void(EDAZoneRiskTier, FDADeathDropRules&)> DeathDropRulesModifier;
	uint64 DeathCounter = 0;
	/** Dev override from "da zonetier" (server only, never in Shipping). */
	bool bDevTierOverride = false;
	EDAZoneRiskTier DevTierOverride = EDAZoneRiskTier::Safe;
};
