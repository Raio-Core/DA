// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DAWeather.h"
#include "World/DAWorldClockPersistence.h"
#include "World/DAWorldTime.h"
#include "DAWorldEnvironment.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDAWeatherChangedSignature, FName, Region, EDAWeatherState, PreviousState, EDAWeatherState, NewState);

/** What the server tells clients about the world clock. Clients carry time forward themselves between updates. */
USTRUCT()
struct FDAWorldTimeSync
{
	GENERATED_BODY()

	/** World seconds since the world began, when the server sent this. */
	UPROPERTY()
	double WorldSeconds = 0.0;

	/** World seconds per real second at that moment. */
	UPROPERTY()
	float TimeRatio = 4.f;

	/** How far through the sky's day it was, 0..1. */
	UPROPERTY()
	double SkyDayFraction = 0.0;

	/** Real seconds in one sky day. 0 = the sky follows the world clock. */
	UPROPERTY()
	float SkyDayRealSeconds = 0.f;
};

/** One region's current and next weather segment, as replicated. Clients work out the blend from the world time. */
USTRUCT()
struct FDARegionWeather
{
	GENERATED_BODY()

	UPROPERTY()
	FName Region;

	UPROPERTY()
	FDAWeatherSegment Current;

	UPROPERTY()
	FDAWeatherSegment Next;
};

/**
 * The world's clock, sun, moon and weather. One per world, owned by the server and replicated to everyone.
 *
 * Time: the server reads the NPC simulation's clock (UDANpcSimulationSubsystem), so the date, the seasons, the moon,
 * the weather, the NPCs and every duration in the game share one world time at whatever ratio is running.
 * By default the sun and moon follow the world clock too (one clock: NPCs work in daylight and go home at dark). A
 * project can still give the sky its own faster day (UDAWorldEnvironmentSettings::SkyDayRealSeconds > 0); then only
 * the sky's time of day is split off, and NPC hours no longer match the sun.
 * Clients are told both clocks and the ratio every couple of seconds and carry them forward on their own.
 * If the simulation is off, the actor keeps world time itself at the ratio in UDASimulationSettings.
 *
 * Saving: the clock is a world section ("DAWorldClock") of the server's checkpoint, so a restart continues the date
 * and time of day. Weather is rebuilt from the seed and the restored time.
 *
 * Weather: each region has its own seeded sequence (FDAWeatherTimeline) rolled on the server. Clients only receive
 * the current and next segment per region, and the blend between them is computed from the world time.
 *
 * Authority: all changes happen on the server in Tick. There is no client RPC and no setter a client could call.
 * Sky assets do not live here: read GetSkyState and GetWeather (from Blueprint or C++) and drive your own sun,
 * moon, cloud and fog actors, or bind OnWeatherChanged for one-off effects such as thunder.
 */
UCLASS(ClassGroup = (DA), meta = (DisplayName = "DA World Environment"))
class DASIMULATION_API ADAWorldEnvironment : public AInfo
{
	GENERATED_BODY()

public:
	ADAWorldEnvironment();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** World seconds since the world began. On clients, the server's last report carried forward. */
	UFUNCTION(BlueprintPure, Category = "DA|World")
	double GetWorldSeconds() const;

	/** World seconds per real second, as the running simulation has it. */
	UFUNCTION(BlueprintPure, Category = "DA|World")
	float GetTimeRatio() const;

	/** Calendar, sun and moon for right now. The sun and moon use the sky's clock; date and season use world time. */
	UFUNCTION(BlueprintPure, Category = "DA|World")
	FDASkyState GetSkyState() const;

	/** How far through the sky's day it is, 0..1. */
	UFUNCTION(BlueprintPure, Category = "DA|World")
	double GetSkyDayFraction() const;

	/**
	 * Weather for a region right now, with values ready for sky and cloud parameters. On the server an unknown
	 * region is started on first use. On a client, false means the server has not told us about the region yet
	 * and Report is clear sky.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|World")
	bool GetWeather(FName Region, FDAWeatherReport& Report);

	/** Starts weather for a region. Server only; a client call does nothing. Regions from settings start automatically. */
	UFUNCTION(BlueprintCallable, Category = "DA|World")
	void RegisterRegion(FName Region);

	/** The weather in a region changed state on the server, or a client saw the change arrive. */
	UPROPERTY(BlueprintAssignable, Category = "DA|World")
	FDAWeatherChangedSignature OnWeatherChanged;

	// ---- Admin and scripted control (server only; each returns false and changes nothing on a client) ----

	/**
	 * Puts the sun and moon at Hour (0-24). With the sky on the world clock (the default) world time is skipped forward
	 * to the next time it is that hour (never backwards), so NPCs follow; with a separate sky clock only the sky moves.
	 */
	bool AdminSetSkyHour(double Hour);

	/**
	 * Skips world time forward: the date, season, moon, weather and the hour NPCs keep their schedules by jump ahead.
	 * The NPC simulation is not run through the skipped time (that would stall the server): needs and crafts carry
	 * on from where they were, but shift work ends at once and NPCs choose again against the new hour.
	 */
	bool AdminAdvanceWorldTime(double WorldSeconds);

	/** World seconds per real second (0 pauses). Goes to the NPC simulation's clock when it runs, else to this actor's own clock. */
	bool AdminSetTimeRatio(float NewRatio);

	/**
	 * Sets the weather in Region (None = every region) to State from now for DurationWorldSeconds, then the
	 * seeded sequence carries on. Starts the region if it had no weather yet.
	 */
	bool AdminForceWeather(FName Region, EDAWeatherState State, float Intensity, double DurationWorldSeconds);

	/** Regions that have weather, in the order they started. */
	TArray<FName> GetWeatherRegions() const;

	/** Most regions the server will track. A guard against a bug filling the list, not a design limit. */
	static constexpr int32 MaxRegions = 128;

private:
	UFUNCTION()
	void OnRep_TimeSync();

	UFUNCTION()
	void OnRep_Regions();

	/** Server: reads the simulation clock (or keeps time itself) and returns raw world seconds (before any restored offset) and the ratio. */
	void ReadServerTime(float DeltaSeconds, double& OutWorldSeconds, float& OutRatio);

	/** Real seconds per sky day from settings, 0 if the sky follows the world clock. */
	static float GetConfiguredSkyDayRealSeconds();

	/** Server: puts the clock at a saved moment and rebuilds the weather from it. */
	void RestoreClock(const FDAWorldClockSave& Saved);
	void RegisterWithPersistence();
	void RestartWeather();
	void PublishTimeSync();

	/** Server: tells the NPC simulation how far the world clock is ahead of its own, so NPC hours follow the sun. */
	void SyncNpcClock();

	const FDARegionWeather* FindRegion(FName Region) const;
	void StartRegion(FName Region);

	UPROPERTY(ReplicatedUsing = OnRep_TimeSync)
	FDAWorldTimeSync TimeSync;

	UPROPERTY(ReplicatedUsing = OnRep_Regions)
	TArray<FDARegionWeather> Regions;

	// Server state
	double ServerWorldSeconds = 0.0;
	double ServerSkyDayFraction = 0.0;
	double LastRawSeconds = 0.0;
	/** TEMPORARY, see Docs/TDD/11. Added to the simulation's seconds. Non-zero after a restore, because the simulation itself restarts at 0. */
	double WorldOffsetSeconds = 0.0;
	float ServerTimeRatio = 4.f;
	double FallbackSeconds = 0.0;
	/** Admin time ratio for the fallback clock (no simulation running). Negative = use the project setting. */
	float FallbackRatioOverride = -1.f;
	float SecondsSinceSync = 0.f;
	TMap<FName, FDAWeatherTimeline> Timelines;

	// Client state
	double ClientBaseSeconds = 0.0;
	double ClientBaseRealSeconds = 0.0;
	double ClientBaseSkyFraction = 0.0;
	TMap<FName, EDAWeatherState> LastSeenStates;
};

/**
 * Makes sure each game world has one ADAWorldEnvironment. If a designer placed one in the level it is used;
 * otherwise the server spawns one at begin play (clients get it by replication).
 */
UCLASS()
class DASIMULATION_API UDAWorldEnvironmentSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAWorldEnvironmentSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** The world's environment, or null before it exists (clients: before it has replicated). */
	UFUNCTION(BlueprintPure, Category = "DA|World")
	ADAWorldEnvironment* GetEnvironment() const { return Environment.Get(); }

	void RegisterEnvironment(ADAWorldEnvironment* InEnvironment);
	void UnregisterEnvironment(ADAWorldEnvironment* InEnvironment);

private:
	TWeakObjectPtr<ADAWorldEnvironment> Environment;
};
