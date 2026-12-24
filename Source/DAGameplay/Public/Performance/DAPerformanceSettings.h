// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAPerformanceSettings.generated.h"

/** Enemies and wild animals far from every player stop moving, animating, thinking and sending until someone comes near. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEnemyPerformance
{
	GENERATED_BODY()

	/** Put enemies and animals to sleep when no player is near. Off = all of them run all the time, across the whole map. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies and Animals")
	bool bSleepWhenFar = true;

	/** Fall asleep when every player is farther than this. Keep it above Wake Distance, or they flicker between the two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies and Animals", meta = (EditCondition = "bSleepWhenFar", ClampMin = "1000.0", Units = "cm"))
	float SleepDistance = 14000.f;

	/** Wake when a player is nearer than this. Keep it above Net Cull Distance and the bodies' draw distance (DarkAge Wildlife). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies and Animals", meta = (EditCondition = "bSleepWhenFar", ClampMin = "1000.0", Units = "cm"))
	float WakeDistance = 12500.f;

	/** Seconds between a sleeper's checks for players. Being hurt or a herd alarm wakes it at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies and Animals", meta = (EditCondition = "bSleepWhenFar", ClampMin = "0.1", UIMax = "5.0", Units = "s"))
	float SleepCheckSeconds = 1.f;

	/** Stay awake at least this long after being hurt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies and Animals", meta = (EditCondition = "bSleepWhenFar", ClampMin = "0.0", Units = "s"))
	float AwakeAfterHurtSeconds = 15.f;

	/** Most times a second an enemy is sent to players. Attack warnings are always sent at once. The engine's default is 100. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies and Animals|Network", meta = (ClampMin = "1.0", ClampMax = "100.0"))
	float NetUpdateFrequency = 20.f;

	/** Fewest times a second, for an enemy that is not changing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies and Animals|Network", meta = (ClampMin = "0.1", ClampMax = "100.0"))
	float MinNetUpdateFrequency = 4.f;

	/** Players farther than this are not sent the enemy at all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies and Animals|Network", meta = (ClampMin = "1000.0", Units = "cm"))
	float NetCullDistance = 12000.f;
};

/**
 * Horses at the rail, pigs and rats in settlements (ADAStandingAnimal). Far from every player they stop animating and
 * blocking people, and carry on from the same pose when someone comes back. Each machine decides for itself.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATownAnimalPerformance
{
	GENERATED_BODY()

	/** Put town animals to sleep when no player is near. Off = all of them run all the time, across the whole map. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town Animals")
	bool bSleepWhenFar = true;

	/** Fall asleep when every player is farther than this. Keep it above Wake Distance, or they flicker between the two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town Animals", meta = (EditCondition = "bSleepWhenFar", ClampMin = "1000.0", Units = "cm"))
	float SleepDistance = 10000.f;

	/** Wake when a player is nearer than this. Keep it above the animals' Draw Distance (DarkAge Wildlife), or they stand frozen in view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town Animals", meta = (EditCondition = "bSleepWhenFar", ClampMin = "1000.0", Units = "cm"))
	float WakeDistance = 9500.f;

	/** Seconds between an animal's checks for players. Read when the level starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town Animals", meta = (EditCondition = "bSleepWhenFar", ClampMin = "0.1", UIMax = "5.0", Units = "s"))
	float CheckSeconds = 1.f;

	/** Sleepers stop blocking people too. Off = they stay solid. Paths still lead around them either way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town Animals", meta = (EditCondition = "bSleepWhenFar"))
	bool bSleepCollision = true;
};

/** Instanced scenery (ADAInstancedScatter): trees, houses, rocks, props and grass. Applied when a level starts; never saved into the map. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASceneryPerformance
{
	GENERATED_BODY()

	/** Scales every scenery draw distance set in the map. 0.7 draws 30% less far. Scenery with no limit stays unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenery", meta = (ClampMin = "0.1", ClampMax = "4.0"))
	float DrawDistanceScale = 1.f;

	/** Below 1 switches to simpler meshes sooner, above 1 later. No effect on Nanite meshes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenery", meta = (ClampMin = "0.1", ClampMax = "4.0"))
	float LodDistanceScale = 1.f;

	/** Scenery without collision that is drawn no farther than this counts as ground cover (grass, ferns, flowers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenery|Ground Cover", meta = (ClampMin = "0.0", Units = "cm"))
	float GroundCoverMaxDrawDistance = 20000.f;

	/** Off saves drawing every blade of grass a second time into the shadow maps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenery|Ground Cover")
	bool bGroundCoverCastsShadows = false;

	/** Shadows of swaying trees and bushes stand still, so they are kept from frame to frame instead of being redrawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenery|Wind")
	bool bStillShadows = true;

	/** Leaves and grass stop swaying beyond this distance. 0 = use what the map says. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenery|Wind", meta = (ClampMin = "0.0", Units = "cm"))
	float WindDistance = 8000.f;
};

/**
 * Enemy regions (ADAEnemySpawnRegion): hunting grounds, outlaw camps, boss lairs. Their enemies and animals exist only
 * while a player is about. Distances count from the region's edge, not its centre. A region can set its own distance and
 * delay, or be always spawned, in its details under Spawn > On Approach.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDARegionSpawnPerformance
{
	GENERATED_BODY()

	/** Fill a region when a player comes near and empty it once they have all left. Off = every region is full from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Regions")
	bool bSpawnOnApproach = true;

	/** Fill a region when a player is this near its edge. Keep it above the enemies' Sleep Distance, or players may see them appear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Regions", meta = (EditCondition = "bSpawnOnApproach", ClampMin = "1000.0", Units = "cm"))
	float SpawnDistance = 25000.f;

	/** Empty a region this long after the last player left. Enemies come back unhurt; the dead keep their respawn time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Regions", meta = (EditCondition = "bSpawnOnApproach", ClampMin = "1.0", Units = "s"))
	float DespawnDelaySeconds = 30.f;

	/**
	 * Most regions filled at once, across the whole server. 0 = no limit. At the limit, regions players have left are emptied
	 * early, then the nearest ones are filled first and the rest stay EMPTY until there is room, so set it with care.
	 * Always-spawned regions do not count.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Regions", meta = (EditCondition = "bSpawnOnApproach", ClampMin = "0"))
	int32 MaxSpawnedRegions = 0;

	/** Most enemies created in one frame, so filling a region does not cause a hitch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Regions", meta = (EditCondition = "bSpawnOnApproach", ClampMin = "1", UIMax = "20"))
	int32 SpawnsPerFrame = 2;

	/** Seconds between checks for players near regions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy Regions", meta = (EditCondition = "bSpawnOnApproach", ClampMin = "0.1", UIMax = "5.0", Units = "s"))
	float CheckSeconds = 1.f;
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASunPerformance
{
	GENERATED_BODY()

	/**
	 * The sun and moon turn in steps this big. Every turn redraws all sun shadows, so small steps are costly. A game day
	 * is six real hours, so 0.25 degrees is one step every 15 seconds. 0 = turn every time.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun", meta = (ClampMin = "0.0", ClampMax = "5.0", Units = "deg"))
	float StepDegrees = 0.25f;

	/** Where a level has both a sky weather driver and a mood director, only the weather driver turns the sun. Off = both do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun")
	bool bWeatherDriverOwnsSunDirection = true;
};

/** The minimap's live ground picture renders the world a second time from above. These limit how often. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMinimapPerformance
{
	GENERATED_BODY()

	/** Only take a new picture when the view has changed. Off = one every Ground View Interval (DarkAge UI - Minimap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	bool bOnlyWhenChanged = true;

	/** Fastest pictures while walking. Turning the map or zooming still follows Ground View Interval. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap", meta = (EditCondition = "bOnlyWhenChanged", ClampMin = "0.02", Units = "s"))
	float MovingInterval = 0.3f;

	/** Moves shorter than this do not need a new picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap", meta = (EditCondition = "bOnlyWhenChanged", ClampMin = "0.0", Units = "cm"))
	float MinMove = 100.f;

	/** Once the player is this share of the picture's width off centre, Ground View Interval applies again (matters zoomed in). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap", meta = (EditCondition = "bOnlyWhenChanged", ClampMin = "0.1", ClampMax = "20.0", Units = "Percent"))
	float MaxDriftPercent = 1.f;

	/** Turns smaller than this do not need a new picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap", meta = (EditCondition = "bOnlyWhenChanged", ClampMin = "0.0", Units = "deg"))
	float MinTurn = 0.5f;

	/** Take one anyway after this long standing still, so new buildings show up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap", meta = (EditCondition = "bOnlyWhenChanged", ClampMin = "0.1", Units = "s"))
	float StandingInterval = 5.f;

	/** Skip shadows and bounced light in the picture unless it is set to be lit; the plain one does not show them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	bool bSkipLightingWhenUnlit = true;
};

/**
 * Project Settings > Game > DarkAge Performance. Saved to Config/DefaultGame.ini.
 * What the world costs to run and draw. Townsfolk bodies have their own list under DarkAge Simulation > NPC Bodies >
 * Performance, animal drawing under DarkAge Wildlife > Performance, anti-aliasing and screen percentage under Rendering.
 * "da.Perf.Enabled 0" in the console runs the game as it was before these, to compare with "stat unit".
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Performance"))
class DAGAMEPLAY_API UDAPerformanceSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Enemies and Animals", meta = (ShowOnlyInnerProperties))
	FDAEnemyPerformance Enemies;

	UPROPERTY(Config, EditAnywhere, Category = "Town Animals", meta = (ShowOnlyInnerProperties))
	FDATownAnimalPerformance TownAnimals;

	UPROPERTY(Config, EditAnywhere, Category = "Scenery", meta = (ShowOnlyInnerProperties))
	FDASceneryPerformance Scenery;

	UPROPERTY(Config, EditAnywhere, Category = "Sun", meta = (ShowOnlyInnerProperties))
	FDASunPerformance Sun;

	UPROPERTY(Config, EditAnywhere, Category = "Minimap", meta = (ShowOnlyInnerProperties))
	FDAMinimapPerformance Minimap;

	UPROPERTY(Config, EditAnywhere, Category = "Enemy Regions", meta = (ShowOnlyInnerProperties))
	FDARegionSpawnPerformance Regions;
};

/** The decisions behind the settings, over plain data so they can be tested without a world. */
struct DAGAMEPLAY_API FDAPerformanceRules
{
	/** False while da.Perf.Enabled is 0. */
	static bool IsEnabled();

	/** Fires on the game thread when da.Perf.Enabled changes. */
	static FSimpleMulticastDelegate& OnEnabledChanged();

	/** Whether distance allows sleep. NearestPlayerSq = the largest double when there is no player at all. */
	static bool FarEnoughToSleep(const FDAEnemyPerformance& Rules, bool bAsleep, double NearestPlayerSq);
	static bool FarEnoughToSleep(const FDATownAnimalPerformance& Rules, bool bAsleep, double NearestPlayerSq);

	/** Whether the light should be turned from Current to Target now. */
	static bool ShouldTurnSun(const FRotator& Current, const FRotator& Target, float StepDegrees);

	/** What a minimap picture was taken from. */
	struct FMinimapView
	{
		FVector Centre = FVector::ZeroVector;
		double WidthCm = 0.0;
		double HeadingDegrees = 0.0;
	};

	/** Whether to take a new ground picture. BaseInterval is the minimap's own Ground View Interval. */
	static bool NeedsMinimapPicture(const FDAMinimapPerformance& Rules, const FMinimapView& Last, const FMinimapView& Wanted,
		float SecondsSinceLast, float BaseInterval);

	/** Scenery without collision and with a short draw distance. DrawDistance 0 = drawn at any distance. */
	static bool IsGroundCover(const FDASceneryPerformance& Rules, bool bHasCollision, float DrawDistance);
};
