// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DAUICraftingLogic.h"

bool DAUICraftingLogic::Passes(const FDAUICraftEntry& Entry, EDAUICraftFilter Filter, int32 LookAheadLevels)
{
	switch (Filter)
	{
	case EDAUICraftFilter::ReadyNow:
		return Entry.CanMakeNow();
	case EDAUICraftFilter::WithinSkill:
		return Entry.IsSkilled() || LookAheadLevels < 0 || Entry.RequiredLevel - Entry.PlayerLevel <= LookAheadLevels;
	case EDAUICraftFilter::All:
	default:
		return true;
	}
}

void DAUICraftingLogic::Sort(TArray<FDAUICraftEntry>& Entries, EDAUICraftSort Order)
{
	Entries.Sort([Order](const FDAUICraftEntry& A, const FDAUICraftEntry& B)
	{
		if (A.bByHand != B.bByHand)
		{
			return B.bByHand;
		}
		if (Order == EDAUICraftSort::ReadyFirst && A.CanMakeNow() != B.CanMakeNow())
		{
			return A.CanMakeNow();
		}
		if (Order != EDAUICraftSort::Name && A.RequiredLevel != B.RequiredLevel)
		{
			return A.RequiredLevel < B.RequiredLevel;
		}
		const int32 ByName = A.Name.Compare(B.Name, ESearchCase::IgnoreCase);
		return ByName != 0 ? ByName < 0 : A.Row.RecipeId.LexicalLess(B.Row.RecipeId);
	});
}

FName DAUICraftingLogic::PickSelection(const TArray<FDAUICraftEntry>& Entries, FName Previous)
{
	const bool bStillListed = Entries.ContainsByPredicate([Previous](const FDAUICraftEntry& Entry) { return Entry.Row.RecipeId == Previous; });
	return bStillListed ? Previous : (Entries.IsEmpty() ? FName() : Entries[0].Row.RecipeId);
}
