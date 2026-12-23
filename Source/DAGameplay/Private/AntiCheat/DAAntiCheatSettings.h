// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "AntiCheat/DAAntiCheatTypes.h"
#include "Engine/DeveloperSettings.h"
#include "Items/DAWeaponTypes.h"
#include "DAAntiCheatSettings.generated.h"

/** Checks on where a player went. */
USTRUCT()
struct FDAMovementCheckRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Movement")
	bool bEnabled = true;

	/** Ground speed allowed over the movement component's own limit, as a factor. */
	UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "1.0"))
	float SpeedSlack = 1.15f;

	/** Unused distance a player may save up, in seconds at top speed. Covers lag spikes that arrive all at once. */
	UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "0.0", Units = "s"))
	float SpeedBurstSeconds = 0.5f;

	/** Fastest fall allowed. */
	UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "0.0", Units = "cm/s"))
	float MaxFallSpeed = 4500.f;

	/** A jump this long in one server tick, that the server did not make itself, is a teleport. */
	UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "0.0", Units = "cm"))
	float TeleportDistance = 600.f;

	/** Not checked for this long after the server moves the player (respawn, dungeon door, admin). */
	UPROPERTY(EditAnywhere, Category = "Movement", meta = (ClampMin = "0.0", Units = "s"))
	float GraceAfterServerMove = 1.f;

	/** Seconds between the costlier ground and nav mesh probes, per player. Spread out so they never share a tick. */
	UPROPERTY(EditAnywhere, Category = "Movement|Probes", meta = (ClampMin = "0.1", Units = "s"))
	float ProbeIntervalSeconds = 2.f;

	/** This far under the ground counts as fallen through the world. */
	UPROPERTY(EditAnywhere, Category = "Movement|Probes", meta = (ClampMin = "0.0", Units = "cm"))
	float BelowGroundDistance = 300.f;

	/** Standing this far from any nav mesh is odd. Evidence only: player-built walls and roofs have gaps in it. */
	UPROPERTY(EditAnywhere, Category = "Movement|Probes", meta = (ClampMin = "0.0", Units = "cm"))
	float NavMeshTolerance = 250.f;

	/** Probes in a row that must find a player off the nav mesh before it is reported. */
	UPROPERTY(EditAnywhere, Category = "Movement|Probes", meta = (ClampMin = "1"))
	int32 OffNavMeshProbesToReport = 5;
};

/** Checks on hits before they are applied. */
USTRUCT()
struct FDACombatCheckRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Combat")
	bool bEnabled = true;

	/** Added to the weapon's reach plus both bodies' radius. */
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = "0.0", Units = "cm"))
	float ReachSlack = 60.f;

	/** Widest angle between where the attacker faces and a melee target. */
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
	float MaxHitAngle = 100.f;

	/** Farthest back a hit may be judged once positions are rewound for lag. */
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = "0.0", ClampMax = "1.0", Units = "s"))
	float MaxRewindSeconds = 0.2f;

	/** A swing may come this much sooner than the weapon's swing time says, as a factor. 1 = no sooner. */
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float SwingTimeSlack = 0.9f;

	/** Most damage a hit may carry into the hit path, as a factor on the weapon's base damage (heavy attack and skill included). */
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = "1.0"))
	float DamageCeilingFactor = 4.f;

	/** A fixed ceiling for a kind of weapon, on top of the factor. No entry = the factor alone. */
	UPROPERTY(EditAnywhere, Category = "Combat")
	TMap<EDAWeaponKind, float> DamageCeilings;

	/** Report criticals from an attacker whose chance of one is 0. Skipped while d20 rolls are on: a natural 20 always crits. */
	UPROPERTY(EditAnywhere, Category = "Combat")
	bool bCatchImpossibleCrits = true;
};

/** Checks on items, coins and orders. */
USTRUCT()
struct FDAEconomyCheckRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Economy")
	bool bEnabled = true;

	/** Look for one marked item in two places. */
	UPROPERTY(EditAnywhere, Category = "Economy")
	bool bCatchDuplicateItems = true;

	/** Check that every craft burned its materials before anything was made. */
	UPROPERTY(EditAnywhere, Category = "Economy")
	bool bCheckCraftBurn = true;

	/** Report an order priced this many times over or under the region's usual price. */
	UPROPERTY(EditAnywhere, Category = "Economy", meta = (ClampMin = "1.0"))
	float OrderPriceFactor = 50.f;

	/** Report more orders than this from one player in a minute. */
	UPROPERTY(EditAnywhere, Category = "Economy", meta = (ClampMin = "1"))
	int32 MaxOrdersPerMinute = 60;

	/** Report one player gaining more coin than this in an hour, from everything together. 0 = never. */
	UPROPERTY(EditAnywhere, Category = "Economy", meta = (ClampMin = "0"))
	int64 CoinsPerHourToReport = 0;
};

/** Limits on what a client may send. */
USTRUCT()
struct FDARequestCheckRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Requests")
	bool bEnabled = true;

	/** Requests a second, for each kind of request that has no limit of its own below. */
	UPROPERTY(EditAnywhere, Category = "Requests", meta = (ClampMin = "0.1"))
	float DefaultPerSecond = 10.f;

	/** How many may come at once after a quiet spell. */
	UPROPERTY(EditAnywhere, Category = "Requests", meta = (ClampMin = "1.0"))
	float DefaultBurst = 20.f;

	/** Requests a second by RPC name, such as ServerMoveItem. */
	UPROPERTY(EditAnywhere, Category = "Requests")
	TMap<FName, float> PerSecondByRequest;

	/** Dropped requests in a minute before it is reported. */
	UPROPERTY(EditAnywhere, Category = "Requests", meta = (ClampMin = "1"))
	int32 DropsPerMinuteToReport = 100;
};

/** When one rolling score is worth a look. */
USTRUCT()
struct FDAAnomalyRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Anomalies")
	bool bEnabled = true;

	/** Outcomes needed before the score means anything. */
	UPROPERTY(EditAnywhere, Category = "Anomalies", meta = (ClampMin = "1"))
	int32 MinSamples = 200;

	/** Report at this many standard deviations above what was expected. */
	UPROPERTY(EditAnywhere, Category = "Anomalies", meta = (ClampMin = "1.0"))
	float ReportScore = 6.f;

	/** After this many more outcomes, an old one counts half. */
	UPROPERTY(EditAnywhere, Category = "Anomalies", meta = (ClampMin = "1.0"))
	float HalfLifeSamples = 1000.f;
};

/**
 * Project Settings > Game > DarkAge Anti-Cheat. Saved to Config/DefaultGame.ini.
 * Private to DAGameplay (its DeveloperSettings dependency is private); other modules ask UDAAntiCheatSubsystem.
 *
 * NOT READ YET, except Report Capacity: the checks are stubs (Docs/TDD/19-AntiCheat.md). Every number is a proposal.
 * DefaultGame.ini ships to players and this repository is public, so set live values in the server's own Game.ini.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Anti-Cheat"))
class UDAAntiCheatSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Start with Observe on real play, and only then Enforce. */
	UPROPERTY(Config, EditAnywhere, Category = "General")
	EDAAntiCheatMode Mode = EDAAntiCheatMode::Off;

	/** Reports kept in memory. The oldest are replaced first. Read when the world starts. */
	UPROPERTY(Config, EditAnywhere, Category = "General", meta = (ClampMin = "1", ClampMax = "65536"))
	int32 ReportCapacity = 1024;

	/** Most reports kept from one player in a minute, so a cheater can't flush out everybody else's. */
	UPROPERTY(Config, EditAnywhere, Category = "General", meta = (ClampMin = "1"))
	int32 ReportsPerPlayerPerMinute = 20;

	/** Share of the server's tick the checks may use. Over it, the ground and nav mesh probes are put off first. */
	UPROPERTY(Config, EditAnywhere, Category = "General", meta = (ClampMin = "0.1", ClampMax = "100.0", Units = "Percent"))
	float TickBudgetPercent = 2.f;

	UPROPERTY(Config, EditAnywhere, Category = "Movement", meta = (ShowOnlyInnerProperties))
	FDAMovementCheckRules Movement;

	UPROPERTY(Config, EditAnywhere, Category = "Combat", meta = (ShowOnlyInnerProperties))
	FDACombatCheckRules Combat;

	UPROPERTY(Config, EditAnywhere, Category = "Economy", meta = (ShowOnlyInnerProperties))
	FDAEconomyCheckRules Economy;

	UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ShowOnlyInnerProperties))
	FDARequestCheckRules Requests;

	UPROPERTY(Config, EditAnywhere, Category = "Anomalies")
	FDAAnomalyRule PvPWinRate;

	UPROPERTY(Config, EditAnywhere, Category = "Anomalies")
	FDAAnomalyRule RangedHitRate;

	UPROPERTY(Config, EditAnywhere, Category = "Anomalies")
	FDAAnomalyRule ParryRate;

	UPROPERTY(Config, EditAnywhere, Category = "Anomalies")
	FDAAnomalyRule GatherRate;

	UPROPERTY(Config, EditAnywhere, Category = "Anomalies")
	FDAAnomalyRule CraftQualityLuck;

	UPROPERTY(Config, EditAnywhere, Category = "Anomalies")
	FDAAnomalyRule SkillGainRate;

	static const UDAAntiCheatSettings& Get() { return *GetDefault<UDAAntiCheatSettings>(); }
};
