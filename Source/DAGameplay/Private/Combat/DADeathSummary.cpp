// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DADeathSummary.h"
#include "Combat/DARespawnShrine.h"
#include "Engine/World.h"

FString FDADeathSummary::FormatDeathText() const
{
	const FString KillerPart = KillerName.IsEmpty()
		? TEXT("the wilds")
		: KillerName;
	const FString RemainsPart = bHasRemains
		? FString::Printf(TEXT("Remains at (%.0f, %.0f, %.0f)"), RemainsLocation.X, RemainsLocation.Y, RemainsLocation.Z)
		: TEXT("No remains dropped");
	return FString::Printf(TEXT("Slain by %s | Items dropped: %d | %s"),
		*KillerPart, ItemsDroppedCount, *RemainsPart);
}

bool FDARespawnResolver::ResolveTransform(
	const UWorld* World,
	const FVector& DeathLocation,
	EDARespawnTarget Target,
	const FTransform* GuildHallTransform,
	const FTransform* KeepTransform,
	FTransform& OutTransform)
{
	if (Target == EDARespawnTarget::GuildHall && GuildHallTransform)
	{
		OutTransform = *GuildHallTransform;
		return true;
	}
	if (Target == EDARespawnTarget::ClaimedKeep && KeepTransform)
	{
		OutTransform = *KeepTransform;
		return true;
	}
	if (World)
	{
		if (const ADARespawnShrine* Shrine = ADARespawnShrine::FindNearestShrine(World, DeathLocation))
		{
			OutTransform = Shrine->GetRespawnTransform();
			return true;
		}
	}
	OutTransform = FTransform(FRotator::ZeroRotator, DeathLocation);
	return false;
}
