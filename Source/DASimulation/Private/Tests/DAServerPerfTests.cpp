// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// DA.Perf: the server cost budgets in Project Settings > DarkAge Server Budgets, checked against the actor-free
// NPC simulation. See Docs/TDD/27-Server-Budgets-and-Profiling.md.
//
// Run:  UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Perf;Quit" -unattended -nullrhi -nosound
// Skip: add -DANoPerfTests to the command line for one run, or turn off Run Perf Tests in the settings. A skipped
//       test passes and says it was skipped. Debug builds always skip: their timings mean nothing.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcSharing.h"
#include "DANpcSimTestData.h"
#include "DANpcSocial.h"
#include "HAL/PlatformTime.h"
#include "Performance/DAServerBudgetSettings.h"

namespace DAServerPerfTests
{
	constexpr EAutomationTestFlags PerfFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** NPCs per village. Gossip, food sharing and witnesses all work region by region, so village size sets their cost. */
	constexpr int32 PerfVillageSize = 50;

	/**
	 * A world of baker villages run the way UDANpcSimulationSubsystem::Tick runs it: fixed 60 sim s steps, memories and
	 * gossip after each step, food sharing once per server frame that stepped (here every step, the server's normal case).
	 * Families, a crime per village and a few deaths keep the memory and grief paths busy.
	 */
	struct FPerfWorld
	{
		DANpcSimulationTests::FTestWorldData Data;
		FDANpcSimulation Sim;
		FDANpcSocialSystem Social;
		FDANpcSocialRules Rules;
		FDANpcSimContext SimContext;
		TArray<FDANpcId> Ids;
		TArray<FDANpcEvent> Events;

		explicit FPerfWorld(int32 NpcCount)
			: SimContext(Data.Context())
		{
			UDANpcArchetype* Archetype = DANpcSimulationTests::AddBaker(Data);
			Archetype->Rest = FDANeedRule(0.05f, 1.f, 0.25f);
			Archetype->Safety = FDANeedRule(0.02f, 1.f, 0.3f);
			Archetype->InventorySlots = 6;
			Archetype->WorkRecipes.Add(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, DANpcSimulationTests::Bake));
			Archetype->bWorksShifts = true;
			Archetype->ShiftStartHour = 7.f;
			Archetype->ShiftEndHour = 18.f;
			Archetype->ShiftBlockSimHours = 2.f;
			// Start at 8 in the morning, inside the shift, so the run times work, crafting and eating, not sleep.
			SimContext.CalendarOffsetSeconds = 8.0 * DANpcSimulationTests::Hour;

			Ids.Reserve(NpcCount);
			for (int32 NpcIndex = 0; NpcIndex < NpcCount; ++NpcIndex)
			{
				const int32 Village = NpcIndex / PerfVillageSize;
				FDANpcSpawnParams Params = DANpcSimulationTests::BakerParams(
					{ FDAItemAmount(DANpcSimulationTests::Flour, 4 + NpcIndex % 7), FDAItemAmount(DANpcSimulationTests::Bread, NpcIndex % 3) });
				Params.HomeRegion = MakeVillageRegion(Village);
				Params.HomeLocation = FVector(Village * 20000.0 + (NpcIndex % 10) * 300.0, ((NpcIndex % PerfVillageSize) / 10) * 300.0, 0.0);
				Params.DisplayName = FString::Printf(TEXT("Perf NPC %d"), NpcIndex);
				Ids.Add(Sim.AddNpc(SimContext, Params));
			}
			// Families of four: two parents, two children who are siblings.
			for (int32 First = 0; First + 3 < Ids.Num(); First += 4)
			{
				Sim.LinkSpouses(Ids[First], Ids[First + 1]);
				Sim.LinkParentChild(Ids[First], Ids[First + 2]);
				Sim.LinkParentChild(Ids[First + 1], Ids[First + 2]);
				Sim.LinkParentChild(Ids[First], Ids[First + 3]);
				Sim.LinkParentChild(Ids[First + 1], Ids[First + 3]);
				Sim.LinkSiblings(Ids[First + 2], Ids[First + 3]);
			}
			// One witnessed crime per village, so gossip has stories to pass on from the first tick.
			for (int32 First = 0; First < Ids.Num(); First += PerfVillageSize)
			{
				const FDANpcRecord* Victim = Sim.FindNpc(Ids[First]);
				FDANpcFact Fact;
				Fact.Kind = EDAFactKind::Robbed;
				Fact.Actor = FDAPersonRef::FromPlayer(1 + First);
				Fact.Target = FDAPersonRef::FromNpc(Ids[First]);
				Fact.Region = Victim ? Victim->HomeRegion : NAME_None;
				Fact.Location = Victim ? Victim->HomeLocation : FVector::ZeroVector;
				Fact.SimTime = 0.0;
				Fact.Severity = 2.f;
				Social.ReportIncident(Sim, Rules, Fact);
			}
		}

		static FName MakeVillageRegion(int32 Village)
		{
			return FName(*FString::Printf(TEXT("Region_Perf%03d"), Village));
		}

		/** One server step, as the subsystem runs it. */
		void RunServerStep()
		{
			Events.Reset();
			Sim.Step(SimContext, DANpcSimulationTests::Step, &Events);
			Social.HandleEvents(Sim, Rules, Events);
			Social.Advance(Sim, Rules, DANpcSimulationTests::Step);
			FDANpcSharing::ShareFood(Data, Data, Sim);
		}

		/** A death in every village, as a raid or a hunt would cause: grief and a fact for the relatives. */
		void KillOnePerVillage(int32 Offset)
		{
			Events.Reset();
			for (int32 First = Offset; First < Ids.Num(); First += PerfVillageSize)
			{
				Sim.KillNpc(Ids[First], EDANpcDeathCause::Killed, &Events);
			}
			Social.HandleEvents(Sim, Rules, Events);
		}
	};

	/** Milliseconds at the given share (0..1) of a sorted list. */
	double Percentile(const TArray<double>& SortedMs, double Share)
	{
		if (SortedMs.IsEmpty())
		{
			return 0.0;
		}
		const int32 At = FMath::Clamp(FMath::CeilToInt32(Share * SortedMs.Num()) - 1, 0, SortedMs.Num() - 1);
		return SortedMs[At];
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAServerBudgetsConsistentTest, "DA.Perf.BudgetsAreConsistent", DAServerPerfTests::PerfFlags)
bool FDAServerBudgetsConsistentTest::RunTest(const FString& Parameters)
{
	// No timing here, so it always runs: the budgets themselves must add up.
	const UDAServerBudgetSettings* Budgets = GetDefault<UDAServerBudgetSettings>();
	TestTrue(TEXT("The frame budget leaves headroom under the tick rate's ceiling"), Budgets->ServerFrameBudgetMs < Budgets->GetServerFrameCeilingMs());
	TestTrue(TEXT("A step at the target NPC count fits under the slow-frame warning"),
		Budgets->GetNpcSimStepBudgetMs(Budgets->TargetSimNpcs) <= Budgets->NpcSimFrameWarnMs);
	TestTrue(TEXT("The slow-frame warning fires before the NPC sim could take the whole frame budget"),
		Budgets->NpcSimFrameWarnMs < Budgets->ServerFrameBudgetMs);
	TestTrue(TEXT("Peak replication is at least the average"),
		Budgets->ReplicationPeakBytesPerSecondPerPlayer >= Budgets->ReplicationBytesPerSecondPerPlayer);
	TestEqual(TEXT("Step budget scales with the NPC count"), Budgets->GetNpcSimStepBudgetMs(2000), 2.f * Budgets->GetNpcSimStepBudgetMs(1000));
	TestEqual(TEXT("No NPCs, no step budget"), Budgets->GetNpcSimStepBudgetMs(0), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAServerSimBudgetTest, "DA.Perf.ServerSimBudget", DAServerPerfTests::PerfFlags)
bool FDAServerSimBudgetTest::RunTest(const FString& Parameters)
{
	const UDAServerBudgetSettings* Budgets = GetDefault<UDAServerBudgetSettings>();
	if (!Budgets->ShouldRunPerfTests())
	{
		AddInfo(TEXT("Skipped: perf tests are off (-DANoPerfTests or Project Settings > DarkAge Server Budgets)."));
		return true;
	}
#if UE_BUILD_DEBUG
	AddInfo(TEXT("Skipped: Debug build, timings would mean nothing. Run it in Development."));
	return true;
#else
	const int32 NpcCount = FMath::Max(10, Budgets->PerfTestNpcs);
	const int32 TimedSteps = FMath::Max(10, Budgets->PerfTestSteps);
	constexpr int32 WarmupSteps = 10;

	const double BuildStart = FPlatformTime::Seconds();
	DAServerPerfTests::FPerfWorld World(NpcCount);
	const double BuildMs = (FPlatformTime::Seconds() - BuildStart) * 1000.0;

	// Warm up first: the first steps fill caches and grow arrays, which a live server did long ago.
	for (int32 Warm = 0; Warm < WarmupSteps; ++Warm)
	{
		World.RunServerStep();
	}

	TArray<double> StepMs;
	StepMs.Reserve(TimedSteps);
	for (int32 Timed = 0; Timed < TimedSteps; ++Timed)
	{
		if (Timed == TimedSteps / 3 || Timed == 2 * TimedSteps / 3)
		{
			World.KillOnePerVillage(1 + Timed % 7);
		}
		const double StepStart = FPlatformTime::Seconds();
		World.RunServerStep();
		StepMs.Add((FPlatformTime::Seconds() - StepStart) * 1000.0);
	}

	double TotalMs = 0.0;
	for (const double Ms : StepMs)
	{
		TotalMs += Ms;
	}
	const double MeanMs = TotalMs / StepMs.Num();
	StepMs.Sort();
	const double P95Ms = DAServerPerfTests::Percentile(StepMs, 0.95);
	const double MaxMs = StepMs.Last();
	const double BudgetMs = Budgets->GetNpcSimStepBudgetMs(NpcCount);
	const double AllowedMs = BudgetMs * FMath::Max(1.f, Budgets->PerfTestSlack);
	const int32 Alive = World.Sim.NumAlive();

	AddInfo(FString::Printf(TEXT("%d NPCs in %d villages (%d alive at the end), %d timed steps after %d warm-up; built in %.0f ms."),
		NpcCount, FMath::DivideAndRoundUp(NpcCount, DAServerPerfTests::PerfVillageSize), Alive, TimedSteps, WarmupSteps, BuildMs));
	AddInfo(FString::Printf(TEXT("Step: mean %.3f ms, p95 %.3f ms, worst %.3f ms. Budget %.3f ms (%.2f ms per 1000 NPCs), allowed %.3f ms with slack x%.2f."),
		MeanMs, P95Ms, MaxMs, BudgetMs, Budgets->NpcSimStepMsPer1000Npcs, AllowedMs, Budgets->PerfTestSlack));
	AddInfo(FString::Printf(TEXT("At the target of %d NPCs that is about %.2f ms per step (budget %.2f ms)."),
		Budgets->TargetSimNpcs, MeanMs * Budgets->TargetSimNpcs / NpcCount, Budgets->GetNpcSimStepBudgetMs(Budgets->TargetSimNpcs)));

	TestTrue(TEXT("Most NPCs are still alive, so the run timed a working world, not a graveyard"), Alive >= NpcCount * 9 / 10);
	TestTrue(*FString::Printf(TEXT("Mean NPC step %.3f ms is within %.3f ms (budget x slack)"), MeanMs, AllowedMs), MeanMs <= AllowedMs);
	return true;
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS
