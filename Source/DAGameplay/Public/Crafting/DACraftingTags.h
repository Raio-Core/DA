// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/**
 * Crafting station kinds. A recipe that carries one of these in its RecipeTags can only be crafted next to a station
 * of that kind (or a child of it: a "Station.Forge.Master" serves "Station.Forge" recipes). A recipe with none is
 * crafted by hand anywhere. Kept apart from DAGameplayTags so crafting can change without touching the shared list.
 */
namespace DACraftingTags
{
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Station);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Station_Workbench);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Station_Forge);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Station_Tannery);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Station_Hearth);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Station_Alchemy);
	/** The prison workshop: serves every workbench recipe, and its own prison-only ones for prisoners serving time. */
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Station_Workbench_Prison);
}
