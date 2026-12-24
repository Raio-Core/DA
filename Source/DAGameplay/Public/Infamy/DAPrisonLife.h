// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAPrisonLife.generated.h"

/**
 * Life inside, as contests and curves rather than flat chances: breaking out, gambling at the tables, and how much a
 * day's work is worth. Each takes the prisoner's skills, gear, health, record and standing, the site, the guards,
 * the light and weather, and what has happened lately, and runs the margin through smooth curves. Every weight is
 * here to tune. Pure; the infamy subsystem gathers the context on the server and rolls.
 *
 * Units: each factor adds "points" to one side, as for pickpocketing (FDAPickpocketRules). Placeholder numbers.
 */

/** How a prisoner tries to get out. Each way leans on different skills and tools, and some are violent. */
UENUM(BlueprintType)
enum class EDAEscapeMethod : uint8
{
	/** Work the cell lock (Lockpicking; a bone pick helps). */
	Locks UMETA(DisplayName = "Pick the locks"),
	/** Over the wall at a blind spot (Acrobatics; darkness matters most). */
	Wall UMETA(DisplayName = "Over the wall"),
	/** Lift the warder's keys (Pickpocketing; a crowd at mealtime helps). */
	Keys UMETA(DisplayName = "Lift the keys"),
	/** Fight past the guards (Brawling; a shiv helps). Caught, it is assault as well. */
	Force UMETA(DisplayName = "Fight your way out"),
};

/** One way out: which skills carry it, what helps, and how hard it is. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEscapeMethodRules
{
	GENERATED_BODY()

	/** Points against, on top of the site's security. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape")
	float Difficulty = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape")
	FName PrimarySkill;

	/** Points from the primary skill at full mastery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape", meta = (ClampMin = "0.0"))
	float PrimaryPoints = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape")
	FName SecondarySkill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape", meta = (ClampMin = "0.0"))
	float SecondaryPoints = 1.5f;

	/** An item in the bags that helps (a pick, a shiv). None = no tool. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape")
	FName ToolItem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape", meta = (ClampMin = "0.0"))
	float ToolPoints = 1.5f;

	/** How much darkness and weather help this way, and how much a crowd of other prisoners does (0..2, 1 = normal). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float DarknessScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float CrowdScale = 1.f;

	/** Caught at it is assault as well as a failed escape. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape")
	bool bViolent = false;
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEscapeRules
{
	GENERATED_BODY()

	FDAEscapeRules();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape")
	TMap<EDAEscapeMethod, FDAEscapeMethodRules> Methods;

	/** Skill levels are read as mastery out of this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape", meta = (ClampMin = "2"))
	int32 SkillLevelScale = 100;

	/** Points against for the walls themselves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Site")
	float JailSecurity = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Site")
	float PrisonSecurity = 4.f;

	/** Points at most from guards nearby, approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Site", meta = (ClampMin = "0.0"))
	float GuardsPoints = 2.5f;

	/** Points at most from other prisoners about (noise and bodies to hide behind), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Site", meta = (ClampMin = "0.0"))
	float CrowdPoints = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Site", meta = (ClampMin = "0.1"))
	float CrowdScale = 6.f;

	/** Points in full darkness, and in the thickest weather (fog, storm), each scaled by the method. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Site", meta = (ClampMin = "0.0"))
	float DarknessPoints = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Site", meta = (ClampMin = "0.0"))
	float WeatherPoints = 1.f;

	/** Points at most from knowing the routine: online time already served, approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "0.0"))
	float RoutinePoints = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "1.0", Units = "s"))
	float RoutineSeconds = 1800.f;

	/** Points at most from underworld standing (friends inside), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "0.0"))
	float UnderworldPoints = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "0.1"))
	float UnderworldScale = 10.f;

	/** Points lost at no health left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "0.0"))
	float InjuryPoints = 2.f;

	/** Points lost at a heavy load (HeavyLoad), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "0.0"))
	float LoadPoints = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "0.1"))
	float HeavyLoad = 40.f;

	/** Points against per infamy tier above Clean: notorious prisoners are watched. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "0.0"))
	float InfamyTierPoints = 0.5f;

	/** Points against at most for a record of breaks (the guards know the face), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "0.0"))
	float RecordPoints = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Prisoner", meta = (ClampMin = "0.1"))
	float RecordScale = 3.f;

	/** Points against at most from the guards' alertness after recent tries, approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Guards", meta = (ClampMin = "0.0"))
	float AlertnessPoints = 3.f;

	/** Online seconds for the guards' alertness to halve. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Guards", meta = (ClampMin = "1.0", Units = "s"))
	float AlertnessHalfLifeSeconds = 600.f;

	/** Alertness a caught try leaves, and an abandoned one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Guards", meta = (ClampMin = "0.0"))
	float AlertFromCaught = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Guards", meta = (ClampMin = "0.0"))
	float AlertFromAborted = 0.4f;

	/** Spam guard between tries, in seconds. Not an odds rule. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Guards", meta = (ClampMin = "0.0", Units = "s"))
	float MinSecondsBetweenTries = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Curves", meta = (ClampMin = "0.05"))
	float Steepness = 1.f;

	/** Margin where getting out is a coin toss, and where being caught is (kept at or below). Between: you back off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Curves")
	float EscapeMidpoint = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Curves")
	float CaughtMidpoint = -1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Curves", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float MinCaught = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Curves", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxEscape = 0.9f;

	/** Caught: share of the original sentence added, from a near miss to a botch (smooth in the margin). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Consequences", meta = (ClampMin = "0.0"))
	float MinExtraShare = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Consequences", meta = (ClampMin = "0.0"))
	float MaxExtraShare = 0.5f;

	/** Caught carrying contraband: this much more of the original sentence. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Consequences", meta = (ClampMin = "0.0"))
	float ContrabandExtraShare = 0.1f;

	/** Out: underworld standing, more for a break against long odds (up to 1 + HardWonBonus times). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Consequences", meta = (ClampMin = "0.0"))
	float EscapeStanding = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Consequences", meta = (ClampMin = "0.0"))
	float HardWonBonus = 1.f;

	/** How much a try teaches the method's primary skill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Learning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AbortedTeaches = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape|Learning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CaughtTeaches = 0.75f;

	const FDAEscapeMethodRules* FindMethod(EDAEscapeMethod Method) const { return Methods.Find(Method); }
};

/** Everything one break is judged on. Built on the server; never from anything a client sends but the method. */
struct DAGAMEPLAY_API FDAEscapeContext
{
	EDAEscapeMethod Method = EDAEscapeMethod::Locks;
	bool bPrison = false;
	int32 PrimaryLevel = 1;
	int32 SecondaryLevel = 1;
	bool bHasTool = false;
	bool bCarryingContraband = false;
	/** 0..1 */
	float HealthFraction = 1.f;
	float CarriedWeight = 0.f;
	/** Infamy tier as a number (0 = Clean). */
	int32 InfamyTier = 0;
	float UnderworldStanding = 0.f;
	int32 PastEscapes = 0;
	int32 PastFailedEscapes = 0;
	/** Online seconds served on this sentence. */
	float SecondsServed = 0.f;
	/** Decayed alertness of the guards (FDASentence::GuardAlertness). */
	float GuardAlertness = 0.f;
	int32 GuardsNearby = 0;
	int32 PrisonersNearby = 0;
	/** 0 dark .. 1 bright; 0 clear .. 1 thickest weather. */
	float Light = 1.f;
	float WeatherCover = 0.f;
	/** The placed site's own security, on top of the kind's walls. */
	float SiteSecurity = 0.f;
};

UENUM(BlueprintType)
enum class EDAEscapeOutcomeKind : uint8
{
	Escaped,
	/** Backed off before anyone saw: nothing gained, the guards a little warier. */
	Aborted,
	Caught,
};

/** Both sides of a break, factor by factor, and the chances. */
struct DAGAMEPLAY_API FDAEscapeOdds
{
	float Skill = 0.f;
	float Tool = 0.f;
	float Routine = 0.f;
	float Friends = 0.f;
	float Body = 0.f;
	float Cover = 0.f;
	float Walls = 0.f;
	float Guards = 0.f;
	float Watched = 0.f;
	float Margin = 0.f;
	float EscapeChance = 0.f;
	float CaughtChance = 0.f;
	float AbortChance = 0.f;
	/** The primary skill level that makes getting out a coin toss: the skill system's challenge. */
	float Challenge = -1.f;
};

struct DAGAMEPLAY_API FDAEscapeResolution
{
	EDAEscapeOutcomeKind Kind = EDAEscapeOutcomeKind::Aborted;
	FDAEscapeOdds Odds;
	/** Caught: share of the original sentence to add. */
	float ExtraShare = 0.f;
	/** Out: underworld standing earned. */
	float StandingEarned = 0.f;
	/** Alertness the try leaves with the guards. */
	float Alertness = 0.f;
	float LearnWeight = 0.f;
	/** Caught at a violent method: assault too. */
	bool bAssault = false;
};

/** Gambling at the prison tables. A coin sink by design: the curve's ceiling stays below even money. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGamblingRules
{
	GENERATED_BODY()

	/** Largest stake on one throw or hand, in coins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "1"))
	int32 MaxWager = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "2"))
	int32 SkillLevelScale = 100;

	/** Points from Gambling at full mastery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0"))
	float GamblingPoints = 4.f;

	/** Points from Pickpocketing at full mastery, as sleight of hand (a share without dice, full with them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0"))
	float SleightPoints = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SleightWithoutDice = 0.35f;

	/** Points from loaded dice. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0"))
	float LoadedDicePoints = 1.5f;

	/** Points at most from underworld standing (nobody cheats a known name), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0"))
	float UnderworldPoints = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.1"))
	float UnderworldScale = 10.f;

	/** How sharp the other players are, in points against: jail has drunks, prison has card sharps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling")
	float JailTable = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling")
	float PrisonTable = 2.5f;

	/** Points lost to nerves when the stake is a big share of the purse (smooth in stake / purse). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0"))
	float NervesPoints = 1.f;

	/** Points against at most from a winning streak (sharper players and watchful eyes come to your table). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0"))
	float StreakPoints = 1.5f;

	/** Online seconds for the streak to halve. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "1.0", Units = "s"))
	float StreakHalfLifeSeconds = 900.f;

	/** Points lost at no health left (a battered player plays badly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0"))
	float InjuryPoints = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.05"))
	float Steepness = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling")
	float WinMidpoint = 0.f;

	/** The win curve runs from MinWin to MaxWin. MaxWin is held below 0.5 so the tables never mint coin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0", ClampMax = "0.49"))
	float MinWin = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0", ClampMax = "0.49"))
	float MaxWin = 0.47f;

	/** Cheating (loaded dice) can be spotted: midpoint of the spotted curve on the cheat margin (sleight against the table). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling|Cheating")
	float SpottedMidpoint = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling|Cheating", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinSpotted = 0.02f;

	/** Spotted: underworld standing lost, and the dice are taken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling|Cheating", meta = (ClampMin = "0.0"))
	float SpottedStandingLoss = 2.f;

	/** Underworld standing per wager at the full MaxWager (less for small stakes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0"))
	float UnderworldPerWager = 0.1f;

	/** How much one win adds to the streak. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0"))
	float StreakPerWin = 1.f;

	/** How much a lost hand teaches against a won one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LossTeaches = 0.6f;
};

struct DAGAMEPLAY_API FDAWagerContext
{
	bool bPrison = false;
	int64 Stake = 0;
	/** Coins in the purse before the stake left. */
	int64 Purse = 0;
	int32 GamblingLevel = 1;
	int32 PickpocketLevel = 1;
	bool bLoadedDice = false;
	float UnderworldStanding = 0.f;
	/** Decayed streak (FDASentence::WinStreak). */
	float Streak = 0.f;
	float HealthFraction = 1.f;
};

struct DAGAMEPLAY_API FDAWagerOdds
{
	float Margin = 0.f;
	float WinChance = 0.f;
	/** Only with loaded dice: chance the table spots it. */
	float SpottedChance = 0.f;
	float Challenge = -1.f;
};

struct DAGAMEPLAY_API FDAWagerResolution
{
	FDAWagerOdds Odds;
	bool bWon = false;
	bool bSpotted = false;
	/** Paid back: stake and as much again on a win, nothing otherwise. */
	int64 Payout = 0;
	float StandingChange = 0.f;
	float StreakAdded = 0.f;
	float LearnWeight = 0.f;
};

/** How much an hour at a prison activity is worth: skill, fatigue, health, the guards' view, contacts. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPrisonLabourRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "2"))
	int32 SkillLevelScale = 100;

	/** Output of a novice and of a master at the activity's skill (1 = the activity's listed rates). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "0.0"))
	float NoviceOutput = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "0.0"))
	float MasterOutput = 1.6f;

	/** Output sinks toward this share after long unbroken hours at one activity, halving the gap every FatigueHalfLife. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FatigueFloor = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "60.0", Units = "s"))
	float FatigueHalfLifeSeconds = 3600.f;

	/** Output at no health left (scales up to 1 at full health). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float InjuredOutput = 0.5f;

	/** Guards credit a troublemaker's honest work less: output / (1 + this * alertness). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "0.0"))
	float AlertnessPenalty = 0.75f;

	/** Underworld activities go further with a name: up to 1 + this, approached smoothly with standing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "0.0"))
	float ContactsBoost = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "0.1"))
	float ContactsScale = 10.f;

	/** Seconds at an activity between skill lessons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "1.0", Units = "s"))
	float SecondsPerLesson = 60.f;
};

struct DAGAMEPLAY_API FDALabourContext
{
	int32 SkillLevel = 1;
	/** Unbroken online seconds at this activity. */
	float SecondsAtIt = 0.f;
	float HealthFraction = 1.f;
	float GuardAlertness = 0.f;
	float UnderworldStanding = 0.f;
	/** Honest labour (cuts time) rather than underworld business (builds standing). */
	bool bHonestWork = true;
};

/** What a prisoner's surroundings are like, from systems the justice code can't see (sky, weather, NPC guards). */
struct DAGAMEPLAY_API FDAPrisonScene
{
	/** 0 dark .. 1 bright. */
	float Light = 1.f;
	/** 0 clear .. 1 thickest weather (fog, storm). */
	float WeatherCover = 0.f;
	int32 Guards = 0;
	int32 Prisoners = 0;
};

/** Pure prison rules. No actors; unit tested. */
struct DAGAMEPLAY_API FDAPrisonLife
{
	static FDAEscapeOdds JudgeEscape(const FDAEscapeContext& Context, const FDAEscapeRules& Rules);
	/** Roll in 0..1: below EscapeChance out, at or above 1 - CaughtChance caught, between backed off. */
	static FDAEscapeResolution ResolveEscape(const FDAEscapeContext& Context, float Roll, const FDAEscapeRules& Rules);

	static FDAWagerOdds JudgeWager(const FDAWagerContext& Context, const FDAGamblingRules& Rules);
	/** WinRoll and SpotRoll in 0..1. Spotted cheating loses the stake whatever the dice said. */
	static FDAWagerResolution ResolveWager(const FDAWagerContext& Context, float WinRoll, float SpotRoll, const FDAGamblingRules& Rules);

	/** Multiplier on an activity's listed rates (time cut, standing) for an hour like this one. */
	static float LabourOutput(const FDALabourContext& Context, const FDAPrisonLabourRules& Rules);

	/** Value after Seconds of halving every HalfLife. */
	static float Decay(float Value, float Seconds, float HalfLifeSeconds);
};
