// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAServerBudgetSettings.generated.h"

/**
 * Rough server cost targets, so a slow system shows up the week it lands instead of at launch.
 * Project Settings > DarkAge Server Budgets. Why these numbers: Docs/TDD/27-Server-Budgets-and-Profiling.md.
 *
 * Nothing here changes gameplay. The numbers are read by the DA.Perf automation tests, by the warning the NPC
 * simulation logs when one frame of it runs long, and by the da.Perf.Budgets console command.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Server Budgets"))
class DAGAMEPLAY_API UDAServerBudgetSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAServerBudgetSettings();

	// --- The load one dedicated server is sized for ---

	/** Players online on one server at once. */
	UPROPERTY(Config, EditAnywhere, Category = "Target Load", meta = (ClampMin = "1"))
	int32 TargetPlayers = 100;

	/** Living NPC records in the actor-free simulation (the whole world, not only the ones near players). */
	UPROPERTY(Config, EditAnywhere, Category = "Target Load", meta = (ClampMin = "1"))
	int32 TargetSimNpcs = 5000;

	/** Server frames per second the frame budget is worked out from (NetServerMaxTickRate). */
	UPROPERTY(Config, EditAnywhere, Category = "Target Load", meta = (ClampMin = "1", Units = "Hz"))
	int32 ServerTickRate = 30;

	// --- Game thread time on the server ---

	/** Average game-thread time per server frame at the target load. 1000 / ServerTickRate is the hard ceiling; this leaves headroom. */
	UPROPERTY(Config, EditAnywhere, Category = "Frame", meta = (ClampMin = "0.1", Units = "ms"))
	float ServerFrameBudgetMs = 20.f;

	/** One fixed NPC simulation step (needs, actions, gossip) per 1000 living NPCs. A step runs every 15 real seconds at 4:1. */
	UPROPERTY(Config, EditAnywhere, Category = "Frame", meta = (ClampMin = "0.01", Units = "ms"))
	float NpcSimStepMsPer1000Npcs = 0.8f;

	/** The NPC simulation's whole frame (steps, food sharing, market visits). Past this the server logs a warning, at most once a minute. */
	UPROPERTY(Config, EditAnywhere, Category = "Frame", meta = (ClampMin = "0.1", Units = "ms"))
	float NpcSimFrameWarnMs = 8.f;

	/** One relevance check of the NPC body (proxy) subsystem: who is near which player, spawn and despawn. */
	UPROPERTY(Config, EditAnywhere, Category = "Frame", meta = (ClampMin = "0.01", Units = "ms"))
	float NpcBodyRelevanceMs = 0.5f;

	/** One pass of a timer-driven livelihood system (farms, hirelings, perishables, battles). */
	UPROPERTY(Config, EditAnywhere, Category = "Frame", meta = (ClampMin = "0.01", Units = "ms"))
	float LivelihoodPassMs = 2.f;

	/** The game-thread part of one world autosave (gathering and writing the sections). */
	UPROPERTY(Config, EditAnywhere, Category = "Frame", meta = (ClampMin = "1", Units = "ms"))
	float AutosaveHitchMs = 50.f;

	// --- Network ---

	/** Average bytes per second sent to one player in a busy town. */
	UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (ClampMin = "100"))
	int32 ReplicationBytesPerSecondPerPlayer = 8000;

	/** Short peak per player in a large fight or siege. */
	UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (ClampMin = "100"))
	int32 ReplicationPeakBytesPerSecondPerPlayer = 16000;

	// --- Player state update rate (UDAPlayerNetRateSubsystem) ---

	/**
	 * Send the player state less often while nothing happens to its abilities, effects or attributes. The player state
	 * carries the ability system and fifteen components, so it is the most expensive actor each player has.
	 * Off: every player state stays at PlayerStateActiveRate.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Network|Player State")
	bool bAdaptPlayerStateRate = true;

	/** Updates per second while the player is doing something. 30 matches the server's 30 Hz tick, which already capped the old 100. */
	UPROPERTY(Config, EditAnywhere, Category = "Network|Player State", meta = (ClampMin = "1", Units = "Hz"))
	float PlayerStateActiveRate = 30.f;

	/** Updates per second while idle. Any ability, effect or attribute change sends at once and goes back to the active rate. */
	UPROPERTY(Config, EditAnywhere, Category = "Network|Player State", meta = (ClampMin = "1", Units = "Hz"))
	float PlayerStateIdleRate = 10.f;

	/** Seconds with no ability, effect or attribute change before a player state drops to the idle rate. */
	UPROPERTY(Config, EditAnywhere, Category = "Network|Player State", meta = (ClampMin = "0.5", Units = "s"))
	float PlayerStateIdleAfterSeconds = 5.f;

	// --- The DA.Perf automation tests ---

	/** Run the DA.Perf tests in a normal "DA." run. -DANoPerfTests on the command line skips them for one run. */
	UPROPERTY(Config, EditAnywhere, Category = "Perf Tests")
	bool bRunPerfTests = true;

	/** NPCs DA.Perf.ServerSimBudget simulates. The budget scales with it, so a smaller number only makes the test faster. */
	UPROPERTY(Config, EditAnywhere, Category = "Perf Tests", meta = (ClampMin = "10"))
	int32 PerfTestNpcs = 2000;

	/** Simulation steps DA.Perf.ServerSimBudget times (120 steps = two sim hours = 30 real seconds of server time). */
	UPROPERTY(Config, EditAnywhere, Category = "Perf Tests", meta = (ClampMin = "10"))
	int32 PerfTestSteps = 120;

	/** The test machine runs the editor and other work: the test passes up to this many times the budget. */
	UPROPERTY(Config, EditAnywhere, Category = "Perf Tests", meta = (ClampMin = "1.0"))
	float PerfTestSlack = 1.5f;

	/** Budget for one NPC simulation step with NpcCount living NPCs. */
	float GetNpcSimStepBudgetMs(int32 NpcCount) const;

	/** Game-thread time one server frame can take before the tick rate drops. */
	float GetServerFrameCeilingMs() const { return 1000.f / static_cast<float>(FMath::Max(1, ServerTickRate)); }

	/** Update rate for a player state whose last ability, effect or attribute change was SecondsSinceActivity ago. */
	float GetPlayerStateNetRate(double SecondsSinceActivity) const;

	/** False when bRunPerfTests is off or -DANoPerfTests is on the command line. */
	bool ShouldRunPerfTests() const;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
