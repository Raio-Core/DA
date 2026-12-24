// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the actor-free NPC simulation core. No world, actor or Asset Manager is needed:
// items, recipes and archetypes are transient objects served by test lookups.
// Run: Window > Test Automation, filter "DA.Simulation", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Simulation;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

#include "DASimClock.h"
#include "DANpcSimTestData.h"

using namespace DANpcSimulationTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASimClockRatioTest, "DA.Simulation.Clock.FourToOneRatio", TestFlags)
bool FDASimClockRatioTest::RunTest(const FString& Parameters)
{
	FDASimClock Clock;
	TestEqual(TEXT("Default ratio is 4:1"), Clock.GetTimeRatio(), 4.0);
	TestEqual(TEXT("Default step is 60 sim s"), Clock.GetStepSimSeconds(), 60.0);
	TestEqual(TEXT("One real hour is four sim hours"), Clock.ToSimSeconds(Hour), 4.0 * Hour);

	// 15 real seconds x 4 = 60 sim seconds = exactly one step.
	TestEqual(TEXT("15 real s -> 1 step"), Clock.Advance(15.0), 1);
	TestEqual(TEXT("Nothing left over"), Clock.GetPendingSimSeconds(), 0.0);

	// Partial frames accumulate.
	TestEqual(TEXT("7.5 real s -> 0 steps"), Clock.Advance(7.5), 0);
	TestEqual(TEXT("30 sim s pending"), Clock.GetPendingSimSeconds(), 30.0);
	TestEqual(TEXT("Another 7.5 real s -> 1 step"), Clock.Advance(7.5), 1);

	// A sim day (86400 sim s) at 4:1 is six real hours = 1440 steps of 60 sim s.
	FDASimClock DayClock(4.0, 60.0, 100000);
	TestEqual(TEXT("Six real hours is one sim day"), DayClock.Advance(6.0 * Hour), 1440);

	// Bad input does nothing.
	TestEqual(TEXT("Negative time"), Clock.Advance(-5.0), 0);
	TestEqual(TEXT("NaN time"), Clock.Advance(std::numeric_limits<double>::quiet_NaN()), 0);

	// A different ratio from settings.
	FDASimClock Fast(10.0, 60.0, 8);
	TestEqual(TEXT("Ratio 10: 6 real s -> 1 step"), Fast.Advance(6.0), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASimClockHitchTest, "DA.Simulation.Clock.CapsStepsAfterHitch", TestFlags)
bool FDASimClockHitchTest::RunTest(const FString& Parameters)
{
	FDASimClock Clock(4.0, 60.0, 8);
	// A 305 real-second hitch is 1220 sim s: 20 whole steps plus 20 s. Only 8 run.
	TestEqual(TEXT("Capped at 8 steps"), Clock.Advance(300.0 + 5.0), 8);
	TestEqual(TEXT("Excess dropped, partial kept"), Clock.GetPendingSimSeconds(), 20.0);
	TestEqual(TEXT("Dropped 12 steps of sim time"), Clock.GetDroppedSimSeconds(), 12.0 * 60.0);
	TestEqual(TEXT("Next normal frame is normal"), Clock.Advance(10.0), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNeedDecayTest, "DA.Simulation.Needs.DecayAtArchetypeRates", TestFlags)
bool FDANpcNeedDecayTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Rest = FDANeedRule(0.05f, 0.9f, 0.f);  // ActBelow 0 so it never goes to rest here
	Archetype->Safety = FDANeedRule(0.2f, 1.f, 0.f);

	FDANpcSimulation Sim;
	const FDANpcId Id = Sim.AddNpc(Data.Context(), BakerParams());
	const FDANpcRecord* Npc = Sim.FindNpc(Id);
	if (!TestNotNull(TEXT("NPC exists"), Npc))
	{
		return false;
	}
	TestEqual(TEXT("Rest starts at archetype StartValue"), Npc->Needs.Rest, 0.9f);

	// One sim hour in 60 steps.
	RunSteps(Sim, Data.Context(), 60);
	TestEqual(TEXT("Sim time is one hour"), Sim.GetSimTimeSeconds(), Hour);
	TestEqual(TEXT("Hunger -0.1 per hour"), Npc->Needs.Hunger, 0.9f, 1.e-4f);
	TestEqual(TEXT("Rest -0.05 per hour"), Npc->Needs.Rest, 0.85f, 1.e-4f);
	TestEqual(TEXT("Safety -0.2 per hour"), Npc->Needs.Safety, 0.8f, 1.e-4f);

	// Ten more hours: needs bottom out at 0, never negative.
	RunSteps(Sim, Data.Context(), 600);
	TestEqual(TEXT("Hunger clamps at 0"), Npc->Needs.Hunger, 0.f);
	TestEqual(TEXT("Safety clamps at 0"), Npc->Needs.Safety, 0.f);
	TestTrue(TEXT("Still alive: starvation is off by default"), Npc->IsAlive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcEatTest, "DA.Simulation.Needs.EatsSharedItemsFromInventory", TestFlags)
bool FDANpcEatTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);

	FDANpcSimulation Sim;
	const FDANpcId Fed = Sim.AddNpc(Data.Context(), BakerParams({ FDAItemAmount(Bread, 2) }));
	const FDANpcId Unfed = Sim.AddNpc(Data.Context(), BakerParams());

	TArray<FDANpcEvent> Events;
	// 5 sim hours: hunger 1.0 -> 0.5, still above ActBelow 0.4, so nobody eats yet.
	RunSteps(Sim, Data.Context(), 300, &Events);
	TestEqual(TEXT("Not hungry yet: no eating"), CountEvents(Events, EDANpcEventType::Ate), 0);
	TestEqual(TEXT("Bread untouched"), Sim.FindNpc(Fed)->Inventory.CountItem(Bread), 2);

	// Past 6 hours hunger drops under 0.4 and the fed NPC eats one bread (+0.5).
	RunSteps(Sim, Data.Context(), 61, &Events);
	TestEqual(TEXT("Ate once"), CountEvents(Events, EDANpcEventType::Ate), 1);
	TestEqual(TEXT("One bread used"), Sim.FindNpc(Fed)->Inventory.CountItem(Bread), 1);
	TestTrue(TEXT("Fed NPC is no longer hungry"), Sim.FindNpc(Fed)->Needs.Hunger > 0.8f);
	TestTrue(TEXT("Unfed NPC stays hungry"), Sim.FindNpc(Unfed)->Needs.Hunger < 0.4f);
	if (Events.Num() > 0)
	{
		const FDANpcEvent& Ate = Events.Last();
		TestTrue(TEXT("Event names the NPC and the item"), Ate.Npc == Fed && Ate.Subject == Bread);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRestTest, "DA.Simulation.Needs.RestsAtHomeUntilRecovered", TestFlags)
bool FDANpcRestTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Hunger = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->Rest = FDANeedRule(0.f, 0.2f, 0.25f); // starts tired, doesn't decay
	Archetype->RestRecoveryPerSimHour = 0.5f;
	Archetype->RestUntil = 0.95f;

	FDANpcSimulation Sim;
	const FDANpcId Id = Sim.AddNpc(Data.Context(), BakerParams());
	TArray<FDANpcEvent> Events;

	RunSteps(Sim, Data.Context(), 1, &Events);
	TestTrue(TEXT("Tired NPC goes to rest"), Sim.FindNpc(Id)->Action == EDANpcAction::Resting);

	// 0.2 -> 0.95 at 0.5 per hour takes 1.5 sim hours = 90 steps.
	RunSteps(Sim, Data.Context(), 89, &Events);
	TestTrue(TEXT("Still resting just before recovery"), Sim.FindNpc(Id)->Action == EDANpcAction::Resting);
	RunSteps(Sim, Data.Context(), 2, &Events);
	TestTrue(TEXT("Back to idle once rested"), Sim.FindNpc(Id)->Action == EDANpcAction::Idle);
	TestEqual(TEXT("Started resting once"), CountEvents(Events, EDANpcEventType::StartedResting), 1);
	TestEqual(TEXT("Finished resting once"), CountEvents(Events, EDANpcEventType::FinishedResting), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcCraftTest, "DA.Simulation.Work.CraftsFromSharedRecipes", TestFlags)
bool FDANpcCraftTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Hunger = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->WorkRecipes.Add(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Bake));

	FDANpcSimulation Sim;
	const FDANpcId Worker = Sim.AddNpc(Data.Context(), BakerParams({ FDAItemAmount(Flour, 5) }));
	const FDANpcId NoFlour = Sim.AddNpc(Data.Context(), BakerParams());
	TArray<FDANpcEvent> Events;

	RunSteps(Sim, Data.Context(), 1, &Events);
	const FDANpcRecord* Npc = Sim.FindNpc(Worker);
	TestTrue(TEXT("Has inputs: starts work"), Npc->Action == EDANpcAction::Working);
	TestTrue(TEXT("Works on the shared recipe"), Npc->CurrentRecipeId == Bake);
	// 30 real s per craft x ratio 4 = 120 sim s.
	TestEqual(TEXT("Craft takes CraftSeconds x time ratio in sim time"), Npc->ActionRemainingSeconds, 120.0);
	TestEqual(TEXT("Inputs are not taken at the start"), Npc->Inventory.CountItem(Flour), 5);
	TestTrue(TEXT("No inputs: stays idle"), Sim.FindNpc(NoFlour)->Action == EDANpcAction::Idle);

	RunSteps(Sim, Data.Context(), 2, &Events);
	TestEqual(TEXT("First bread after 120 sim s"), Npc->Inventory.CountItem(Bread), 1);
	TestEqual(TEXT("Two flour consumed"), Npc->Inventory.CountItem(Flour), 3);

	// Keeps working while inputs last: 5 flour makes 2 bread, then stops with 1 flour left.
	RunSteps(Sim, Data.Context(), 20, &Events);
	TestEqual(TEXT("Two bread total"), Npc->Inventory.CountItem(Bread), 2);
	TestEqual(TEXT("One flour left over"), Npc->Inventory.CountItem(Flour), 1);
	TestTrue(TEXT("Idle once inputs run out"), Npc->Action == EDANpcAction::Idle);
	TestEqual(TEXT("Two Crafted events"), CountEvents(Events, EDANpcEventType::Crafted), 2);

	// The NPC result matches a player craft of the same recipe on the same inventory rules.
	FDAInventory PlayerInventory;
	PlayerInventory.Initialize(4);
	PlayerInventory.AddItem(Data, Flour, 5);
	PlayerInventory.Craft(Data, *Data.FindRecipeDefinition(Bake));
	PlayerInventory.Craft(Data, *Data.FindRecipeDefinition(Bake));
	TestTrue(TEXT("Same result as two player crafts"), PlayerInventory.Slots == Npc->Inventory.Slots);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcCraftStockCapTest, "DA.Simulation.Work.StopsWhileOutputsGoUnsold", TestFlags)
bool FDANpcCraftStockCapTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Hunger = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->WorkRecipes.Add(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Bake));
	Archetype->StopWorkAtHeld = 2;

	FDANpcSimulation Sim;
	const FDANpcId Worker = Sim.AddNpc(Data.Context(), BakerParams({ FDAItemAmount(Flour, 10) }));
	TArray<FDANpcEvent> Events;

	// Flour for five loaves, but two unsold loaves is enough: the baker stops with flour left.
	RunSteps(Sim, Data.Context(), 30, &Events);
	FDANpcRecord* Npc = Sim.GetMutableLivingNpc(Worker);
	TestEqual(TEXT("Bakes up to the cap"), Npc->Inventory.CountItem(Bread), 2);
	TestEqual(TEXT("And keeps the rest of the flour"), Npc->Inventory.CountItem(Flour), 6);
	TestTrue(TEXT("Not baking"), Npc->CurrentRecipeId.IsNone());

	// One loaf sells: baking starts again, back up to the cap.
	Npc->Inventory.RemoveItem(Bread, 1);
	RunSteps(Sim, Data.Context(), 30, &Events);
	TestEqual(TEXT("Bakes again once one sells"), Npc->Inventory.CountItem(Bread), 2);
	TestEqual(TEXT("Using two more flour"), Npc->Inventory.CountItem(Flour), 4);
	TestEqual(TEXT("Three loaves baked in all"), CountEvents(Events, EDANpcEventType::Crafted), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcCraftFailTest, "DA.Simulation.Work.CraftRechecksInputsAtTheEnd", TestFlags)
bool FDANpcCraftFailTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Hunger = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->WorkRecipes.Add(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Bake));

	FDANpcSimulation Sim;
	const FDANpcId Id = Sim.AddNpc(Data.Context(), BakerParams({ FDAItemAmount(Flour, 2) }));
	TArray<FDANpcEvent> Events;
	RunSteps(Sim, Data.Context(), 1, &Events);
	TestTrue(TEXT("Working"), Sim.FindNpc(Id)->Action == EDANpcAction::Working);

	// Server code takes the flour mid-craft (a trade, a theft).
	FDAInventory* Inventory = Sim.GetMutableInventory(Id);
	if (!TestNotNull(TEXT("Living NPC inventory is reachable on the server"), Inventory))
	{
		return false;
	}
	TestTrue(TEXT("Flour taken"), Inventory->RemoveItem(Flour, 1) == EDAInventoryResult::Success);
	const TArray<FDAInventorySlot> Before = Inventory->Slots;

	RunSteps(Sim, Data.Context(), 2, &Events);
	TestEqual(TEXT("Craft failed"), CountEvents(Events, EDANpcEventType::CraftFailed), 1);
	TestEqual(TEXT("No bread from nothing"), Sim.FindNpc(Id)->Inventory.CountItem(Bread), 0);
	TestTrue(TEXT("Inventory unchanged by the failed craft"), Sim.FindNpc(Id)->Inventory.Slots == Before);
	TestTrue(TEXT("Back to idle"), Sim.FindNpc(Id)->Action == EDANpcAction::Idle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcShiftTest, "DA.Simulation.Work.ShiftWorkWithNothingToCraft", TestFlags)
bool FDANpcShiftTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Hunger = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->Rest = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->Safety = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->WorkRecipes.Add(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Bake));
	Archetype->bWorksShifts = true;
	Archetype->ShiftStartHour = 7.f;
	Archetype->ShiftEndHour = 18.f;
	Archetype->ShiftBlockSimHours = 2.f;

	// Hours: the shift window, including one that wraps past midnight.
	TestTrue(TEXT("In shift"), Archetype->IsShiftHour(7.f) && Archetype->IsShiftHour(17.9f));
	TestFalse(TEXT("Before and after the shift"), Archetype->IsShiftHour(6.9f) || Archetype->IsShiftHour(18.f));
	UDANpcArchetype* Night = Data.AddArchetype(TEXT("Archetype_Watch"));
	Night->bWorksShifts = true;
	Night->ShiftStartHour = 20.f;
	Night->ShiftEndHour = 6.f;
	TestTrue(TEXT("Night shift wraps midnight"), Night->IsShiftHour(23.f) && Night->IsShiftHour(3.f) && !Night->IsShiftHour(12.f));
	Night->bWorksShifts = false;
	TestFalse(TEXT("Shifts off: never"), Night->IsShiftHour(23.f));

	FDANpcSimContext Context = Data.Context();
	TestTrue(TEXT("Hour from sim time"), FMath::IsNearlyEqual(Context.HourAt(3.5 * 3600.0), 3.5f, 0.001f));
	Context.CalendarOffsetSeconds = 8.0 * 3600.0;
	TestTrue(TEXT("Calendar start hour shifts the clock"), FMath::IsNearlyEqual(Context.HourAt(0.0), 8.f, 0.001f));
	TestTrue(TEXT("Wraps at midnight"), FMath::IsNearlyEqual(Context.HourAt(17.0 * 3600.0), 1.f, 0.001f));
	Context.CalendarOffsetSeconds = 0.0;

	FDANpcSimulation Sim;
	const FDANpcId Labourer = Sim.AddNpc(Context, BakerParams());
	const FDANpcId Breadmaker = Sim.AddNpc(Context, BakerParams({ FDAItemAmount(Flour, 2) }));
	TArray<FDANpcEvent> Events;

	// Midnight: the one with flour bakes (crafting needs no shift), the other has nothing to do yet.
	RunSteps(Sim, Context, 1, &Events);
	TestTrue(TEXT("Night: nothing to craft, stays idle"), Sim.FindNpc(Labourer)->Action == EDANpcAction::Idle);
	TestTrue(TEXT("Crafting comes first, any hour"), Sim.FindNpc(Breadmaker)->CurrentRecipeId == Bake);

	// 07:05: the shift has started.
	RunSteps(Sim, Context, 7 * 60 + 4, &Events);
	const FDANpcRecord* Npc = Sim.FindNpc(Labourer);
	TestTrue(TEXT("Shift: goes to work"), Npc->Action == EDANpcAction::Working);
	TestTrue(TEXT("Shift work has no recipe"), Npc->CurrentRecipeId.IsNone());
	TestTrue(TEXT("One block at most"), Npc->ActionRemainingSeconds <= 2.0 * 3600.0);
	TestTrue(TEXT("The baker, out of flour, works the shift too"), Sim.FindNpc(Breadmaker)->Action == EDANpcAction::Working);

	// 09:30: a block has ended and the next one started.
	RunSteps(Sim, Context, 145, &Events);
	TestTrue(TEXT("Block ended"), CountEvents(Events, EDANpcEventType::FinishedShift) >= 1);
	TestTrue(TEXT("Still working the shift"), Npc->Action == EDANpcAction::Working);

	// 19:00: the shift is over; nothing was made from nothing.
	RunSteps(Sim, Context, 570, &Events);
	TestTrue(TEXT("After the shift: idle"), Npc->Action == EDANpcAction::Idle);
	TestEqual(TEXT("Shift work makes no bread"), Npc->Inventory.CountItem(Bread), 0);
	TestEqual(TEXT("No failed crafts from shift work"), CountEvents(Events, EDANpcEventType::CraftFailed), 0);

	// The last block of the day is cut to end with the shift.
	Archetype->ShiftEndHour = 7.5f;
	FDANpcSimulation Short;
	const FDANpcId Late = Short.AddNpc(Context, BakerParams());
	RunSteps(Short, Context, 7 * 60 + 2, nullptr);
	TestTrue(TEXT("Block ends with the shift"), Short.FindNpc(Late)->Action == EDANpcAction::Working
		&& Short.FindNpc(Late)->ActionRemainingSeconds <= 0.5 * 3600.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcShiftClockJumpTest, "DA.Simulation.Work.ShiftFollowsTheWorldClock", TestFlags)
bool FDANpcShiftClockJumpTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Hunger = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->Rest = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->Safety = FDANeedRule(0.f, 1.f, 0.4f);
	Archetype->WorkRecipes.Add(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Bake));
	Archetype->bWorksShifts = true;
	Archetype->ShiftStartHour = 7.f;
	Archetype->ShiftEndHour = 18.f;
	Archetype->ShiftBlockSimHours = 2.f;

	// Sim time starts at midnight; the world clock (what the sun shows) is 10 hours ahead after an admin skip.
	FDANpcSimContext Context = Data.Context();
	Context.CalendarOffsetSeconds = 10.0 * 3600.0;
	FDANpcSimulation Sim;
	const FDANpcId Worker = Sim.AddNpc(Context, BakerParams());
	const FDANpcId Breadmaker = Sim.AddNpc(Context, BakerParams({ FDAItemAmount(Flour, 2) }));
	TArray<FDANpcEvent> Events;
	RunSteps(Sim, Context, 1, &Events);
	TestTrue(TEXT("10:00 on the world clock: at work, though sim time says midnight"), Sim.FindNpc(Worker)->Action == EDANpcAction::Working);

	// The clock jumps to 22:00 ("da time 22"): shift work ends at once, crafts carry on.
	const int32 Ended = Sim.EndShiftWork(&Events);
	TestEqual(TEXT("One NPC was on shift"), Ended, 1);
	TestTrue(TEXT("Shift worker stops"), Sim.FindNpc(Worker)->Action == EDANpcAction::Idle);
	TestTrue(TEXT("A craft is not interrupted"), Sim.FindNpc(Breadmaker)->Action == EDANpcAction::Working
		&& Sim.FindNpc(Breadmaker)->CurrentRecipeId == Bake);
	TestTrue(TEXT("FinishedShift raised"), CountEvents(Events, EDANpcEventType::FinishedShift) == 1);

	Context.CalendarOffsetSeconds = 22.0 * 3600.0;
	RunSteps(Sim, Context, 1, &Events);
	TestTrue(TEXT("22:00: does not go back to work"), Sim.FindNpc(Worker)->Action == EDANpcAction::Idle);
	TestEqual(TEXT("Nothing left to end"), Sim.EndShiftWork(nullptr), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcDeadNeverActTest, "DA.Simulation.Death.DeadNpcsNeverAct", TestFlags)
bool FDANpcDeadNeverActTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->WorkRecipes.Add(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Bake));

	FDANpcSimulation Sim;
	FDANpcSpawnParams Params = BakerParams({ FDAItemAmount(Flour, 10), FDAItemAmount(Bread, 3) });
	Params.HomeLocation = FVector(100.0, 0.0, 0.0);
	const FDANpcId Id = Sim.AddNpc(Data.Context(), Params);

	RunSteps(Sim, Data.Context(), 1);
	TestTrue(TEXT("Was working before death"), Sim.FindNpc(Id)->Action == EDANpcAction::Working);

	TArray<FDANpcEvent> Events;
	TestTrue(TEXT("Kill succeeds"), Sim.KillNpc(Id, EDANpcDeathCause::Killed, &Events));
	TestEqual(TEXT("Died event"), CountEvents(Events, EDANpcEventType::Died), 1);
	TestFalse(TEXT("Second kill refused"), Sim.KillNpc(Id, EDANpcDeathCause::Killed));

	const FDANpcRecord AtDeath = *Sim.FindNpc(Id);
	TestFalse(TEXT("Dead"), AtDeath.IsAlive());
	TestTrue(TEXT("Cause kept"), AtDeath.DeathCause == EDANpcDeathCause::Killed);
	TestTrue(TEXT("Work cancelled"), AtDeath.Action == EDANpcAction::Idle);

	Events.Reset();
	RunSteps(Sim, Data.Context(), 2000, &Events); // more than a sim day
	TestEqual(TEXT("No events from the dead"), Events.Num(), 0);
	TestTrue(TEXT("Record exactly as it was at death: no decay, eating, work or revival"), SameRecord(*Sim.FindNpc(Id), AtDeath));

	TestNull(TEXT("No inventory access through the living-NPC API"), Sim.GetMutableInventory(Id));
	TArray<FDANpcId> Near;
	Sim.GatherAliveNpcsNear(FVector::ZeroVector, 1000.0, Near);
	TestEqual(TEXT("Dead NPCs are never offered for spawning"), Near.Num(), 0);
	TestEqual(TEXT("Record kept so others can still refer to it"), Sim.NumNpcs(), 1);
	TestEqual(TEXT("None alive"), Sim.NumAlive(), 0);

	// A new NPC never reuses the dead one's ID.
	const FDANpcId Next = Sim.AddNpc(Data.Context(), BakerParams());
	TestTrue(TEXT("IDs are never reused"), Next.IsValid() && Next != Id && Id < Next);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcStarvationTest, "DA.Simulation.Death.StarvationIsPermanent", TestFlags)
bool FDANpcStarvationTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Hunger = FDANeedRule(1.f, 0.5f, 0.4f); // empty after half a sim hour
	Archetype->StarvationDeathSimHours = 1.f;

	FDANpcSimulation Sim;
	const FDANpcId Id = Sim.AddNpc(Data.Context(), BakerParams());
	TArray<FDANpcEvent> Events;

	RunSteps(Sim, Data.Context(), 30 + 58, &Events); // ~30 min to reach 0, then under an hour at 0
	TestTrue(TEXT("Alive before the allowance runs out"), Sim.FindNpc(Id)->IsAlive());
	RunSteps(Sim, Data.Context(), 4, &Events);
	TestFalse(TEXT("Starved"), Sim.FindNpc(Id)->IsAlive());
	TestTrue(TEXT("Cause is starvation"), Sim.FindNpc(Id)->DeathCause == EDANpcDeathCause::Starvation);

	// Food arriving later changes nothing: there is no way back.
	Archetype->Hunger = FDANeedRule(0.f, 1.f, 0.4f);
	RunSteps(Sim, Data.Context(), 120, &Events);
	TestFalse(TEXT("Still dead"), Sim.FindNpc(Id)->IsAlive());
	TestEqual(TEXT("Died exactly once"), CountEvents(Events, EDANpcEventType::Died), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcDeterminismTest, "DA.Simulation.Determinism.SameInputsSameWorld", TestFlags)
bool FDANpcDeterminismTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Rest = FDANeedRule(0.07f, 1.f, 0.25f);
	Archetype->WorkRecipes.Add(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Bake));

	auto Build = [&Data](FDANpcSimulation& Sim)
	{
		for (int32 Index = 0; Index < 20; ++Index)
		{
			Sim.AddNpc(Data.Context(), BakerParams({ FDAItemAmount(Flour, Index % 7), FDAItemAmount(Bread, Index % 3) }));
		}
	};

	FDANpcSimulation A;
	FDANpcSimulation B;
	Build(A);
	Build(B);
	TArray<FDANpcEvent> EventsA;
	TArray<FDANpcEvent> EventsB;
	RunSteps(A, Data.Context(), 3000, &EventsA);
	RunSteps(B, Data.Context(), 3000, &EventsB);

	TestEqual(TEXT("Same number of events"), EventsA.Num(), EventsB.Num());
	bool bSame = A.NumNpcs() == B.NumNpcs();
	for (int32 Index = 0; bSame && Index < A.NumNpcs(); ++Index)
	{
		bSame = SameRecord(A.GetNpcs()[Index], B.GetNpcs()[Index]);
	}
	TestTrue(TEXT("Identical records"), bSame);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcSpawnTest, "DA.Simulation.Spawn.ArchetypeSetsTheStart", TestFlags)
bool FDANpcSpawnTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->StartingItems.Add(FDAItemAmount(Flour, 4));
	Archetype->InventorySlots = 6;

	FDANpcSimulation Sim;
	FDANpcSpawnParams Unknown = BakerParams();
	Unknown.ArchetypeId = TEXT("Npc_DoesNotExist");
	TestFalse(TEXT("Unknown archetype is refused"), Sim.AddNpc(Data.Context(), Unknown).IsValid());
	TestEqual(TEXT("Nothing added"), Sim.NumNpcs(), 0);

	FDANpcSpawnParams Params = BakerParams({ FDAItemAmount(Bread, 1) });
	Params.Family.Spouse = FDANpcId(99); // nobody has this ID yet
	const FDANpcId Id = Sim.AddNpc(Data.Context(), Params);
	const FDANpcRecord* Npc = Sim.FindNpc(Id);
	if (!TestNotNull(TEXT("Added"), Npc))
	{
		return false;
	}
	TestEqual(TEXT("First ID is 1"), Id.Value, int64(1));
	TestEqual(TEXT("Archetype slot count"), Npc->Inventory.NumSlots(), 6);
	TestEqual(TEXT("Archetype starting items"), Npc->Inventory.CountItem(Flour), 4);
	TestEqual(TEXT("Extra items"), Npc->Inventory.CountItem(Bread), 1);
	TestTrue(TEXT("Home region"), Npc->HomeRegion == FName(TEXT("Region_Heartland")));
	TestFalse(TEXT("Link to an unknown NPC is dropped, not stored one-way"), Npc->Family.Spouse.IsValid());
	TestTrue(TEXT("Alive"), Npc->IsAlive());

	// Family requested at spawn is linked both ways through the same rules as LinkSpouses / LinkParentChild.
	FDANpcSpawnParams ChildParams = BakerParams();
	ChildParams.Family.Parents.Add(Id);
	const FDANpcId Child = Sim.AddNpc(Data.Context(), ChildParams);
	FDANpcSpawnParams SpouseParams = BakerParams();
	SpouseParams.Family.Spouse = Id;
	const FDANpcId Spouse = Sim.AddNpc(Data.Context(), SpouseParams);
	Npc = Sim.FindNpc(Id);
	TestTrue(TEXT("Parent sees the child"), Npc->Family.Children.Contains(Child));
	TestTrue(TEXT("Child sees the parent"), Sim.FindNpc(Child)->Family.Parents.Contains(Id));
	TestTrue(TEXT("Spouse linked both ways"), Npc->Family.Spouse == Spouse && Sim.FindNpc(Spouse)->Family.Spouse == Id);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
