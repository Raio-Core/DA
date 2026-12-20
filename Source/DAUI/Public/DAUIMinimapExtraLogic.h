// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Pure helpers for the minimap's live ground view and marker rules, kept apart from DAUIMinimapLogic.h so they need
 * no settings types (and can be tested on their own).
 */
namespace DAUIMinimapLogic
{
	/**
	 * Texture size for the live ground view of a minimap Aspect wide per unit of height: the long side is Resolution
	 * (kept within 64..2048), the short side follows the aspect and never drops below 16. A bad aspect gives a square.
	 */
	DAUI_API void GroundTargetSize(int32 Resolution, double Aspect, int32& OutWidth, int32& OutHeight);

	/** Ground the live view must cover from left to right, in cm, for a minimap SizeX pixels wide at PixelsPerCm. */
	DAUI_API double GroundViewWidthCm(double SizeX, double PixelsPerCm);

	/** An animal that will not hunt people: skittish or defensive. Wolves (Aggressive), monsters and people are not. */
	DAUI_API bool IsCalmAnimal(bool bIsAnimal, const FString& TemperamentName);
}
