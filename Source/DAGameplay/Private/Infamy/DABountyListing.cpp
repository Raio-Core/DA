// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DABountyListing.h"
#include "Infamy/DABountyBoard.h"

namespace DABountyListing
{
	TArray<FDABountyTargetSummary> Summarize(const FDABountyBoard& Board, const FDAPlayerKey& Viewer, TFunctionRef<bool(const FDAPlayerKey&)> IsOnline)
	{
		TArray<FDABountyTargetSummary> Rows;
		// Index by target so a big board costs one pass, not one scan per bounty (this runs on a client request).
		TMap<FDAPlayerKey, int32> RowOf;
		for (const FDABounty& Bounty : Board.Bounties)
		{
			if (!Bounty.Target.IsValid() || !IsOnline(Bounty.Target))
			{
				continue;
			}
			int32& RowIndex = RowOf.FindOrAdd(Bounty.Target, INDEX_NONE);
			if (RowIndex == INDEX_NONE)
			{
				RowIndex = Rows.AddDefaulted();
				Rows[RowIndex].Target = Bounty.Target;
				Rows[RowIndex].bIsViewer = Viewer.IsValid() && Bounty.Target == Viewer;
			}
			FDABountyTargetSummary* Row = &Rows[RowIndex];
			Row->BountyCount += 1;
			// Sums are capped by the purse limits, but stay safe against overflow anyway.
			const int64 Reward = Bounty.GetTotalReward();
			Row->TotalReward = (Reward > 0 && Row->TotalReward > MAX_int64 - Reward) ? MAX_int64 : Row->TotalReward + FMath::Max<int64>(0, Reward);
			if (Viewer.IsValid() && Bounty.Source == EDABountySource::Player && Bounty.Funder == Viewer)
			{
				Row->bFundedByViewer = true;
			}
		}
		Rows.Sort([](const FDABountyTargetSummary& A, const FDABountyTargetSummary& B)
		{
			if (A.TotalReward != B.TotalReward)
			{
				return A.TotalReward > B.TotalReward;
			}
			return A.Target.ToString() < B.Target.ToString();
		});
		if (Rows.Num() > MaxRows)
		{
			Rows.SetNum(MaxRows);
		}
		return Rows;
	}
}
