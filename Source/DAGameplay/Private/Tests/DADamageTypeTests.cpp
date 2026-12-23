// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Damage types and resistances: the settings' starting tables, the pure rules, and real hits against set resistances.
// Run: Automation RunTests DA.Gameplay.Combat.DamageTypes

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/DACombatHit.h"
#include "Combat/DADamageTypes.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DAItemTypes.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DADamageTypeTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** The preset armours, found by ID. */
	class FArmourCatalog : public FDAItemCatalog
	{
	public:
		FArmourCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DADamageTypeTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
			for (const TCHAR* Id : {TEXT("Item_Robe"), TEXT("Item_MailShirt"), TEXT("Item_PlateCuirass"), TEXT("Item_SteelPlate"), TEXT("Item_IronShield"), TEXT("Item_Sword")})
			{
				Items.Add(FName(Id), TStrongObjectPtr<UDAItemDefinition>(DAItemPresets::CreateItem(FName(Id), Package.Get())));
			}
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName) const override { return nullptr; }

		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADamageTypeTablesTest, "DA.Gameplay.Combat.DamageTypes.StartingTablesAreComplete", DADamageTypeTests::Flags)
bool FDADamageTypeTablesTest::RunTest(const FString& Parameters)
{
	const FDADamageTypeSettings Settings;
	TestEqual(TEXT("One row a type"), Settings.Types.Num(), FDADamageRules::AllTypes().Num());
	for (const EDADamageType Type : FDADamageRules::AllTypes())
	{
		const FDADamageTypeRow* Row = Settings.FindType(Type);
		if (TestNotNull(*FString::Printf(TEXT("%s has a row"), *UEnum::GetValueAsString(Type)), Row))
		{
			TestTrue(TEXT("Its minor type is another type"), Row->MinorShare <= 0.f || Row->MinorType != Type);
		}
	}
	for (const EDAWeaponKind Kind : {EDAWeaponKind::Dagger, EDAWeaponKind::Sword, EDAWeaponKind::Axe, EDAWeaponKind::Spear, EDAWeaponKind::Bow, EDAWeaponKind::Staff})
	{
		const FDAWeaponDamageRow* Row = Settings.FindWeapon(Kind);
		if (TestNotNull(*FString::Printf(TEXT("%s has a row"), *UEnum::GetValueAsString(Kind)), Row))
		{
			TestTrue(TEXT("Every weapon has a primary and a minor type"), Row->MinorShare > 0.f && Row->MinorType != Row->PrimaryType);
		}
	}
	for (const EDAArmourClass Armour : {EDAArmourClass::None, EDAArmourClass::Cloth, EDAArmourClass::Leather, EDAArmourClass::Mail, EDAArmourClass::Plate})
	{
		TestTrue(*FString::Printf(TEXT("%s has a row"), *UEnum::GetValueAsString(Armour)),
			Settings.ArmourResistances.ContainsByPredicate([Armour](const FDAArmourResistanceRow& Row) { return Row.Armour == Armour; }));
	}
	float Coverage = 0.f;
	for (const FDAArmourCoverageRow& Row : Settings.ArmourCoverage)
	{
		TestTrue(TEXT("Coverage names a slot"), Row.Slot.IsValid());
		Coverage += Row.Coverage;
	}
	TestEqual(TEXT("A full suit covers the whole body"), Coverage, 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADamageTypeMultiplierTest, "DA.Gameplay.Combat.DamageTypes.MinorTypeSharesTheBlow", DADamageTypeTests::Flags)
bool FDADamageTypeMultiplierTest::RunTest(const FString& Parameters)
{
	FDADamageTypeSettings Settings;
	const FDADamageResistances Resist = FDADamageResistances::Make(50.f, 0.f, -20.f, 0.f, 100.f, -300.f, 0.f);
	using T = EDADamageType;
	TestEqual(TEXT("Half the slash gets through"), FDADamageRules::HitMultiplier(T::Slash, T::Pierce, 0.f, Resist, Settings), 0.5f);
	TestEqual(TEXT("A weakness adds damage"), FDADamageRules::HitMultiplier(T::Blunt, T::Pierce, 0.f, Resist, Settings), 1.2f);
	TestEqual(TEXT("A quarter pierces past it"), FDADamageRules::HitMultiplier(T::Slash, T::Pierce, 0.25f, Resist, Settings), 0.625f);
	TestEqual(TEXT("Nothing is immune"), FDADamageRules::HitMultiplier(T::Fire, T::Pierce, 0.f, Resist, Settings), 1.f - Settings.MaxResistance / 100.f);
	TestEqual(TEXT("A weakness at most doubles"), FDADamageRules::HitMultiplier(T::Cold, T::Pierce, 0.f, Resist, Settings), 2.f);

	Settings.bMinorTypes = false;
	TestEqual(TEXT("Minor types off"), FDADamageRules::HitMultiplier(T::Slash, T::Pierce, 0.25f, Resist, Settings), 0.5f);
	Settings.bDamageTypesMatter = false;
	TestEqual(TEXT("Damage types off"), FDADamageRules::HitMultiplier(T::Slash, T::Pierce, 0.25f, Resist, Settings), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADamageTypeWeaponTest, "DA.Gameplay.Combat.DamageTypes.WeaponsTakeTypesFromTheTable", DADamageTypeTests::Flags)
bool FDADamageTypeWeaponTest::RunTest(const FString& Parameters)
{
	FDADamageTypeSettings Settings;
	FDAWeaponStats Weapon;
	Weapon.Kind = EDAWeaponKind::Axe;
	FDADamageRules::SetWeaponTypes(Weapon, Settings);
	TestTrue(TEXT("An axe slashes"), Weapon.DamageType == EDADamageType::Slash);
	TestTrue(TEXT("and has weight behind it"), Weapon.MinorDamageType == EDADamageType::Blunt && Weapon.MinorDamageShare > 0.f);

	FDADamageRules::SetWeaponTypes(Weapon, Settings, EDADamageType::Blunt);
	TestTrue(TEXT("A mace bludgeons"), Weapon.DamageType == EDADamageType::Blunt);
	TestTrue(TEXT("with another minor type"), Weapon.MinorDamageType != EDADamageType::Blunt && Weapon.MinorDamageShare > 0.f);

	Settings.Types.Reset();
	Settings.Weapons.Reset();
	FDADamageRules::SetWeaponTypes(Weapon, Settings);
	TestTrue(TEXT("Rows deleted: the type stays"), Weapon.DamageType == EDADamageType::Blunt);
	TestEqual(TEXT("without a minor one"), Weapon.MinorDamageShare, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADamageTypeWornTest, "DA.Gameplay.Combat.DamageTypes.EachPieceCoversItsPart", DADamageTypeTests::Flags)
bool FDADamageTypeWornTest::RunTest(const FString& Parameters)
{
	const DADamageTypeTests::FArmourCatalog Catalog;
	const FDADamageTypeSettings Settings;
	auto Worn = [&Catalog, &Settings](std::initializer_list<FName> Ids)
	{
		const TArray<FName> List(Ids);
		return FDADamageRules::WornResistances(Catalog, List, Settings);
	};
	const FDADamageResistances Skin = Settings.GetArmour(EDAArmourClass::None);
	const FDADamageResistances Plate = Settings.GetArmour(EDAArmourClass::Plate);

	TestEqual(TEXT("Nothing worn is bare skin"), Worn({}).Slash, Skin.Slash);
	TestEqual(TEXT("A sword is no armour"), Worn({TEXT("Item_Sword")}).Slash, Skin.Slash);
	TestEqual(TEXT("Nor is a carried shield"), Worn({TEXT("Item_IronShield")}).Slash, Skin.Slash);
	TestEqual(TEXT("A cuirass covers the chest, skin the rest"), Worn({TEXT("Item_PlateCuirass")}).Slash, Plate.Slash * 0.6f + Skin.Slash * 0.4f, 0.01f);
	TestTrue(TEXT("Mail turns edges better than wool"), Worn({TEXT("Item_MailShirt")}).Slash > Worn({TEXT("Item_Robe")}).Slash);
	TestTrue(TEXT("Wool keeps the cold out better than mail"), Worn({TEXT("Item_Robe")}).Cold > Worn({TEXT("Item_MailShirt")}).Cold);
	TestEqual(TEXT("An item's own resistance counts in full"), Worn({TEXT("Item_SteelPlate")}).Pierce - Worn({TEXT("Item_PlateCuirass")}).Pierce,
		Catalog.FindItemDefinition(TEXT("Item_SteelPlate"))->Resistances.Pierce, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADamageTypeCreatureTest, "DA.Gameplay.Combat.DamageTypes.CreatureTable", DADamageTypeTests::Flags)
bool FDADamageTypeCreatureTest::RunTest(const FString& Parameters)
{
	FDADamageTypeSettings Settings;
	Settings.ArmourResistances.Reset();
	Settings.CreatureResistances.Reset();
	FDACreatureResistanceRow& Faction = Settings.CreatureResistances.AddDefaulted_GetRef();
	Faction.Creature = TEXT("Undead");
	Faction.Resistances.Cold = 40.f;
	FDACreatureResistanceRow& Single = Settings.CreatureResistances.AddDefaulted_GetRef();
	Single.Creature = TEXT("Enemy_Skeleton");
	Single.Resistances.Pierce = 50.f;

	FDADamageResistances Own;
	Own.Pierce = 5.f;
	const FName Skeleton[] = {TEXT("Enemy_Skeleton"), FName(), TEXT("Undead")};
	const FName Ghoul[] = {TEXT("Enemy_Barrow_Ghoul"), FName(), TEXT("Undead")};
	const FDADamageResistances ById = FDADamageRules::CreatureResistances(EDAArmourClass::None, Skeleton, Own, Settings);
	TestEqual(TEXT("Its own row plus its own resistance"), ById.Pierce, 55.f);
	TestEqual(TEXT("replaces the faction's row"), ById.Cold, 0.f);
	TestEqual(TEXT("No row of its own: the faction's"), FDADamageRules::CreatureResistances(EDAArmourClass::None, Ghoul, Own, Settings).Cold, 40.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADamageTypeRealHitTest, "DA.Gameplay.Combat.DamageTypes.RealHitsMeetResistance", DADamageTypeTests::Flags)
bool FDADamageTypeRealHitTest::RunTest(const FString& Parameters)
{
	const FDADamageTypeSettings& Settings = FDADamageTypeSettings::Get();
	if (!Settings.bDamageTypesMatter || !Settings.bMinorTypes)
	{
		AddInfo(TEXT("Damage types are switched off in the project settings; nothing to test."));
		return true;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto MakeFighter = [World]()
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UDAAbilitySystemComponent* ASC = NewObject<UDAAbilitySystemComponent>(Actor);
		ASC->RegisterComponent();
		ASC->InitAbilityActorInfo(Actor, Actor);
		UDAAttributeSet* Attributes = NewObject<UDAAttributeSet>(Actor);
		Attributes->InitCritChance(0.f); // No luck in this test.
		Attributes->InitMaxHealth(1000.f);
		Attributes->InitHealth(1000.f);
		ASC->AddAttributeSetSubobject(Attributes);
		return ASC;
	};
	UDAAbilitySystemComponent* Attacker = MakeFighter();

	/** Health one 40 point blow takes from a fresh fighter with these resistances. */
	auto Strike = [&MakeFighter, Attacker](const FDADamageResistances& Resist, EDADamageType Primary, EDADamageType Minor, float Share)
	{
		UDAAbilitySystemComponent* Target = MakeFighter();
		Target->SetDamageResistances(Resist);
		FDACombatHit Hit;
		Hit.Damage = 40.f;
		Hit.DamageType = Primary;
		Hit.MinorDamageType = Minor;
		Hit.MinorDamageShare = Share;
		const float Shield = Target->GetNumericAttribute(UDAAttributeSet::GetShieldAttribute());
		const float Before = Target->GetNumericAttribute(UDAAttributeSet::GetHealthAttribute()) + Shield;
		FDACombatHits::ServerApply(*Attacker, *Target, Hit);
		return Before - Target->GetNumericAttribute(UDAAttributeSet::GetHealthAttribute())
			- Target->GetNumericAttribute(UDAAttributeSet::GetShieldAttribute());
	};

	const FDADamageResistances Bones = FDADamageResistances::Make(0.f, 50.f, -25.f, 0.f, 0.f, 0.f, 0.f);
	const float Unarmoured = Strike(FDADamageResistances(), EDADamageType::Pierce, EDADamageType::Blunt, 0.f);
	const float Point = Strike(Bones, EDADamageType::Pierce, EDADamageType::Blunt, 0.f);
	const float Club = Strike(Bones, EDADamageType::Blunt, EDADamageType::Pierce, 0.f);
	const float Mixed = Strike(Bones, EDADamageType::Pierce, EDADamageType::Blunt, 0.4f);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);

	const float PierceScale = FDADamageRules::HitMultiplier(EDADamageType::Pierce, EDADamageType::Blunt, 0.f, Bones, Settings);
	const float MixedScale = FDADamageRules::HitMultiplier(EDADamageType::Pierce, EDADamageType::Blunt, 0.4f, Bones, Settings);
	TestTrue(TEXT("The blow lands"), Unarmoured > 0.f);
	TestTrue(TEXT("Points do less to bones"), Point < Unarmoured);
	TestTrue(TEXT("Clubs do more"), Club > Point);
	TestTrue(TEXT("A point with weight behind it falls between"), Mixed > Point && Mixed < Club);
	TestEqual(TEXT("in the share the rules give"), Mixed * PierceScale, Point * MixedScale, 0.05f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
