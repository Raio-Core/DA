// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemyContribution.h"

void FDAEnemyContribution::AddDamage(int32 PlayerId, float Amount)
{
	if (Amount <= 0.f)
	{
		return;
	}
	Damage.FindOrAdd(PlayerId) += Amount;
	Total += Amount;
}

float FDAEnemyContribution::GetDamage(int32 PlayerId) const
{
	const float* Found = Damage.Find(PlayerId);
	return Found ? *Found : 0.f;
}

TArray<int32> FDAEnemyContribution::GetParticipants(float MinShare) const
{
	TArray<int32> Result;
	if (Total <= 0.f)
	{
		return Result;
	}
	for (const TPair<int32, float>& Pair : Damage)
	{
		if (Pair.Value / Total >= MinShare)
		{
			Result.Add(Pair.Key);
		}
	}
	Result.Sort();
	return Result;
}

void FDAEnemyContribution::Reset()
{
	Damage.Reset();
	Total = 0.f;
}

int64 FDAEnemyContribution::SplitCoins(int64 Total, int32 Count, int32 Index)
{
	if (Total <= 0 || Count <= 0 || Index < 0 || Index >= Count)
	{
		return 0;
	}
	const int64 Share = Total / Count;
	const int64 Remainder = Total % Count;
	return Share + (Index < Remainder ? 1 : 0);
}
