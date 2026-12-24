// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Farming/DAFarmSimulation.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulation.h"
#include "DASimRandom.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemTags.h"

namespace DAFarmSimulationPrivate
{
	/** Below this Hunger an NPC puts food first: harvesting, collecting and slaughtering score higher. */
	constexpr float HungryBelow = 0.4f;
	/** A pen stops gathering produce at this many waiting units per animal (eggs pile up, then hens stop laying). */
	constexpr int32 MaxStoredPerAnimal = 10;
	/** A household keeps at least this many grown animals of a kind for breeding before it slaughters. */
	constexpr int32 KeepBreedingPair = 2;
	/** A neighbour steps in when a household's trough is below this share of full (the household itself acts at half). */
	constexpr float NeighbourFeedsBelow = 0.35f;
	/** Longest single chunk a step is split into, in sim seconds. */
	constexpr double MaxChunkSeconds = 3600.0;

	bool KeyLess(FName A, FName B) { return A.Compare(B) < 0; }

	void AddStored(TArray<FDAItemAmount>& Stored, FName Item, int32 Count)
	{
		for (FDAItemAmount& Amount : Stored)
		{
			if (Amount.GetItemId() == Item)
			{
				Amount.Count += Count;
				return;
			}
		}
		Stored.Emplace(Item, Count);
	}
}

// ---- FDAFarmRules ----

FDAFarmRules FDAFarmRules::MakeDefaults()
{
	FDAFarmRules R;

	FDACropSpec Wheat;
	Wheat.CropId = TEXT("Crop_Wheat");
	Wheat.YieldItem = TEXT("Item_Grain");
	// Yields are tuned with the year test (DA.Simulation.WorldYear): a settlement with two fields per founder must eat
	// through a 96-day year and carry a store into winter. At a quarter of these, every village starved by midwinter.
	Wheat.BaseYield = 32;
	Wheat.GrowSimHours = 24.f * 8.f;
	Wheat.bSowInSpring = true;
	Wheat.bSowInSummer = false;
	Wheat.bSowInAutumn = true; // winter wheat: sown in autumn, stands through winter, ripens in spring
	R.Crops.Add(Wheat);

	FDACropSpec Turnip;
	Turnip.CropId = TEXT("Crop_Turnip");
	Turnip.YieldItem = TEXT("Item_Turnip");
	Turnip.BaseYield = 24;
	Turnip.GrowSimHours = 24.f * 5.f;
	Turnip.bSowInAutumn = true;
	Turnip.bGrowsInWinter = true;
	R.Crops.Add(Turnip);

	FDACropSpec Cabbage;
	Cabbage.CropId = TEXT("Crop_Cabbage");
	Cabbage.YieldItem = TEXT("Item_Cabbage");
	Cabbage.BaseYield = 20;
	Cabbage.GrowSimHours = 24.f * 6.f;
	// Winter greens: sown in autumn too and hardy, so a village has a second crop growing through the cold beside turnips.
	Cabbage.bSowInAutumn = true;
	Cabbage.bGrowsInWinter = true;
	R.Crops.Add(Cabbage);

	// Village workings: the NPC economy's own trickle of ore and timber, so a smith can still forge a pickaxe in a year
	// with no players (the year test, DA.Simulation.WorldYear, checks it). Deliberately small beside what players bring
	// to market: about one ore and half a log a day for a settlement, where one iron vein gives a player 5 to 10 ore.
	FDACropSpec IronSeam;
	IronSeam.CropId = TEXT("Working_IronSeam");
	IronSeam.YieldItem = TEXT("Item_IronOre");
	IronSeam.BaseYield = 5;
	IronSeam.GrowSimHours = 24.f * 4.f;
	IronSeam.bWorkedYearRound = true;
	IronSeam.Working.RequiredTool = TEXT("Item_Pickaxe");
	IronSeam.Working.SkillId = TEXT("Skill_Mining");
	// Frozen ground and short days slow the digging; a seam is worked out a little faster than a wood regrows.
	IronSeam.Working.SeasonPace = FDASeasonScale(1.f, 1.05f, 0.95f, 0.7f);
	IronSeam.Working.DepletionPerLoad = 0.12f;
	R.Crops.Add(IronSeam);

	FDACropSpec Woodlot;
	Woodlot.CropId = TEXT("Working_Woodlot");
	Woodlot.YieldItem = TEXT("Item_Log");
	Woodlot.BaseYield = 3;
	Woodlot.GrowSimHours = 24.f * 4.f;
	Woodlot.bWorkedYearRound = true;
	Woodlot.Working.RequiredTool = TEXT("Item_Axe");
	Woodlot.Working.SkillId = TEXT("Skill_Woodcutting");
	// Felling is winter work (sap down, fields idle), slower in high summer; axes wear a little less than picks.
	Woodlot.Working.SeasonPace = FDASeasonScale(0.95f, 0.85f, 1.f, 1.05f);
	Woodlot.Working.WearPerLoad = 0.1f;
	R.Crops.Add(Woodlot);

	FDAAnimalSpec Chicken;
	Chicken.Kind = TEXT("Chicken");
	Chicken.ProduceItem = TEXT("Item_Egg");
	Chicken.ProduceCount = 1;
	Chicken.ProduceEverySimHours = 24.f;
	Chicken.MatureSimHours = 24.f * 6.f;
	Chicken.FeedPerSimDay = 0.5f;
	Chicken.ForageShare = 0.5f;
	Chicken.WinterForageShare = 0.35f;
	Chicken.StarveDeathSimHours = 24.f * 4.f;
	Chicken.BreedEverySimHours = 24.f * 6.f;
	Chicken.SlaughterYield = {FDAItemAmount(TEXT("Item_RawMeat"), 1)};
	R.Animals.Add(Chicken);

	FDAAnimalSpec Pig;
	Pig.Kind = TEXT("Pig");
	Pig.ProduceItem = NAME_None;
	Pig.ProduceCount = 0;
	Pig.MatureSimHours = 24.f * 12.f;
	Pig.FeedPerSimDay = 2.f;
	Pig.StarveDeathSimHours = 24.f * 6.f;
	Pig.BreedEverySimHours = 24.f * 10.f;
	Pig.SlaughterYield = {FDAItemAmount(TEXT("Item_RawMeat"), 6), FDAItemAmount(TEXT("Item_Hide"), 1)};
	R.Animals.Add(Pig);

	FDAAnimalSpec Goat;
	Goat.Kind = TEXT("Goat");
	Goat.ProduceItem = TEXT("Item_GoatMilk");
	Goat.ProduceCount = 1;
	Goat.ProduceEverySimHours = 24.f;
	Goat.MatureSimHours = 24.f * 10.f;
	Goat.FeedPerSimDay = 1.f;
	Goat.StarveDeathSimHours = 24.f * 6.f;
	Goat.BreedEverySimHours = 24.f * 12.f;
	Goat.SlaughterYield = {FDAItemAmount(TEXT("Item_RawMeat"), 3), FDAItemAmount(TEXT("Item_Hide"), 1)};
	R.Animals.Add(Goat);

	R.FeedItems = {FDAFeedItem(TEXT("Item_Grain"), 1.f), FDAFeedItem(TEXT("Item_Turnip"), 1.f), FDAFeedItem(TEXT("Item_Cabbage"), 0.75f)};
	R.FieldWorkerRoles = {TEXT("Farmer"), TEXT("Labourer")};
	return R;
}

// ---- FDAWorkingSpec ----

float FDAWorkingSpec::Learned(float Skill) const
{
	const float Curve = FMath::Max(1.f, SkillCurve);
	const float Full = 1.f - FMath::Exp(-100.f / Curve);
	return FMath::Clamp((1.f - FMath::Exp(-FMath::Clamp(Skill, 0.f, 100.f) / Curve)) / Full, 0.f, 1.f);
}

float FDAWorkingSpec::Vigour(float Hunger, float Rest)
{
	return FMath::SmoothStep(0.1f, 0.6f, FMath::Clamp(Hunger, 0.f, 1.f)) * FMath::SmoothStep(0.1f, 0.6f, FMath::Clamp(Rest, 0.f, 1.f));
}

float FDAWorkingSpec::LoadShare(float Skill, float ToolCondition, float WorkerVigour, float Richness) const
{
	const float FromSkill = FMath::Lerp(NoviceYield, MasterYield, Learned(Skill));
	// A tool loses its edge slowly, then all at once near the end.
	const float FromTool = FMath::Lerp(WornToolYield, 1.f, FMath::Sqrt(FMath::Clamp(ToolCondition, 0.f, 1.f)));
	const float FromWorker = FMath::Lerp(SpentWorkerYield, 1.f, FMath::Clamp(WorkerVigour, 0.f, 1.f));
	const float FromRichness = FMath::Lerp(ExhaustedYield, 1.f, FMath::Clamp(Richness, 0.f, 1.f));
	return FMath::Max(0.f, FromSkill * FromTool * FromWorker * FromRichness);
}

float FDAWorkingSpec::WearFor(float Skill, float WorkerVigour, float LoadFraction) const
{
	const float Handling = FMath::Lerp(1.f, MasterWearShare, Learned(Skill));
	const float Strain = 1.f + SpentWorkerExtraWear * (1.f - FMath::Clamp(WorkerVigour, 0.f, 1.f));
	// A bigger load is more swings, but not proportionally: skill is half of why it is bigger.
	return WearPerLoad * Handling * Strain * FMath::Sqrt(FMath::Max(0.f, LoadFraction));
}

float FDAWorkingSpec::GainFor(float Skill, float WorkerVigour) const
{
	const float Headroom = 1.f - FMath::Clamp(Skill, 0.f, 100.f) / 100.f;
	return SkillGainPerLoad * Headroom * FMath::Lerp(0.5f, 1.f, FMath::Clamp(WorkerVigour, 0.f, 1.f));
}

float FDAWorkingSpec::PaceFor(EDASeason Season, float Hardship) const
{
	return FMath::Max(0.f, SeasonPace.Get(Season)) * FMath::Lerp(1.f, StormPace, FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Hardship, 0.f, 1.f)));
}

// ---- FDAFarmWorker ----

const FDAFarmWorkerValue* FDAFarmWorker::Find(const TArray<FDAFarmWorkerValue>& Values, FName Id)
{
	return Values.FindByPredicate([Id](const FDAFarmWorkerValue& V) { return V.Id == Id; });
}

float& FDAFarmWorker::FindOrAdd(TArray<FDAFarmWorkerValue>& Values, FName Id, float Initial)
{
	if (FDAFarmWorkerValue* Found = Values.FindByPredicate([Id](const FDAFarmWorkerValue& V) { return V.Id == Id; }))
	{
		return Found->Value;
	}
	return Values.Emplace_GetRef(Id, Initial).Value;
}

const FDACropSpec* FDAFarmRules::FindCrop(FName CropId) const
{
	return Crops.FindByPredicate([CropId](const FDACropSpec& C) { return C.CropId == CropId; });
}

const FDAAnimalSpec* FDAFarmRules::FindAnimal(FName Kind) const
{
	return Animals.FindByPredicate([Kind](const FDAAnimalSpec& A) { return A.Kind == Kind; });
}

float FDAFarmRules::FeedPointsOf(FName Item) const
{
	const FDAFeedItem* Found = FeedItems.FindByPredicate([Item](const FDAFeedItem& F) { return F.Item == Item; });
	return Found ? Found->FeedPoints : 0.f;
}

int32 FDAFarmRules::FlockLimit(int32 Capacity, EDASeason Season) const
{
	if (Season != EDASeason::Autumn && Season != EDASeason::Winter)
	{
		return Capacity;
	}
	const int32 Kept = FMath::FloorToInt(Capacity * FMath::Clamp(WinterFlockShare, 0.f, 1.f));
	return FMath::Min(Capacity, FMath::Max(DAFarmSimulationPrivate::KeepBreedingPair, Kept));
}

bool FDAFarmRules::IsOverstocked(int32 AnimalCount, int32 Capacity, EDASeason Season) const
{
	return AnimalCount >= Capacity || AnimalCount > FlockLimit(Capacity, Season);
}

int32 FDAAnimalPen::CountKind(FName Kind) const
{
	int32 N = 0;
	for (const FDAFarmAnimal& A : Animals)
	{
		N += A.Kind == Kind ? 1 : 0;
	}
	return N;
}

int32 FDAAnimalPen::CountStored() const
{
	int32 N = 0;
	for (const FDAItemAmount& A : Stored)
	{
		N += FMath::Max(0, A.Count);
	}
	return N;
}

// ---- Sites ----

void FDAFarmSimulation::SortSites()
{
	using namespace DAFarmSimulationPrivate;
	Plots.Sort([](const FDAFarmPlot& A, const FDAFarmPlot& B) { return KeyLess(A.Key, B.Key); });
	Pens.Sort([](const FDAAnimalPen& A, const FDAAnimalPen& B) { return KeyLess(A.Key, B.Key); });
}

bool FDAFarmSimulation::AddPlot(const FDAFarmPlot& Plot)
{
	if (Plot.Key.IsNone() || FindPen(Plot.Key))
	{
		return false;
	}
	if (FDAFarmPlot* Existing = FindMutablePlot(Plot.Key))
	{
		Existing->Location = Plot.Location;
		Existing->Region = Plot.Region;
		Existing->Ownership = Plot.Ownership;
		if (!Plot.CropId.IsNone())
		{
			Existing->CropId = Plot.CropId;
		}
		return true;
	}
	Plots.Add(Plot);
	SortSites();
	return true;
}

bool FDAFarmSimulation::AddPen(const FDAAnimalPen& Pen)
{
	if (Pen.Key.IsNone() || FindPlot(Pen.Key))
	{
		return false;
	}
	if (FDAAnimalPen* Existing = FindMutablePen(Pen.Key))
	{
		Existing->Location = Pen.Location;
		Existing->Region = Pen.Region;
		Existing->Ownership = Pen.Ownership;
		Existing->Capacity = FMath::Max(1, Pen.Capacity);
		return true;
	}
	FDAAnimalPen Copy = Pen;
	Copy.Capacity = FMath::Max(1, Copy.Capacity);
	if (Copy.Animals.Num() > Copy.Capacity)
	{
		Copy.Animals.SetNum(Copy.Capacity);
	}
	Pens.Add(MoveTemp(Copy));
	SortSites();
	return true;
}

bool FDAFarmSimulation::RemoveSite(FName Key)
{
	return Plots.RemoveAll([Key](const FDAFarmPlot& P) { return P.Key == Key; }) + Pens.RemoveAll([Key](const FDAAnimalPen& P) { return P.Key == Key; }) > 0;
}

const FDAFarmPlot* FDAFarmSimulation::FindPlot(FName Key) const
{
	return Plots.FindByPredicate([Key](const FDAFarmPlot& P) { return P.Key == Key; });
}

const FDAAnimalPen* FDAFarmSimulation::FindPen(FName Key) const
{
	return Pens.FindByPredicate([Key](const FDAAnimalPen& P) { return P.Key == Key; });
}

FDAFarmPlot* FDAFarmSimulation::FindMutablePlot(FName Key)
{
	return Plots.FindByPredicate([Key](const FDAFarmPlot& P) { return P.Key == Key; });
}

FDAAnimalPen* FDAFarmSimulation::FindMutablePen(FName Key)
{
	return Pens.FindByPredicate([Key](const FDAAnimalPen& P) { return P.Key == Key; });
}

void FDAFarmSimulation::RestoreSaved(TArray<FDAFarmPlot>&& SavedPlots, TArray<FDAAnimalPen>&& SavedPens, TArray<FDAFarmWorker>&& SavedWorkers)
{
	RestoreSaved(MoveTemp(SavedPlots), MoveTemp(SavedPens));
	Workers = MoveTemp(SavedWorkers);
	Workers.Sort([](const FDAFarmWorker& A, const FDAFarmWorker& B) { return A.Npc.Value < B.Npc.Value; });
}

void FDAFarmSimulation::RestoreSaved(TArray<FDAFarmPlot>&& SavedPlots, TArray<FDAAnimalPen>&& SavedPens)
{
	for (FDAFarmPlot& Saved : SavedPlots)
	{
		if (FDAFarmPlot* Live = FindMutablePlot(Saved.Key))
		{
			const FVector Location = Live->Location;
			const FName Region = Live->Region;
			*Live = MoveTemp(Saved);
			Live->Location = Location;
			Live->Region = Region;
		}
		else if (!Saved.Key.IsNone() && !FindPen(Saved.Key))
		{
			Plots.Add(MoveTemp(Saved));
		}
	}
	for (FDAAnimalPen& Saved : SavedPens)
	{
		if (FDAAnimalPen* Live = FindMutablePen(Saved.Key))
		{
			const FVector Location = Live->Location;
			const FName Region = Live->Region;
			const int32 Capacity = Live->Capacity;
			*Live = MoveTemp(Saved);
			Live->Location = Location;
			Live->Region = Region;
			Live->Capacity = Capacity;
		}
		else if (!Saved.Key.IsNone() && !FindPlot(Saved.Key))
		{
			Pens.Add(MoveTemp(Saved));
		}
	}
	SortSites();
}

bool FDAFarmSimulation::GetRecentWorkSite(FDANpcId NpcId, double NowSimSeconds, double MaxAgeSimHours, FVector& OutLocation, FName& OutSite) const
{
	const FWorkRecord* Record = Work.Find(NpcId);
	if (!Record || Record->LastJobSimTime < 0.0 || NowSimSeconds - Record->LastJobSimTime > MaxAgeSimHours * 3600.0)
	{
		return false;
	}
	OutLocation = Record->Location;
	OutSite = Record->Site;
	return true;
}

void FDAFarmSimulation::GatherHousehold(const FDANpcSimulation& Npcs, FDANpcId Owner, TArray<FDANpcId>& OutIds)
{
	OutIds.Reset();
	const FDANpcRecord* Head = Npcs.FindNpc(Owner);
	if (!Head)
	{
		return;
	}
	TArray<FDANpcId> Candidates = {Owner, Head->Family.Spouse};
	Candidates.Append(Head->Family.Parents);
	Candidates.Append(Head->Family.Children);
	for (const FDANpcId Id : Candidates)
	{
		const FDANpcRecord* Member = Npcs.FindNpc(Id);
		if (Member && Member->IsAlive())
		{
			OutIds.AddUnique(Id);
		}
	}
	OutIds.Sort();
}

// ---- Step ----

void FDAFarmSimulation::Step(const FDAFarmStepContext& Context, double StepSimSeconds, TArray<FDAFarmEvent>* OutEvents)
{
	double Remaining = FMath::Max(0.0, StepSimSeconds);
	while (Remaining > 0.0)
	{
		const double Dt = FMath::Min(Remaining, DAFarmSimulationPrivate::MaxChunkSeconds);
		Remaining -= Dt;
		StepChunk(Context, Dt, OutEvents);
	}
}

void FDAFarmSimulation::StepChunk(const FDAFarmStepContext& Context, double Dt, TArray<FDAFarmEvent>* OutEvents)
{
	SimTimeSeconds += Dt;
	const double Hours = Dt / 3600.0;
	GrowPlots(Context, Hours, OutEvents);
	LivePens(Context, Hours, OutEvents);
	ResolveOwners(Context, OutEvents);
	RunJobs(Context, OutEvents);
}

void FDAFarmSimulation::Emit(TArray<FDAFarmEvent>* OutEvents, EDAFarmEventType Type, FDANpcId Npc, FName Site, const FVector& Location, FName Subject, int32 Count) const
{
	if (!OutEvents)
	{
		return;
	}
	FDAFarmEvent& E = OutEvents->AddDefaulted_GetRef();
	E.Type = Type;
	E.Npc = Npc;
	E.Site = Site;
	E.Location = Location;
	E.Subject = Subject;
	E.Count = Count;
	E.SimTime = SimTimeSeconds;
}

void FDAFarmSimulation::GrowPlots(const FDAFarmStepContext& Context, double Hours, TArray<FDAFarmEvent>* OutEvents)
{
	const FDAFarmRules& Rules = Context.Rules;
	for (FDAFarmPlot& Plot : Plots)
	{
		const FDACropSpec* Crop = Rules.FindCrop(Plot.CropId);
		if (!Crop)
		{
			continue;
		}
		if (Crop->bWorkedYearRound)
		{
			// A seam or wood comes back slowly, whether it is being worked or not.
			Plot.Richness = FMath::Min(1.f, Plot.Richness + Crop->Working.RecoveryPerSimDay * static_cast<float>(Hours / 24.0));
		}
		if (Plot.State == EDACropState::Growing)
		{
			if (Context.Season == EDASeason::Winter && !Crop->bGrowsInWinter && !Crop->bWorkedYearRound)
			{
				continue; // dormant: no growth, and nobody needs to weed frozen ground
			}
			// A working goes at the pace the season and the weather allow, whatever the weeding; a crop grows faster for care.
			const float Hardship = Context.WeatherHardshipOf ? Context.WeatherHardshipOf(Plot.Region) : 0.f;
			const float CareFactor = Crop->bWorkedYearRound ? Crop->Working.PaceFor(Context.Season, Hardship)
				: FMath::Lerp(Rules.MinCareGrowth, 1.f, FMath::Clamp(Plot.Care, 0.f, 1.f));
			Plot.CareSum += Plot.Care * Hours;
			Plot.CareSamples += Hours;
			Plot.Growth = FMath::Min(1.f, Plot.Growth + static_cast<float>(Hours / Crop->GrowSimHours) * CareFactor);
			Plot.Care = FMath::Max(0.f, Plot.Care - Rules.CareDecayPerSimHour * static_cast<float>(Hours));
			if (Plot.Growth >= 1.f)
			{
				Plot.State = EDACropState::Ripe;
				Plot.RipeHours = 0.f;
			}
		}
		else if (Plot.State == EDACropState::Ripe)
		{
			Plot.RipeHours += static_cast<float>(Hours);
			// Ore and cut timber keep until they are carried home; only crops rot.
			if (!Crop->bWorkedYearRound && Plot.RipeHours >= Rules.RipeRotSimHours)
			{
				Emit(OutEvents, EDAFarmEventType::CropRotted, FDANpcId(), Plot.Key, Plot.Location, Crop->YieldItem, 0);
				Plot.State = EDACropState::Fallow;
				Plot.Growth = 0.f;
				Plot.Care = 0.f;
				Plot.CareSum = 0.f;
				Plot.CareSamples = 0.f;
				Plot.RipeHours = 0.f;
			}
		}
	}
}

void FDAFarmSimulation::LivePens(const FDAFarmStepContext& Context, double Hours, TArray<FDAFarmEvent>* OutEvents)
{
	using namespace DAFarmSimulationPrivate;
	const FDAFarmRules& Rules = Context.Rules;
	for (FDAAnimalPen& Pen : Pens)
	{
		// Oldest first: they reach the trough first.
		for (int32 i = 0; i < Pen.Animals.Num();)
		{
			FDAFarmAnimal& Animal = Pen.Animals[i];
			const FDAAnimalSpec* Spec = Rules.FindAnimal(Animal.Kind);
			if (!Spec)
			{
				++i;
				continue;
			}
			const float Foraged = FMath::Clamp(Context.Season == EDASeason::Winter ? Spec->WinterForageShare : Spec->ForageShare, 0.f, 0.9f);
			const float Need = Spec->FeedPerSimDay * (1.f - Foraged) * static_cast<float>(Hours) / 24.f;
			const bool bFed = Pen.Feed >= Need;
			if (bFed)
			{
				Pen.Feed -= Need;
				Animal.StarvingHours = 0.f;
			}
			else
			{
				Pen.Feed = 0.f;
				Animal.StarvingHours += static_cast<float>(Hours);
			}
			Animal.AgeSimHours += static_cast<float>(Hours);

			if (Animal.StarvingHours >= Spec->StarveDeathSimHours)
			{
				Emit(OutEvents, EDAFarmEventType::AnimalDied, FDANpcId(), Pen.Key, Pen.Location, Animal.Kind, 1);
				Pen.Animals.RemoveAt(i);
				continue;
			}

			const bool bGrown = Animal.AgeSimHours >= Spec->MatureSimHours;
			if (bFed && bGrown && !Spec->ProduceItem.IsNone() && Spec->ProduceCount > 0 && Pen.CountStored() < MaxStoredPerAnimal * Pen.Animals.Num())
			{
				Animal.ProduceHours += static_cast<float>(Hours);
				while (Animal.ProduceHours >= Spec->ProduceEverySimHours)
				{
					Animal.ProduceHours -= Spec->ProduceEverySimHours;
					AddStored(Pen.Stored, Spec->ProduceItem, Spec->ProduceCount);
				}
			}
			++i;
		}

		// Breeding: the first kind (in pen order) with a fed, grown pair and room in the pen.
		const FDAAnimalSpec* Breeder = nullptr;
		if (Pen.Animals.Num() < Rules.FlockLimit(Pen.Capacity, Context.Season))
		{
			for (const FDAFarmAnimal& Animal : Pen.Animals)
			{
				const FDAAnimalSpec* Spec = Rules.FindAnimal(Animal.Kind);
				if (!Spec || Spec->BreedEverySimHours <= 0.f)
				{
					continue;
				}
				int32 Pair = 0;
				for (const FDAFarmAnimal& Other : Pen.Animals)
				{
					Pair += (Other.Kind == Animal.Kind && Other.StarvingHours <= 0.f && Other.AgeSimHours >= Spec->MatureSimHours) ? 1 : 0;
				}
				if (Pair >= 2)
				{
					Breeder = Spec;
					break;
				}
			}
		}
		if (!Breeder)
		{
			Pen.BreedHours = 0.f;
			continue;
		}
		Pen.BreedHours += static_cast<float>(Hours);
		if (Pen.BreedHours >= Breeder->BreedEverySimHours)
		{
			Pen.BreedHours -= Breeder->BreedEverySimHours;
			FDAFarmAnimal& Young = Pen.Animals.AddDefaulted_GetRef();
			Young.Kind = Breeder->Kind;
			Emit(OutEvents, EDAFarmEventType::AnimalBorn, FDANpcId(), Pen.Key, Pen.Location, Breeder->Kind, 1);
		}
	}
}

void FDAFarmSimulation::ResolveOwners(const FDAFarmStepContext& Context, TArray<FDAFarmEvent>* OutEvents)
{
	const FDANpcSimulation& Npcs = Context.Npcs;
	auto Resolve = [&](EDAFarmOwnership Ownership, FDANpcId& Owner, FName Region, const FVector& Location, FName Key)
	{
		if (Ownership != EDAFarmOwnership::Household)
		{
			return;
		}
		const FDANpcRecord* Current = Npcs.FindNpc(Owner);
		if (Current && Current->IsAlive())
		{
			return;
		}
		FDANpcId Heir;
		if (Current)
		{
			// Inherited by the household: spouse, then the eldest living child (lowest ID), then a parent.
			TArray<FDANpcId> Line = {Current->Family.Spouse};
			TArray<FDANpcId> Children = Current->Family.Children;
			Children.Sort();
			Line.Append(Children);
			Line.Append(Current->Family.Parents);
			for (const FDANpcId Id : Line)
			{
				const FDANpcRecord* R = Npcs.FindNpc(Id);
				if (R && R->IsAlive())
				{
					Heir = Id;
					break;
				}
			}
		}
		if (!Heir.IsValid())
		{
			// Nobody of the family left (or never bound): the nearest living home in range takes it on.
			double Best = FMath::Square(static_cast<double>(Context.Rules.OwnerSearchRadius));
			for (const FDANpcRecord& R : Npcs.GetNpcs())
			{
				if (!R.IsAlive() || (!Region.IsNone() && R.HomeRegion != Region))
				{
					continue;
				}
				const double D = FVector::DistSquared(R.HomeLocation, Location);
				if (D <= Best)
				{
					Best = D;
					Heir = R.Id;
				}
			}
		}
		if (Heir != Owner)
		{
			Owner = Heir;
			Emit(OutEvents, EDAFarmEventType::OwnerChanged, Heir, Key, Location, NAME_None, 0);
		}
	};
	for (FDAFarmPlot& Plot : Plots)
	{
		Resolve(Plot.Ownership, Plot.Owner, Plot.Region, Plot.Location, Plot.Key);
	}
	for (FDAAnimalPen& Pen : Pens)
	{
		Resolve(Pen.Ownership, Pen.Owner, Pen.Region, Pen.Location, Pen.Key);
	}
}

int32 FDAFarmSimulation::MealsInHand(const FDAFarmStepContext& Context, FDANpcId Npc) const
{
	const FDANpcRecord* Record = Context.Npcs.FindNpc(Npc);
	if (!Record)
	{
		return 0;
	}
	int32 Meals = 0;
	for (const FDAInventorySlot& Slot : Record->Inventory.Slots)
	{
		if (Slot.IsEmpty())
		{
			continue;
		}
		const UDAItemDefinition* Def = Context.Catalog.FindItemDefinition(Slot.ItemId);
		if (Def && Def->ItemTags.HasTag(DAItemTags::Item_Food))
		{
			Meals += Slot.Count;
		}
	}
	return Meals;
}

bool FDAFarmSimulation::CanWorkSite(const FDAFarmStepContext& Context, const FDANpcRecord& Npc, EDAFarmOwnership Ownership, FDANpcId Owner, FName Region, const FVector& Location) const
{
	if (!Region.IsNone() && Npc.HomeRegion != Region)
	{
		return false;
	}
	if (Context.Rules.WorkRadius > 0.f && FVector::DistSquared(Npc.HomeLocation, Location) > FMath::Square(static_cast<double>(Context.Rules.WorkRadius)))
	{
		return false;
	}
	if (Ownership == EDAFarmOwnership::Household)
	{
		if (!Owner.IsValid())
		{
			return false;
		}
		TArray<FDANpcId> Household;
		GatherHousehold(Context.Npcs, Owner, Household);
		return Household.Contains(Npc.Id);
	}
	const FName Role = Context.RoleOf ? Context.RoleOf(Npc.ArchetypeId) : DANpcArchetypePresets::GetRole(Npc.ArchetypeId);
	return Context.Rules.IsFieldWorkerRole(Role);
}

int32 FDAFarmSimulation::GiveToHousehold(const FDAFarmStepContext& Context, FDANpcId Worker, FDANpcId Owner, FName Item, int32 Count) const
{
	int32 Placed = 0;
	for (const FDANpcId Target : {Worker, Owner})
	{
		FDAInventory* Inventory = Target.IsValid() ? Context.Npcs.GetMutableInventory(Target) : nullptr;
		if (!Inventory || Placed >= Count)
		{
			continue;
		}
		if (Inventory->AddItem(Context.Catalog, Item, Count - Placed) == EDAInventoryResult::Success)
		{
			return Count;
		}
		// Not all of it fits: as much as does, one at a time.
		while (Placed < Count && Inventory->AddItem(Context.Catalog, Item, 1) == EDAInventoryResult::Success)
		{
			++Placed;
		}
	}
	return Placed;
}

void FDAFarmSimulation::RunJobs(const FDAFarmStepContext& Context, TArray<FDAFarmEvent>* OutEvents)
{
	if (Plots.IsEmpty() && Pens.IsEmpty())
	{
		return;
	}
	for (const FDANpcRecord& Npc : Context.Npcs.GetNpcs())
	{
		if (!Npc.IsAlive() || Npc.Action == EDANpcAction::Resting)
		{
			continue;
		}
		FWorkRecord& Record = Work.FindOrAdd(Npc.Id);
		if (SimTimeSeconds < Record.NextJobSimTime)
		{
			continue;
		}
		if (DoBestJob(Context, Npc, OutEvents))
		{
			Record.NextJobSimTime = SimTimeSeconds + Context.Rules.SimHoursPerJob * 3600.0;
		}
	}
	// Forget the dead.
	for (auto It = Work.CreateIterator(); It; ++It)
	{
		const FDANpcRecord* R = Context.Npcs.FindNpc(It.Key());
		if (!R || !R->IsAlive())
		{
			It.RemoveCurrent();
		}
	}
	Workers.RemoveAll([&Context](const FDAFarmWorker& W)
	{
		const FDANpcRecord* R = Context.Npcs.FindNpc(W.Npc);
		return !R || !R->IsAlive();
	});
}

bool FDAFarmSimulation::DoBestJob(const FDAFarmStepContext& Context, const FDANpcRecord& Npc, TArray<FDAFarmEvent>* OutEvents)
{
	using namespace DAFarmSimulationPrivate;
	const FDAFarmRules& Rules = Context.Rules;
	const bool bHungry = Npc.Needs.Hunger < HungryBelow;
	// A craftsman at their bench only leaves it when hungry; farmers and idle hands are free, but not at table or prayer.
	const bool bFree = Npc.IsFreeForJobs();

	enum class EJob : uint8 { None, Sow, Tend, Harvest, Feed, Collect, Slaughter };
	EJob BestJob = EJob::None;
	float BestScore = 0.f;
	int32 BestIndex = INDEX_NONE;

	auto Consider = [&](EJob Job, float Score, int32 Index, bool bHousehold, bool bFoodJob)
	{
		if (!bFree && !(bHungry && bFoodJob))
		{
			return;
		}
		Score += bHousehold ? 0.5f : 0.f;
		Score += (bHungry && bFoodJob) ? 2.f : 0.f;
		if (Score > BestScore)
		{
			BestScore = Score;
			BestJob = Job;
			BestIndex = Index;
		}
	};

	// Feed in hand: anything the pen accepts.
	float FeedPointsHeld = 0.f;
	for (const FDAFeedItem& FeedItem : Rules.FeedItems)
	{
		FeedPointsHeld += Npc.Inventory.CountItem(FeedItem.Item) * FeedItem.FeedPoints;
	}

	const int32 SpareFeedUnits = Rules.NeighbourFeedKeepsFood < 0 ? 0 : FMath::Max(0, MealsInHand(Context, Npc.Id) - Rules.NeighbourFeedKeepsFood);

	for (int32 i = 0; i < Pens.Num(); ++i)
	{
		const FDAAnimalPen& Pen = Pens[i];
		if (!CanWorkSite(Context, Npc, Pen.Ownership, Pen.Owner, Pen.Region, Pen.Location))
		{
			// A neighbour's animals: a field worker with food to spare tops up a trough that is running out, nothing more.
			if (SpareFeedUnits > 0 && FeedPointsHeld > 0.f && Pen.Ownership == EDAFarmOwnership::Household && Pen.Animals.Num() > 0
				&& Pen.Feed < Rules.FeedStorePerAnimal * Pen.Animals.Num() * NeighbourFeedsBelow
				&& CanWorkSite(Context, Npc, EDAFarmOwnership::Village, FDANpcId(), Pen.Region, Pen.Location))
			{
				Consider(EJob::Feed, 2.75f, i, false, false);
			}
			continue;
		}
		const bool bHousehold = Pen.Ownership == EDAFarmOwnership::Household;
		const float Store = Rules.FeedStorePerAnimal * Pen.Animals.Num();
		if (Pen.Animals.Num() > 0 && Pen.Feed < Store * 0.5f && FeedPointsHeld > 0.f)
		{
			bool bStarving = false;
			for (const FDAFarmAnimal& A : Pen.Animals)
			{
				bStarving |= A.StarvingHours > 0.f;
			}
			Consider(EJob::Feed, bStarving ? 5.f : 3.f, i, bHousehold, false);
		}
		if (Pen.CountStored() > 0)
		{
			Consider(EJob::Collect, 2.f, i, bHousehold, true);
		}
		// Slaughter keeps a breeding pair, and happens when the household runs short of food or the pen is overstocked
		// (full, or from autumn holding more than the winter flock).
		const FDANpcId Head = bHousehold ? Pen.Owner : Npc.Id;
		const bool bShort = MealsInHand(Context, Head) < Rules.SlaughterWhenMealsBelow;
		const bool bFull = Rules.IsOverstocked(Pen.Animals.Num(), Pen.Capacity, Context.Season);
		if (bShort || bFull)
		{
			for (const FDAFarmAnimal& A : Pen.Animals)
			{
				const FDAAnimalSpec* Spec = Rules.FindAnimal(A.Kind);
				if (!Spec || Spec->SlaughterYield.IsEmpty() || A.AgeSimHours < Spec->MatureSimHours)
				{
					continue;
				}
				// Layers and milkers are only slaughtered to make room, never for a meal.
				if (!Spec->ProduceItem.IsNone() && !bFull)
				{
					continue;
				}
				int32 Grown = 0;
				for (const FDAFarmAnimal& Other : Pen.Animals)
				{
					Grown += (Other.Kind == A.Kind && Other.AgeSimHours >= Spec->MatureSimHours) ? 1 : 0;
				}
				if (Grown > KeepBreedingPair)
				{
					Consider(EJob::Slaughter, 2.5f, i, bHousehold, true);
					break;
				}
			}
		}
	}

	const int32 PenCount = Pens.Num();
	for (int32 i = 0; i < Plots.Num(); ++i)
	{
		const FDAFarmPlot& Plot = Plots[i];
		const FDACropSpec* Crop = Rules.FindCrop(Plot.CropId);
		if (!Crop || !CanWorkSite(Context, Npc, Plot.Ownership, Plot.Owner, Plot.Region, Plot.Location))
		{
			continue;
		}
		const bool bHousehold = Plot.Ownership == EDAFarmOwnership::Household;
		// Workings come after the food: opening one ranks below sowing a field, and its yield is not a meal.
		const bool bWorking = Crop->bWorkedYearRound;
		// A hand still carrying a load from the workings (unsold, because nobody is buying) leaves them be, so ore and logs
		// never crowd food out of a pack and the workings only run as fast as the smith and carpenter buy.
		if (bWorking && Npc.Inventory.CountItem(Crop->YieldItem) >= Crop->BaseYield)
		{
			continue;
		}
		// No pickaxe, no ore: a hand without the tool leaves the working to someone who has one.
		if (!Crop->Working.RequiredTool.IsNone() && Npc.Inventory.CountItem(Crop->Working.RequiredTool) <= 0)
		{
			continue;
		}
		switch (Plot.State)
		{
		case EDACropState::Ripe:
			Consider(EJob::Harvest, bWorking ? 2.f : 3.f, PenCount + i, bHousehold, !bWorking);
			break;
		case EDACropState::Fallow:
			if (Crop->CanSowIn(Context.Season))
			{
				Consider(EJob::Sow, bWorking ? 1.25f : 1.5f, PenCount + i, bHousehold, false);
			}
			break;
		case EDACropState::Growing:
			if (!bWorking && Plot.Care < Rules.TendBelowCare && (Context.Season != EDASeason::Winter || Crop->bGrowsInWinter))
			{
				Consider(EJob::Tend, 1.f, PenCount + i, bHousehold, false);
			}
			break;
		}
	}

	if (BestJob == EJob::None)
	{
		return false;
	}

	FName SiteKey;
	FVector SiteLocation = FVector::ZeroVector;
	bool bDone = false;

	if (BestIndex < PenCount)
	{
		FDAAnimalPen& Pen = Pens[BestIndex];
		SiteKey = Pen.Key;
		SiteLocation = Pen.Location;
		FDAInventory* Own = Context.Npcs.GetMutableInventory(Npc.Id);
		switch (BestJob)
		{
		case EJob::Feed:
		{
			const float Store = Rules.FeedStorePerAnimal * Pen.Animals.Num();
			// The household gives what it has; a neighbour only what it can spare.
			int32 MayGive = CanWorkSite(Context, Npc, Pen.Ownership, Pen.Owner, Pen.Region, Pen.Location) ? MAX_int32 : SpareFeedUnits;
			for (const FDAFeedItem& FeedItem : Rules.FeedItems)
			{
				if (!Own || Pen.Feed >= Store || MayGive <= 0)
				{
					break;
				}
				const int32 Held = Own->CountItem(FeedItem.Item);
				const int32 Want = FMath::CeilToInt((Store - Pen.Feed) / FeedItem.FeedPoints);
				const int32 Units = FMath::Min3(Held, Want, MayGive);
				if (Units > 0 && Own->RemoveItem(FeedItem.Item, Units) == EDAInventoryResult::Success)
				{
					Pen.Feed += Units * FeedItem.FeedPoints;
					MayGive -= Units;
					Emit(OutEvents, EDAFarmEventType::Fed, Npc.Id, Pen.Key, Pen.Location, FeedItem.Item, Units);
					bDone = true;
				}
			}
			break;
		}
		case EJob::Collect:
			for (int32 s = Pen.Stored.Num() - 1; s >= 0; --s)
			{
				FDAItemAmount& Amount = Pen.Stored[s];
				const int32 Placed = GiveToHousehold(Context, Npc.Id, Pen.Owner, Amount.GetItemId(), Amount.Count);
				if (Placed > 0)
				{
					Emit(OutEvents, EDAFarmEventType::Collected, Npc.Id, Pen.Key, Pen.Location, Amount.GetItemId(), Placed);
					bDone = true;
				}
				Amount.Count -= Placed;
				if (Amount.Count <= 0)
				{
					Pen.Stored.RemoveAt(s);
				}
			}
			break;
		case EJob::Slaughter:
		{
			// The oldest grown animal that may be slaughtered.
			int32 Victim = INDEX_NONE;
			for (int32 a = 0; a < Pen.Animals.Num(); ++a)
			{
				const FDAAnimalSpec* Spec = Rules.FindAnimal(Pen.Animals[a].Kind);
				const bool bFull = Rules.IsOverstocked(Pen.Animals.Num(), Pen.Capacity, Context.Season);
				if (Spec && !Spec->SlaughterYield.IsEmpty() && Pen.Animals[a].AgeSimHours >= Spec->MatureSimHours && (Spec->ProduceItem.IsNone() || bFull)
					&& (Victim == INDEX_NONE || Pen.Animals[a].AgeSimHours > Pen.Animals[Victim].AgeSimHours))
				{
					Victim = a;
				}
			}
			if (Victim != INDEX_NONE)
			{
				const FDAAnimalSpec* Spec = Rules.FindAnimal(Pen.Animals[Victim].Kind);
				const FName Kind = Pen.Animals[Victim].Kind;
				Pen.Animals.RemoveAt(Victim);
				for (const FDAItemAmount& Yield : Spec->SlaughterYield)
				{
					GiveToHousehold(Context, Npc.Id, Pen.Owner, Yield.GetItemId(), Yield.Count);
				}
				Emit(OutEvents, EDAFarmEventType::Slaughtered, Npc.Id, Pen.Key, Pen.Location, Kind, 1);
				bDone = true;
			}
			break;
		}
		default:
			break;
		}
	}
	else
	{
		FDAFarmPlot& Plot = Plots[BestIndex - PenCount];
		const FDACropSpec* Crop = Rules.FindCrop(Plot.CropId);
		SiteKey = Plot.Key;
		SiteLocation = Plot.Location;
		switch (BestJob)
		{
		case EJob::Sow:
			Plot.State = EDACropState::Growing;
			Plot.Growth = 0.f;
			Plot.Care = 1.f;
			Plot.CareSum = 0.f;
			Plot.CareSamples = 0.f;
			Emit(OutEvents, EDAFarmEventType::Sowed, Npc.Id, Plot.Key, Plot.Location, Plot.CropId, 1);
			bDone = true;
			break;
		case EJob::Tend:
			Plot.Care = 1.f;
			Emit(OutEvents, EDAFarmEventType::Tended, Npc.Id, Plot.Key, Plot.Location, Plot.CropId, 1);
			bDone = true;
			break;
		case EJob::Harvest:
		{
			if (Crop->bWorkedYearRound)
			{
				bDone = WorkLoad(Context, Npc, Plot, *Crop, OutEvents);
				break;
			}
			const float AverageCare = Plot.CareSamples > 0.f ? FMath::Clamp(Plot.CareSum / Plot.CareSamples, 0.f, 1.f) : Plot.Care;
			const int32 Yield = FMath::Max(1, FMath::RoundToInt(Crop->BaseYield * FMath::Lerp(Rules.MinCareYield, 1.f, AverageCare)));
			const int32 Placed = GiveToHousehold(Context, Npc.Id, Plot.Owner, Crop->YieldItem, Yield);
			if (Placed > 0)
			{
				// What does not fit is left in the field for the birds.
				Emit(OutEvents, EDAFarmEventType::Harvested, Npc.Id, Plot.Key, Plot.Location, Crop->YieldItem, Placed);
				Plot.State = EDACropState::Fallow;
				Plot.Growth = 0.f;
				Plot.Care = 0.f;
				Plot.CareSum = 0.f;
				Plot.CareSamples = 0.f;
				Plot.RipeHours = 0.f;
				bDone = true;
			}
			break;
		}
		default:
			break;
		}
	}

	if (bDone)
	{
		FWorkRecord& Record = Work.FindOrAdd(Npc.Id);
		Record.LastJobSimTime = SimTimeSeconds;
		Record.Site = SiteKey;
		Record.Location = SiteLocation;
	}
	return bDone;
}

// ---- Workings ----

FDAFarmWorker& FDAFarmSimulation::FindOrAddWorker(FDANpcId NpcId)
{
	// Kept in NPC ID order, so the save is the same for the same world.
	int32 Index = 0;
	while (Index < Workers.Num() && Workers[Index].Npc.Value < NpcId.Value)
	{
		++Index;
	}
	if (Workers.IsValidIndex(Index) && Workers[Index].Npc == NpcId)
	{
		return Workers[Index];
	}
	FDAFarmWorker Added;
	Added.Npc = NpcId;
	Workers.Insert(MoveTemp(Added), Index);
	return Workers[Index];
}

const FDAFarmWorker* FDAFarmSimulation::FindWorker(FDANpcId NpcId) const
{
	return Workers.FindByPredicate([NpcId](const FDAFarmWorker& W) { return W.Npc == NpcId; });
}

float FDAFarmSimulation::GetWorkerSkill(const FDACropSpec& Working, FDANpcId NpcId) const
{
	const FDAWorkingSpec& Spec = Working.Working;
	if (const FDAFarmWorker* Worker = FindWorker(NpcId))
	{
		if (const FDAFarmWorkerValue* Known = FDAFarmWorker::Find(Worker->Skills, Spec.SkillId))
		{
			return Known->Value;
		}
	}
	// Where they start is fixed by who they are and what the work is: a seeded roll, the same on every server.
	uint64 SkillSeed = 1469598103934665603ull;
	const FString SkillName = Spec.SkillId.ToString();
	for (const TCHAR* Char = *SkillName; *Char; ++Char)
	{
		SkillSeed = (SkillSeed ^ static_cast<uint64>(*Char)) * 1099511628211ull;
	}
	FDASimRandom Roll(FDASimRandom::Seed(static_cast<uint64>(NpcId.Value), SkillSeed));
	const double Unit = static_cast<double>(Roll.Next() >> 11) / static_cast<double>(1ull << 53);
	return FMath::Lerp(FMath::Min(Spec.StartSkillMin, Spec.StartSkillMax), FMath::Max(Spec.StartSkillMin, Spec.StartSkillMax), static_cast<float>(Unit));
}

bool FDAFarmSimulation::WorkLoad(const FDAFarmStepContext& Context, const FDANpcRecord& Npc, FDAFarmPlot& Plot, const FDACropSpec& Crop, TArray<FDAFarmEvent>* OutEvents)
{
	const FDAWorkingSpec& Spec = Crop.Working;
	const float Skill = GetWorkerSkill(Crop, Npc.Id);
	FDAFarmWorker& Worker = FindOrAddWorker(Npc.Id);
	float* Condition = Spec.RequiredTool.IsNone() ? nullptr : &FDAFarmWorker::FindOrAdd(Worker.Tools, Spec.RequiredTool, 1.f);
	const float Vigour = FDAWorkingSpec::Vigour(Npc.Needs.Hunger, Npc.Needs.Rest);
	const float Share = Spec.LoadShare(Skill, Condition ? *Condition : 1.f, Vigour, Plot.Richness);
	const int32 Load = FMath::Max(1, FMath::RoundToInt(Crop.BaseYield * Share));
	const int32 Placed = GiveToHousehold(Context, Npc.Id, Plot.Owner, Crop.YieldItem, Load);
	if (Placed <= 0)
	{
		return false;
	}
	Emit(OutEvents, EDAFarmEventType::Harvested, Npc.Id, Plot.Key, Plot.Location, Crop.YieldItem, Placed);

	const float LoadFraction = static_cast<float>(Placed) / static_cast<float>(FMath::Max(1, Crop.BaseYield));
	Plot.Richness = FMath::Max(0.f, Plot.Richness - Spec.DepletionPerLoad * LoadFraction);
	FDAFarmWorker::FindOrAdd(Worker.Skills, Spec.SkillId, Skill) = FMath::Min(100.f, Skill + Spec.GainFor(Skill, Vigour));
	if (Condition)
	{
		*Condition -= Spec.WearFor(Skill, Vigour, LoadFraction);
		FDAInventory* Pack = Context.Npcs.GetMutableInventory(Npc.Id);
		if (*Condition <= 0.f && Pack && Pack->RemoveItem(Spec.RequiredTool, 1) == EDAInventoryResult::Success)
		{
			// Broken and used up; the next one they get is new.
			const FName Tool = Spec.RequiredTool;
			Worker.Tools.RemoveAll([Tool](const FDAFarmWorkerValue& V) { return V.Id == Tool; });
			Emit(OutEvents, EDAFarmEventType::ToolWorn, Npc.Id, Plot.Key, Plot.Location, Tool, 1);
		}
	}

	Plot.State = EDACropState::Fallow;
	Plot.Growth = 0.f;
	Plot.Care = 0.f;
	Plot.CareSum = 0.f;
	Plot.CareSamples = 0.f;
	Plot.RipeHours = 0.f;
	return true;
}
