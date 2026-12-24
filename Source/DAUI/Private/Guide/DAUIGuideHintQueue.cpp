// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guide/DAUIGuideHintQueue.h"

void FDAUIGuideHintQueue::Add(FDAUIGuideHint Hint)
{
	if (Hint.Text.IsEmpty() || Hints.ContainsByPredicate([&Hint](const FDAUIGuideHint& Other) { return Other.Id == Hint.Id; }))
	{
		return;
	}
	int32 Index = 0;
	while (Index < Hints.Num() && Hints[Index].Priority >= Hint.Priority)
	{
		++Index;
	}
	if (Index == 0)
	{
		SecondsShown = 0.f;
	}
	Hints.Insert(MoveTemp(Hint), Index);
}

const FDAUIGuideHint* FDAUIGuideHintQueue::Tick(float DeltaSeconds)
{
	if (Hints.IsEmpty())
	{
		return nullptr;
	}
	SecondsShown += DeltaSeconds;
	if (Hints[0].Seconds > 0.f && SecondsShown > Hints[0].Seconds)
	{
		Dismiss();
	}
	return Hints.IsEmpty() ? nullptr : &Hints[0];
}

void FDAUIGuideHintQueue::Dismiss()
{
	if (!Hints.IsEmpty())
	{
		Hints.RemoveAt(0);
	}
	SecondsShown = 0.f;
}

void FDAUIGuideHintQueue::Clear()
{
	Hints.Reset();
	SecondsShown = 0.f;
}
