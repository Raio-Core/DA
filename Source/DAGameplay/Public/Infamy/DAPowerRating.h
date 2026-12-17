// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class FDAItemCatalog;
struct FDAEquipment;
struct FDAEquipmentLayout;

/**
 * How strong a player is, for the power gap on death events. A first, gear-only rating; skill totals should join it
 * once classless progression exists. Swap it with UDAZoneRiskSubsystem::SetPowerRatingProvider.
 */
struct DAGAMEPLAY_API FDAPowerRating
{
	/**
	 * Sum of EquippedEffectLevel over the gear that grants stats (so Tether gear counts only while it stands in for an
	 * empty regular slot, the same rule the gear stats use). 0 with no gear.
	 */
	static float GearScore(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment);
};
