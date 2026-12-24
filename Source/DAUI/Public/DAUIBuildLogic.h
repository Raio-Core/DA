// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DABuildTypes.h"

/** Words and list steps for build mode, as pure functions so they can be unit tested without a world. */
namespace DAUIBuildLogic
{
	/** What to tell the player. Empty for Ok. */
	DAUI_API FText Result(EDABuildResult Result);

	DAUI_API FText KindName(EDAPartKind Kind);
	DAUI_API FText MaterialName(EDAPartMaterial Material);

	/** Next or previous kind of piece in the palette, in the same material if it comes in that. Returns a palette index, or INDEX_NONE if it is empty. */
	DAUI_API int32 StepKind(const TArray<FDAPaletteEntry>& Palette, int32 Index, int32 Step);

	/** The same kind in its next material. */
	DAUI_API int32 StepMaterial(const TArray<FDAPaletteEntry>& Palette, int32 Index);

	/** "Paid for 5 more days", or how much is owed. Empty if there is no upkeep. */
	DAUI_API FText Upkeep(const FDAPlotView& Plot, int64 WeeklyUpkeep, int64 UtcNow);

	/** The walls' health and any deadline of a guild's Keep. FullHealth 0 = nothing stands yet. */
	DAUI_API FText Keep(const FDAPlotView& Plot, int32 Health, int32 FullHealth, int64 UtcNow);
}
