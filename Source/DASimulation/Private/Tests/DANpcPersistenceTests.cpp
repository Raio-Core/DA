// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for saving and loading the whole NPC world. Plain data: no world or actor.
// Run: Window > Test Automation, filter "DA.Simulation.Persistence".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcPersistence.h"
#include "DANpcSimTestData.h"
#include "DANpcSocial.h"
#include <limits>

using namespace DANpcSimulationTests;

namespace DANpcPersistenceTests
{
	const FName RegionA(TEXT("Region_Heartland"));

	/** A little village with a family, a death, some coin and a witnessed crime, then ten hours of life and gossip. */
	struct FVillage
	{
		FTestWorldData Data;
		FDANpcSimulation Sim;
		FDANpcSocialSystem Social;
		FDANpcSocialRules Rules;
		TArray<FDANpcId> Ids;

		FVillage()
		{
			UDANpcArchetype* Archetype = AddBaker(Data);
			Archetype->TradePolicy.bTrades = true;
			Archetype->TradePolicy.StartingCoins = 120;
			for (int32 i = 0; i < 6; ++i)
			{
				FDANpcSpawnParams Params = BakerParams({ FDAItemAmount(Bread, 1 + i), FDAItemAmount(Flour, 3) });
				Params.HomeRegion = RegionA;
				Params.HomeLocation = FVector(100.0 * i, 50.0 * i, 0.0);
				Params.DisplayName = FString::Printf(TEXT("Villager %d"), i);
				Ids.Add(Sim.AddNpc(Data.Context(), Params));
			}
			Sim.LinkParentChild(Ids[0], Ids[2]);
			Sim.LinkParentChild(Ids[1], Ids[2]);
			Sim.LinkSpouses(Ids[0], Ids[1]);
			Sim.LinkSiblings(Ids[3], Ids[4]);
			Sim.KillNpc(Ids[5], EDANpcDeathCause::Killed);

			FDANpcFact Fact;
			Fact.Kind = EDAFactKind::Robbed;
			Fact.Actor = FDAPersonRef::FromPlayer(7);
			Fact.Target = FDAPersonRef::FromNpc(Ids[3]);
			Fact.Region = RegionA;
			Fact.Location = FVector(120.0, 60.0, 5.0);
			Fact.SimTime = 0.0;
			Fact.Severity = 2.f;
			Social.ReportIncident(Sim, Rules, Fact);
			Live(10);
		}

		void Live(int32 Hours)
		{
			for (int32 Index = 0; Index < Hours; ++Index)
			{
				Sim.Step(Data.Context(), Hour);
				Social.RunGossipTick(Sim, Rules, Hour);
			}
		}

		DANpcPersistence::FWorldState Capture() const
		{
			DANpcPersistence::FWorldState State;
			State.SimTimeSeconds = Sim.GetSimTimeSeconds();
			State.NextNpcId = Sim.GetNextNpcId();
			State.NextFactId = Social.GetNextFactId();
			State.PendingGossipSeconds = Social.GetPendingGossipSeconds();
			State.GossipTicks = Social.GetGossipTickCount();
			State.LastSpeakerId = Social.GetLastSpeakerId();
			State.Npcs = Sim.GetNpcs();
			return State;
		}

		TArray<uint8> Bytes() const
		{
			TArray<uint8> Out;
			DANpcPersistence::Write(Capture(), Out);
			return Out;
		}

		/** Loads Bytes into this (empty) village's simulation and social clocks. */
		bool Load(const TArray<uint8>& Bytes, FString& Error)
		{
			DANpcPersistence::FWorldState State;
			if (!DANpcPersistence::Read(DANpcPersistence::SectionVersion, Bytes, State, Error))
			{
				return false;
			}
			if (!Sim.RestoreState(MoveTemp(State.Npcs), State.SimTimeSeconds, State.NextNpcId, Error))
			{
				return false;
			}
			Social.RestoreClocks(State.NextFactId, State.PendingGossipSeconds, State.GossipTicks, State.LastSpeakerId);
			return true;
		}
	};

	/** An empty simulation with the same data, to load into. */
	struct FEmptyWorld
	{
		FTestWorldData Data;
		FDANpcSimulation Sim;
		FDANpcSocialSystem Social;
		FDANpcSocialRules Rules;

		FEmptyWorld() { AddBaker(Data)->TradePolicy.bTrades = true; }

		void Live(int32 Hours)
		{
			for (int32 Index = 0; Index < Hours; ++Index)
			{
				Sim.Step(Data.Context(), Hour);
				Social.RunGossipTick(Sim, Rules, Hour);
			}
		}

		TArray<uint8> Bytes() const
		{
			DANpcPersistence::FWorldState State;
			State.SimTimeSeconds = Sim.GetSimTimeSeconds();
			State.NextNpcId = Sim.GetNextNpcId();
			State.NextFactId = Social.GetNextFactId();
			State.PendingGossipSeconds = Social.GetPendingGossipSeconds();
			State.GossipTicks = Social.GetGossipTickCount();
			State.LastSpeakerId = Social.GetLastSpeakerId();
			State.Npcs = Sim.GetNpcs();
			TArray<uint8> Out;
			DANpcPersistence::Write(State, Out);
			return Out;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcPersistRoundTripTest, "DA.Simulation.Persistence.RoundTripThenSameFuture", TestFlags)
bool FDANpcPersistRoundTripTest::RunTest(const FString& Parameters)
{
	DANpcPersistenceTests::FVillage Village;
	const TArray<uint8> Saved = Village.Bytes();
	TestTrue(TEXT("Something happened worth saving"), Village.Social.GetNextFactId() > 1 && Village.Sim.NumAlive() == 5);

	DANpcPersistenceTests::FEmptyWorld Loaded;
	FString Error;
	DANpcPersistence::FWorldState State;
	TestTrue(*FString::Printf(TEXT("Reads (%s)"), *Error), DANpcPersistence::Read(DANpcPersistence::SectionVersion, Saved, State, Error));
	TestTrue(TEXT("Restores"), Loaded.Sim.RestoreState(MoveTemp(State.Npcs), State.SimTimeSeconds, State.NextNpcId, Error));
	Loaded.Social.RestoreClocks(State.NextFactId, State.PendingGossipSeconds, State.GossipTicks, State.LastSpeakerId);

	TestTrue(TEXT("Saving what was loaded gives the same bytes"), Loaded.Bytes() == Saved);
	TestEqual(TEXT("Dead stay dead"), Loaded.Sim.NumAlive(), 5);
	TestEqual(TEXT("Coin kept"), Loaded.Sim.GetNpcs()[0].Coins, (int64)120);
	TestEqual(TEXT("Inventory kept"), Loaded.Sim.GetNpcs()[2].Inventory.CountItem(Bread), Village.Sim.GetNpcs()[2].Inventory.CountItem(Bread));
	TestEqual(TEXT("Marriage kept"), Loaded.Sim.GetNpcs()[0].Family.Spouse.Value, Village.Ids[1].Value);
	TestEqual(TEXT("Next NPC id kept, so ids are never reused"), Loaded.Sim.GetNextNpcId(), Village.Sim.GetNextNpcId());

	// The point of saving: the loaded world lives the same future as the one that never stopped.
	Village.Live(30);
	Loaded.Live(30);
	TestTrue(TEXT("Thirty more hours give identical worlds"), Loaded.Bytes() == Village.Bytes());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcPersistRefusesTest, "DA.Simulation.Persistence.RefusesBadData", TestFlags)
bool FDANpcPersistRefusesTest::RunTest(const FString& Parameters)
{
	DANpcPersistenceTests::FVillage Village;

	// Damage a captured state, write it, and expect the read to refuse it with a reason.
	auto ExpectRefused = [this, &Village](const TCHAR* What, const TFunction<void(DANpcPersistence::FWorldState&)>& Damage)
	{
		DANpcPersistence::FWorldState State = Village.Capture();
		Damage(State);
		TArray<uint8> Bytes;
		DANpcPersistence::Write(State, Bytes);
		DANpcPersistence::FWorldState Out;
		FString Error;
		TestFalse(What, DANpcPersistence::Read(DANpcPersistence::SectionVersion, Bytes, Out, Error));
		TestFalse(*FString::Printf(TEXT("%s: gives a reason"), What), Error.IsEmpty());
	};

	ExpectRefused(TEXT("Negative coin"), [](DANpcPersistence::FWorldState& S) { S.Npcs[0].Coins = -1; });
	ExpectRefused(TEXT("Need above 1"), [](DANpcPersistence::FWorldState& S) { S.Npcs[0].Needs.Hunger = 1.5f; });
	ExpectRefused(TEXT("NaN need"), [](DANpcPersistence::FWorldState& S) { S.Npcs[0].Needs.Rest = std::numeric_limits<float>::quiet_NaN(); });
	ExpectRefused(TEXT("Id at or above NextNpcId"), [](DANpcPersistence::FWorldState& S) { S.NextNpcId = 3; });
	ExpectRefused(TEXT("Ids out of order"), [](DANpcPersistence::FWorldState& S) { S.Npcs.Swap(0, 1); });
	ExpectRefused(TEXT("Dead NPC without a cause"), [](DANpcPersistence::FWorldState& S) { S.Npcs[5].DeathCause = EDANpcDeathCause::None; });
	ExpectRefused(TEXT("Living NPC with a cause"), [](DANpcPersistence::FWorldState& S) { S.Npcs[0].DeathCause = EDANpcDeathCause::Starvation; });
	ExpectRefused(TEXT("One-way marriage"), [](DANpcPersistence::FWorldState& S) { S.Npcs[1].Family.Spouse = FDANpcId(); });
	ExpectRefused(TEXT("Parent without the child link"), [](DANpcPersistence::FWorldState& S) { S.Npcs[0].Family.Children.Reset(); });
	ExpectRefused(TEXT("Sibling that does not exist"), [](DANpcPersistence::FWorldState& S) { S.Npcs[3].Family.Siblings.Add(FDANpcId(999)); });
	ExpectRefused(TEXT("Memory with confidence above 1"), [](DANpcPersistence::FWorldState& S)
	{
		for (FDANpcRecord& Npc : S.Npcs)
		{
			for (FDANpcMemory& Memory : Npc.Memories)
			{
				Memory.Confidence = 2.f;
			}
		}
	});

	// Damaged bytes.
	const TArray<uint8> Good = Village.Bytes();
	DANpcPersistence::FWorldState Out;
	FString Error;
	TArray<uint8> Cut = Good;
	Cut.SetNum(Cut.Num() - 5);
	TestFalse(TEXT("Cut short"), DANpcPersistence::Read(DANpcPersistence::SectionVersion, Cut, Out, Error));
	TArray<uint8> Long = Good;
	Long.Add(1);
	TestFalse(TEXT("Extra byte"), DANpcPersistence::Read(DANpcPersistence::SectionVersion, Long, Out, Error));
	TestFalse(TEXT("Unknown version"), DANpcPersistence::Read(DANpcPersistence::SectionVersion + 1, Good, Out, Error));
	TArray<uint8> Huge = Good;
	for (int32 i = 48; i < 52; ++i)
	{
		Huge[i] = 0xFF; // the NPC count, far beyond the bytes left
	}
	TestFalse(TEXT("A huge count allocates nothing and is refused"), DANpcPersistence::Read(DANpcPersistence::SectionVersion, Huge, Out, Error));

	// A world that already has NPCs can't be loaded over.
	DANpcPersistenceTests::FVillage Busy;
	FString LoadError;
	TestFalse(TEXT("Loading over existing NPCs is refused"), Busy.Load(Good, LoadError));
	TestEqual(TEXT("...and changes nothing"), Busy.Sim.NumNpcs(), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcPersistOldStarterItemsTest, "DA.Simulation.Persistence.OldSavesGetStartingItems", TestFlags)
bool FDANpcPersistOldStarterItemsTest::RunTest(const FString& Parameters)
{
	// A village saved before archetypes had starting items: version 1 bytes are the current ones without the list of
	// maker's marks at the end, which for this village is only its count of 0.
	DANpcPersistenceTests::FVillage Village;
	const TArray<uint8> Saved = Village.Bytes();
	FString Error;

	DANpcPersistence::FWorldState Current;
	TestTrue(TEXT("Current version reads"), DANpcPersistence::Read(DANpcPersistence::SectionVersion, Saved, Current, Error));
	TestFalse(TEXT("Current version needs no top-up"), Current.bFromBeforeStarterItems);

	TArray<uint8> OldBytes = Saved;
	OldBytes.SetNum(Saved.Num() - 4);
	DANpcPersistence::FWorldState Old;
	if (!TestTrue(*FString::Printf(TEXT("Version 1 still reads (%s)"), *Error), DANpcPersistence::Read(1, OldBytes, Old, Error)))
	{
		return false;
	}
	TestTrue(TEXT("Version 1 is flagged for a top-up"), Old.bFromBeforeStarterItems);

	// The baker's archetype now starts them with 4 flour. Everyone alive holds 3: each gets 1; the dead get nothing.
	UDANpcArchetype* BakerArchetype = const_cast<UDANpcArchetype*>(Village.Data.FindArchetype(DANpcSimulationTests::Baker));
	BakerArchetype->StartingItems = { FDAItemAmount(DANpcSimulationTests::Flour, 4) };
	const int32 DeadIndex = Old.Npcs.IndexOfByPredicate([](const FDANpcRecord& N) { return !N.IsAlive(); });
	const int32 DeadFlourBefore = DeadIndex != INDEX_NONE ? Old.Npcs[DeadIndex].Inventory.CountItem(DANpcSimulationTests::Flour) : 0;

	const int32 Count = FDANpcSimulation::TopUpStartingItems(Village.Data, Village.Data, Old.Npcs);
	int32 Living = 0;
	for (const FDANpcRecord& Npc : Old.Npcs)
	{
		if (Npc.IsAlive())
		{
			++Living;
			TestTrue(*FString::Printf(TEXT("%s holds at least the starting flour"), *Npc.DisplayName), Npc.Inventory.CountItem(DANpcSimulationTests::Flour) >= 4);
		}
	}
	TestEqual(TEXT("Every living baker was short and topped up"), Count, Living);
	if (DeadIndex != INDEX_NONE)
	{
		TestEqual(TEXT("The dead get nothing"), Old.Npcs[DeadIndex].Inventory.CountItem(DANpcSimulationTests::Flour), DeadFlourBefore);
	}
	TestEqual(TEXT("A second top-up gives nothing more"), FDANpcSimulation::TopUpStartingItems(Village.Data, Village.Data, Old.Npcs), 0);
	TestFalse(TEXT("A future version is still refused"), DANpcPersistence::Read(DANpcPersistence::SectionVersion + 1, Saved, Old, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcPersistMarksTest, "DA.Simulation.Persistence.MakersMarks", TestFlags)
bool FDANpcPersistMarksTest::RunTest(const FString& Parameters)
{
	DANpcPersistenceTests::FVillage Village;
	DANpcPersistence::FWorldState State = Village.Capture();
	FDAInventorySlot Marked(TEXT("Item_MarkedAxe"), 1);
	Marked.Provenance = FDAItemProvenanceRules::MakeCraftStamp(TEXT("Edda"), TEXT("steam_1"), NAME_None, EDACraftQualityTier::Fine, 1000);
	const int32 SlotIndex = State.Npcs[1].Inventory.Slots.Add(Marked);

	TArray<uint8> Bytes;
	DANpcPersistence::Write(State, Bytes);
	DANpcPersistence::FWorldState Loaded;
	FString Error;
	if (!TestTrue(*FString::Printf(TEXT("Reads (%s)"), *Error), DANpcPersistence::Read(DANpcPersistence::SectionVersion, Bytes, Loaded, Error)))
	{
		return false;
	}
	TestTrue(TEXT("The NPC still holds the same item"), Loaded.Npcs[1].Inventory.Slots[SlotIndex] == Marked);

	Bytes.SetNum(Bytes.Num() - 1);
	TestFalse(TEXT("A mark cut short is refused"), DANpcPersistence::Read(DANpcPersistence::SectionVersion, Bytes, Loaded, Error));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
