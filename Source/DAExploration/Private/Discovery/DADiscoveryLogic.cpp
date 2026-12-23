// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Discovery/DADiscoveryLogic.h"

namespace DADiscoveryLogicPrivate
{
	constexpr double CmPerMetre = 100.0;
	/** A lookout says roughly where, so walking there is still looking for something. */
	constexpr double PinGridCm = 10000.0;

	double DistFlat(const FDADiscoveryPlace& Place, const FVector& Where)
	{
		const double DX = Place.X - Where.X;
		const double DY = Place.Y - Where.Y;
		return FMath::Sqrt(DX * DX + DY * DY);
	}

	void AddItems(TArray<FDADiscoveryFind>& Total, const TArray<FDADiscoveryFind>& More)
	{
		for (const FDADiscoveryFind& Find : More)
		{
			bool bMerged = false;
			for (FDADiscoveryFind& Have : Total)
			{
				if (Have.Item == Find.Item)
				{
					Have.Count += Find.Count;
					bMerged = true;
					break;
				}
			}
			if (!bMerged)
			{
				Total.Add(Find);
			}
		}
	}

	bool AreFindsValid(const TArray<FDADiscoveryFind>& Finds)
	{
		for (const FDADiscoveryFind& Find : Finds)
		{
			if (Find.Item.IsNone() || Find.Count <= 0 || Find.Count > 1000)
			{
				return false;
			}
		}
		return true;
	}

	void LearnLeads(const TArray<FName>& Leads, FDAStudyOutcome& Out)
	{
		for (const FName Lead : Leads)
		{
			if (!Out.Record.Has(Lead, DADiscoveryState::Found) && Out.Record.Add(Lead, DADiscoveryState::Lead))
			{
				Out.NewLeads.Add(Lead);
			}
		}
	}
}

// ---- Catalog ----

bool FDADiscoveryCatalog::Build(FDADiscoveryFile&& File, FDADiscoveryCatalog& Out, FString& OutError)
{
	using namespace DADiscoveryLogicPrivate;
	Out = FDADiscoveryCatalog();
	FDADiscoveryCatalog Made;
	Made.Map = File.Map;
	Made.Sets = MoveTemp(File.Sets);
	Made.Places = MoveTemp(File.Places);

	for (int32 Index = 0; Index < Made.Sets.Num(); ++Index)
	{
		const FDADiscoverySet& SetRow = Made.Sets[Index];
		if (SetRow.Id.IsNone() || Made.SetIndex.Contains(SetRow.Id) || !AreFindsValid(SetRow.Rewards))
		{
			OutError = FString::Printf(TEXT("collection %d (%s) has no id, a repeated id or a bad reward"), Index, *SetRow.Id.ToString());
			return false;
		}
		Made.SetIndex.Add(SetRow.Id, Index);
	}
	for (int32 Index = 0; Index < Made.Places.Num(); ++Index)
	{
		const FDADiscoveryPlace& Place = Made.Places[Index];
		if (Place.Id.IsNone() || Made.PlaceIndex.Contains(Place.Id) || !AreFindsValid(Place.Finds))
		{
			OutError = FString::Printf(TEXT("place %d (%s) has no id, a repeated id or a bad find"), Index, *Place.Id.ToString());
			return false;
		}
		if (!Made.SetIndex.Contains(Place.Set))
		{
			OutError = FString::Printf(TEXT("%s is in unknown collection %s"), *Place.Id.ToString(), *Place.Set.ToString());
			return false;
		}
		if (Place.Name.IsEmpty() || Place.FindMetres <= 0.f || (Place.bNeedsLead && Place.Riddle.IsEmpty()))
		{
			OutError = FString::Printf(TEXT("%s has no name, no size, or needs a riddle it does not have"), *Place.Id.ToString());
			return false;
		}
		Made.PlaceIndex.Add(Place.Id, Index);
	}

	// Leads may point forwards, so check them once every place is known.
	TArray<FName> AllLeads;
	for (const FDADiscoverySet& SetRow : Made.Sets)
	{
		AllLeads.Append(SetRow.Leads);
	}
	for (const FDADiscoveryPlace& Place : Made.Places)
	{
		AllLeads.Append(Place.Leads);
	}
	for (const FName Lead : AllLeads)
	{
		if (!Made.PlaceIndex.Contains(Lead))
		{
			OutError = FString::Printf(TEXT("a lead points at %s, which does not exist"), *Lead.ToString());
			return false;
		}
	}
	for (const FDADiscoveryPlace& Place : Made.Places)
	{
		if (Place.bNeedsLead && !AllLeads.Contains(Place.Id))
		{
			OutError = FString::Printf(TEXT("%s needs a riddle but nothing teaches it"), *Place.Id.ToString());
			return false;
		}
	}
	Out = MoveTemp(Made);
	return true;
}

const FDADiscoveryPlace* FDADiscoveryCatalog::FindPlace(FName Id) const
{
	const int32* Index = PlaceIndex.Find(Id);
	return Index ? &Places[*Index] : nullptr;
}

const FDADiscoverySet* FDADiscoveryCatalog::FindSet(FName Id) const
{
	const int32* Index = SetIndex.Find(Id);
	return Index ? &Sets[*Index] : nullptr;
}

void FDADiscoveryCatalog::MovePlace(FName Id, const FVector& Location)
{
	if (const int32* Index = PlaceIndex.Find(Id))
	{
		FDADiscoveryPlace& Place = Places[*Index];
		Place.X = Location.X;
		Place.Y = Location.Y;
		Place.Z = Location.Z;
	}
}

// ---- Record ----

uint8 FDADiscoveryRecord::Get(FName Id) const
{
	const uint8* State = States.Find(Id);
	return State ? *State : 0;
}

bool FDADiscoveryRecord::Add(FName Id, uint8 Bits)
{
	uint8& State = States.FindOrAdd(Id);
	const uint8 Before = State;
	State = static_cast<uint8>(State | Bits);
	return State != Before;
}

// ---- Rules ----

TArray<FName> FDADiscoveryLogic::FindInReach(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, const FVector& Where)
{
	using namespace DADiscoveryLogicPrivate;
	TArray<FName> Found;
	for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
	{
		const uint8 State = Record.Get(Place.Id);
		if ((State & DADiscoveryState::Found) != 0 || (Place.bNeedsLead && (State & DADiscoveryState::Lead) == 0))
		{
			continue;
		}
		if (DistFlat(Place, Where) <= Place.FindMetres * CmPerMetre)
		{
			Found.Add(Place.Id);
		}
	}
	return Found;
}

FName FDADiscoveryLogic::NearestLead(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, const FVector& Where, float Metres)
{
	using namespace DADiscoveryLogicPrivate;
	FName Best;
	double BestDist = Metres * CmPerMetre;
	for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
	{
		const uint8 State = Record.Get(Place.Id);
		if ((State & DADiscoveryState::Lead) == 0 || (State & DADiscoveryState::Found) != 0)
		{
			continue;
		}
		const double Dist = DistFlat(Place, Where);
		if (Dist <= BestDist)
		{
			BestDist = Dist;
			Best = Place.Id;
		}
	}
	return Best;
}

FDAStudyOutcome FDADiscoveryLogic::Study(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, FName Id, bool bHasDiggingTool)
{
	using namespace DADiscoveryLogicPrivate;
	FDAStudyOutcome Out;
	const FDADiscoveryPlace* Place = Catalog.FindPlace(Id);
	if (!Place)
	{
		return Out;
	}
	const uint8 State = Record.Get(Id);
	if ((State & DADiscoveryState::Studied) != 0)
	{
		Out.Result = EDAStudyResult::AlreadyStudied;
		return Out;
	}
	if (Place->bNeedsLead && (State & DADiscoveryState::Lead) == 0)
	{
		Out.Result = EDAStudyResult::NeedsLead;
		return Out;
	}
	if (Place->bDig && !bHasDiggingTool)
	{
		Out.Result = EDAStudyResult::NeedsTool;
		return Out;
	}

	Out.Result = EDAStudyResult::Ok;
	Out.Record = Record;
	Out.Record.Add(Id, DADiscoveryState::Found | DADiscoveryState::Studied);
	AddItems(Out.Items, Place->Finds);
	LearnLeads(Place->Leads, Out);

	if (Place->RevealMetres > 0.f)
	{
		const FVector Here = Place->GetLocation();
		for (const FDADiscoveryPlace& Other : Catalog.GetPlaces())
		{
			if (Other.bHidden || Out.Record.Has(Other.Id, DADiscoveryState::Found) || DistFlat(Other, Here) > Place->RevealMetres * CmPerMetre)
			{
				continue;
			}
			if (Out.Record.Add(Other.Id, DADiscoveryState::Hinted))
			{
				Out.NewPins.Add(Other.Id);
			}
		}
	}

	if (const FDADiscoverySet* SetRow = Catalog.FindSet(Place->Set))
	{
		int32 Total = 0;
		if (!Out.Record.PaidSets.Contains(SetRow->Id) && CountStudied(Catalog, Out.Record, SetRow->Id, Total) == Total)
		{
			Out.Record.PaidSets.Add(SetRow->Id);
			Out.DoneSets.Add(SetRow->Id);
			AddItems(Out.Items, SetRow->Rewards);
			LearnLeads(SetRow->Leads, Out);
		}
	}
	return Out;
}

int32 FDADiscoveryLogic::CountStudied(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, FName SetId, int32& OutTotal)
{
	OutTotal = 0;
	int32 Done = 0;
	for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
	{
		if (Place.Set == SetId)
		{
			++OutTotal;
			Done += Record.Has(Place.Id, DADiscoveryState::Studied) ? 1 : 0;
		}
	}
	return Done;
}

TArray<FDADiscoveryEntry> FDADiscoveryLogic::MakeView(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, const TMap<FName, FString>& FirstFinders)
{
	using namespace DADiscoveryLogicPrivate;
	TArray<FDADiscoveryEntry> View;
	for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
	{
		const uint8 State = Record.Get(Place.Id);
		if (State == 0)
		{
			continue;
		}
		FDADiscoveryEntry Entry;
		Entry.Id = Place.Id;
		Entry.State = State;
		if ((State & DADiscoveryState::Found) != 0)
		{
			Entry.Location = Place.GetLocation();
			if (const FString* First = FirstFinders.Find(Place.Id))
			{
				Entry.FirstFinder = *First;
			}
		}
		else if ((State & DADiscoveryState::Hinted) != 0)
		{
			Entry.Location = FVector(FMath::RoundToDouble(Place.X / PinGridCm) * PinGridCm, FMath::RoundToDouble(Place.Y / PinGridCm) * PinGridCm, 0.0);
		}
		View.Add(MoveTemp(Entry));
	}
	return View;
}
