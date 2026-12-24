// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Using salves and food: which items can be used, when, and what they do to a real ability system.
// Run: Window > Test Automation, filter "DA.Gameplay.Consumables".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "Items/DAConsumable.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DAItemTags.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAConsumableTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** A throwaway world with one character's ability system: 100 health, 100 stamina. */
	struct FPatient
	{
		UWorld* World = nullptr;
		UDAAbilitySystemComponent* ASC = nullptr;

		FPatient()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			AActor* Actor = World->SpawnActor<AActor>();
			ASC = NewObject<UDAAbilitySystemComponent>(Actor);
			ASC->RegisterComponent();
			ASC->InitAbilityActorInfo(Actor, Actor);
			ASC->AddAttributeSetSubobject(NewObject<UDAAttributeSet>(Actor));
		}

		~FPatient()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		float Get(const FGameplayAttribute& Attribute) const { return ASC->GetNumericAttribute(Attribute); }
		void Set(const FGameplayAttribute& Attribute, float Value) const { ASC->SetNumericAttributeBase(Attribute, Value); }

		/** An endless effect that grants an ailment tag, as whatever inflicts ailments must. */
		void Afflict(const FGameplayTag& Ailment) const
		{
			UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
			Effect->DurationPolicy = EGameplayEffectDurationType::Infinite;
			FGameplayEffectSpec Spec(Effect, ASC->MakeEffectContext(), 1.f);
			Spec.DynamicGrantedTags.AddTag(Ailment);
			ASC->ApplyGameplayEffectSpecToSelf(Spec);
		}
	};

	FDAConsumableStats Preset(const TCHAR* Id)
	{
		return FDAConsumables::MakePreset(FName(Id), FGameplayTagContainer(), 0.f);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAConsumablePresetTest, "DA.Gameplay.Consumables.PresetItems", DAConsumableTests::Flags)
bool FDAConsumablePresetTest::RunTest(const FString& Parameters)
{
	// A package of its own: a preset must not be created twice under one outer.
	const FString PackageName = FString::Printf(TEXT("/Temp/DAConsumables_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	const TStrongObjectPtr<UPackage> Package(CreatePackage(*PackageName));
	Package->SetFlags(RF_Transient);

	const TSet<FName> NeedCooking = {FName(TEXT("Item_RawMeat")), FName(TEXT("Item_RawFish")), FName(TEXT("Item_Grain"))};
	const TSet<FName> Remedies = {FName(TEXT("Item_Bandage")), FName(TEXT("Item_HealingPoultice")), FName(TEXT("Item_MoonwortSalve"))};
	for (const FName Id : DAItemPresets::GetItemIds())
	{
		const UDAItemDefinition* Item = DAItemPresets::CreateItem(Id, Package.Get());
		if (!TestNotNull(FString::Printf(TEXT("%s builds"), *Id.ToString()), Item))
		{
			continue;
		}
		const bool bMeal = Item->ItemTags.HasTag(DAItemTags::Item_Food) && !NeedCooking.Contains(Id);
		const EDAConsumableKind Expected = Remedies.Contains(Id) ? EDAConsumableKind::Remedy : bMeal ? EDAConsumableKind::Food : EDAConsumableKind::None;
		TestTrue(FString::Printf(TEXT("%s is the right kind"), *Id.ToString()), Item->Consumable.Kind == Expected);
		if (Item->Consumable.IsUsable())
		{
			TestTrue(FString::Printf(TEXT("%s has a cooldown"), *Id.ToString()), Item->Consumable.CooldownSeconds > 0.f);
		}
	}

	const FGameplayTagContainer FoodTags(DAItemTags::Item_Food);
	TestTrue(TEXT("World food is a snack"), FDAConsumables::MakePreset(TEXT("Item_SomeHam"), FoodTags, 1.f).Kind == EDAConsumableKind::Food);
	TestFalse(TEXT("A cask of it is not"), FDAConsumables::MakePreset(TEXT("Item_SomeCask"), FoodTags, 3.f).IsUsable());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAConsumableRemedyTest, "DA.Gameplay.Consumables.RemediesHealAndCure", DAConsumableTests::Flags)
bool FDAConsumableRemedyTest::RunTest(const FString& Parameters)
{
	using namespace DAConsumableTests;
	const FPatient Patient;
	const FGameplayAttribute Health = UDAAttributeSet::GetHealthAttribute();
	const FDAConsumableStats Salve = Preset(TEXT("Item_MoonwortSalve"));
	const FDAConsumableStats Bandage = Preset(TEXT("Item_Bandage"));

	TestTrue(TEXT("Healthy: not wasted"), FDAConsumables::CanUse(*Patient.ASC, Salve) == EDAInventoryResult::NoEffect);

	Patient.Set(Health, 20.f);
	TestTrue(TEXT("Hurt: usable"), FDAConsumables::CanUse(*Patient.ASC, Salve) == EDAInventoryResult::Success);
	FDAConsumables::ServerApply(*Patient.ASC, Salve);
	TestEqual(TEXT("Heals"), Patient.Get(Health), 20.f + Salve.Heal);
	FDAConsumables::ServerApply(*Patient.ASC, Salve);
	TestEqual(TEXT("Never past the maximum"), Patient.Get(Health), 100.f);
	TestEqual(TEXT("nor in the base value"), Patient.ASC->GetNumericAttributeBase(Health), 100.f);

	Patient.Afflict(DAGameplayTags::State_Ailment_Bleeding);
	Patient.Afflict(DAGameplayTags::State_Ailment_Burning);
	Patient.Afflict(DAGameplayTags::State_Ailment_Poisoned);
	TestTrue(TEXT("Ailing at full health: usable"), FDAConsumables::CanUse(*Patient.ASC, Bandage) == EDAInventoryResult::Success);
	FDAConsumables::ServerApply(*Patient.ASC, Bandage);
	TestFalse(TEXT("A bandage stops bleeding"), Patient.ASC->HasMatchingGameplayTag(DAGameplayTags::State_Ailment_Bleeding));
	TestTrue(TEXT("but not poison"), Patient.ASC->HasMatchingGameplayTag(DAGameplayTags::State_Ailment_Poisoned));
	FDAConsumables::ServerApply(*Patient.ASC, Salve);
	TestFalse(TEXT("A salve lifts every ailment"), Patient.ASC->HasMatchingGameplayTag(DAGameplayTags::State_Ailment));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAConsumableFoodTest, "DA.Gameplay.Consumables.FoodFeedsAndBuffs", DAConsumableTests::Flags)
bool FDAConsumableFoodTest::RunTest(const FString& Parameters)
{
	using namespace DAConsumableTests;
	const FPatient Patient;
	const FGameplayAttribute Stamina = UDAAttributeSet::GetStaminaAttribute();
	const FGameplayAttribute MaxHealth = UDAAttributeSet::GetMaxHealthAttribute();
	const FGameplayAttribute MaxStamina = UDAAttributeSet::GetMaxStaminaAttribute();
	const FGameplayAttribute Regen = UDAAttributeSet::GetStaminaRegenRateAttribute();
	const float BaseRegen = Patient.Get(Regen);
	const FDAConsumableStats Feast = Preset(TEXT("Item_FeastPlatter"));
	const FDAConsumableStats Bread = Preset(TEXT("Item_Bread"));
	const FDAConsumableStats Turnip = FDAConsumables::MakePreset(TEXT("Item_Turnip"), FGameplayTagContainer(DAItemTags::Item_Food), 0.4f);

	TestTrue(TEXT("A plain snack is not wasted on a full bar"), FDAConsumables::CanUse(*Patient.ASC, Turnip) == EDAInventoryResult::NoEffect);
	TestTrue(TEXT("A meal with a buff is always worth eating"), FDAConsumables::CanUse(*Patient.ASC, Feast) == EDAInventoryResult::Success);

	Patient.Set(Stamina, 10.f);
	FDAConsumables::ServerApply(*Patient.ASC, Feast);
	TestEqual(TEXT("Restores stamina"), Patient.Get(Stamina), 10.f + Feast.Stamina);
	TestEqual(TEXT("Raises max health"), Patient.Get(MaxHealth), 100.f + Feast.BuffMaxHealth);
	TestEqual(TEXT("Raises max stamina"), Patient.Get(MaxStamina), 100.f + Feast.BuffMaxStamina);
	TestEqual(TEXT("Raises regen"), Patient.Get(Regen), BaseRegen + Feast.BuffStaminaRegen);
	TestTrue(TEXT("Well fed"), Patient.ASC->HasMatchingGameplayTag(DAGameplayTags::State_WellFed));

	FDAConsumables::ServerApply(*Patient.ASC, Turnip);
	TestEqual(TEXT("A snack leaves the feast's buff alone"), Patient.Get(MaxHealth), 100.f + Feast.BuffMaxHealth);

	FDAConsumables::ServerApply(*Patient.ASC, Bread);
	TestEqual(TEXT("The next meal replaces it"), Patient.Get(MaxHealth), 100.f);
	TestEqual(TEXT("instead of adding to it"), Patient.Get(Regen), BaseRegen + Bread.BuffStaminaRegen);
	TestEqual(TEXT("One buff at a time"), Patient.ASC->GetTagCount(DAGameplayTags::State_WellFed), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAConsumableHotTest, "DA.Gameplay.Consumables.HotFoodWarms", DAConsumableTests::Flags)
bool FDAConsumableHotTest::RunTest(const FString& Parameters)
{
	using namespace DAConsumableTests;
	const FPatient Patient;
	const FDAConsumableStats Roast = Preset(TEXT("Item_CookedMeat"));
	const FDAConsumableStats Bread = Preset(TEXT("Item_Bread"));
	TestTrue(TEXT("Roast meat is hot"), Roast.WarmSeconds > 0.f);
	TestEqual(TEXT("Bread is not"), Bread.WarmSeconds, 0.f);

	int32 Heard = 0;
	const FDelegateHandle Handle = FDAConsumables::OnConsumedNative.AddLambda([&Heard, &Patient](UAbilitySystemComponent& User, const FDAConsumableStats&)
	{
		Heard += &User == Patient.ASC ? 1 : 0;
	});
	FDAConsumables::ServerApply(*Patient.ASC, Roast);
	FDAConsumables::ServerApply(*Patient.ASC, Bread);
	FDAConsumables::OnConsumedNative.Remove(Handle);
	TestTrue(TEXT("Still warm after cold bread"), Patient.ASC->HasMatchingGameplayTag(DAGameplayTags::Status_Weather_HotFood));
	TestEqual(TEXT("Both meals announced"), Heard, 2);

	FDAConsumables::ServerApply(*Patient.ASC, Roast);
	TestEqual(TEXT("A second roast replaces the first's warmth"), Patient.ASC->GetTagCount(DAGameplayTags::Status_Weather_HotFood), 1);

	FDAConsumableStats Broth;
	Broth.Kind = EDAConsumableKind::Food;
	Broth.WarmSeconds = 60.f;
	TestTrue(TEXT("Warmth alone is reason enough to eat"), FDAConsumables::CanUse(*Patient.ASC, Broth) == EDAInventoryResult::Success);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAConsumableStateTest, "DA.Gameplay.Consumables.RefusedWhenUnable", DAConsumableTests::Flags)
bool FDAConsumableStateTest::RunTest(const FString& Parameters)
{
	using namespace DAConsumableTests;
	const FPatient Patient;
	Patient.Set(UDAAttributeSet::GetHealthAttribute(), 20.f);
	const FDAConsumableStats Salve = Preset(TEXT("Item_MoonwortSalve"));

	TestTrue(TEXT("A log is not usable"), FDAConsumables::CanUse(*Patient.ASC, Preset(TEXT("Item_Log"))) == EDAInventoryResult::NotUsable);
	const FGameplayTag Busy[] = {DAGameplayTags::State_Dead, DAGameplayTags::State_Downed, DAGameplayTags::State_PostureBroken,
		DAGameplayTags::State_Attacking, DAGameplayTags::State_Dodging, DAGameplayTags::State_Blocking};
	for (const FGameplayTag& Tag : Busy)
	{
		Patient.ASC->AddLooseGameplayTag(Tag);
		TestTrue(FString::Printf(TEXT("Refused during %s"), *Tag.ToString()), FDAConsumables::CanUse(*Patient.ASC, Salve) == EDAInventoryResult::CannotUseNow);
		Patient.ASC->RemoveLooseGameplayTag(Tag);
	}
	TestTrue(TEXT("Fine again afterwards"), FDAConsumables::CanUse(*Patient.ASC, Salve) == EDAInventoryResult::Success);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
