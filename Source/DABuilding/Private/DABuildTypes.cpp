// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DABuildTypes.h"

int64 FDAUpkeepRules::GetWeekSeconds() const
{
	return FMath::Max<int64>(1, FMath::RoundToInt64(DaysPerWeek * 86400.0));
}

int32 FDAUpkeepRules::GetWeeksMissed(int64 PaidUntil, int64 Now) const
{
	return PaidUntil <= 0 || Now < PaidUntil ? 0 : static_cast<int32>(FMath::Min<int64>((Now - PaidUntil) / GetWeekSeconds(), MAX_int32 - 1));
}

int32 FDAUpkeepRules::GetWeeksOwed(int64 PaidUntil, int64 Now) const
{
	return PaidUntil <= 0 || Now < PaidUntil ? 0 : GetWeeksMissed(PaidUntil, Now) + 1;
}

int32 FDAUpkeepRules::GetWeeksToPay(int64 PaidUntil, int64 Now) const
{
	if (PaidUntil <= 0)
	{
		return 0;
	}
	if (const int32 Owed = GetWeeksOwed(PaidUntil, Now); Owed > 0)
	{
		return Owed;
	}
	return PaidUntil + GetWeekSeconds() <= Now + MaxWeeksAhead * GetWeekSeconds() ? 1 : 0;
}

const FDAPlotKind* FDAPlayerBuildRules::FindPlot(FName Purpose) const
{
	return Plots.FindByPredicate([Purpose](const FDAPlotKind& Kind) { return Kind.Purpose == Purpose; });
}

bool FDAPlayerBuildRules::Offers(EDAPartKind Kind, EDAPartMaterial Material) const
{
	return Palette.ContainsByPredicate([Kind, Material](const FDAPaletteEntry& Entry) { return Entry.Kind == Kind && Entry.Material == Material; });
}

void FDAPlayerBuildRules::GetRefund(const FDAStructurePart& Part, const FDAPartRules& Parts, TArray<FDAItemAmount>& OutItems) const
{
	OutItems.Reset();
	if (!bUseMaterials)
	{
		return;
	}
	FDAStructureParts::MakeBill({ Part }, Parts, OutItems);
	for (FDAItemAmount& Item : OutItems)
	{
		Item.Count = FMath::FloorToInt32(Item.Count * FMath::Clamp(RefundShare, 0.0, 1.0));
	}
	OutItems.RemoveAll([](const FDAItemAmount& Item) { return Item.Count <= 0; });
}

EDABuildResult FDAPlayerBuildRules::FromProblem(EDAPartProblem Problem)
{
	switch (Problem)
	{
	case EDAPartProblem::None: return EDABuildResult::Ok;
	case EDAPartProblem::OutsidePlot: return EDABuildResult::OutsidePlot;
	case EDAPartProblem::Taken: return EDABuildResult::Taken;
	case EDAPartProblem::NoSupport: return EDABuildResult::NoSupport;
	case EDAPartProblem::HoldsOthers: return EDABuildResult::HoldsOthers;
	case EDAPartProblem::NotFound: return EDABuildResult::NoSuchPiece;
	default: return EDABuildResult::BadPiece;
	}
}
