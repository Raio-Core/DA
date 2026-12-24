// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Loop/DAUILoopLogic.h"
#include "DAUICraftingLogic.generated.h"

/** Which recipes the crafting screen lists. */
UENUM(BlueprintType)
enum class EDAUICraftFilter : uint8
{
	/** Everything the player is skilled enough for, plus the next few levels' worth to work towards. */
	WithinSkill,
	/** Only what can be made this moment: skill, materials and bag room. */
	ReadyNow,
	/** Every recipe the station has. */
	All,
};

/** The order recipes are listed in. By-hand recipes always come after the station's own. */
UENUM(BlueprintType)
enum class EDAUICraftSort : uint8
{
	/** What can be made now first, then by skill level. */
	ReadyFirst,
	SkillLevel,
	Name,
};

/** One recipe on the crafting screen: the bag's side of it and the player's skill. */
struct DAUI_API FDAUICraftEntry
{
	FDAUIRecipeRow Row;
	FString Name;
	/** Level needed, 0 for none, and the player's level in that skill. */
	int32 RequiredLevel = 0;
	int32 PlayerLevel = 1;
	bool bByHand = false;

	bool IsSkilled() const { return RequiredLevel <= 1 || PlayerLevel >= RequiredLevel; }
	bool CanMakeNow() const { return IsSkilled() && Row.bCanCraft; }
};

/** The crafting screen's choices as pure functions, so they are testable without widgets. */
namespace DAUICraftingLogic
{
	/** LookAheadLevels: how far above the player's skill WithinSkill still lists. Below 0 = any distance. */
	DAUI_API bool Passes(const FDAUICraftEntry& Entry, EDAUICraftFilter Filter, int32 LookAheadLevels);

	DAUI_API void Sort(TArray<FDAUICraftEntry>& Entries, EDAUICraftSort Order);

	/** The entry to show: Previous if it is still listed, otherwise the first. None when the list is empty. */
	DAUI_API FName PickSelection(const TArray<FDAUICraftEntry>& Entries, FName Previous);
}
