// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DABountyListing.h"
#include "Infamy/DABountyBoard.h"

namespace DABountyListing
{
	TArray<FDABountyTargetSummary> Summarize(const FDABountyBoard& Board, const FDAPlayerKey& Viewer, TFunctionRef<bool(const FDAPlayerKey&)> IsOnline)
	{
		TArray<FDABountyTargetSummary> Rows;
		for (const FDABounty& Bounty : Board.Bounties)
		{
			if (!Bounty.Target.IsValid() || !IsOnline(Bounty.Target))
			{
				continue;
			}
			FDABountyTargetSummary* Row = Rows.FindByPredicate([&](const FDABountyTargetSummary& R) { return R.Target == Bounty.Target; });
			if (!Row)
			{
				Row = &Rows.AddDefaulted_GetRef();
				Row->Target = Bounty.Target;
				Row->bIsViewer = Viewer.IsValid() && Bounty.Target == Viewer;
			}
			Row->BountyCount += 1;
			// Sums are capped by the purse limits, but stay safe against overflow anyway.
			const int64 Reward = Bounty.GetTotalReward();
			Row->TotalReward = (Reward > 0 && Row->TotalReward > MAX_int64 - Reward) ? MAX_int64 : Row->TotalReward + FMath::Max<int64>(0, Reward);
			if (Viewer.IsValid() && Bounty.Source == EDABountySource::Player && Bounty.Funder == Viewer)
			{
				Row->bFundedByViewer = true;
			}
		}
		for (FDABountyTargetSummary& Row : Rows)
		{
			if (Row.bIsViewer)
			{
				Row.TotalReward = 0;
			}
		}
		Rows.Sort([](const FDABountyTargetSummary& A, const FDABountyTargetSummary& B)
		{
			if (A.bIsViewer != B.bIsViewer)
			{
				return !A.bIsViewer;
			}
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
