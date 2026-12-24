// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Village health: counts from the NPC simulation and farms, levels, smoothing, markers and the bell. Pure: no world.
// Run: Automation RunTests DA.Livelihoods.VillageHealth

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetype.h"
#include "DANpcArchetypePresets.h"
#include "DANpcMemory.h"
#include "DANpcSimulation.h"
#include "DANpcSocial.h"
#include "Farming/DAFarmTypes.h"
#include "Items/DAInventory.h"
#include "Tests/DALivelihoodTestCatalog.h"
#include "VillageHealth/DAVillageHealth.h"

namespace DAVillageHealthTests
{
	const FName TownA(TEXT("Region_VillageA"));
	const FName TownB(TEXT("Region_VillageB"));
	const FName GrainItem(TEXT("Item_Grain"));

	/** Preset items, recipes and archetypes, standing in for the catalog and NPC subsystems. */
	class FVillageWorld : public DALivelihoodTests::FPresetCatalog, public FDANpcArchetypeSource
	{
	public:
		FVillageWorld()
		{
			for (const FName Id : DANpcArchetypePresets::GetIds())
			{
				ArchetypeAssets.Add(Id, TStrongObjectPtr<UDANpcArchetype>(DANpcArchetypePresets::Create(Id, Package.Get())));
			}
		}

		virtual const UDANpcArchetype* FindArchetype(FName ArchetypeId) const override
		{
			const TStrongObjectPtr<UDANpcArchetype>* Found = ArchetypeAssets.Find(ArchetypeId);
			return Found ? Found->Get() : nullptr;
		}

		FDANpcId AddPerson(FDANpcSimulation& Npcs, const TCHAR* Role, FName Town, const FVector& Home = FVector::ZeroVector)
		{
			FDANpcSimContext Context(*this, *this, 4.0);
			FDANpcSpawnParams Params;
			Params.ArchetypeId = DANpcArchetypePresets::MakeId(TEXT("Faction_EmberCrown"), Role);
			Params.HomeRegion = Town;
			Params.HomeLocation = Home;
			return Npcs.AddNpc(Context, Params);
		}

		TMap<FName, TStrongObjectPtr<UDANpcArchetype>> ArchetypeAssets;
	};

	FDAVillageHealthInputs MakeHealthyInputs()
	{
		FDAVillageHealthInputs In;
		In.Living = 10;
		In.FedSum = 9.f;
		In.Crafters = 4;
		In.CraftersWorking = 3;
		In.Smiths = 2;
		In.SmithsWorking = 2;
		In.GrainHeld = 40;
		In.Plots = 4;
		In.PlotsInGrowth = 4;
		return In;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAVillageHealthLevelsTest, "DA.Livelihoods.VillageHealth.Levels", DALivelihoodTests::Flags)

bool FDAVillageHealthLevelsTest::RunTest(const FString& Parameters)
{
	const FDAVillageHealthRules Rules;

	const FDAVillageHealth Busy = FDAVillageHealthMath::Compute(DAVillageHealthTests::TownA, DAVillageHealthTests::MakeHealthyInputs(), Rules);
	TestEqual(TEXT("Region kept"), Busy.Region, DAVillageHealthTests::TownA);
	TestTrue(TEXT("A fed, full village smokes hard"), Busy.GetHearth() > 0.95f);
	TestTrue(TEXT("Both smiths working: full smithy"), Busy.GetSmithy() > 0.99f);
	TestTrue(TEXT("Three of four crafters working"), FMath::IsNearlyEqual(Busy.GetWorkshop(), 0.75f, 0.01f));
	TestTrue(TEXT("Full grain store and fields: full mill"), Busy.GetMill() > 0.99f);
	TestEqual(TEXT("No hunger"), Busy.Hunger, uint8(0));
	TestEqual(TEXT("No distress"), Busy.Distress, uint8(0));

	FDAVillageHealthInputs Hungry = DAVillageHealthTests::MakeHealthyInputs();
	Hungry.FedSum = 1.f;
	Hungry.Hungry = 9;
	Hungry.Starving = 6;
	Hungry.GrainHeld = 0;
	Hungry.PlotsInGrowth = 0;
	const FDAVillageHealth Famine = FDAVillageHealthMath::Compute(DAVillageHealthTests::TownA, Hungry, Rules);
	TestTrue(TEXT("Famine: hunger is high"), Famine.GetHunger() > 0.9f);
	TestTrue(TEXT("Famine: thin smoke"), Famine.GetHearth() < 0.3f && Famine.GetHearth() > 0.f);
	TestEqual(TEXT("Famine: the mill stands"), Famine.Mill, uint8(0));
	TestTrue(TEXT("Famine draws crows"), Famine.GetDistress() > Busy.GetDistress() + 0.3f);

	FDAVillageHealthInputs Small = DAVillageHealthTests::MakeHealthyInputs();
	Small.Living = 2;
	Small.FedSum = 2.f;
	TestTrue(TEXT("A hamlet smokes less than a town"), FDAVillageHealthMath::Compute(DAVillageHealthTests::TownA, Small, Rules).Hearth < Busy.Hearth);

	FDAVillageHealthInputs Troubled = DAVillageHealthTests::MakeHealthyInputs();
	Troubled.CrimesRecent = 2;
	Troubled.RootrotNearby = Rules.RootrotForFull;
	Troubled.DeadRecent = 1;
	Troubled.DeadTotal = 5;
	const FDAVillageHealth Hurt = FDAVillageHealthMath::Compute(DAVillageHealthTests::TownA, Troubled, Rules);
	TestTrue(TEXT("Half the crimes for full: half crime"), FMath::IsNearlyEqual(Hurt.GetCrime(), 0.5f, 0.01f));
	TestEqual(TEXT("Rootrot at full"), Hurt.Rootrot, uint8(255));
	TestEqual(TEXT("Dead total carried"), static_cast<int32>(Hurt.DeadTotal), 5);
	TestEqual(TEXT("Recent deaths carried"), static_cast<int32>(Hurt.RecentDeaths), 1);
	TestTrue(TEXT("Trouble raises distress"), Hurt.Distress > 0);

	FDAVillageHealthInputs Gone;
	Gone.DeadTotal = 7;
	const FDAVillageHealth Abandoned = FDAVillageHealthMath::Compute(DAVillageHealthTests::TownA, Gone, Rules);
	TestTrue(TEXT("Abandoned"), Abandoned.IsAbandoned());
	TestEqual(TEXT("Abandoned: no smoke"), Abandoned.Hearth, uint8(0));
	TestTrue(TEXT("Abandoned: crows gather"), Abandoned.GetDistress() >= Rules.AbandonedDistress - 0.01f);

	const FDAVillageHealth Empty = FDAVillageHealthMath::Compute(DAVillageHealthTests::TownA, FDAVillageHealthInputs(), Rules);
	TestFalse(TEXT("Never-lived-in is not abandoned"), Empty.IsAbandoned());
	TestEqual(TEXT("Never-lived-in: calm"), Empty.Distress, uint8(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAVillageHealthSmoothingTest, "DA.Livelihoods.VillageHealth.Smoothing", DALivelihoodTests::Flags)

bool FDAVillageHealthSmoothingTest::RunTest(const FString& Parameters)
{
	FDAVillageHealth Before;
	Before.Living = 5;
	Before.Smithy = 0;
	Before.Hunger = 0;
	FDAVillageHealth After = Before;
	After.Smithy = 255;
	After.Hunger = 200;
	FDAVillageHealthMath::SmoothActivity(Before, After, 0.3f);
	TestTrue(TEXT("Smithy moves part way"), After.Smithy > 50 && After.Smithy < 100);
	TestEqual(TEXT("Distress levels are not smoothed"), After.Hunger, uint8(200));

	FDAVillageHealth Close = Before;
	Close.Smithy = 254;
	FDAVillageHealth Target = Before;
	Target.Smithy = 255;
	FDAVillageHealthMath::SmoothActivity(Close, Target, 0.01f);
	TestEqual(TEXT("Never stalls one short"), Target.Smithy, uint8(255));

	FDAVillageHealth Emptied = Before;
	Emptied.Living = 0;
	Emptied.Hearth = 0;
	FDAVillageHealth Lit = Before;
	Lit.Hearth = 255;
	FDAVillageHealthMath::SmoothActivity(Lit, Emptied, 0.3f);
	TestEqual(TEXT("A village that just emptied goes cold at once"), Emptied.Hearth, uint8(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAVillageHealthMarkersTest, "DA.Livelihoods.VillageHealth.Markers", DALivelihoodTests::Flags)

bool FDAVillageHealthMarkersTest::RunTest(const FString& Parameters)
{
	TArray<FDAVillageMarker> Markers;
	Markers.Emplace(EDAVillageMarkerKind::BlightedPlot, FName(TEXT("Plot_B")), FVector::ZeroVector);
	Markers.Emplace(EDAVillageMarkerKind::BlightedPlot, FName(TEXT("Plot_A")), FVector::ZeroVector);
	Markers.Emplace(EDAVillageMarkerKind::FouledWell, FName(TEXT("Well_1")), FVector::ZeroVector);
	Markers.Emplace(EDAVillageMarkerKind::SaltRing, FName(TEXT("SaltRing")), FVector::ZeroVector);
	FDAVillageHealthMath::SelectMarkers(Markers, 3);
	if (!TestEqual(TEXT("Capped"), Markers.Num(), 3))
	{
		return false;
	}
	TestEqual(TEXT("Salt ring first"), Markers[0].Kind, EDAVillageMarkerKind::SaltRing);
	TestEqual(TEXT("Then wells"), Markers[1].Kind, EDAVillageMarkerKind::FouledWell);
	TestEqual(TEXT("Then fields by key"), Markers[2].Key, FName(TEXT("Plot_A")));

	const FVector Centre(100.f, 100.f, 50.f);
	const FVector Ring = FDAVillageHealthMath::SaltRingSpot(Centre, 3000.f, FVector(100.f, 9000.f, 0.f));
	TestTrue(TEXT("Ring on the edge, toward the Rootrot"), Ring.Equals(FVector(100.f, 3100.f, 50.f), 0.5f));
	TestTrue(TEXT("No direction: still on the edge"), FMath::IsNearlyEqual(static_cast<float>(FVector::Dist2D(FDAVillageHealthMath::SaltRingSpot(Centre, 3000.f, Centre), Centre)), 3000.f, 0.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAVillageHealthBellTest, "DA.Livelihoods.VillageHealth.Bell", DALivelihoodTests::Flags)

bool FDAVillageHealthBellTest::RunTest(const FString& Parameters)
{
	FDAVillageBellTracker Bell;
	TestEqual(TEXT("First sight: silent (no year of funerals on login)"), Bell.Observe(DAVillageHealthTests::TownA, 12, 5), 0);
	TestEqual(TEXT("No change: silent"), Bell.Observe(DAVillageHealthTests::TownA, 12, 5), 0);
	TestEqual(TEXT("One death: one toll"), Bell.Observe(DAVillageHealthTests::TownA, 13, 5), 1);
	TestEqual(TEXT("Many deaths: capped"), Bell.Observe(DAVillageHealthTests::TownA, 30, 5), 5);
	TestEqual(TEXT("Going down (a new world): silent"), Bell.Observe(DAVillageHealthTests::TownA, 2, 5), 0);
	TestEqual(TEXT("And counts from there"), Bell.Observe(DAVillageHealthTests::TownA, 3, 5), 1);
	TestEqual(TEXT("Each settlement apart"), Bell.Observe(DAVillageHealthTests::TownB, 3, 5), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAVillageHealthGatherTest, "DA.Livelihoods.VillageHealth.Gather", DALivelihoodTests::Flags)

bool FDAVillageHealthGatherTest::RunTest(const FString& Parameters)
{
	DAVillageHealthTests::FVillageWorld World;
	FDANpcSimulation Npcs;
	const FDANpcId Smith = World.AddPerson(Npcs, TEXT("Smith"), DAVillageHealthTests::TownA);
	const FDANpcId Cook = World.AddPerson(Npcs, TEXT("Cook"), DAVillageHealthTests::TownA, FVector(500.f, 0.f, 0.f));
	World.AddPerson(Npcs, TEXT("Labourer"), DAVillageHealthTests::TownA, FVector(800.f, 0.f, 0.f));
	const FDANpcId Doomed = World.AddPerson(Npcs, TEXT("Labourer"), DAVillageHealthTests::TownA);
	World.AddPerson(Npcs, TEXT("Smith"), DAVillageHealthTests::TownB);
	if (!TestTrue(TEXT("NPCs added"), Smith.IsValid() && Cook.IsValid() && Doomed.IsValid()))
	{
		return false;
	}
	TestTrue(TEXT("Killed"), Npcs.KillNpc(Doomed, EDANpcDeathCause::Starvation));
	FDAInventory* Bag = Npcs.GetMutableInventory(Cook);
	if (!TestNotNull(TEXT("Cook has a bag"), Bag))
	{
		return false;
	}
	TestEqual(TEXT("Grain stored"), Bag->AddItem(World, DAVillageHealthTests::GrainItem, 3), EDAInventoryResult::Success);

	FDANpcSocialSystem Social;
	const FDANpcSocialRules SocialRules;
	FDANpcFact Theft;
	Theft.Kind = EDAFactKind::Robbed;
	Theft.Actor = FDAPersonRef::FromPlayer(7);
	Theft.Target = FDAPersonRef::FromNpc(Cook);
	Theft.Region = DAVillageHealthTests::TownA;
	Theft.Location = FVector::ZeroVector;
	TestTrue(TEXT("Theft reported"), Social.ReportIncident(Npcs, SocialRules, Theft) > 0);
	FDANpcFact Kindness = Theft;
	Kindness.Kind = EDAFactKind::Helped;
	Social.ReportIncident(Npcs, SocialRules, Kindness);

	TMap<FName, FDAVillageHealthInputs> Counts;
	Counts.Add(DAVillageHealthTests::TownA);
	TSet<FName> Grain;
	Grain.Add(DAVillageHealthTests::GrainItem);
	const FDAVillageHealthRules Rules;
	FDAVillageHealthMath::GatherNpcs(Npcs, Grain, Rules, [](FName ArchetypeId) { return DANpcArchetypePresets::GetRole(ArchetypeId); }, Counts);

	TestEqual(TEXT("Untracked regions are left out"), Counts.Num(), 1);
	const FDAVillageHealthInputs& A = Counts.FindChecked(DAVillageHealthTests::TownA);
	TestEqual(TEXT("Living"), A.Living, 3);
	TestEqual(TEXT("Dead"), A.DeadTotal, 1);
	TestEqual(TEXT("Died just now: recent"), A.DeadRecent, 1);
	TestEqual(TEXT("Crafters: the smith and the cook"), A.Crafters, 2);
	TestEqual(TEXT("One smith"), A.Smiths, 1);
	TestEqual(TEXT("Grain counted"), A.GrainHeld, 3);
	TestEqual(TEXT("One crime, counted once however many remember it; kindness is no crime"), A.CrimesRecent, 1);
	TestTrue(TEXT("Fed people add to the fed sum"), A.FedSum > 0.f);

	TArray<FDAFarmPlot> Plots;
	FDAFarmPlot& Growing = Plots.AddDefaulted_GetRef();
	Growing.Key = TEXT("Plot_1");
	Growing.Region = DAVillageHealthTests::TownA;
	Growing.State = EDACropState::Growing;
	FDAFarmPlot& Fallow = Plots.AddDefaulted_GetRef();
	Fallow.Key = TEXT("Plot_2");
	Fallow.Region = DAVillageHealthTests::TownA;
	FDAFarmPlot& Foreign = Plots.AddDefaulted_GetRef();
	Foreign.Key = TEXT("Plot_3");
	Foreign.Region = DAVillageHealthTests::TownB;
	FDAVillageHealthMath::GatherPlots(Plots, Counts);
	TestEqual(TEXT("Plots in the region"), Counts.FindChecked(DAVillageHealthTests::TownA).Plots, 2);
	TestEqual(TEXT("Plots in growth"), Counts.FindChecked(DAVillageHealthTests::TownA).PlotsInGrowth, 1);
	return true;
}

#endif
