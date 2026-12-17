// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for the gear-score power rating the infamy rules read through the death event's power gap.
// Run: Window > Test Automation, filter "DA.Gameplay.Infamy.Power".
// Everything is qualified with DAPowerRatingTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DAPowerRating.h"
#include "Items/DAEquipment.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemTypes.h"
#include "Items/DARecipeDefinition.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAPowerRatingTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Serves transient item definitions, standing in for UDAItemCatalogSubsystem. */
	class FPowerTestCatalog : public FDAItemCatalog
	{
	public:
		FPowerTestCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DAPowerRatingTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		void AddGear(FName ItemId, const FGameplayTag& EquipSlot, float Level, bool bTetherEligible = false)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = 1;
			Def->EquipSlot = EquipSlot;
			Def->bTetherEligible = bTetherEligible;
			Def->EquippedEffectLevel = Level;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			return nullptr;
		}

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};

	int32 FindSlot(const FDAEquipmentLayout& Layout, const TCHAR* Name)
	{
		return Layout.Slots.IndexOfByPredicate([Name](const FDAEquipmentSlotDefinition& Slot) { return Slot.SlotName == FName(Name); });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerRatingGearScoreTest, "DA.Gameplay.Infamy.Power.GearScoreCountsStatActiveGear", DAPowerRatingTests::TestFlags)
bool FDAPowerRatingGearScoreTest::RunTest(const FString& Parameters)
{
	DAPowerRatingTests::FPowerTestCatalog Catalog;
	Catalog.AddGear(FName(TEXT("Helm")), DAEquipmentTags::Equip_Slot_Head, 2.f);
	Catalog.AddGear(FName(TEXT("Sword")), DAEquipmentTags::Equip_Slot_MainHand, 3.f);
	Catalog.AddGear(FName(TEXT("HeirloomHelm")), DAEquipmentTags::Equip_Slot_Head, 4.f, true);

	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	const int32 Head = DAPowerRatingTests::FindSlot(Layout, TEXT("Head"));
	const int32 MainHand = DAPowerRatingTests::FindSlot(Layout, TEXT("MainHand"));
	const int32 Tether1 = DAPowerRatingTests::FindSlot(Layout, TEXT("Tether1"));
	if (!TestTrue(TEXT("Default layout has the slots"), Head != INDEX_NONE && MainHand != INDEX_NONE && Tether1 != INDEX_NONE))
	{
		return false;
	}

	FDAEquipment Equipment;
	Equipment.Initialize(Layout);
	TestEqual(TEXT("No gear: 0"), FDAPowerRating::GearScore(Catalog, Layout, Equipment), 0.f);

	Equipment.Items[Head] = FName(TEXT("Helm"));
	Equipment.Items[MainHand] = FName(TEXT("Sword"));
	Equipment.Items[Tether1] = FName(TEXT("HeirloomHelm"));
	TestEqual(TEXT("Tether helm behind a worn helm adds nothing"), FDAPowerRating::GearScore(Catalog, Layout, Equipment), 5.f);

	Equipment.Items[Head] = NAME_None;
	TestEqual(TEXT("Tether helm stands in for the empty head slot"), FDAPowerRating::GearScore(Catalog, Layout, Equipment), 7.f);

	FDAEquipment Mismatched;
	TestEqual(TEXT("Equipment that doesn't match the layout: 0"), FDAPowerRating::GearScore(Catalog, Layout, Mismatched), 0.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
