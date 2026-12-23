// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// What NPCs choose to build, for whom, and what their town's store has to do with it.
// Run: Automation RunTests DA.Livelihoods.Towns.Building

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/DALivelihoodTestCatalog.h"
#include "Towns/DANpcBuilders.h"
#include "Towns/DATownPlots.h"

namespace DANpcBuilderTests
{
	const FName Mill(TEXT("Region_Mill"));

	FDATownState MakeTown(const TCHAR* FactionId, float Woodland = 0.5f, float Stone = 0.1f)
	{
		FDATownState Town;
		Town.Region = Mill;
		Town.FactionId = FactionId;
		Town.bFounded = true;
		Town.FoundedPeople = 10;
		Town.Latest.People = 10;
		Town.Averages.People = 10;
		Town.Land.bSurveyed = true;
		Town.Land.Woodland = Woodland;
		Town.Land.Stone = Stone;
		return Town;
	}

	FDANpcRecord MakeNpc(int64 Id, int64 Coins, FName TownRegion = Mill)
	{
		FDANpcRecord Npc;
		Npc.Id = FDANpcId(Id);
		Npc.Coins = Coins;
		Npc.HomeRegion = TownRegion;
		Npc.ArchetypeId = TEXT("Archetype_EmberCrown_Smith");
		return Npc;
	}

	/** How often each template comes up over many plots. */
	TMap<FName, int32> CountPicks(const FDATownState& Town, const FDANpcBuildOwner& Owner, const TArray<FName>& Allowed, const FDANpcBuildRules& Rules)
	{
		TMap<FName, int32> Out;
		for (int32 Seed = 1; Seed <= 200; ++Seed)
		{
			FDANpcBuildPlan Plan;
			if (FDANpcBuilders::MakePlan(Town, Owner, Allowed, Seed * 104729, FVector2D(550.0, 500.0), FDAPartRules(), FDAStructureLimits(), Rules, Plan))
			{
				++Out.FindOrAdd(Plan.TemplateId);
			}
		}
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcBuilderChoiceTest, "DA.Livelihoods.Towns.Building.Choice", DALivelihoodTests::Flags)

bool FDANpcBuilderChoiceTest::RunTest(const FString& Parameters)
{
	using namespace DANpcBuilderTests;
	FDANpcBuildRules Rules;
	FDANpcBuildOwner Smith;
	Smith.Npc = FDANpcId(1);
	Smith.Role = TEXT("Smith");
	Smith.Coins = 900;
	FDANpcBuildOwner Farmer;
	Farmer.Npc = FDANpcId(2);
	Farmer.Role = TEXT("Farmer");
	Farmer.Coins = 10;

	const TMap<FName, int32> ForSmith = CountPicks(MakeTown(TEXT("Faction_EmberCrown")), Smith, {}, Rules);
	const TMap<FName, int32> ForFarmer = CountPicks(MakeTown(TEXT("Faction_EmberCrown")), Farmer, {}, Rules);
	TestTrue(TEXT("A rich smith may have a workshop or a town house"), ForSmith.Contains(TEXT("Workshop")) && ForSmith.Contains(TEXT("TownHouse")) && !ForSmith.Contains(TEXT("Farmstead")));
	TestTrue(TEXT("a poor farmer a farmstead, but neither of those"), ForFarmer.Contains(TEXT("Farmstead")) && !ForFarmer.Contains(TEXT("Workshop")) && !ForFarmer.Contains(TEXT("TownHouse")));
	TestFalse(TEXT("The Barrow Clans never build town houses"), CountPicks(MakeTown(TEXT("Faction_Wyrdkin")), Smith, {}, Rules).Contains(TEXT("TownHouse")));
	const TMap<FName, int32> OnlyHuts = CountPicks(MakeTown(TEXT("Faction_EmberCrown")), Smith, {TEXT("Hut")}, Rules);
	TestTrue(TEXT("A settlement can be kept to some templates"), OnlyHuts.Num() == 1 && OnlyHuts.FindRef(TEXT("Hut")) == 200);
	TestTrue(TEXT("An unknown template builds nothing"), CountPicks(MakeTown(TEXT("Faction_EmberCrown")), Smith, {TEXT("Palace")}, Rules).IsEmpty());

	FDANpcBuildPlan Plan;
	TestTrue(TEXT("A house for the town itself"), FDANpcBuilders::MakePlan(MakeTown(TEXT("Faction_EmberCrown")), FDANpcBuildOwner(), {}, 7, FVector2D(550.0, 500.0), FDAPartRules(), FDAStructureLimits(), Rules, Plan));
	TestTrue(TEXT("has pieces and a bill"), Plan.Parts.Num() > 0 && Plan.Bill.Num() > 0);
	Rules.bUseMaterials = false;
	FDANpcBuilders::MakePlan(MakeTown(TEXT("Faction_EmberCrown")), FDANpcBuildOwner(), {}, 7, FVector2D(550.0, 500.0), FDAPartRules(), FDAStructureLimits(), Rules, Plan);
	TestTrue(TEXT("or no bill, with materials off"), Plan.Parts.Num() > 0 && Plan.Bill.IsEmpty());

	const auto Pick = [&Rules](const TCHAR* FactionId, float Woodland, float Stone)
	{
		const FDATownState Town = MakeTown(FactionId, Woodland, Stone);
		return FDANpcBuilders::PickMaterials(Town.Land, Rules.FindFaction(Town.FactionId), Rules);
	};
	const FDABuildMaterials Woods = Pick(TEXT("Faction_Unlisted"), 0.6f, 0.1f);
	const FDABuildMaterials Hills = Pick(TEXT("Faction_Unlisted"), 0.1f, 0.6f);
	TestTrue(TEXT("Timber and thatch in the woods"), Woods.GroundWalls == EDAPartMaterial::Timber && Woods.Roof == EDAPartMaterial::Thatch);
	TestTrue(TEXT("Stone and slate in the hills"), Hills.GroundWalls == EDAPartMaterial::Stone && Hills.Roof == EDAPartMaterial::Stone);
	const FDABuildMaterials Barrow = Pick(TEXT("Faction_Wyrdkin"), 0.6f, 0.1f);
	TestTrue(TEXT("Faction taste comes before the land"), Barrow.GroundWalls == EDAPartMaterial::Stone && Barrow.UpperWalls == EDAPartMaterial::Timber);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcBuilderStoreTest, "DA.Livelihoods.Towns.Building.Store", DALivelihoodTests::Flags)

bool FDANpcBuilderStoreTest::RunTest(const FString& Parameters)
{
	using namespace DANpcBuilderTests;
	FDANpcBuildRules Rules;
	const FName Log = FDANpcBuilders::LogItem();
	const FName Plank = FDANpcBuilders::PlankItem();
	const FName Stone = FDANpcBuilders::StoneItem();

	TMap<FName, int32> Store;
	FDANpcBuilders::Gather(MakeTown(TEXT("Faction_EmberCrown"), 0.8f, 0.f), 4, Rules, Store);
	TestEqual(TEXT("A full day's timber in the woods"), Store.FindRef(Log), 20);
	TestEqual(TEXT("and a little stone from far off"), Store.FindRef(Stone), 4);
	for (int32 Day = 0; Day < 100; ++Day)
	{
		FDANpcBuilders::Gather(MakeTown(TEXT("Faction_EmberCrown"), 0.8f, 0.f), 4, Rules, Store);
	}
	TestTrue(TEXT("The store fills up and stops"), Store.FindRef(Log) == Rules.StoreRoom && Store.FindRef(Stone) == Rules.StoreRoom);
	TMap<FName, int32> Bare;
	FDANpcBuilders::Gather(MakeTown(TEXT("Faction_EmberCrown")), 0, Rules, Bare);
	Rules.bBuildersGather = false;
	FDANpcBuilders::Gather(MakeTown(TEXT("Faction_EmberCrown")), 4, Rules, Bare);
	TestTrue(TEXT("Nobody to gather, or gathering off: nothing"), Bare.IsEmpty());

	Store.Reset();
	Store.Add(Log, 10);
	Store.Add(Plank, 1);
	FDANpcBuilders::Saw(6, Rules, Store);
	TestTrue(TEXT("Three logs become six planks"), Store.FindRef(Log) == 7 && Store.FindRef(Plank) == 7);
	FDANpcBuilders::Saw(5, Rules, Store);
	TestEqual(TEXT("Enough planks, no sawing"), Store.FindRef(Log), 7);
	FDANpcBuilders::Saw(500, Rules, Store);
	TestTrue(TEXT("No more than there are logs"), Store.FindRef(Log) == 0 && Store.FindRef(Plank) == 21);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcBuilderOwnerTest, "DA.Livelihoods.Towns.Building.Owners", DALivelihoodTests::Flags)

bool FDANpcBuilderOwnerTest::RunTest(const FString& Parameters)
{
	using namespace DANpcBuilderTests;
	TArray<FDANpcRecord> Npcs = {MakeNpc(1, 50), MakeNpc(2, 700), MakeNpc(4, 300), MakeNpc(5, 9000, TEXT("Region_Ford")), MakeNpc(7, 60), MakeNpc(8, 60)};
	Npcs[1].Family.Spouse = FDANpcId(4);
	Npcs[2].Family.Spouse = FDANpcId(2);
	Npcs[1].Family.Children = {FDANpcId(8), FDANpcId(7)};

	const FDANpcBuildOwner First = FDANpcBuilders::PickClaimant(Npcs, Mill, {});
	TestTrue(TEXT("The richest here claims first"), First.Npc == FDANpcId(2) && First.Role == TEXT("Smith") && First.Coins == 700);
	TestTrue(TEXT("then not their spouse, but the next, the elder of two equals"), FDANpcBuilders::PickClaimant(Npcs, Mill, {FDANpcId(2)}).Npc == FDANpcId(7));
	TestFalse(TEXT("Nobody left"), FDANpcBuilders::PickClaimant(Npcs, Mill, {FDANpcId(1), FDANpcId(2), FDANpcId(7), FDANpcId(8)}).Npc.IsValid());

	Npcs[1].bAlive = false;
	TestTrue(TEXT("The widow inherits"), FDANpcBuilders::PickHeir(Npcs, Npcs[1], {FDANpcId(2)}) == FDANpcId(4));
	Npcs[2].bAlive = false;
	TestTrue(TEXT("then the eldest child"), FDANpcBuilders::PickHeir(Npcs, Npcs[1], {FDANpcId(2)}) == FDANpcId(7));
	TestFalse(TEXT("then nobody"), FDANpcBuilders::PickHeir(Npcs, Npcs[1], {FDANpcId(7), FDANpcId(8)}).IsValid());

	TestTrue(TEXT("An owner survives being written down"), FDANpcBuilders::FromOwnerKey(FDANpcBuilders::ToOwnerKey(FDANpcId(123456789012))) == FDANpcId(123456789012));
	TestFalse(TEXT("A town's name is nobody"), FDANpcBuilders::FromOwnerKey(TEXT("Region_Mill")).IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcBuilderLimitTest, "DA.Livelihoods.Towns.Building.Limits", DALivelihoodTests::Flags)

bool FDANpcBuilderLimitTest::RunTest(const FString& Parameters)
{
	using namespace DANpcBuilderTests;
	FDANpcBuildRules Rules;
	Rules.MaxBuildsPerTown = 3;
	Rules.MaxBuildsInWorld = 10;
	const FName HomeFaction(TEXT("Faction_EmberCrown"));
	TestEqual(TEXT("The usual number"), FDANpcBuilders::GetSiteLimit(true, -1, HomeFaction, 0, 0, Rules), 3);
	TestEqual(TEXT("The settlement's own"), FDANpcBuilders::GetSiteLimit(true, 1, HomeFaction, 0, 0, Rules), 1);
	TestEqual(TEXT("Switched off here"), FDANpcBuilders::GetSiteLimit(false, 5, HomeFaction, 2, 2, Rules), 0);
	TestEqual(TEXT("The world is busy: only what is begun goes on"), FDANpcBuilders::GetSiteLimit(true, -1, HomeFaction, 1, 12, Rules), 1);
	TestEqual(TEXT("Room for one more"), FDANpcBuilders::GetSiteLimit(true, -1, HomeFaction, 1, 9, Rules), 2);
	Rules.MaxBuildsPerTown = -1;
	Rules.MaxBuildsInWorld = -1;
	TestEqual(TEXT("No limits"), FDANpcBuilders::GetSiteLimit(true, -1, HomeFaction, 1, 900, Rules), -1);
	Rules.Factions[0].bBuilds = false;
	TestEqual(TEXT("A faction that does not build"), FDANpcBuilders::GetSiteLimit(true, -1, Rules.Factions[0].FactionId, 0, 0, Rules), 0);

	// The day's plan keeps to the limit, and a town that may not build can still use an empty house.
	FDATownState Town = MakeTown(TEXT("Faction_EmberCrown"));
	Town.Mood = EDATownMood::Steady;
	Town.Latest.PeopleByRole.Add(TEXT("Labourer"), 9);
	TArray<FDATownPlotView> Plots;
	Plots.AddDefaulted(6);
	Plots[0].Stage = EDATownPlotStage::Building;
	Plots[0].Progress = 0.5f;
	FDATownPlotRules PlotRules;
	const auto CountSteps = [&Town, &Plots, &PlotRules](EDATownPlotStep Step)
	{
		int32 Count = 0;
		for (const FDATownPlotAction& Action : FDATownPlotPlanner::PlanDay(Town, 6, Plots, PlotRules))
		{
			Count += Action.Step == Step ? 1 : 0;
		}
		return Count;
	};
	TestTrue(TEXT("Three crews: work goes on and a plot is staked"), CountSteps(EDATownPlotStep::Build) == 1 && CountSteps(EDATownPlotStep::Stake) == 1);
	PlotRules.MaxSites = 1;
	TestTrue(TEXT("One at a time: no new stakes"), CountSteps(EDATownPlotStep::Build) == 1 && CountSteps(EDATownPlotStep::Stake) == 0);
	PlotRules.MaxSites = 0;
	TestTrue(TEXT("None: work stops"), CountSteps(EDATownPlotStep::Build) == 0 && CountSteps(EDATownPlotStep::Stake) == 0);
	Plots[1].Stage = EDATownPlotStage::Derelict;
	Plots[1].Progress = 1.f;
	TestEqual(TEXT("but an empty house is moved into"), CountSteps(EDATownPlotStep::Reoccupy), 1);
	return true;
}

#endif
