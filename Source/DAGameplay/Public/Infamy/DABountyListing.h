// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAInfamyTypes.h"
#include "DABountyListing.generated.h"

class APlayerState;
struct FDABountyBoard;

/**
 * One row of the bounty board as a client sees it: an online player with bounties on them, summed. Funders are never
 * named, and a player is never shown how much is on their own head (only that something is).
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDABountyListing
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Bounty")
	TObjectPtr<APlayerState> Target = nullptr;

	/** Total reward on the target; 0 when the row is the viewer themselves. */
	UPROPERTY(BlueprintReadOnly, Category = "Bounty")
	int64 TotalReward = 0;

	/** How many separate bounties make up the total. */
	UPROPERTY(BlueprintReadOnly, Category = "Bounty")
	int32 BountyCount = 0;

	/** The row is the viewer. */
	UPROPERTY(BlueprintReadOnly, Category = "Bounty")
	bool bIsViewer = false;

	/** The viewer funded at least one of these bounties. */
	UPROPERTY(BlueprintReadOnly, Category = "Bounty")
	bool bFundedByViewer = false;
};

/** Plain-data summary of the board per target, before the server attaches player states. */
struct DAGAMEPLAY_API FDABountyTargetSummary
{
	FDAPlayerKey Target;
	int64 TotalReward = 0;
	int32 BountyCount = 0;
	bool bIsViewer = false;
	bool bFundedByViewer = false;
};

namespace DABountyListing
{
	/** Most rows ever sent, so one reply stays small. */
	constexpr int32 MaxRows = 50;

	/**
	 * Sums Board per target, keeping only targets IsOnline accepts, hides the viewer's own total, and orders rows by
	 * reward (highest first, ties by key so the order is stable), cut to MaxRows. The viewer's own row sorts last.
	 */
	DAGAMEPLAY_API TArray<FDABountyTargetSummary> Summarize(const FDABountyBoard& Board, const FDAPlayerKey& Viewer, TFunctionRef<bool(const FDAPlayerKey&)> IsOnline);
}
