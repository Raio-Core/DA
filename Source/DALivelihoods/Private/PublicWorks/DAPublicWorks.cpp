// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "PublicWorks/DAPublicWorks.h"
#include "DANpcSimulation.h"
#include "DASimRandom.h"
#include "Items/DAInventory.h"

namespace DAPublicWorksPrivate
{
	constexpr float Full = 100.f;

	/** Same ceiling as one inventory request. */
	constexpr int32 MaxUnitsPerRequest = 1000000;

	/** Share of a bill line that MissingPercent of integrity asks for: rounded up, at least 1 when the line has any. */
	int64 NeedFor(int64 BillCount, float MissingPercent)
	{
		if (BillCount <= 0 || MissingPercent <= 0.f)
		{
			return 0;
		}
		const double Share = static_cast<double>(BillCount) * FMath::Clamp(static_cast<double>(MissingPercent), 0.0, 100.0) / 100.0;
		return FMath::Max<int64>(1, static_cast<int64>(FMath::CeilToDouble(Share - 1e-9)));
	}

	/** Stable across runs and platforms (FName hashes are not): FNV-1a over the lower-case ID. */
	uint64 StableHash(FName Id)
	{
		const FString Text = Id.ToString().ToLower();
		uint64 Hash = 14695981039346656037ull;
		for (int32 Index = 0; Index < Text.Len(); ++Index)
		{
			Hash ^= static_cast<uint64>(Text[Index]);
			Hash *= 1099511628211ull;
		}
		return Hash;
	}

	int64 DayOf(double WorldHours)
	{
		return static_cast<int64>(FMath::FloorToDouble(FMath::Max(0.0, WorldHours) / 24.0));
	}

	FDAPublicWorkLine* FindLine(TArray<FDAPublicWorkLine>& Lines, FName ItemId)
	{
		return Lines.FindByPredicate([ItemId](const FDAPublicWorkLine& Line) { return Line.ItemId == ItemId; });
	}

	const FDAPublicWorkLine* FindLine(const TArray<FDAPublicWorkLine>& Lines, FName ItemId)
	{
		return Lines.FindByPredicate([ItemId](const FDAPublicWorkLine& Line) { return Line.ItemId == ItemId; });
	}

	bool IsCrossingKind(EDAPublicWorkKind Kind)
	{
		return Kind == EDAPublicWorkKind::Bridge || Kind == EDAPublicWorkKind::Ford;
	}
}

// ---- Registration ----

FDAPublicWorkState& FDAPublicWorks::FindOrAddState(const FDAPublicWorkDefinitionData& Definition)
{
	if (FDAPublicWorkState* Existing = States.Find(Definition.WorkId))
	{
		return *Existing;
	}
	FDAPublicWorkState& Added = States.Add(Definition.WorkId);
	Added.WorkId = Definition.WorkId;
	Added.Integrity = FMath::Clamp(Definition.StartingIntegrity, 0.f, DAPublicWorksPrivate::Full);
	return Added;
}

bool FDAPublicWorks::RegisterWork(const FDAPublicWorkDefinitionData& Definition, const FDAPublicWorksRules& Rules, FString* OutError)
{
	FString Error;
	if (!Definition.Validate(Error))
	{
		if (OutError)
		{
			*OutError = Error;
		}
		return false;
	}
	Definitions.Add(Definition.WorkId, Definition);
	FDAPublicWorkState& State = FindOrAddState(Definition);
	UpdateRound(State, Definition, Rules, nullptr);
	return true;
}

void FDAPublicWorks::RestoreSaved(TArray<FDAPublicWorkState>&& SavedStates, const FDAPublicWorksTotals& SavedTotals, const FDAPublicWorksRules& Rules)
{
	TSet<FName> SavedIds;
	for (const FDAPublicWorkState& SavedState : SavedStates)
	{
		SavedIds.Add(SavedState.WorkId);
	}
	// Works registered before the load that the save does not know keep what they have (and what they took in).
	FDAPublicWorksTotals Merged = SavedTotals;
	for (const TPair<FName, FDAPublicWorkState>& Pair : States)
	{
		if (!SavedIds.Contains(Pair.Key))
		{
			Merged.CoinIn += Pair.Value.CoinsPledged + Pair.Value.LifetimeCoinSunk;
			Merged.UnitsIn += Pair.Value.PledgedUnits() + Pair.Value.LifetimeUnitsSunk;
			Merged.CoinSunk += Pair.Value.LifetimeCoinSunk;
			Merged.UnitsSunk += Pair.Value.LifetimeUnitsSunk;
			Merged.CoinIn += Pair.Value.LifetimeCoinTaken;
			Merged.UnitsIn += Pair.Value.LifetimeUnitsTaken;
			Merged.CoinTaken += Pair.Value.LifetimeCoinTaken;
			Merged.UnitsTaken += Pair.Value.LifetimeUnitsTaken;
		}
	}
	for (FDAPublicWorkState& Saved : SavedStates)
	{
		const FName Id = Saved.WorkId;
		States.Add(Id, MoveTemp(Saved));
		if (const FDAPublicWorkDefinitionData* Definition = Definitions.Find(Id))
		{
			UpdateRound(States[Id], *Definition, Rules, nullptr);
		}
	}
	Totals = Merged;
}

TArray<FName> FDAPublicWorks::GetSortedWorkIds() const
{
	TArray<FName> Ids;
	States.GetKeys(Ids);
	Ids.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	return Ids;
}

TArray<FDAPublicWorkState> FDAPublicWorks::GetSortedStates() const
{
	TArray<FDAPublicWorkState> Out;
	for (const FName Id : GetSortedWorkIds())
	{
		Out.Add(States[Id]);
	}
	return Out;
}

// ---- Condition ----

EDAPublicWorkCondition FDAPublicWorks::ConditionOf(const FDAPublicWorkState& State, const FDAPublicWorksRules& Rules)
{
	if (State.Integrity < Rules.BrokenBelowPercent)
	{
		return State.HasPledges() ? EDAPublicWorkCondition::Repairing : EDAPublicWorkCondition::Broken;
	}
	return State.Integrity < Rules.DamagedBelowPercent ? EDAPublicWorkCondition::Damaged : EDAPublicWorkCondition::Working;
}

EDAPublicWorkCondition FDAPublicWorks::GetCondition(FName WorkId, const FDAPublicWorksRules& Rules) const
{
	const FDAPublicWorkState* State = States.Find(WorkId);
	return State ? ConditionOf(*State, Rules) : EDAPublicWorkCondition::Broken;
}

float FDAPublicWorks::GetEffectStrength(FName WorkId, const FDAPublicWorksRules& Rules) const
{
	if (!Definitions.Contains(WorkId))
	{
		return 0.f;
	}
	float Strength = 0.f;
	switch (GetCondition(WorkId, Rules))
	{
	case EDAPublicWorkCondition::Working: Strength = 1.f; break;
	case EDAPublicWorkCondition::Damaged: Strength = FMath::Clamp(Rules.DamagedEffectScale, 0.f, 1.f); break;
	default: return 0.f;
	}
	// A jammed or poisoned work does less (or nothing) while it lasts.
	if (const FDAPublicWorkOverlay* Overlay = Overlays.Find(WorkId))
	{
		Strength *= FMath::Clamp(Overlay->EffectScale, 0.f, 1.f);
	}
	return Strength;
}

void FDAPublicWorks::EmitConditionChange(FName WorkId, EDAPublicWorkCondition Before, EDAPublicWorkCondition After, TArray<FDAPublicWorkEvent>* OutEvents)
{
	if (OutEvents && Before != After)
	{
		FDAPublicWorkEvent& Event = OutEvents->AddDefaulted_GetRef();
		Event.Type = EDAPublicWorkEventType::ConditionChanged;
		Event.WorkId = WorkId;
		Event.OldCondition = Before;
		Event.NewCondition = After;
	}
}

// ---- Rounds ----

void FDAPublicWorks::UpdateRound(FDAPublicWorkState& State, const FDAPublicWorkDefinitionData& Definition, const FDAPublicWorksRules& Rules,
	TArray<FDAPublicWorkEvent>* OutEvents) const
{
	using namespace DAPublicWorksPrivate;
	const float Missing = Full - FMath::Clamp(State.Integrity, 0.f, Full);
	if (!State.bRoundOpen)
	{
		if (Missing + KINDA_SMALL_NUMBER < Rules.MinRepairPercent)
		{
			return;
		}
		State.bRoundOpen = true;
		State.Lines.Reset();
		State.CoinsNeeded = 0;
		State.CoinsPledged = 0;
		if (OutEvents)
		{
			FDAPublicWorkEvent& Event = OutEvents->AddDefaulted_GetRef();
			Event.Type = EDAPublicWorkEventType::RoundOpened;
			Event.WorkId = State.WorkId;
		}
	}
	// Grow (never shrink) each line to the share now missing. Lines the bill no longer has keep what was given.
	for (const FDAItemAmount& Bill : Definition.RepairBill)
	{
		const int32 Need = static_cast<int32>(FMath::Min<int64>(NeedFor(Bill.Count, Missing), MAX_int32));
		if (FDAPublicWorkLine* Line = FindLine(State.Lines, Bill.GetItemId()))
		{
			Line->Needed = FMath::Max(Line->Needed, Need);
		}
		else if (Need > 0)
		{
			State.Lines.Emplace(Bill.GetItemId(), Need, 0);
		}
	}
	for (FDAPublicWorkLine& Line : State.Lines)
	{
		Line.Needed = FMath::Max(Line.Needed, Line.Pledged);
	}
	State.CoinsNeeded = FMath::Max3(State.CoinsNeeded, NeedFor(Definition.RepairCoins, Missing), State.CoinsPledged);
}

void FDAPublicWorks::CompleteIfCovered(FDAPublicWorkState& State, const FDAPublicWorksRules& Rules, TArray<FDAPublicWorkEvent>* OutEvents)
{
	if (!State.bRoundOpen || State.CoinsPledged < State.CoinsNeeded)
	{
		return;
	}
	for (const FDAPublicWorkLine& Line : State.Lines)
	{
		if (Line.Pledged < Line.Needed)
		{
			return;
		}
	}
	const EDAPublicWorkCondition Before = ConditionOf(State, Rules);
	const int64 Units = State.PledgedUnits();
	State.LifetimeCoinSunk += State.CoinsPledged;
	State.LifetimeUnitsSunk += Units;
	Totals.CoinSunk += State.CoinsPledged;
	Totals.UnitsSunk += Units;
	State.Integrity = DAPublicWorksPrivate::Full;
	State.bRoundOpen = false;
	State.Lines.Reset();
	State.CoinsNeeded = 0;
	State.CoinsPledged = 0;
	++State.TimesRestored;
	if (OutEvents)
	{
		FDAPublicWorkEvent& Event = OutEvents->AddDefaulted_GetRef();
		Event.Type = EDAPublicWorkEventType::Restored;
		Event.WorkId = State.WorkId;
		Event.Count = Units;
	}
	EmitConditionChange(State.WorkId, Before, ConditionOf(State, Rules), OutEvents);
}

int32 FDAPublicWorks::GetItemsNeeded(FName WorkId, FName ItemId) const
{
	const FDAPublicWorkState* State = States.Find(WorkId);
	if (!State || !State->bRoundOpen || !Definitions.Contains(WorkId))
	{
		return 0;
	}
	const FDAPublicWorkLine* Line = DAPublicWorksPrivate::FindLine(State->Lines, ItemId);
	return Line ? Line->Remaining() : 0;
}

int64 FDAPublicWorks::GetCoinsNeeded(FName WorkId) const
{
	const FDAPublicWorkState* State = States.Find(WorkId);
	if (!State || !State->bRoundOpen || !Definitions.Contains(WorkId))
	{
		return 0;
	}
	return FMath::Max<int64>(0, State->CoinsNeeded - State->CoinsPledged);
}

double FDAPublicWorks::PointsPerUnit(const FDAPublicWorkState& State, int64 LineNeeded)
{
	int32 Parts = State.CoinsNeeded > 0 ? 1 : 0;
	for (const FDAPublicWorkLine& Line : State.Lines)
	{
		Parts += Line.Needed > 0 ? 1 : 0;
	}
	if (Parts <= 0 || LineNeeded <= 0)
	{
		return 0.0;
	}
	return (100.0 / Parts) / static_cast<double>(LineNeeded);
}

void FDAPublicWorks::CreditDonor(FDAPublicWorkState& State, const FDAPublicWorkDonor& Donor, double Points, int64 Coins, int64 Units,
	const FDAPublicWorksRules& Rules) const
{
	auto Credit = [Points, Coins, Units](TArray<FDAPublicWorkCredit>& Board, const FString& Key, const FString& Name, int32 Max)
	{
		FDAPublicWorkCredit* Entry = Board.FindByPredicate([&Key](const FDAPublicWorkCredit& C) { return C.Key == Key; });
		if (!Entry)
		{
			Entry = &Board.AddDefaulted_GetRef();
			Entry->Key = Key;
		}
		Entry->Name = Name;
		Entry->Points += Points;
		Entry->Coins += Coins;
		Entry->Units += Units;
		Board.StableSort([](const FDAPublicWorkCredit& A, const FDAPublicWorkCredit& B) { return A.Points > B.Points; });
		if (Board.Num() > Max)
		{
			Board.SetNum(Max);
		}
	};
	if (!Donor.Key.IsEmpty())
	{
		Credit(State.Contributors, Donor.Key, Donor.Name.IsEmpty() ? Donor.Key : Donor.Name, FMath::Clamp(Rules.MaxContributors, 1, 64));
	}
	if (!Donor.GuildTag.IsEmpty())
	{
		Credit(State.GuildCredits, TEXT("guild:") + Donor.GuildTag, Donor.GuildTag, FMath::Clamp(Rules.MaxGuildCredits, 1, 64));
	}
}

EDAPublicWorksResult FDAPublicWorks::ContributeItems(FName WorkId, const FDAPublicWorkDonor& Donor, FName ItemId, int32 Count, double NowWorldHours,
	const FDAPublicWorksRules& Rules, int32& OutAccepted, TArray<FDAPublicWorkEvent>* OutEvents, bool bFromVillage)
{
	OutAccepted = 0;
	FDAPublicWorkState* State = States.Find(WorkId);
	if (!State || !Definitions.Contains(WorkId))
	{
		return EDAPublicWorksResult::UnknownWork;
	}
	if (Count <= 0 || ItemId.IsNone() || Count > DAPublicWorksPrivate::MaxUnitsPerRequest)
	{
		return EDAPublicWorksResult::InvalidCount;
	}
	if (!State->bRoundOpen)
	{
		return EDAPublicWorksResult::NothingNeeded;
	}
	FDAPublicWorkLine* Line = DAPublicWorksPrivate::FindLine(State->Lines, ItemId);
	if (!Line || Line->Remaining() <= 0)
	{
		return EDAPublicWorksResult::NotNeeded;
	}
	const EDAPublicWorkCondition Before = ConditionOf(*State, Rules);
	const int32 Taken = FMath::Min(Count, Line->Remaining());
	const double Points = PointsPerUnit(*State, Line->Needed) * Taken;
	Line->Pledged += Taken;
	Totals.UnitsIn += Taken;
	if (bFromVillage)
	{
		Totals.UnitsFromVillages += Taken;
	}
	CreditDonor(*State, Donor, Points, 0, Taken, Rules);
	OutAccepted = Taken;
	if (OutEvents)
	{
		FDAPublicWorkEvent& Event = OutEvents->AddDefaulted_GetRef();
		Event.Type = EDAPublicWorkEventType::Contributed;
		Event.WorkId = WorkId;
		Event.Who = Donor.Key;
		Event.ItemId = ItemId;
		Event.Count = Taken;
	}
	EmitConditionChange(WorkId, Before, ConditionOf(*State, Rules), OutEvents);
	CompleteIfCovered(*State, Rules, OutEvents);
	(void)NowWorldHours;
	return EDAPublicWorksResult::Ok;
}

EDAPublicWorksResult FDAPublicWorks::ContributeCoins(FName WorkId, const FDAPublicWorkDonor& Donor, int64 Coins, double NowWorldHours,
	const FDAPublicWorksRules& Rules, int64& OutAccepted, TArray<FDAPublicWorkEvent>* OutEvents, bool bFromVillage)
{
	OutAccepted = 0;
	FDAPublicWorkState* State = States.Find(WorkId);
	if (!State || !Definitions.Contains(WorkId))
	{
		return EDAPublicWorksResult::UnknownWork;
	}
	if (Coins <= 0)
	{
		return EDAPublicWorksResult::InvalidCount;
	}
	if (!State->bRoundOpen)
	{
		return EDAPublicWorksResult::NothingNeeded;
	}
	const int64 Remaining = FMath::Max<int64>(0, State->CoinsNeeded - State->CoinsPledged);
	if (Remaining <= 0)
	{
		return EDAPublicWorksResult::NotNeeded;
	}
	const EDAPublicWorkCondition Before = ConditionOf(*State, Rules);
	const int64 Taken = FMath::Min(Coins, Remaining);
	const double Points = PointsPerUnit(*State, State->CoinsNeeded) * static_cast<double>(Taken);
	State->CoinsPledged += Taken;
	Totals.CoinIn += Taken;
	if (bFromVillage)
	{
		Totals.CoinFromVillages += Taken;
	}
	CreditDonor(*State, Donor, Points, Taken, 0, Rules);
	OutAccepted = Taken;
	if (OutEvents)
	{
		FDAPublicWorkEvent& Event = OutEvents->AddDefaulted_GetRef();
		Event.Type = EDAPublicWorkEventType::Contributed;
		Event.WorkId = WorkId;
		Event.Who = Donor.Key;
		Event.Count = Taken;
	}
	EmitConditionChange(WorkId, Before, ConditionOf(*State, Rules), OutEvents);
	CompleteIfCovered(*State, Rules, OutEvents);
	(void)NowWorldHours;
	return EDAPublicWorksResult::Ok;
}

// ---- Damage ----

void FDAPublicWorks::LoseIntegrity(FDAPublicWorkState& State, float Percent, EDAPublicWorkDamageCause Cause, double NowWorldHours,
	const FDAPublicWorksRules& Rules, TArray<FDAPublicWorkEvent>* OutEvents)
{
	if (!(Percent > 0.f) || State.Integrity <= 0.f)
	{
		return;
	}
	const EDAPublicWorkCondition Before = ConditionOf(State, Rules);
	const float Lost = FMath::Min(Percent, State.Integrity);
	State.Integrity = FMath::Max(0.f, State.Integrity - Lost);
	if (Cause != EDAPublicWorkDamageCause::Wear)
	{
		State.LastDamageCause = Cause;
		State.LastDamageWorldHours = NowWorldHours;
		if (OutEvents)
		{
			FDAPublicWorkEvent& Event = OutEvents->AddDefaulted_GetRef();
			Event.Type = EDAPublicWorkEventType::Damaged;
			Event.WorkId = State.WorkId;
			Event.Cause = Cause;
			Event.Amount = Lost;
		}
	}
	if (const FDAPublicWorkDefinitionData* Definition = Definitions.Find(State.WorkId))
	{
		UpdateRound(State, *Definition, Rules, OutEvents);
	}
	EmitConditionChange(State.WorkId, Before, ConditionOf(State, Rules), OutEvents);
}

bool FDAPublicWorks::ApplyDamage(FName WorkId, float Percent, EDAPublicWorkDamageCause Cause, double NowWorldHours, const FDAPublicWorksRules& Rules,
	TArray<FDAPublicWorkEvent>* OutEvents)
{
	FDAPublicWorkState* State = States.Find(WorkId);
	if (!State || !Definitions.Contains(WorkId) || !(Percent > 0.f) || !FMath::IsFinite(Percent))
	{
		return false;
	}
	LoseIntegrity(*State, FMath::Min(Percent, DAPublicWorksPrivate::Full), Cause, NowWorldHours, Rules, OutEvents);
	return true;
}

int32 FDAPublicWorks::DamageTerritory(FName TerritoryId, float Percent, EDAPublicWorkDamageCause Cause, double NowWorldHours,
	const FDAPublicWorksRules& Rules, TArray<FDAPublicWorkEvent>* OutEvents)
{
	if (TerritoryId.IsNone())
	{
		return 0;
	}
	int32 Hit = 0;
	for (const FName Id : GetSortedWorkIds())
	{
		const FDAPublicWorkDefinitionData* Definition = Definitions.Find(Id);
		if (Definition && Definition->TerritoryId == TerritoryId && ApplyDamage(Id, Percent, Cause, NowWorldHours, Rules, OutEvents))
		{
			++Hit;
		}
	}
	return Hit;
}

bool FDAPublicWorks::AdminSetIntegrity(FName WorkId, float Integrity, double NowWorldHours, const FDAPublicWorksRules& Rules, TArray<FDAPublicWorkEvent>* OutEvents)
{
	FDAPublicWorkState* State = States.Find(WorkId);
	const FDAPublicWorkDefinitionData* Definition = Definitions.Find(WorkId);
	if (!State || !Definition || !FMath::IsFinite(Integrity))
	{
		return false;
	}
	const EDAPublicWorkCondition Before = ConditionOf(*State, Rules);
	State->Integrity = FMath::Clamp(Integrity, 0.f, DAPublicWorksPrivate::Full);
	State->LastDamageCause = EDAPublicWorkDamageCause::Admin;
	State->LastDamageWorldHours = NowWorldHours;
	UpdateRound(*State, *Definition, Rules, OutEvents);
	EmitConditionChange(WorkId, Before, ConditionOf(*State, Rules), OutEvents);
	return true;
}

// ---- Passing time ----

TArray<FDAPublicWorks::FRegionNpc> FDAPublicWorks::LivingNpcsIn(const FDANpcSimulation& Npcs, FName Region)
{
	TArray<FRegionNpc> Out;
	if (Region.IsNone())
	{
		return Out;
	}
	for (const FDANpcRecord& Npc : Npcs.GetNpcs())
	{
		if (Npc.IsAlive() && Npc.HomeRegion == Region)
		{
			Out.Add({Npc.Id.Value, Npc.Coins});
		}
	}
	// Richest first, then by ID, so the same world always gives the same order.
	Out.Sort([](const FRegionNpc& A, const FRegionNpc& B) { return A.Coins != B.Coins ? A.Coins > B.Coins : A.Id < B.Id; });
	return Out;
}

void FDAPublicWorks::VillageFunding(FDAPublicWorkState& State, const FDAPublicWorkDefinitionData& Definition, const FDAPublicWorksStepContext& Context,
	TArray<FDAPublicWorkEvent>* OutEvents)
{
	if (!Context.Npcs || !Definition.bVillageFunds || !State.bRoundOpen || Definition.RegionId.IsNone())
	{
		return;
	}
	const FDAPublicWorksRules& Rules = Context.Rules;
	FDAPublicWorkDonor Village;
	Village.Key = TEXT("village:") + Definition.RegionId.ToString();
	Village.Name = Definition.RegionId.ToString();

	const TArray<FRegionNpc> Villagers = LivingNpcsIn(*Context.Npcs, Definition.RegionId);
	// A village upset about sabotage gives more toward putting it right (the overlay's funding scale).
	const FDAPublicWorkOverlay* Overlay = Overlays.Find(State.WorkId);
	const double Urgency = Overlay ? FMath::Clamp(static_cast<double>(Overlay->FundingScale), 0.0, 10.0) : 1.0;
	int64 CoinBudget = static_cast<int64>(FMath::FloorToDouble(static_cast<double>(FMath::Max<int64>(0, Rules.VillageCoinPerWorldDay)) * Urgency));
	for (const FRegionNpc& Villager : Villagers)
	{
		const int64 StillNeeded = GetCoinsNeeded(State.WorkId);
		if (CoinBudget <= 0 || StillNeeded <= 0)
		{
			break;
		}
		FDANpcRecord* Npc = Context.Npcs->GetMutableLivingNpc(FDANpcId(Villager.Id));
		const int64 Spare = Npc ? Npc->Coins - FMath::Max<int64>(0, Rules.VillageCoinReserve) : 0;
		const int64 Give = FMath::Min3(Spare, CoinBudget, StillNeeded);
		if (Give <= 0)
		{
			continue;
		}
		int64 Taken = 0;
		if (ContributeCoins(State.WorkId, Village, Give, Context.NowWorldHours, Rules, Taken, OutEvents, /*bFromVillage*/ true) == EDAPublicWorksResult::Ok)
		{
			Npc->Coins -= Taken; // Taken <= Give <= Spare: never below the reserve.
			CoinBudget -= Taken;
		}
		if (!State.bRoundOpen)
		{
			return; // That finished the repair.
		}
	}

	int32 ItemBudget = FMath::FloorToInt(static_cast<float>(FMath::Max(0, Rules.VillageItemsPerWorldDay)) * static_cast<float>(Urgency));
	const TArray<FDAPublicWorkLine> Lines = State.Lines; // Copy: contributions change the live lines.
	for (const FDAPublicWorkLine& Line : Lines)
	{
		for (const FRegionNpc& Giver : Villagers)
		{
			const int32 StillNeeded = GetItemsNeeded(State.WorkId, Line.ItemId);
			if (ItemBudget <= 0 || StillNeeded <= 0 || !State.bRoundOpen)
			{
				break;
			}
			FDANpcRecord* Npc = Context.Npcs->GetMutableLivingNpc(FDANpcId(Giver.Id));
			const int32 Held = Npc ? Npc->Inventory.CountItem(Line.ItemId) : 0;
			const int32 Give = FMath::Min3(Held, ItemBudget, StillNeeded);
			if (Give <= 0)
			{
				continue;
			}
			// Take the goods first; give them to the work only if they really came out of the bag.
			if (Npc->Inventory.RemoveItem(Line.ItemId, Give) != EDAInventoryResult::Success)
			{
				continue;
			}
			int32 Taken = 0;
			ContributeItems(State.WorkId, Village, Line.ItemId, Give, Context.NowWorldHours, Rules, Taken, OutEvents, /*bFromVillage*/ true);
			ItemBudget -= Taken;
			if (Taken < Give && Context.Catalog)
			{
				// Cannot happen (Give <= StillNeeded), but never let goods vanish: hand back what the line refused.
				Npc->Inventory.AddItem(*Context.Catalog, Line.ItemId, Give - Taken);
			}
		}
		if (ItemBudget <= 0 || !State.bRoundOpen)
		{
			break;
		}
	}
}

void FDAPublicWorks::RunConversion(const FDAPublicWorkState& State, const FDAPublicWorkDefinitionData& Definition, const FDAPublicWorksStepContext& Context,
	TArray<FDAPublicWorkEvent>* OutEvents) const
{
	const FDAPublicWorkConversion& Conv = Definition.Conversion;
	if (!Context.Npcs || !Context.Catalog || !Conv.IsEnabled() || Definition.RegionId.IsNone())
	{
		return;
	}
	const float Strength = GetEffectStrength(State.WorkId, Context.Rules);
	int32 Batches = FMath::FloorToInt(static_cast<float>(Conv.MaxBatchesPerWorldDay) * Strength);
	if (Batches <= 0)
	{
		return;
	}
	TArray<FRegionNpc> Households = LivingNpcsIn(*Context.Npcs, Definition.RegionId);
	Households.Sort([](const FRegionNpc& A, const FRegionNpc& B) { return A.Id < B.Id; });
	const TArray<FDAItemAmount> In = {FDAItemAmount(Conv.InputItem, Conv.InputCount)};
	const TArray<FDAItemAmount> Out = {FDAItemAmount(Conv.OutputItem, Conv.OutputCount)};
	int32 Done = 0;
	for (const FRegionNpc& Household : Households)
	{
		FDANpcRecord* Npc = Context.Npcs->GetMutableLivingNpc(FDANpcId(Household.Id));
		while (Npc && Batches > 0 && Npc->Inventory.CountItem(Conv.InputItem) >= Conv.InputCount + FMath::Max(0, Conv.KeepInputReserve))
		{
			if (Npc->Inventory.Exchange(*Context.Catalog, In, Out) != EDAInventoryResult::Success)
			{
				break; // No room for the output: next household.
			}
			--Batches;
			++Done;
		}
		if (Batches <= 0)
		{
			break;
		}
	}
	if (OutEvents && Done > 0)
	{
		FDAPublicWorkEvent& Event = OutEvents->AddDefaulted_GetRef();
		Event.Type = EDAPublicWorkEventType::Converted;
		Event.WorkId = State.WorkId;
		Event.ItemId = Conv.OutputItem;
		Event.Count = Done;
	}
}

void FDAPublicWorks::RollDay(FDAPublicWorkState& State, const FDAPublicWorkDefinitionData& Definition, int64 Day, const FDAPublicWorksStepContext& Context,
	TArray<FDAPublicWorkEvent>* OutEvents)
{
	const FDAPublicWorksRules& Rules = Context.Rules;
	const int32 SeasonIndex = static_cast<int32>(Context.Season);
	const double DayHours = static_cast<double>(Day) * 24.0;

	// Hidden weakening (sabotage) makes wear and floods bite harder.
	const FDAPublicWorkOverlay* Overlay = Overlays.Find(State.WorkId);
	const float HarmScale = Overlay ? FMath::Clamp(Overlay->HarmScale, 0.f, 100.f) : 1.f;
	LoseIntegrity(State, Definition.DecayPercentPerWorldDay * Rules.DecayScaleFor(SeasonIndex) * HarmScale, EDAPublicWorkDamageCause::Wear, DayHours, Rules,
		OutEvents);

	if (Definition.FloodChancePerWorldDay > 0.f && State.Integrity > 0.f)
	{
		float WeatherScale = 1.f;
		if (Context.WeatherOf)
		{
			const EDAWeatherState Weather = Context.WeatherOf(Definition.RegionId);
			WeatherScale = Weather == EDAWeatherState::Storm ? Rules.StormFloodScale : (Weather == EDAWeatherState::Rain ? Rules.RainFloodScale : 1.f);
		}
		const double Chance = FMath::Clamp(static_cast<double>(Definition.FloodChancePerWorldDay) * Rules.FloodScaleFor(SeasonIndex) * WeatherScale, 0.0, 1.0);
		FDASimRandom Random(FDASimRandom::Seed(DAPublicWorksPrivate::StableHash(State.WorkId), static_cast<uint64>(Day), 0x466C6F6F64ull /*"Flood"*/));
		if (Random.Chance(Chance))
		{
			LoseIntegrity(State, Definition.FloodDamagePercent * HarmScale, EDAPublicWorkDamageCause::Flood, DayHours, Rules, OutEvents);
		}
	}

	VillageFunding(State, Definition, Context, OutEvents);
	RunConversion(State, Definition, Context, OutEvents);
}

void FDAPublicWorks::Step(const FDAPublicWorksStepContext& Context, TArray<FDAPublicWorkEvent>* OutEvents)
{
	using namespace DAPublicWorksPrivate;
	const int64 Today = DayOf(Context.NowWorldHours);
	const int64 MaxDays = FMath::Clamp(Context.Rules.MaxCatchUpWorldDays, 1, 365);

	for (const FName Id : GetSortedWorkIds())
	{
		FDAPublicWorkState& State = States[Id];
		const FDAPublicWorkDefinitionData* Definition = Definitions.Find(Id);
		if (!Definition)
		{
			continue; // Saved but not placed in this world: left exactly as saved.
		}
		if (State.LastRolledDay < 0 || State.LastRolledDay > Today)
		{
			State.LastRolledDay = Today; // First sight (or the clock went back): mark the day, roll nothing.
			continue;
		}
		const int64 First = FMath::Max(State.LastRolledDay + 1, Today - MaxDays + 1);
		for (int64 Day = First; Day <= Today; ++Day)
		{
			RollDay(State, *Definition, Day, Context, OutEvents);
		}
		State.LastRolledDay = Today;
	}

	// Fouled water: once per world day per region, every villager feels it.
	if (LastRegionDay < 0 || Today < LastRegionDay)
	{
		LastRegionDay = Today;
		return;
	}
	const int64 Days = FMath::Min<int64>(Today - LastRegionDay, MaxDays);
	LastRegionDay = Today;
	if (Days <= 0)
	{
		return;
	}
	if (!Context.Npcs || !(Context.Rules.FouledWellSafetyPerWorldDay > 0.f))
	{
		return;
	}
	TSet<FName> Regions;
	for (const TPair<FName, FDAPublicWorkDefinitionData>& Pair : Definitions)
	{
		if (Pair.Value.Kind == EDAPublicWorkKind::Well && !Pair.Value.RegionId.IsNone())
		{
			Regions.Add(Pair.Value.RegionId);
		}
	}
	for (const FName Region : Regions)
	{
		if (!IsWaterFouled(Region, Context.Rules))
		{
			continue;
		}
		const float Drain = Context.Rules.FouledWellSafetyPerWorldDay * static_cast<float>(Days);
		for (const FRegionNpc& Villager : LivingNpcsIn(*Context.Npcs, Region))
		{
			if (FDANpcRecord* Npc = Context.Npcs->GetMutableLivingNpc(FDANpcId(Villager.Id)))
			{
				Npc->Needs.Add(EDANeed::Safety, -Drain);
			}
		}
	}
}

// ---- Effects ----

float FDAPublicWorks::GetPriceMultiplier(FName Region, FName ItemId, const FDAPublicWorksRules& Rules) const
{
	double Multiplier = 1.0;
	for (const TPair<FName, FDAPublicWorkDefinitionData>& Pair : Definitions)
	{
		if (Pair.Value.RegionId != Region)
		{
			continue;
		}
		const float Strength = GetEffectStrength(Pair.Key, Rules);
		if (Strength <= 0.f)
		{
			continue;
		}
		for (const FDAPublicWorkPriceEffect& Effect : Pair.Value.PriceEffects)
		{
			if (Effect.ItemId == ItemId)
			{
				const double AtFullStrength = FMath::Clamp(static_cast<double>(Effect.MultiplierWhenWorking), 0.25, 4.0);
				Multiplier *= FMath::Lerp(1.0, AtFullStrength, static_cast<double>(Strength));
			}
		}
	}
	return static_cast<float>(FMath::Clamp(Multiplier, 0.25, 4.0));
}

bool FDAPublicWorks::IsCrossingOpen(FName WorkId, const FDAPublicWorksRules& Rules) const
{
	const FDAPublicWorkDefinitionData* Definition = Definitions.Find(WorkId);
	if (!Definition || !DAPublicWorksPrivate::IsCrossingKind(Definition->Kind))
	{
		return true;
	}
	return GetEffectStrength(WorkId, Rules) > 0.f;
}

bool FDAPublicWorks::IsWaterFouled(FName Region, const FDAPublicWorksRules& Rules) const
{
	bool bHasWell = false;
	for (const TPair<FName, FDAPublicWorkDefinitionData>& Pair : Definitions)
	{
		if (Pair.Value.Kind == EDAPublicWorkKind::Well && Pair.Value.RegionId == Region)
		{
			bHasWell = true;
			if (GetEffectStrength(Pair.Key, Rules) > 0.f)
			{
				return false;
			}
		}
	}
	return bHasWell;
}

bool FDAPublicWorks::IsRootrotHeldBack(FName Region, const FDAPublicWorksRules& Rules) const
{
	for (const TPair<FName, FDAPublicWorkDefinitionData>& Pair : Definitions)
	{
		if (Pair.Value.Kind == EDAPublicWorkKind::SaltTrench && Pair.Value.RegionId == Region && GetEffectStrength(Pair.Key, Rules) > 0.f)
		{
			return true;
		}
	}
	return false;
}

// ---- Sabotage ----

void FDAPublicWorks::SetOverlay(FName WorkId, const FDAPublicWorkOverlay& Overlay)
{
	if (Overlay.IsNeutral())
	{
		Overlays.Remove(WorkId);
	}
	else
	{
		Overlays.Add(WorkId, Overlay);
	}
}

FDAPublicWorkOverlay FDAPublicWorks::GetOverlay(FName WorkId) const
{
	const FDAPublicWorkOverlay* Found = Overlays.Find(WorkId);
	return Found ? *Found : FDAPublicWorkOverlay();
}

int64 FDAPublicWorks::GetPledged(FName WorkId, FName ItemId) const
{
	const FDAPublicWorkState* State = States.Find(WorkId);
	if (!State || !State->bRoundOpen)
	{
		return 0;
	}
	if (ItemId.IsNone())
	{
		return State->CoinsPledged;
	}
	const FDAPublicWorkLine* Line = DAPublicWorksPrivate::FindLine(State->Lines, ItemId);
	return Line ? Line->Pledged : 0;
}

EDAPublicWorksResult FDAPublicWorks::TakeFromRound(FName WorkId, FName ItemId, int64 MaxCount, double NowWorldHours, const FDAPublicWorksRules& Rules,
	int64& OutTaken, TArray<FDAPublicWorkEvent>* OutEvents)
{
	OutTaken = 0;
	FDAPublicWorkState* State = States.Find(WorkId);
	if (!State || !Definitions.Contains(WorkId))
	{
		return EDAPublicWorksResult::UnknownWork;
	}
	if (MaxCount <= 0)
	{
		return EDAPublicWorksResult::InvalidCount;
	}
	if (!State->bRoundOpen)
	{
		return EDAPublicWorksResult::NothingNeeded;
	}
	const EDAPublicWorkCondition Before = ConditionOf(*State, Rules);
	if (ItemId.IsNone())
	{
		const int64 Taken = FMath::Min(MaxCount, State->CoinsPledged);
		if (Taken <= 0)
		{
			return EDAPublicWorksResult::NotNeeded;
		}
		State->CoinsPledged -= Taken;
		State->LifetimeCoinTaken += Taken;
		Totals.CoinTaken += Taken;
		OutTaken = Taken;
	}
	else
	{
		FDAPublicWorkLine* Line = DAPublicWorksPrivate::FindLine(State->Lines, ItemId);
		const int64 Taken = Line ? FMath::Min<int64>(MaxCount, Line->Pledged) : 0;
		if (Taken <= 0)
		{
			return EDAPublicWorksResult::NotNeeded;
		}
		Line->Pledged -= static_cast<int32>(Taken);
		State->LifetimeUnitsTaken += Taken;
		Totals.UnitsTaken += Taken;
		OutTaken = Taken;
	}
	if (OutEvents)
	{
		FDAPublicWorkEvent& Event = OutEvents->AddDefaulted_GetRef();
		Event.Type = EDAPublicWorkEventType::Plundered;
		Event.WorkId = WorkId;
		Event.ItemId = ItemId;
		Event.Count = OutTaken;
		Event.Cause = EDAPublicWorkDamageCause::Sabotage;
	}
	// A broken work stripped of every gift is no longer "being repaired".
	EmitConditionChange(WorkId, Before, ConditionOf(*State, Rules), OutEvents);
	(void)NowWorldHours;
	return EDAPublicWorksResult::Ok;
}

void FDAPublicWorks::UndoTake(FName WorkId, FName ItemId, int64 Count)
{
	FDAPublicWorkState* State = States.Find(WorkId);
	if (!State || !State->bRoundOpen || Count <= 0)
	{
		return;
	}
	if (ItemId.IsNone())
	{
		const int64 Back = FMath::Min3(Count, State->LifetimeCoinTaken, State->CoinsNeeded - State->CoinsPledged);
		State->CoinsPledged += Back;
		State->LifetimeCoinTaken -= Back;
		Totals.CoinTaken -= Back;
		return;
	}
	if (FDAPublicWorkLine* Line = DAPublicWorksPrivate::FindLine(State->Lines, ItemId))
	{
		const int64 Back = FMath::Min3<int64>(Count, State->LifetimeUnitsTaken, static_cast<int64>(Line->Remaining()));
		Line->Pledged += static_cast<int32>(Back);
		State->LifetimeUnitsTaken -= Back;
		Totals.UnitsTaken -= Back;
	}
}

// ---- Conservation ----

bool FDAPublicWorks::CheckConservation(FString& OutError) const
{
	int64 CoinHeld = 0;
	int64 UnitsHeld = 0;
	for (const TPair<FName, FDAPublicWorkState>& Pair : States)
	{
		const FDAPublicWorkState& State = Pair.Value;
		if (State.CoinsPledged < 0 || State.CoinsPledged > State.CoinsNeeded)
		{
			OutError = FString::Printf(TEXT("%s: coin pledged %lld outside 0..%lld"), *Pair.Key.ToString(), State.CoinsPledged, State.CoinsNeeded);
			return false;
		}
		for (const FDAPublicWorkLine& Line : State.Lines)
		{
			if (Line.Pledged < 0 || Line.Pledged > Line.Needed)
			{
				OutError = FString::Printf(TEXT("%s: %s pledged %d outside 0..%d"), *Pair.Key.ToString(), *Line.ItemId.ToString(), Line.Pledged, Line.Needed);
				return false;
			}
		}
		CoinHeld += State.CoinsPledged;
		UnitsHeld += State.PledgedUnits();
	}
	if (Totals.CoinIn != CoinHeld + Totals.CoinSunk + Totals.CoinTaken)
	{
		OutError = FString::Printf(TEXT("coin in %lld != pledged %lld + used up %lld + carried off %lld"), Totals.CoinIn, CoinHeld, Totals.CoinSunk,
			Totals.CoinTaken);
		return false;
	}
	if (Totals.UnitsIn != UnitsHeld + Totals.UnitsSunk + Totals.UnitsTaken)
	{
		OutError = FString::Printf(TEXT("units in %lld != pledged %lld + used up %lld + carried off %lld"), Totals.UnitsIn, UnitsHeld, Totals.UnitsSunk,
			Totals.UnitsTaken);
		return false;
	}
	return true;
}
