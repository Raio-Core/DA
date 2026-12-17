// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAPowerRating.h"
#include "Items/DAEquipment.h"
#include "Items/DAItemTypes.h"
#include "Items/DAItemDefinition.h"

float FDAPowerRating::GearScore(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment)
{
	if (!Equipment.MatchesLayout(Layout))
	{
		return 0.f;
	}
	TArray<bool> Active;
	Equipment.GetStatActiveSlots(Catalog, Layout, Active);

	float Score = 0.f;
	for (int32 SlotIndex = 0; SlotIndex < Active.Num(); ++SlotIndex)
	{
		if (!Active[SlotIndex])
		{
			continue;
		}
		if (const UDAItemDefinition* Def = Catalog.FindItemDefinition(Equipment.GetItem(SlotIndex)))
		{
			Score += FMath::Max(0.f, Def->EquippedEffectLevel);
		}
	}
	return Score;
}
