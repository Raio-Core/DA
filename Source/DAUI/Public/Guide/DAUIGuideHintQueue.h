// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/** One hint waiting for its turn on the HUD. */
struct DAUI_API FDAUIGuideHint
{
	/** The table row it came from. */
	FName Id;
	FText Text;
	/** 0 = until dismissed. */
	float Seconds = 0.f;
	int32 Priority = 0;
};

/** Shows first-time hints one at a time, highest priority first, then in the order they came. Pure, for tests. */
class DAUI_API FDAUIGuideHintQueue
{
public:
	/** Queues Hint. One that outranks the hint showing takes its place; the other gets its full time again afterwards. */
	void Add(FDAUIGuideHint Hint);

	/** Lets DeltaSeconds pass and returns the hint to show, or null. The pointer is good until the queue next changes. */
	const FDAUIGuideHint* Tick(float DeltaSeconds);

	/** Puts away the hint showing. */
	void Dismiss();

	void Clear();
	int32 Num() const { return Hints.Num(); }

private:
	/** The first one is showing. */
	TArray<FDAUIGuideHint> Hints;
	float SecondsShown = 0.f;
};
