// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Forensics/DAForensicsTypes.h"
#include "Interaction/DAServerInteraction.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/Function.h"
#include "DADeathSiteSubsystem.generated.h"

class ADADeathMarker;
class ADALootContainer;
class ADAPlayerState;
class APawn;
struct FDAPlayerDeathEvent;

/**
 * Server: fills in what a killer was, for killers this module can't see (creatures live in DAEncounters).
 * Return true when the describer knew the actor; it should set Cause, Wound, TrackMaker and bRootrotTouched.
 */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnDeathRecordedNative, const FDADeathRecord&);

using FDAKillerDescriber = TFunction<bool(const AActor& /*Killer*/, FDADeathRecord& /*InOutRecord*/)>;

/**
 * Death sites for one world: where people died, how, and which way the killer went, kept on the server so a player
 * can inspect remains, a grave or a bloodied spot and read what happened.
 *
 * Recording (server only, never from a client):
 *   - Player deaths come from UDAZoneRiskSubsystem::OnPlayerDiedNative. A player killer's wielded weapon gives the
 *     wound; other killers go to the registered describers (DAEncounters registers one for creatures).
 *   - NPC deaths come from DASimulation through RecordDeath (UDANpcDeathSiteRecorder).
 *   - The killer is watched for a short while after the kill; the first time they are MinTrackDistance away, the
 *     bearing from the site is kept as "which way the tracks lead". The killer's identity is never stored.
 *
 * Reading: ServerInspect builds fuzzed text (FDAForensics::Describe) for one player and sends it to them alone, as an
 * interaction notice and a system chat line. Precision comes from PrecisionSkillId when set, else BasePrecision.
 *
 * Markers: an ADADeathMarker stands at every site that has no loot container (NPC graves, deaths that dropped
 * nothing, remains that were emptied or crumbled), so there is always something to walk up to and inspect.
 *
 * Saved as the world section "DADeathSites" (ages, not clock times, so it survives restarts and clock changes).
 *
 * Config (DefaultGame.ini):
 *   [/Script/DAGameplay.DADeathSiteSubsystem]
 *   MarkerClass=/Game/DarkAge/Forensics/BP_DeathMarker.BP_DeathMarker_C
 *   PrecisionSkillId=
 */
UCLASS(Config = Game)
class DAGAMEPLAY_API UDADeathSiteSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDADeathSiteSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	// ---- Recording (server) ----

	/**
	 * Server: records a death. Record needs Kind, Location, Cause and (for NPCs) VictimLabel; times, expiry and id are
	 * filled in here. Killer is whatever did it (player state, pawn, controller, creature) or null: it fills in the
	 * wound when Record has none, and its movement over the next seconds gives the tracks. Container, when given, is
	 * the remains at the site; a marker appears once it is gone. Returns the record id, or 0 on a client.
	 */
	int64 RecordDeath(FDADeathRecord Record, AActor* Killer, ADALootContainer* Container = nullptr);

	/** Server, C++: adds a describer for killers. Returns a handle for RemoveKillerDescriber. */
	int32 AddKillerDescriber(FDAKillerDescriber Describer);
	void RemoveKillerDescriber(int32 Handle);

	/**
	 * Server, C++: the world clock in world seconds (DASimulation sets this to the simulation's clock). A provider
	 * that returns a negative number means "not available", and server time x FallbackTimeRatio is used.
	 */
	void SetWorldClockProvider(TFunction<double()> Provider) { WorldClockProvider = MoveTemp(Provider); }

	/** World seconds now. */
	double GetWorldNow() const;

	// ---- Reading (server) ----

	/**
	 * Server: Player inspects Target (a marker, remains, or anything standing at a site). Finds the site, builds the
	 * text and sends it to Player alone. NotAvailable when nothing readable is near.
	 */
	EDAInteractResult ServerInspect(ADAPlayerState& Player, const AActor& Target);

	/** Server: the text Player would read for RecordId, without sending it. Empty when the record is gone. */
	FText DescribeFor(const ADAPlayerState& Player, int64 RecordId) const;

	/** Server: how sharp Player's eye is (0..1). */
	float GetPrecisionFor(const ADAPlayerState& Player) const;

	const FDADeathSiteLedger& GetLedger() const { return Ledger; }
	const FDAForensicRules& GetRules() const { return Rules; }

	/** Server: fires after every new record. */
	FDAOnDeathRecordedNative OnDeathRecordedNative;

protected:
	/** Marker actor to spawn. Unset means the bare ADADeathMarker (an invisible sphere the prompt can find). */
	UPROPERTY(Config)
	TSoftClassPtr<ADADeathMarker> MarkerClass;

	/** Skill that sharpens the eye. None until a tracking skill exists; everyone then reads at BasePrecision. */
	UPROPERTY(Config)
	FName PrecisionSkillId;

	UPROPERTY(Config)
	float BasePrecision = 0.5f;

	/** World seconds a player's death site lasts (6 world hours = 1.5 real hours at 4:1). */
	UPROPERTY(Config)
	float PlayerSiteLifetimeSeconds = 6.f * 3600.f;

	/** World seconds an NPC's grave lasts (14 world days = 3.5 real days at 4:1). */
	UPROPERTY(Config)
	float NpcGraveLifetimeSeconds = 14.f * 86400.f;

	/** World seconds tracks stay readable at precision 0.5 (scales from x0.5 to x1.5 with precision). */
	UPROPERTY(Config)
	float TrackLifetimeSeconds = 3.f * 3600.f;

	UPROPERTY(Config)
	float InspectRadius = 400.f;

	UPROPERTY(Config)
	float MinTrackDistance = 600.f;

	/** Real seconds between looks at where the killer went (three looks). */
	UPROPERTY(Config)
	float TrackSampleIntervalSeconds = 15.f;

	UPROPERTY(Config)
	int32 MaxRecords = 2048;

	/** World seconds per real second when no world clock is set. */
	UPROPERTY(Config)
	float FallbackTimeRatio = 4.f;

private:
	bool IsServerWorld() const;
	void HandlePlayerDied(const FDAPlayerDeathEvent& Event);

	/** Fills Wound, WeaponKind, TrackMaker and Rootrot from the killer. Returns the actor whose movement is the trail. */
	AActor* DescribeKiller(AActor* Killer, FDADeathRecord& InOutRecord) const;

	void SampleTrack(int64 RecordId, int32 Attempt);
	void PruneExpired();
	void SpawnMarker(const FDADeathRecord& Record);
	void RemoveMarker(int64 RecordId);
	void SpawnMarkersForLoadedRecords();
	int64 FindRecordForActor(const AActor& Target) const;

	UFUNCTION()
	void HandleContainerDestroyed(AActor* DestroyedActor);

	bool ExportSaved(TArray<uint8>& OutData) const;
	bool ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);

	FDADeathSiteLedger Ledger;
	FDAForensicRules Rules;

	TFunction<double()> WorldClockProvider;
	TMap<int32, FDAKillerDescriber> KillerDescribers;
	int32 NextDescriberHandle = 1;

	/** Killers being followed for their tracks, by record. */
	TMap<int64, TWeakObjectPtr<AActor>> TrailActors;
	TMap<int64, TWeakObjectPtr<ADADeathMarker>> Markers;
	TMap<TWeakObjectPtr<ADALootContainer>, int64> ContainerRecords;

	UPROPERTY(Transient)
	TSubclassOf<ADADeathMarker> LoadedMarkerClass;

	FDelegateHandle DeathHandle;
	FTimerHandle PruneHandle;
};
