// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Pure helpers for the extra read-only admin views (zone, market, guilds, items) and take/npckill.
 * Kept free of world state so they can be unit-tested.
 */
namespace DAAdminExtraViews
{
	/** Most reply lines a view sends; the rest are replaced by one "(more lines cut)" line. */
	inline constexpr int32 MaxReplyLines = 120;

	/** IDs whose text contains Filter (any case), in the order given. An empty filter keeps every ID. */
	DAADMIN_API TArray<FString> FilterIds(const TArray<FName>& Ids, const FString& Filter);

	/** Joins Names into rows of PerRow, comma separated, using at most MaxNames names. */
	DAADMIN_API TArray<FString> PackRows(const TArray<FString>& Names, int32 PerRow, int32 MaxNames);

	/** Joins Lines with newlines, cutting after MaxLines with a "(more lines cut)" line. */
	DAADMIN_API FString JoinCapped(const TArray<FString>& Lines, int32 MaxLines = MaxReplyLines);

	/** A count typed by an admin: whole number from 1 to Max. False on junk, zero, negatives or more than Max. */
	DAADMIN_API bool ParseCount(const FString& Text, int64 Max, int64& OutCount);
}
