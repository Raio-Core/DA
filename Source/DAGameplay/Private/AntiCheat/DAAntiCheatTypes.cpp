// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "AntiCheat/DAAntiCheatTypes.h"

void FDACheatReportRing::Reset(int32 InCapacity)
{
	Capacity = FMath::Max(1, InCapacity);
	Reports.Empty(Capacity);
	NextIndex = 0;
	TotalPushed = 0;
}

void FDACheatReportRing::Push(const FDACheatReport& Report)
{
	if (Capacity <= 0)
	{
		return;
	}
	if (Reports.Num() < Capacity)
	{
		Reports.Add(Report);
	}
	else
	{
		Reports[NextIndex] = Report;
		NextIndex = (NextIndex + 1) % Capacity;
	}
	++TotalPushed;
}

TArray<FDACheatReport> FDACheatReportRing::GetNewest(int32 MaxCount) const
{
	const int32 Count = FMath::Clamp(MaxCount, 0, Reports.Num());
	TArray<FDACheatReport> Out;
	Out.Reserve(Count);
	for (int32 Age = 0; Age < Count; ++Age)
	{
		// NextIndex is the oldest report, so the one before it (wrapping round) is the newest.
		Out.Add(Reports[(NextIndex + Reports.Num() - 1 - Age) % Reports.Num()]);
	}
	return Out;
}
