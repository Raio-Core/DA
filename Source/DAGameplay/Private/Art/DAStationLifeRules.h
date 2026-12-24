// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Art/DAStationLifeSettings.h"

/** The sums behind living stations, kept free of the world so tests can run them. */
struct FDAStationLifeRules
{
	/**
	 * Brightness multiplier at TimeSeconds: smooth noise, so a fire shimmers instead of strobing, and a different
	 * pattern per Seed so two forges never pulse together. Amount 0 = always 1; otherwise within
	 * [1 - Amount, 1 + Amount / 2]. Speed is roughly how many times a second it turns.
	 */
	static float Flicker(double TimeSeconds, uint32 Seed, float Amount, float Speed);

	/** The anchor point of LocalBox (the station's bounds in its own space) plus Offset, in the same space. */
	static FVector AnchorPoint(const FBox& LocalBox, EDAStationAnchor Anchor, const FVector& Offset);

	/** Seconds until an accent plays again, between EverySeconds.X and .Y (either order). Negative = never (a loop). */
	static float NextAccentDelay(const FVector2D& EverySeconds, FRandomStream& Stream);

	/** True for a sound that loops rather than plays now and then. */
	static bool IsLoop(const FVector2D& EverySeconds);

	/** A stable seed from an actor's name, so a forge flickers the same way every time the level loads. */
	static uint32 SeedFor(const FString& Name);
};
