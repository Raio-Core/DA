// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Infamy/DAInfamyTypes.h"
#include "World/DAWeather.h"
#include "DAPickpocket.generated.h"

enum class EDAArmourClass : uint8;

/**
 * Picking a purse is a contest, not a coin flip. The thief's side (skills, approach, cover, darkness, weather) is
 * set against the mark's side (how watchful they are, what they are doing, how they feel, what they believe about
 * the thief, how fat the purse is). The difference, the margin, runs through smooth curves for a clean lift, a caught
 * hand, and how much comes away. Every weight is here so designers tune it without code; nothing is a fixed cut-off.
 *
 * Units: each factor adds "points" to one side. A point is roughly one step of the logistic (Steepness 1).
 * Placeholder numbers until playtests.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAPickpocketRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket")
	bool bEnabled = true;

	// ---- Thief: skills ----

	/** Skill levels are read as mastery out of this (the skill system's top level). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Thief", meta = (ClampMin = "2"))
	int32 SkillLevelScale = 100;

	/** Points from Pickpocketing at full mastery. The heart of the contest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Thief", meta = (ClampMin = "0.0"))
	float PickpocketSkillPoints = 6.f;

	/** Points from Acrobatics at full mastery: light feet and a quick step away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Thief", meta = (ClampMin = "0.0"))
	float AcrobaticsSkillPoints = 1.f;

	/** Points from Haggling at full mastery, only from the front: patter that keeps the mark's eyes on your face. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Thief", meta = (ClampMin = "0.0"))
	float PatterSkillPoints = 2.f;

	/** Points at most from underworld standing (tricks learned from fences and old lags), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Thief", meta = (ClampMin = "0.0"))
	float UnderworldPoints = 0.75f;

	/** Underworld standing that gives about 63% of UnderworldPoints. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Thief", meta = (ClampMin = "0.1"))
	float UnderworldScale = 10.f;

	// ---- Thief: approach and body ----

	/** Points for coming from straight behind; the same taken away when face to face (smooth in between). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "0.0"))
	float ApproachPoints = 1.5f;

	/** Within this distance the hand reaches easily. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "0.0", Units = "cm"))
	float CloseDistance = 80.f;

	/** At this distance the reach is awkward and costs ReachPenaltyPoints (smoothly from CloseDistance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "1.0", Units = "cm"))
	float FarDistance = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "0.0"))
	float ReachPenaltyPoints = 1.5f;

	/** Speed counted as running. Points lost rise with the square of speed up to this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "1.0", Units = "cm/s"))
	float RunSpeed = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "0.0"))
	float RunningPenaltyPoints = 2.f;

	/** Points for brushing past a mark who is walking (the jostle); full at WalkSpeed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "0.0"))
	float JostlePoints = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkSpeed = 150.f;

	/** Points for creeping up crouched; it also looks odd, so the mark gains CrouchOddPoints if facing you. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "0.0"))
	float CrouchPoints = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Approach", meta = (ClampMin = "0.0"))
	float CrouchOddPoints = 1.f;

	// ---- Thief: gear ----

	/** Noise of worn armour, 0..1 per piece by class. Summed, then soft-capped at 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Gear", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ClothNoise = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Gear", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LeatherNoise = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Gear", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MailNoise = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Gear", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PlateNoise = 0.5f;

	/** Points lost at full noise (jingling mail, clanking plate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Gear", meta = (ClampMin = "0.0"))
	float NoisePenaltyPoints = 2.5f;

	/** Weight carried that counts as a heavy load (pack straps, clumsy elbows). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Gear", meta = (ClampMin = "0.1"))
	float HeavyLoad = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Gear", meta = (ClampMin = "0.0"))
	float LoadPenaltyPoints = 1.f;

	/** Mark's points when the thief walks up with a weapon in hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Gear", meta = (ClampMin = "0.0"))
	float WeaponOutPoints = 1.f;

	// ---- Scene ----

	/** People within this distance of the mark count as the crowd (and watchers among them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0", Units = "cm"))
	float CrowdRadius = 1200.f;

	/** Points at most from a crowd to hide in, approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0"))
	float CrowdCoverPoints = 1.5f;

	/** People nearby that give about 63% of the cover. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.1"))
	float CrowdScale = 6.f;

	/** Points on market or fair days: everyone is looking at the stalls. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0"))
	float MarketDayPoints = 0.5f;

	/** Mark's points at most from watchful people nearby (soldiers on watch), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0"))
	float WatchNearbyPoints = 2.5f;

	/** Vigilance (see UDANpcArchetype::Vigilance) at which a bystander counts as a watcher. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float WatcherVigilance = 0.5f;

	/** Points in full darkness; scaled by how dark it is (1 - light). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0"))
	float DarknessPoints = 2.f;

	/** How much a full moon high in the sky lights the night, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FullMoonLight = 0.3f;

	/** Lamps and windows in town keep the night from being fully dark, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TownNightLight = 0.25f;

	/** How much each weather hides a hand, 0..1 (scaled by WeatherPoints). Rain pulls hoods up; fog hides everything. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OvercastCover = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RainCover = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StormCover = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FogCover = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SnowCover = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Scene", meta = (ClampMin = "0.0"))
	float WeatherPoints = 1.5f;

	// ---- Mark: who they are ----

	/** Everyone keeps some eye on their purse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark")
	float BaseAwareness = 3.f;

	/** Points per unit of the archetype's Vigilance (-1..1): soldiers high, field hands low. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark", meta = (ClampMin = "0.0"))
	float VigilancePoints = 2.f;

	/** Shopkeepers count coins all day and know where every one of them is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark", meta = (ClampMin = "0.0"))
	float ShopkeeperPoints = 1.f;

	/** Points per step of standing (journeyman, master): a master guards what they earned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark", meta = (ClampMin = "0.0"))
	float StandingPoints = 0.3f;

	/** A purse this full counts as rich: care for it rises with the log of the coins, up to PurseCarePoints here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark", meta = (ClampMin = "2"))
	int32 RichPurse = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark", meta = (ClampMin = "0.0"))
	float PurseCarePoints = 1.f;

	// ---- Mark: what they are doing and how they feel ----

	/** Points taken off a mark who is resting at home (dozing, or busy with the hearth). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark State", meta = (ClampMin = "0.0"))
	float RestingPoints = 2.f;

	/** Points taken off a mark at work (hands busy, eyes on the job). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark State", meta = (ClampMin = "0.0"))
	float WorkingPoints = 1.f;

	/** Points taken off at no Rest left (scaled by tiredness, 1 - Rest). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark State", meta = (ClampMin = "0.0"))
	float TiredPoints = 1.25f;

	/** Points taken off at no Hunger left: a hungry mark thinks of food. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark State", meta = (ClampMin = "0.0"))
	float HungryPoints = 0.5f;

	/** Points added at no Safety left: a frightened mark jumps at every touch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark State", meta = (ClampMin = "0.0"))
	float FrightenedPoints = 1.25f;

	/** Points taken off a grieving mark. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark State", meta = (ClampMin = "0.0"))
	float GriefPoints = 1.f;

	/** Points taken off a mark who has been drinking, at full drunkenness. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Mark State", meta = (ClampMin = "0.0"))
	float DrunkPoints = 2.f;

	// ---- Mark: what they believe about the thief ----

	/** The mark believes this player is a thief. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.0"))
	float KnownThiefPoints = 2.5f;

	/** The mark believes this player is violent or a killer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.0"))
	float KnownViolentPoints = 1.f;

	/** The mark heard this player was locked up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.0"))
	float ServedTimePoints = 0.75f;

	/** The player hurt, robbed or killed the mark or their kin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.0"))
	float GrudgePoints = 2.f;

	/** Points at most off a mark who thinks well of the player (trust lowers the guard), smooth in the opinion score. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.0"))
	float TrustPoints = 1.5f;

	/** Points at most for a mark who thinks badly of the player, smooth in the opinion score. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.0"))
	float DistrustPoints = 1.5f;

	/** Opinion score that gives about 76% of the trust or distrust points. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.1"))
	float OpinionScale = 1.f;

	/** Points per infamy tier above Clean: wanted faces are known faces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.0"))
	float InfamyTierPoints = 0.6f;

	/** Points at most from the thief's known theft record, approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.0"))
	float RecordPoints = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Suspicion", meta = (ClampMin = "0.1"))
	float RecordScale = 4.f;

	// ---- Wariness after tries ----

	/** Points at most from recent tries on this mark, by anyone (a hand stays on the purse). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Wariness", meta = (ClampMin = "0.0"))
	float MarkWaryPoints = 3.f;

	/** Points at most from this thief's recent tries anywhere nearby (word goes round the square). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Wariness", meta = (ClampMin = "0.0"))
	float ThiefHeatPoints = 1.5f;

	/** Seconds for wariness and heat to halve. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Wariness", meta = (ClampMin = "1.0", Units = "s"))
	float WaryHalfLifeSeconds = 300.f;

	/** How much one try adds to wariness: a caught hand counts in full, a fumble partly, a clean lift a little. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Wariness", meta = (ClampMin = "0.0"))
	float WaryFromCaught = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Wariness", meta = (ClampMin = "0.0"))
	float WaryFromFumble = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Wariness", meta = (ClampMin = "0.0"))
	float WaryFromClean = 0.25f;

	/** Spam guard: seconds between tries by one player on one mark. Not an odds rule. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Wariness", meta = (ClampMin = "0.0", Units = "s"))
	float MinSecondsBetweenTries = 3.f;

	// ---- Curves ----

	/** How sharply the odds turn as the margin changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Curves", meta = (ClampMin = "0.05"))
	float Steepness = 1.f;

	/** Margin where a clean lift is a coin toss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Curves")
	float CleanMidpoint = 0.f;

	/** Margin where being caught is a coin toss; kept at or below CleanMidpoint. Between them sits the fumble. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Curves")
	float CaughtMidpoint = -1.5f;

	/** Nobody is perfect: at least this chance of being caught, and never above MaxClean for a clean lift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Curves", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float MinCaught = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Curves", meta = (ClampMin = "0.5", ClampMax = "1.0"))
	float MaxClean = 0.97f;

	// ---- Haul ----

	/** Share of the purse a barely clean lift takes, and a masterful one. Smooth in the margin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Haul", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinShare = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Haul", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxShare = 0.5f;

	/** Margin above the clean midpoint where the share is halfway between Min and Max. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Haul")
	float ShareMidpoint = 2.f;

	/** Most coins one lift takes, from a novice to a master (by Pickpocketing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Haul", meta = (ClampMin = "1"))
	int32 NoviceMaxCoins = 15;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Haul", meta = (ClampMin = "1"))
	int32 MasterMaxCoins = 120;

	// ---- Learning ----

	/** How much a try teaches: clean lifts teach most, but fumbles and a caught hand teach too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Learning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FumbleTeaches = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket|Learning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CaughtTeaches = 0.75f;
};

/** What the villager's body sees around a try. Filled on the server from actors; never from anything a client sends. */
struct DASIMULATION_API FDAPickpocketScene
{
	FVector MarkLocation = FVector::ZeroVector;
	FVector MarkForward = FVector::ForwardVector;
	float MarkSpeed = 0.f;
	FVector ThiefLocation = FVector::ZeroVector;
	float ThiefSpeed = 0.f;
	bool bThiefCrouched = false;
	/** Other people near (not thief or mark), and the watchful ones among them. */
	int32 Bystanders = 0;
	int32 Watchers = 0;
};

/** Everything one try is judged on. Built on the server from what it can see; never from anything a client sends. */
struct DASIMULATION_API FDAPickpocketContext
{
	// Thief
	int32 PickpocketLevel = 1;
	int32 AcrobaticsLevel = 1;
	int32 HagglingLevel = 1;
	float UnderworldStanding = 0.f;
	/** Thefts the law knows of. */
	int32 KnownThefts = 0;
	EDAInfamyTier Infamy = EDAInfamyTier::Clean;
	/** From GearNoise: 0 silent .. 1 loud. */
	float GearNoise = 0.f;
	float CarriedWeight = 0.f;
	bool bWeaponOut = false;
	bool bCrouched = false;
	float ThiefSpeed = 0.f;

	// Scene
	/** Mark's forward against the direction to the thief: 1 face to face, -1 from straight behind. */
	float FacingCos = 0.f;
	float Distance = 100.f;
	float MarkSpeed = 0.f;
	/** Other people near (not counting thief and mark), and how many of them are watchers. */
	int32 Bystanders = 0;
	int32 Watchers = 0;
	/** 0 dark .. 1 bright, from SceneLight. */
	float Light = 1.f;
	/** The region's weather, the weather it is turning into, and how far along (0..1). */
	EDAWeatherState Weather = EDAWeatherState::Clear;
	EDAWeatherState NextWeather = EDAWeatherState::Clear;
	float WeatherBlend = 0.f;
	bool bMarketDay = false;

	// Mark
	float Vigilance = 0.f;
	bool bShopkeeper = false;
	EDANpcStanding Standing = EDANpcStanding::Common;
	int64 Coins = 0;
	EDANpcAction Action = EDANpcAction::Idle;
	FDANeedValues Needs;
	bool bGrieving = false;
	/** 0 sober .. 1 very drunk. Nothing makes villagers drunk yet; the factor is ready for when taverns do. */
	float Drunkenness = 0.f;
	/** What the mark believes about this player (FDANpcGreetingRules::OpinionOf). */
	float OpinionScore = 0.f;
	bool bBelievesThief = false;
	bool bBelievesViolent = false;
	bool bBelievesServedTime = false;
	bool bHarmedSelfOrKin = false;
	/** Decayed counts of recent tries (see FDAPickpocketWariness). */
	float MarkWariness = 0.f;
	float ThiefHeat = 0.f;
};

/** The two sides of the contest, factor by factor, for logs, tuning and tests. Thief-side factors are positive when they help. */
struct DASIMULATION_API FDAPickpocketOdds
{
	float Skill = 0.f;
	float Patter = 0.f;
	float Underworld = 0.f;
	float Approach = 0.f;
	float Reach = 0.f;
	float Movement = 0.f;
	float Gear = 0.f;
	float Cover = 0.f;
	float Darkness = 0.f;
	float WeatherCover = 0.f;

	float Watchfulness = 0.f;
	float Distraction = 0.f;
	float Suspicion = 0.f;
	float Wariness = 0.f;
	float PurseCare = 0.f;

	float ThiefTotal = 0.f;
	float MarkTotal = 0.f;
	/** ThiefTotal - MarkTotal. */
	float Margin = 0.f;
	float CleanChance = 0.f;
	float CaughtChance = 0.f;
	/** 1 - Clean - Caught: the hand withdraws and nobody notices. */
	float FumbleChance = 0.f;
	/** Share of the purse a clean lift takes now. */
	float Share = 0.f;
	/** Most coins this thief can take in one lift. */
	int64 MaxCoins = 0;
	/** The Pickpocketing level at which this try would be a coin toss for a clean lift (the skill system's challenge). */
	float Challenge = -1.f;
};

UENUM(BlueprintType)
enum class EDAPickpocketResult : uint8
{
	/** Coins lifted unseen. */
	Clean,
	/** The hand withdrew empty, unnoticed. */
	Fumbled,
	/** Caught in the act: nothing taken, and it is a theft for the law. */
	Caught,
};

/** What one pickpocket try did. */
struct DASIMULATION_API FDAPickpocketOutcome
{
	EDAPickpocketResult Result = EDAPickpocketResult::Fumbled;
	int64 Taken = 0;
	FDAPickpocketOdds Odds;
	/** How much this try teaches (0..1), for the skill system. */
	float LearnWeight = 0.f;

	bool IsCaught() const { return Result == EDAPickpocketResult::Caught; }
};

/** A count that halves every HalfLife seconds: recent tries on a mark, or a thief's heat. */
struct DASIMULATION_API FDAPickpocketWariness
{
	float Value = 0.f;
	double AtSeconds = 0.0;

	float ValueAt(double Now, float HalfLifeSeconds) const;
	void Add(double Now, float Amount, float HalfLifeSeconds);
};

/** Pure pickpocket rules. No actors; unit tested. */
struct DASIMULATION_API FDAPickpocket
{
	/** 0..1 how well the scene is lit, from daylight, the moon (lit share 0..1; elevation in degrees) and town lamps. */
	static float SceneLight(float Daylight, float MoonIllumination, float MoonElevationDegrees, bool bInTown, const FDAPickpocketRules& Rules);

	/** 0..1 how much the weather hides (fog and storm most), blending as it turns. Prison breaks use it too. */
	static float WeatherCover(EDAWeatherState Weather, EDAWeatherState Next, float Blend, const FDAPickpocketRules& Rules);

	/** 0..1 noise of worn armour. */
	static float GearNoise(TConstArrayView<EDAArmourClass> Worn, const FDAPickpocketRules& Rules);

	/** Both sides, the margin and the chances. */
	static FDAPickpocketOdds Judge(const FDAPickpocketContext& Context, const FDAPickpocketRules& Rules);

	/** One try with Roll in 0..1. Below CleanChance is a clean lift; at or above 1 - CaughtChance the hand is caught. */
	static FDAPickpocketOutcome Resolve(const FDAPickpocketContext& Context, float Roll, const FDAPickpocketRules& Rules);

	/** How much wariness a try of this result leaves. */
	static float WarinessFrom(EDAPickpocketResult Result, const FDAPickpocketRules& Rules);
};
