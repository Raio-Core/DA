// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// NPC farming: crop growth over sim time and seasons, tending and yields, household plots and inheritance, pens that
// feed, lay, starve and are slaughtered, the food flow into NPC inventories and meals, and the save section.
// Run: Automation RunTests DA.Simulation.Farming

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetype.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulation.h"
#include "Farming/DAFarmPersistence.h"
#include "Farming/DAFarmSimulation.h"
#include "Items/DAInventory.h"
#include "Tests/DALivelihoodTestCatalog.h"

namespace DAFarmingTests
{
	const FName Grain(TEXT("Item_Grain"));
	const FName Egg(TEXT("Item_Egg"));
	const FName RawMeat(TEXT("Item_RawMeat"));
	const FName SaltedMeat(TEXT("Item_SaltedMeat"));
	const FName Region(TEXT("Region_Test"));
	constexpr double Hour = 3600.0;
	constexpr double Day = 24.0 * Hour;

	/** Preset items and recipes plus the preset archetypes, standing in for the catalog and NPC subsystems. */
	class FWorld : public DALivelihoodTests::FPresetCatalog, public FDANpcArchetypeSource
	{
	public:
		FWorld()
		{
			for (const FName Id : DANpcArchetypePresets::GetIds())
			{
				Archetypes.Add(Id, TStrongObjectPtr<UDANpcArchetype>(DANpcArchetypePresets::Create(Id, Package.Get())));
			}
		}

		virtual const UDANpcArchetype* FindArchetype(FName ArchetypeId) const override
		{
			const TStrongObjectPtr<UDANpcArchetype>* Found = Archetypes.Find(ArchetypeId);
			return Found ? Found->Get() : nullptr;
		}

		FDANpcId Add(FDANpcSimulation& Npcs, const TCHAR* Role, const TCHAR* Name, const FVector& Home = FVector::ZeroVector)
		{
			FDANpcSimContext Context(*this, *this, 4.0);
			FDANpcSpawnParams Params;
			Params.ArchetypeId = DANpcArchetypePresets::MakeId(TEXT("Faction_EmberCrown"), Role);
			Params.DisplayName = Name;
			Params.HomeRegion = Region;
			Params.HomeLocation = Home;
			return Npcs.AddNpc(Context, Params);
		}

		TMap<FName, TStrongObjectPtr<UDANpcArchetype>> Archetypes;
	};

	FDAFarmPlot MakePlot(const TCHAR* Key, FName Crop, EDAFarmOwnership Ownership = EDAFarmOwnership::Village, FDANpcId Owner = FDANpcId())
	{
		FDAFarmPlot Plot;
		Plot.Key = Key;
		Plot.Ownership = Ownership;
		Plot.Owner = Owner;
		Plot.Region = Region;
		Plot.Location = FVector(500.f, 0.f, 0.f);
		Plot.CropId = Crop;
		return Plot;
	}

	FDAAnimalPen MakePen(const TCHAR* Key, FName Kind, int32 Count, float AgeHours, float Feed, FDANpcId Owner = FDANpcId())
	{
		FDAAnimalPen Pen;
		Pen.Key = Key;
		Pen.Ownership = EDAFarmOwnership::Household;
		Pen.Owner = Owner;
		Pen.Region = Region;
		Pen.Location = FVector(0.f, 300.f, 0.f);
		Pen.Capacity = 8;
		Pen.Feed = Feed;
		for (int32 i = 0; i < Count; ++i)
		{
			FDAFarmAnimal& A = Pen.Animals.AddDefaulted_GetRef();
			A.Kind = Kind;
			A.AgeSimHours = AgeHours;
		}
		return Pen;
	}

	int32 CountEvents(const TArray<FDAFarmEvent>& Events, EDAFarmEventType Type, FDANpcId Npc = FDANpcId())
	{
		int32 N = 0;
		for (const FDAFarmEvent& E : Events)
		{
			N += (E.Type == Type && (!Npc.IsValid() || E.Npc == Npc)) ? 1 : 0;
		}
		return N;
	}

	void ClearFood(FDANpcSimulation& Npcs, FDANpcId Id)
	{
		if (FDAInventory* Inv = Npcs.GetMutableInventory(Id))
		{
			Inv->RemoveItem(SaltedMeat, Inv->CountItem(SaltedMeat));
			Inv->RemoveItem(Grain, Inv->CountItem(Grain));
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmCropCycleTest, "DA.Simulation.Farming.FieldIsTendedAndHarvestedIntoInventory", DALivelihoodTests::Flags)
bool FDAFarmCropCycleTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	FWorld World;
	FDANpcSimulation Npcs;
	const FDANpcId Farmer = World.Add(Npcs, TEXT("Farmer"), TEXT("Wat Field"));
	const int32 GrainBefore = Npcs.FindNpc(Farmer)->Inventory.CountItem(Grain);

	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	FDAFarmSimulation Farms;
	TestTrue(TEXT("Add the field"), Farms.AddPlot(MakePlot(TEXT("Field_A"), TEXT("Crop_Wheat"))));
	FDAFarmStepContext Context(World, Npcs, Rules, EDASeason::Spring);

	TArray<FDAFarmEvent> Events;
	Farms.Step(Context, Hour, &Events);
	TestEqual(TEXT("The farmer sows the fallow field in spring"), CountEvents(Events, EDAFarmEventType::Sowed, Farmer), 1);
	TestTrue(TEXT("It is growing"), Farms.FindPlot(TEXT("Field_A"))->State == EDACropState::Growing);

	Farms.Step(Context, 12.0 * Day, &Events);
	TestTrue(TEXT("The farmer tends it as care wears off"), CountEvents(Events, EDAFarmEventType::Tended, Farmer) > 0);
	TestEqual(TEXT("And harvests it once ripe"), CountEvents(Events, EDAFarmEventType::Harvested, Farmer), 1);
	int32 Harvested = 0;
	for (const FDAFarmEvent& E : Events)
	{
		Harvested += E.Type == EDAFarmEventType::Harvested ? E.Count : 0;
	}
	const int32 WheatYield = Rules.FindCrop(TEXT("Crop_Wheat"))->BaseYield;
	TestTrue(*FString::Printf(TEXT("A tended field gives most of its yield (%d of %d)"), Harvested, WheatYield),
		Harvested >= WheatYield * 3 / 4 && Harvested <= WheatYield);
	TestEqual(TEXT("The harvest is in the farmer's own pack"), Npcs.FindNpc(Farmer)->Inventory.CountItem(Grain), GrainBefore + Harvested);
	FVector Where;
	FName Site;
	TestTrue(TEXT("Bodies can find where the farmer works"), Farms.GetRecentWorkSite(Farmer, Farms.GetSimTimeSeconds(), 24.0 * 12.0, Where, Site));
	TestTrue(TEXT("At the field"), Site == FName(TEXT("Field_A")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmSeasonTest, "DA.Simulation.Farming.WinterStopsMostCrops", DALivelihoodTests::Flags)
bool FDAFarmSeasonTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	FWorld World;
	FDANpcSimulation Npcs; // nobody to work: growth alone
	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	FDAFarmSimulation Farms;
	FDAFarmPlot Wheat = MakePlot(TEXT("Wheat"), TEXT("Crop_Wheat"));
	Wheat.State = EDACropState::Growing;
	Wheat.Growth = 0.5f;
	FDAFarmPlot Turnip = MakePlot(TEXT("Turnip"), TEXT("Crop_Turnip"));
	Turnip.State = EDACropState::Growing;
	Turnip.Growth = 0.2f;
	Farms.AddPlot(Wheat);
	Farms.AddPlot(Turnip);

	Farms.Step(FDAFarmStepContext(World, Npcs, Rules, EDASeason::Winter), 2.0 * Day);
	TestEqual(TEXT("Wheat stands still in winter"), Farms.FindPlot(TEXT("Wheat"))->Growth, 0.5f);
	TestTrue(TEXT("Turnips keep growing"), Farms.FindPlot(TEXT("Turnip"))->Growth > 0.2f);

	// Untended growth runs at MinCareGrowth of full speed.
	FDAFarmSimulation Neglect;
	FDAFarmPlot Cabbage = MakePlot(TEXT("Cabbage"), TEXT("Crop_Cabbage"));
	Cabbage.State = EDACropState::Growing;
	Neglect.AddPlot(Cabbage);
	const FDACropSpec* Spec = Rules.FindCrop(TEXT("Crop_Cabbage"));
	Neglect.Step(FDAFarmStepContext(World, Npcs, Rules, EDASeason::Summer), Spec->GrowSimHours * Hour);
	TestTrue(TEXT("A neglected patch grows at the slow rate"), FMath::IsNearlyEqual(Neglect.FindPlot(TEXT("Cabbage"))->Growth, Rules.MinCareGrowth, 0.01f));

	// Ripe and left alone, it rots.
	FDAFarmSimulation Rot;
	FDAFarmPlot Ripe = MakePlot(TEXT("Ripe"), TEXT("Crop_Cabbage"));
	Ripe.State = EDACropState::Ripe;
	Rot.AddPlot(Ripe);
	TArray<FDAFarmEvent> Events;
	Rot.Step(FDAFarmStepContext(World, Npcs, Rules, EDASeason::Summer), (Rules.RipeRotSimHours + 1.0) * Hour, &Events);
	TestEqual(TEXT("It rots"), CountEvents(Events, EDAFarmEventType::CropRotted), 1);
	TestTrue(TEXT("And the plot is fallow"), Rot.FindPlot(TEXT("Ripe"))->State == EDACropState::Fallow);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmWorkingTest, "DA.Simulation.Farming.LabourersWorkTheIronSeamAndWearOutPickaxes", DALivelihoodTests::Flags)
bool FDAFarmWorkingTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	const FName SeamOre(TEXT("Item_IronOre"));
	const FName PickaxeItem(TEXT("Item_Pickaxe"));
	FWorld World;
	FDANpcSimulation Npcs;
	const FDANpcId Digger = World.Add(Npcs, TEXT("Labourer"), TEXT("Hob Delver"));
	const FDANpcId Ploughman = World.Add(Npcs, TEXT("Farmer"), TEXT("Wat Field"));
	TestEqual(TEXT("A labourer starts with a pickaxe"), Npcs.FindNpc(Digger)->Inventory.CountItem(PickaxeItem), 1);
	TestEqual(TEXT("A farmer has none"), Npcs.FindNpc(Ploughman)->Inventory.CountItem(PickaxeItem), 0);

	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	const FDACropSpec* Seam = Rules.FindCrop(TEXT("Working_IronSeam"));
	if (!TestNotNull(TEXT("The default rules have an iron seam"), Seam))
	{
		return false;
	}
	FDAFarmSimulation Farms;
	Farms.AddPlot(MakePlot(TEXT("Seam"), Seam->CropId));
	// Midwinter: no field can be sown, but a seam can be opened.
	FDAFarmStepContext Context(World, Npcs, Rules, EDASeason::Winter);
	TArray<FDAFarmEvent> Events;
	Farms.Step(Context, Hour, &Events);
	TestEqual(TEXT("The labourer opens the seam in winter"), CountEvents(Events, EDAFarmEventType::Sowed, Digger), 1);
	TestEqual(TEXT("The farmer has no pickaxe and leaves it"), CountEvents(Events, EDAFarmEventType::Sowed, Ploughman), 0);

	// Frozen ground: winter digging goes at the seam's winter pace. The load answers to the labourer's skill (where they
	// start is seeded per NPC), their new pickaxe, how fed and rested they are, and the seam's richness.
	const FDAWorkingSpec& Spec = Seam->Working;
	const float StartSkill = Farms.GetWorkerSkill(*Seam, Digger);
	TestTrue(TEXT("A starting skill within the spec's range"), StartSkill >= Spec.StartSkillMin && StartSkill <= Spec.StartSkillMax);
	const FDANpcRecord* DiggerRecord = Npcs.FindNpc(Digger);
	const int32 Expected = FMath::Max(1, FMath::RoundToInt(Seam->BaseYield
		* Spec.LoadShare(StartSkill, 1.f, FDAWorkingSpec::Vigour(DiggerRecord->Needs.Hunger, DiggerRecord->Needs.Rest), 1.f)));
	Events.Reset();
	Farms.Step(Context, (Seam->GrowSimHours / Spec.PaceFor(EDASeason::Winter, 0.f) + 3.0) * Hour, &Events);
	TestEqual(TEXT("A seam needs no tending"), CountEvents(Events, EDAFarmEventType::Tended), 0);
	TestEqual(TEXT("The load is what skill, tool, vigour and richness make it"), Npcs.FindNpc(Digger)->Inventory.CountItem(SeamOre), Expected);
	TestEqual(TEXT("Into the labourer's pack only"), Npcs.FindNpc(Ploughman)->Inventory.CountItem(SeamOre), 0);
	TestTrue(TEXT("The labourer learned from it"), Farms.GetWorkerSkill(*Seam, Digger) > StartSkill);
	TestTrue(TEXT("The seam gave some of itself"), Farms.FindPlot(TEXT("Seam"))->Richness < 1.f);
	const FDAFarmWorker* Worker = Farms.FindWorker(Digger);
	const FDAFarmWorkerValue* Edge = Worker ? FDAFarmWorker::Find(Worker->Tools, PickaxeItem) : nullptr;
	TestTrue(TEXT("And the pickaxe lost some of its edge"), Edge && Edge->Value < 1.f && Edge->Value > 0.f);

	// Left ripe, ore waits for someone instead of rotting.
	FDAFarmSimulation Idle;
	FDAFarmPlot Ripe = MakePlot(TEXT("Ripe"), Seam->CropId);
	Ripe.State = EDACropState::Ripe;
	Idle.AddPlot(Ripe);
	FDANpcSimulation Nobody;
	Events.Reset();
	Idle.Step(FDAFarmStepContext(World, Nobody, Rules, EDASeason::Summer), (Rules.RipeRotSimHours + 24.0) * Hour, &Events);
	TestEqual(TEXT("Ore never rots"), CountEvents(Events, EDAFarmEventType::CropRotted), 0);

	// Worked until the pickaxe breaks: it is used up, and the labourer digs no more until they buy one.
	FDAInventory* Pack = Npcs.GetMutableInventory(Digger);
	Events.Reset();
	for (int32 Trip = 0; Trip < 60 && Pack->CountItem(PickaxeItem) > 0; ++Trip)
	{
		Pack->RemoveItem(SeamOre, Pack->CountItem(SeamOre)); // sold at market
		Farms.Step(Context, (Seam->GrowSimHours / Spec.PaceFor(EDASeason::Winter, 0.f) + 6.0) * Hour, &Events);
	}
	TestEqual(TEXT("The pickaxe breaks once"), CountEvents(Events, EDAFarmEventType::ToolWorn, Digger), 1);
	TestEqual(TEXT("And is gone"), Pack->CountItem(PickaxeItem), 0);
	const int32 Loads = CountEvents(Events, EDAFarmEventType::Harvested, Digger);
	TestTrue(*FString::Printf(TEXT("After a working life of several loads (%d)"), Loads), Loads >= 5 && Loads <= 20);
	Events.Reset();
	Farms.Step(Context, 2.0 * Seam->GrowSimHours * Hour, &Events);
	TestEqual(TEXT("No pickaxe, no more digging"), CountEvents(Events, EDAFarmEventType::Sowed) + CountEvents(Events, EDAFarmEventType::Harvested), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmWorkingCurvesTest, "DA.Simulation.Farming.WorkingLoadsAnswerToSkillToolVigourAndRichness", DALivelihoodTests::Flags)
bool FDAFarmWorkingCurvesTest::RunTest(const FString& Parameters)
{
	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	const FDACropSpec* SeamCrop = Rules.FindCrop(TEXT("Working_IronSeam"));
	const FDACropSpec* LotCrop = Rules.FindCrop(TEXT("Working_Woodlot"));
	if (!TestNotNull(TEXT("Seam"), SeamCrop) || !TestNotNull(TEXT("Woodlot"), LotCrop))
	{
		return false;
	}
	const FDAWorkingSpec& Spec = SeamCrop->Working;
	TestEqual(TEXT("Skill 0 is a novice"), Spec.Learned(0.f), 0.f);
	TestTrue(TEXT("Skill 100 is a master"), FMath::IsNearlyEqual(Spec.Learned(100.f), 1.f, 0.001f));
	TestTrue(TEXT("Learning is quick early and slow late"), Spec.Learned(25.f) - Spec.Learned(0.f) > Spec.Learned(100.f) - Spec.Learned(75.f));

	// Every factor moves the load the way it should, smoothly, with no cliff.
	const float Base = Spec.LoadShare(30.f, 0.8f, 0.8f, 0.8f);
	TestTrue(TEXT("More skill, bigger load"), Spec.LoadShare(60.f, 0.8f, 0.8f, 0.8f) > Base);
	TestTrue(TEXT("A sharper tool, bigger load"), Spec.LoadShare(30.f, 1.f, 0.8f, 0.8f) > Base);
	TestTrue(TEXT("Fed and rested, bigger load"), Spec.LoadShare(30.f, 0.8f, 1.f, 0.8f) > Base);
	TestTrue(TEXT("A richer seam, bigger load"), Spec.LoadShare(30.f, 0.8f, 0.8f, 1.f) > Base);
	TestTrue(TEXT("A master with everything in their favour beats the base yield"), Spec.LoadShare(100.f, 1.f, 1.f, 1.f) > 1.f);
	TestTrue(TEXT("A spent novice with a worn tool on a worked-out seam still brings something"), Spec.LoadShare(0.f, 0.f, 0.f, 0.f) > 0.f);
	float Previous = Spec.LoadShare(0.f, 1.f, 1.f, 1.f);
	bool bSmooth = true;
	for (int32 Skill = 1; Skill <= 100; ++Skill)
	{
		const float Next = Spec.LoadShare(static_cast<float>(Skill), 1.f, 1.f, 1.f);
		bSmooth &= Next >= Previous && Next - Previous < 0.05f;
		Previous = Next;
	}
	TestTrue(TEXT("The load rises with skill in small steps"), bSmooth);

	TestEqual(TEXT("Vigour is full when fed and rested"), FDAWorkingSpec::Vigour(1.f, 1.f), 1.f);
	TestTrue(TEXT("And falls with hunger or fatigue"), FDAWorkingSpec::Vigour(0.3f, 1.f) < 1.f && FDAWorkingSpec::Vigour(1.f, 0.3f) < 1.f);

	TestTrue(TEXT("A master wears a pick slower than a novice"), Spec.WearFor(100.f, 1.f, 1.f) < Spec.WearFor(0.f, 1.f, 1.f));
	TestTrue(TEXT("A tired worker wears it faster"), Spec.WearFor(30.f, 0.2f, 1.f) > Spec.WearFor(30.f, 1.f, 1.f));
	TestTrue(TEXT("A novice learns more from a load than an expert"), Spec.GainFor(10.f, 1.f) > Spec.GainFor(80.f, 1.f));
	TestEqual(TEXT("Nothing left to learn at 100"), Spec.GainFor(100.f, 1.f), 0.f);

	TestTrue(TEXT("Frozen ground slows the digging"), Spec.PaceFor(EDASeason::Winter, 0.f) < Spec.PaceFor(EDASeason::Spring, 0.f));
	TestTrue(TEXT("Felling goes well in winter"), LotCrop->Working.PaceFor(EDASeason::Winter, 0.f) >= LotCrop->Working.PaceFor(EDASeason::Summer, 0.f));
	TestTrue(TEXT("A storm slows the work"), Spec.PaceFor(EDASeason::Summer, 1.f) < Spec.PaceFor(EDASeason::Summer, 0.3f));
	TestTrue(TEXT("Light weather barely does"), Spec.PaceFor(EDASeason::Summer, 0.1f) > 0.95f * Spec.PaceFor(EDASeason::Summer, 0.f));

	// A seam worked hard gives less until it rests, then comes back.
	using namespace DAFarmingTests;
	FWorld World;
	FDANpcSimulation Npcs;
	FDAFarmSimulation Farms;
	FDAFarmPlot Tired = MakePlot(TEXT("Tired"), SeamCrop->CropId);
	Tired.Richness = 0.4f;
	Farms.AddPlot(Tired);
	Farms.Step(FDAFarmStepContext(World, Npcs, Rules, EDASeason::Summer), 10.0 * Day);
	TestTrue(TEXT("A resting seam recovers"), FMath::IsNearlyEqual(Farms.FindPlot(TEXT("Tired"))->Richness, 0.4f + 10.f * Spec.RecoveryPerSimDay, 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmHouseholdTest, "DA.Simulation.Farming.HouseholdSharesAndInheritsItsPlot", DALivelihoodTests::Flags)
bool FDAFarmHouseholdTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	FWorld World;
	FDANpcSimulation Npcs;
	const FDANpcId Husband = World.Add(Npcs, TEXT("Smith"), TEXT("Osric Hale"));
	const FDANpcId Wife = World.Add(Npcs, TEXT("Carpenter"), TEXT("Edith Hale"));
	const FDANpcId Neighbour = World.Add(Npcs, TEXT("Farmer"), TEXT("Wat Field"));
	TestTrue(TEXT("Married"), Npcs.LinkSpouses(Husband, Wife));

	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	FDAFarmSimulation Farms;
	Farms.AddPlot(MakePlot(TEXT("Patch"), TEXT("Crop_Cabbage"), EDAFarmOwnership::Household, Husband));
	FDAFarmStepContext Context(World, Npcs, Rules, EDASeason::Summer);
	TArray<FDAFarmEvent> Events;
	Farms.Step(Context, 8.0 * Day, &Events);

	TestEqual(TEXT("The neighbouring farmer leaves the family patch alone"),
		CountEvents(Events, EDAFarmEventType::Sowed, Neighbour) + CountEvents(Events, EDAFarmEventType::Tended, Neighbour) + CountEvents(Events, EDAFarmEventType::Harvested, Neighbour), 0);
	TestTrue(TEXT("The household works it"), CountEvents(Events, EDAFarmEventType::Sowed, Husband) + CountEvents(Events, EDAFarmEventType::Sowed, Wife) > 0);
	TestTrue(TEXT("Cabbages reach the household"),
		Npcs.FindNpc(Husband)->Inventory.CountItem(TEXT("Item_Cabbage")) + Npcs.FindNpc(Wife)->Inventory.CountItem(TEXT("Item_Cabbage")) > 0);

	TestTrue(TEXT("The husband dies"), Npcs.KillNpc(Husband, EDANpcDeathCause::Killed));
	Events.Reset();
	Farms.Step(Context, Hour, &Events);
	TestTrue(TEXT("The widow inherits the patch"), Farms.FindPlot(TEXT("Patch"))->Owner == Wife);
	TestEqual(TEXT("Once"), CountEvents(Events, EDAFarmEventType::OwnerChanged), 1);
	Events.Reset();
	Farms.Step(Context, 8.0 * Day, &Events);
	TestTrue(TEXT("And works it herself"), CountEvents(Events, EDAFarmEventType::Sowed, Wife) + CountEvents(Events, EDAFarmEventType::Tended, Wife)
		+ CountEvents(Events, EDAFarmEventType::Harvested, Wife) > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmPenTest, "DA.Simulation.Farming.HensLayWhenFedAndStarveWhenNot", DALivelihoodTests::Flags)
bool FDAFarmPenTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	FWorld World;
	FDANpcSimulation Npcs;
	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	const float Grown = Rules.FindAnimal(TEXT("Chicken"))->MatureSimHours;

	FDAFarmSimulation Hungry;
	Hungry.AddPen(MakePen(TEXT("Coop"), TEXT("Chicken"), 3, Grown, 0.f));
	TArray<FDAFarmEvent> Events;
	Hungry.Step(FDAFarmStepContext(World, Npcs, Rules, EDASeason::Summer), 5.0 * Day, &Events);
	TestEqual(TEXT("Unfed hens starve"), CountEvents(Events, EDAFarmEventType::AnimalDied), 3);
	TestEqual(TEXT("And lay nothing"), Hungry.FindPen(TEXT("Coop"))->CountStored(), 0);

	FDAFarmSimulation Fed;
	Fed.AddPen(MakePen(TEXT("Coop"), TEXT("Chicken"), 3, Grown, 10.f));
	Fed.Step(FDAFarmStepContext(World, Npcs, Rules, EDASeason::Summer), 2.0 * Day);
	TestEqual(TEXT("Three fed hens lay six eggs in two days"), Fed.FindPen(TEXT("Coop"))->CountStored(), 6);
	TestEqual(TEXT("None died"), Fed.FindPen(TEXT("Coop"))->Animals.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmForageTest, "DA.Simulation.Farming.ForagingStretchesFeedLessInWinter", DALivelihoodTests::Flags)
bool FDAFarmForageTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	FWorld World;
	FDANpcSimulation Npcs;
	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	const FDAAnimalSpec& Hen = *Rules.FindAnimal(TEXT("Chicken"));
	auto FeedEaten = [&](EDASeason Season)
	{
		FDAFarmSimulation Farms;
		Farms.AddPen(MakePen(TEXT("Coop"), TEXT("Chicken"), 1, Hen.MatureSimHours, 10.f));
		Farms.Step(FDAFarmStepContext(World, Npcs, Rules, Season), 4.0 * Day);
		return 10.f - Farms.FindPen(TEXT("Coop"))->Feed;
	};
	TestEqual(TEXT("In summer a hen finds part of its feed"), FeedEaten(EDASeason::Summer), Hen.FeedPerSimDay * 4.f * (1.f - Hen.ForageShare), 0.01f);
	TestEqual(TEXT("In winter it finds its winter share"), FeedEaten(EDASeason::Winter), Hen.FeedPerSimDay * 4.f * (1.f - Hen.WinterForageShare), 0.01f);
	TestTrue(TEXT("So winter takes more from the trough"), FeedEaten(EDASeason::Winter) > FeedEaten(EDASeason::Summer));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmWinterFlockTest, "DA.Simulation.Farming.FlocksAreThinnedForWinter", DALivelihoodTests::Flags)
bool FDAFarmWinterFlockTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	FWorld World;
	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	const float Grown = Rules.FindAnimal(TEXT("Chicken"))->MatureSimHours;
	auto FlockAfter = [&](const FDAFarmRules& UseRules, EDASeason Season, int32 Hens, double Days, int32& OutSlaughtered)
	{
		FDANpcSimulation Npcs;
		const FDANpcId Owner = World.Add(Npcs, TEXT("Soldier"), TEXT("Oswin Gate"));
		FDAFarmSimulation Farms;
		Farms.AddPen(MakePen(TEXT("Coop"), TEXT("Chicken"), Hens, Grown, 200.f, Owner));
		TArray<FDAFarmEvent> Events;
		Farms.Step(FDAFarmStepContext(World, Npcs, UseRules, Season), Days * Day, &Events);
		OutSlaughtered = CountEvents(Events, EDAFarmEventType::Slaughtered, Owner);
		return Farms.FindPen(TEXT("Coop"))->Animals.Num();
	};
	int32 Slaughtered = 0;
	// MakePen's coops hold 8.
	const int32 Kept = Rules.FlockLimit(8, EDASeason::Autumn);
	TestTrue(TEXT("The winter flock is smaller than the pen, and more than a pair"), Kept > 2 && Kept < 8);
	TestEqual(TEXT("Spring and summer pens may fill up"), Rules.FlockLimit(8, EDASeason::Summer), 8);
	TestEqual(TEXT("In autumn a crowded coop is thinned to the winter flock"), FlockAfter(Rules, EDASeason::Autumn, 7, 2.0, Slaughtered), Kept);
	TestEqual(TEXT("By slaughter, not hunger"), Slaughtered, 7 - Kept);
	TestEqual(TEXT("The winter flock does not breed past its limit"), FlockAfter(Rules, EDASeason::Winter, Kept, 14.0, Slaughtered), Kept);
	TestEqual(TEXT("And is left alone"), Slaughtered, 0);
	TestEqual(TEXT("In summer nobody thins a coop with room"), FlockAfter(Rules, EDASeason::Summer, 7, 2.0, Slaughtered), 7);

	FDAFarmRules Off = Rules;
	Off.WinterFlockShare = 1.f;
	TestEqual(TEXT("The rule can be turned off"), FlockAfter(Off, EDASeason::Autumn, 7, 2.0, Slaughtered), 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmNeighbourFeedTest, "DA.Simulation.Farming.FieldWorkersFeedNeighboursHensFromSpare", DALivelihoodTests::Flags)
bool FDAFarmNeighbourFeedTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	FWorld World;
	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	auto Run = [&](const TCHAR* HelperRole, int32 HelperGrain, const FDAFarmRules& UseRules, int32& OutLeft)
	{
		FDANpcSimulation Npcs;
		const FDANpcId Owner = World.Add(Npcs, TEXT("Soldier"), TEXT("Oswin Gate"));
		const FDANpcId Helper = World.Add(Npcs, HelperRole, TEXT("Wat Field"));
		for (const FDANpcId Id : {Owner, Helper})
		{
			FDAInventory* Pack = Npcs.GetMutableInventory(Id);
			for (const FDAFeedItem& Feed : UseRules.FeedItems)
			{
				Pack->RemoveItem(Feed.Item, Pack->CountItem(Feed.Item));
			}
		}
		ClearFood(Npcs, Helper);
		Npcs.GetMutableInventory(Helper)->AddItem(World, Grain, HelperGrain);
		FDAFarmSimulation Farms;
		Farms.AddPen(MakePen(TEXT("Coop"), TEXT("Chicken"), 4, UseRules.FindAnimal(TEXT("Chicken"))->MatureSimHours, 0.f, Owner));
		TArray<FDAFarmEvent> Events;
		Farms.Step(FDAFarmStepContext(World, Npcs, UseRules, EDASeason::Spring), Hour, &Events);
		OutLeft = Npcs.FindNpc(Helper)->Inventory.CountItem(Grain);
		return CountEvents(Events, EDAFarmEventType::Fed, Helper);
	};
	int32 Left = 0;
	const int32 Keep = Rules.NeighbourFeedKeepsFood;
	TestTrue(TEXT("A farmer with grain to spare feeds a soldier's hens"), Run(TEXT("Farmer"), Keep + 4, Rules, Left) > 0);
	TestEqual(TEXT("But keeps their own food back"), Left, Keep);
	TestEqual(TEXT("A farmer with none to spare does not"), Run(TEXT("Farmer"), Keep, Rules, Left), 0);
	TestEqual(TEXT("Nor does someone who is not a field worker"), Run(TEXT("Smith"), Keep + 4, Rules, Left), 0);
	FDAFarmRules Off = Rules;
	Off.NeighbourFeedKeepsFood = -1;
	TestEqual(TEXT("And the rule can be turned off"), Run(TEXT("Farmer"), Keep + 4, Off, Left), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmFoodFlowTest, "DA.Simulation.Farming.GrainFeedsHensAndEggsFeedTheFamily", DALivelihoodTests::Flags)
bool FDAFarmFoodFlowTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	FWorld World;
	FDANpcSimulation Npcs;
	const FDANpcId Farmer = World.Add(Npcs, TEXT("Farmer"), TEXT("Wat Field"));
	const int32 GrainBefore = Npcs.FindNpc(Farmer)->Inventory.CountItem(Grain);
	TestTrue(TEXT("Farmers start with seed grain"), GrainBefore > 0);

	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	FDAFarmSimulation Farms;
	Farms.AddPen(MakePen(TEXT("Coop"), TEXT("Chicken"), 2, Rules.FindAnimal(TEXT("Chicken"))->MatureSimHours, 0.f, Farmer));
	FDAFarmStepContext Context(World, Npcs, Rules, EDASeason::Summer);
	TArray<FDAFarmEvent> Events;
	Farms.Step(Context, 2.0 * Day, &Events);

	TestTrue(TEXT("The farmer feeds grain from their own stock"), CountEvents(Events, EDAFarmEventType::Fed, Farmer) > 0);
	TestTrue(TEXT("Grain left the farmer's pack"), Npcs.FindNpc(Farmer)->Inventory.CountItem(Grain) < GrainBefore);
	TestTrue(TEXT("And collected eggs"), CountEvents(Events, EDAFarmEventType::Collected, Farmer) > 0);
	const int32 Eggs = Npcs.FindNpc(Farmer)->Inventory.CountItem(Egg);
	TestTrue(TEXT("Eggs are in the farmer's inventory, where markets and meals find them"), Eggs > 0);

	// The NPC simulation's own eating rule picks the eggs up.
	Npcs.GetMutableLivingNpc(Farmer)->Needs.Hunger = 0.1f;
	FDANpcSimContext NpcContext(World, World, 4.0);
	TArray<FDANpcEvent> NpcEvents;
	Npcs.Step(NpcContext, 1.0, &NpcEvents);
	bool bAteEgg = false;
	for (const FDANpcEvent& E : NpcEvents)
	{
		bAteEgg |= E.Type == EDANpcEventType::Ate && E.Subject == Egg;
	}
	TestTrue(TEXT("A hungry farmer eats an egg"), bAteEgg);
	TestTrue(TEXT("One fewer egg"), Npcs.FindNpc(Farmer)->Inventory.CountItem(Egg) < Eggs);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmSlaughterTest, "DA.Simulation.Farming.PigsAreSlaughteredWhenFoodRunsShort", DALivelihoodTests::Flags)
bool FDAFarmSlaughterTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	FWorld World;
	FDANpcSimulation Npcs;
	const FDANpcId Owner = World.Add(Npcs, TEXT("Tanner"), TEXT("Hild Barrow"));
	const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
	const float Grown = Rules.FindAnimal(TEXT("Pig"))->MatureSimHours;

	FDAFarmSimulation Farms;
	Farms.AddPen(MakePen(TEXT("Sty"), TEXT("Pig"), 4, Grown, 40.f, Owner));
	FDAFarmStepContext Context(World, Npcs, Rules, EDASeason::Autumn);

	TArray<FDAFarmEvent> Events;
	Farms.Step(Context, Hour, &Events);
	TestEqual(TEXT("A household with food in hand keeps its pigs"), CountEvents(Events, EDAFarmEventType::Slaughtered), 0);

	ClearFood(Npcs, Owner);
	Events.Reset();
	Farms.Step(Context, Hour * 3.0, &Events);
	TestEqual(TEXT("With no food left, one pig is slaughtered"), CountEvents(Events, EDAFarmEventType::Slaughtered, Owner), 1);
	TestEqual(TEXT("Its meat lands in the household's stock"), Npcs.FindNpc(Owner)->Inventory.CountItem(RawMeat), 6);

	ClearFood(Npcs, Owner);
	Npcs.GetMutableInventory(Owner)->RemoveItem(RawMeat, 6);
	Farms.Step(Context, Day, &Events);
	TestEqual(TEXT("A breeding pair is always kept"), Farms.FindPen(TEXT("Sty"))->CountKind(TEXT("Pig")), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmSaveTest, "DA.Simulation.Farming.SaveRoundTripAndRejectsBadData", DALivelihoodTests::Flags)
bool FDAFarmSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAFarmingTests;
	TArray<FDAFarmPlot> Plots = {MakePlot(TEXT("Field_A"), TEXT("Crop_Wheat")), MakePlot(TEXT("Patch"), TEXT("Crop_Cabbage"), EDAFarmOwnership::Household, FDANpcId(7))};
	Plots[0].State = EDACropState::Growing;
	Plots[0].Growth = 0.5f;
	Plots[0].Care = 0.75f;
	Plots[0].CareSum = 3.f;
	Plots[0].CareSamples = 4.f;
	TArray<FDAAnimalPen> Pens = {MakePen(TEXT("Coop"), TEXT("Chicken"), 3, 200.f, 2.5f, FDANpcId(7))};
	Pens[0].Stored.Emplace(Egg, 4);
	Pens[0].Animals[1].StarvingHours = 6.f;

	Plots.Add(MakePlot(TEXT("Seam"), TEXT("Working_IronSeam")));
	Plots.Last().Richness = 0.45f;
	FDAFarmWorker Hob;
	Hob.Npc = FDANpcId(3);
	Hob.Skills.Emplace(TEXT("Skill_Mining"), 42.5f);
	Hob.Tools.Emplace(TEXT("Item_Pickaxe"), 0.3f);
	const TArray<FDAFarmWorker> Workers = {Hob};

	TArray<uint8> Data;
	DAFarmPersistence::Write(Plots, Pens, Workers, Data);
	TArray<FDAFarmPlot> LoadedPlots;
	TArray<FDAAnimalPen> LoadedPens;
	TArray<FDAFarmWorker> LoadedWorkers;
	FString Error;
	TestTrue(TEXT("Reads back"), DAFarmPersistence::Read(DAFarmPersistence::SectionVersion, Data, LoadedPlots, LoadedPens, LoadedWorkers, Error));
	TestTrue(TEXT("Plots match, a seam's richness too"), LoadedPlots == Plots);
	TestTrue(TEXT("Pens match"), LoadedPens == Pens);
	TestTrue(TEXT("Workers' skills and tools match"), LoadedWorkers == Workers);

	// A version 1 section (before workings) still loads: no richness, no workers.
	{
		TArray<uint8> V1;
		DAFarmPersistence::Write({Plots[0]}, {}, V1);
		// Version 2 wrote 4 bytes of richness per plot and a 4-byte worker count; version 1 had neither.
		V1.RemoveAt(V1.Num() - 12, 4);
		V1.SetNum(V1.Num() - 4);
		TArray<FDAFarmPlot> OldPlots;
		TArray<FDAAnimalPen> OldPens;
		TestTrue(TEXT("A version 1 section loads"), DAFarmPersistence::Read(1, V1, OldPlots, OldPens, Error));
		TestTrue(TEXT("With full richness"), OldPlots.Num() == 1 && OldPlots[0].Richness == 1.f && OldPlots[0].Growth == Plots[0].Growth);
	}
	TArray<FDAFarmWorker> BadWorkers = Workers;
	BadWorkers[0].Tools[0].Value = 1.5f;
	TArray<uint8> Bad;
	DAFarmPersistence::Write(Plots, Pens, BadWorkers, Bad);
	TestFalse(TEXT("A tool better than new is refused"), DAFarmPersistence::Read(DAFarmPersistence::SectionVersion, Bad, LoadedPlots, LoadedPens, LoadedWorkers, Error));
	DAFarmPersistence::Read(DAFarmPersistence::SectionVersion, Data, LoadedPlots, LoadedPens, LoadedWorkers, Error);

	TArray<uint8> Short = Data;
	Short.SetNum(Short.Num() - 3);
	TestFalse(TEXT("A cut section is refused"), DAFarmPersistence::Read(DAFarmPersistence::SectionVersion, Short, LoadedPlots, LoadedPens, Error));
	TestFalse(TEXT("An unknown version is refused"), DAFarmPersistence::Read(DAFarmPersistence::SectionVersion + 1, Data, LoadedPlots, LoadedPens, Error));

	// A marker that began play before the save loaded keeps its place but takes the saved crop.
	FDAFarmSimulation Farms;
	FDAFarmPlot Fresh = MakePlot(TEXT("Field_A"), TEXT("Crop_Wheat"));
	Fresh.Location = FVector(1.f, 2.f, 3.f);
	Farms.AddPlot(Fresh);
	Farms.RestoreSaved(MoveTemp(LoadedPlots), MoveTemp(LoadedPens), MoveTemp(LoadedWorkers));
	TestTrue(TEXT("The workers come back"), Farms.FindWorker(FDANpcId(3)) && *Farms.FindWorker(FDANpcId(3)) == Hob);
	TestEqual(TEXT("Saved growth applies"), Farms.FindPlot(TEXT("Field_A"))->Growth, 0.5f);
	TestTrue(TEXT("The marker's location stays"), Farms.FindPlot(TEXT("Field_A"))->Location == FVector(1.f, 2.f, 3.f));
	TestNotNull(TEXT("Sites whose marker has not loaded yet are kept"), Farms.FindPen(TEXT("Coop")));
	return true;
}

#endif
