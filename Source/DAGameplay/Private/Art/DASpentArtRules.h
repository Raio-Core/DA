// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Art/DAPlaceholderArtSettings.h"
#include "Art/DASpentArtSettings.h"

/** The sums behind spent-state art, kept free of the world so tests can run them. */
struct FDASpentArtRules
{
	/**
	 * True when a state reads as spent. Text is the property's exported text, bNumeric and Number its value when it is a
	 * number. AtMostZero: a number at or below zero (text that is a number counts too). TextMatches: the value's name
	 * (the part after any "::") is one of SpentValue's words split by |, case ignored. An empty SpentValue never matches.
	 */
	static bool IsSpent(EDASpentTest Test, const FString& Text, bool bNumeric, double Number, const FString& SpentValue);

	/** The row's look fields as a placeholder-art row, so FDAPlaceholderArtRules places the spent mesh the same way. */
	static FDAPlaceholderArt AsPlacement(const FDASpentArt& Row);
};
