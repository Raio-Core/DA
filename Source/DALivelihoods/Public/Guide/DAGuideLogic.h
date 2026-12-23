// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAGuideLogic.generated.h"

/**
 * The first things a new player is pointed at, in the order they are suggested. They can be done in any order.
 * The number is the bit in the saved progress: add new steps before Count and never reorder.
 */
UENUM(BlueprintType)
enum class EDAGuideStep : uint8
{
	/** Create a character, which is where a homeland is picked. */
	Homeland,
	/** Leave the place they woke up in and reach a town. */
	SetOut,
	/** Talk to an NPC shopkeeper or open a merchant's stall. */
	Shopkeeper,
	/** Work any gathering node once. */
	Gather,
	/** Finish any craft. */
	Craft,
	/** Take a job from a board or from the person asking. */
	Job,
	Count UMETA(Hidden),
};

/** First-hour guide rules over one byte of progress (bit N = step N done). Pure, for tests. */
struct DALIVELIHOODS_API FDAGuideLogic
{
	static constexpr uint8 Bit(EDAGuideStep Step) { return static_cast<uint8>(1u << static_cast<uint8>(Step)); }

	static bool IsDone(uint8 Progress, EDAGuideStep Step) { return (Progress & Bit(Step)) != 0; }

	/** Progress with Step done. Reaching a shop, a node, a bench or a job also means they have set out. */
	static uint8 WithDone(uint8 Progress, EDAGuideStep Step);

	/** Drops bits that are not steps, from a damaged or newer save. */
	static uint8 Sanitize(uint8 Progress);

	/** False for Homeland while there is no screen to pick one on (UDAGuideSettings::bAskForHomeland). */
	static bool IsAsked(EDAGuideStep Step, bool bAskForHomeland);

	/** The first asked step not done yet, or Count when the guide is finished. */
	static EDAGuideStep CurrentStep(uint8 Progress, bool bAskForHomeland);

	static bool IsFinished(uint8 Progress, bool bAskForHomeland) { return CurrentStep(Progress, bAskForHomeland) == EDAGuideStep::Count; }

	/** How many asked steps are done, out of how many. */
	static void CountSteps(uint8 Progress, bool bAskForHomeland, int32& OutDone, int32& OutTotal);

	/**
	 * True once a player has set out: MinDistance (cm, on the ground) from where they woke and, if they woke outside a
	 * town and there is one to find, inside a town.
	 */
	static bool HasSetOut(const FVector& Start, const FVector& Now, float MinDistance, bool bWokeInTown, bool bAnyTown, bool bInTownNow);
};
