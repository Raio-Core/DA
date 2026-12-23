// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DADamageTypes.h"
#include "Combat/DACombatSettings.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemTypes.h"

FDADamageResistances FDADamageResistances::Make(float InSlash, float InPierce, float InBlunt, float InArcane, float InFire, float InCold, float InRot)
{
	FDADamageResistances Out;
	Out.Slash = InSlash;
	Out.Pierce = InPierce;
	Out.Blunt = InBlunt;
	Out.Arcane = InArcane;
	Out.Fire = InFire;
	Out.Cold = InCold;
	Out.Rot = InRot;
	return Out;
}

float FDADamageResistances::Get(EDADamageType Type) const
{
	switch (Type)
	{
	case EDADamageType::Slash: return Slash;
	case EDADamageType::Pierce: return Pierce;
	case EDADamageType::Blunt: return Blunt;
	case EDADamageType::Arcane: return Arcane;
	case EDADamageType::Fire: return Fire;
	case EDADamageType::Cold: return Cold;
	case EDADamageType::Rot: return Rot;
	}
	return 0.f;
}

void FDADamageResistances::Add(const FDADamageResistances& Other, float Scale)
{
	Slash += Other.Slash * Scale;
	Pierce += Other.Pierce * Scale;
	Blunt += Other.Blunt * Scale;
	Arcane += Other.Arcane * Scale;
	Fire += Other.Fire * Scale;
	Cold += Other.Cold * Scale;
	Rot += Other.Rot * Scale;
}

FDADamageTypeSettings::FDADamageTypeSettings()
{
	auto AddType = [this](EDADamageType Type, EDADamageType Minor, float Share)
	{
		FDADamageTypeRow& Row = Types.AddDefaulted_GetRef();
		Row.Type = Type;
		Row.MinorType = Minor;
		Row.MinorShare = Share;
	};
	AddType(EDADamageType::Slash, EDADamageType::Pierce, 0.2f);
	AddType(EDADamageType::Pierce, EDADamageType::Blunt, 0.15f);
	AddType(EDADamageType::Blunt, EDADamageType::Pierce, 0.15f); // Flanges and studs.
	AddType(EDADamageType::Arcane, EDADamageType::Blunt, 0.f);
	AddType(EDADamageType::Fire, EDADamageType::Blunt, 0.25f);
	AddType(EDADamageType::Cold, EDADamageType::Pierce, 0.25f);
	AddType(EDADamageType::Rot, EDADamageType::Pierce, 0.25f);

	auto AddWeapon = [this](EDAWeaponKind Kind, EDADamageType Primary, EDADamageType Minor, float Share)
	{
		FDAWeaponDamageRow& Row = Weapons.AddDefaulted_GetRef();
		Row.Kind = Kind;
		Row.PrimaryType = Primary;
		Row.MinorType = Minor;
		Row.MinorShare = Share;
	};
	AddWeapon(EDAWeaponKind::Unarmed, EDADamageType::Blunt, EDADamageType::Pierce, 0.f);
	AddWeapon(EDAWeaponKind::Dagger, EDADamageType::Slash, EDADamageType::Pierce, 0.4f);
	AddWeapon(EDAWeaponKind::Sword, EDADamageType::Slash, EDADamageType::Pierce, 0.25f);
	AddWeapon(EDAWeaponKind::Axe, EDADamageType::Slash, EDADamageType::Blunt, 0.3f);
	AddWeapon(EDAWeaponKind::Spear, EDADamageType::Pierce, EDADamageType::Slash, 0.15f);
	AddWeapon(EDAWeaponKind::Bow, EDADamageType::Pierce, EDADamageType::Slash, 0.1f);
	AddWeapon(EDAWeaponKind::Staff, EDADamageType::Blunt, EDADamageType::Pierce, 0.1f);

	auto AddArmour = [this](EDAArmourClass Armour, const FDADamageResistances& Resistances)
	{
		FDAArmourResistanceRow& Row = ArmourResistances.AddDefaulted_GetRef();
		Row.Armour = Armour;
		Row.Resistances = Resistances;
	};
	//                                                                Slash  Pierce  Blunt  Arcane  Fire   Cold    Rot
	AddArmour(EDAArmourClass::None,    FDADamageResistances::Make(-15.f,   0.f,  10.f,   0.f,   0.f, -10.f,   0.f));
	AddArmour(EDAArmourClass::Cloth,   FDADamageResistances::Make(-10.f,  -5.f,   5.f,   0.f, -10.f,  20.f,   5.f));
	AddArmour(EDAArmourClass::Leather, FDADamageResistances::Make(  0.f, -10.f,   0.f,   0.f,  10.f,  15.f,  10.f));
	AddArmour(EDAArmourClass::Mail,    FDADamageResistances::Make( 30.f,   0.f, -10.f,   0.f,   5.f,  -5.f,  10.f));
	AddArmour(EDAArmourClass::Plate,   FDADamageResistances::Make( 50.f,  30.f, -20.f,   0.f,  10.f, -15.f,  20.f));

	auto AddCoverage = [this](const FGameplayTag& Slot, float Coverage)
	{
		FDAArmourCoverageRow& Row = ArmourCoverage.AddDefaulted_GetRef();
		Row.Slot = Slot;
		Row.Coverage = Coverage;
	};
	AddCoverage(DAEquipmentTags::Equip_Slot_Chest, 0.6f);
	AddCoverage(DAEquipmentTags::Equip_Slot_Head, 0.15f);
	AddCoverage(DAEquipmentTags::Equip_Slot_Legs, 0.15f);
	AddCoverage(DAEquipmentTags::Equip_Slot_Hands, 0.05f);
	AddCoverage(DAEquipmentTags::Equip_Slot_Feet, 0.05f);

	auto AddCreature = [this](const TCHAR* Creature, const FDADamageResistances& Resistances)
	{
		FDACreatureResistanceRow& Row = CreatureResistances.AddDefaulted_GetRef();
		Row.Creature = FName(Creature);
		Row.Resistances = Resistances;
	};
	// Factions. Fire drives the Rootrot down and edges cut roots; it has nothing to fear from rot.
	//                                                                     Slash  Pierce  Blunt  Arcane  Fire   Cold    Rot
	AddCreature(TEXT("Rootrot"),              FDADamageResistances::Make(-10.f,  15.f,   0.f,   0.f, -40.f,   0.f,  75.f));
	AddCreature(TEXT("Undead"),               FDADamageResistances::Make(  0.f,  25.f,   0.f,   0.f, -20.f,  50.f,  50.f));
	AddCreature(TEXT("Beasts"),               FDADamageResistances::Make(  0.f,   0.f,   0.f,   0.f, -15.f,  25.f,   0.f));
	AddCreature(TEXT("Wildlife"),             FDADamageResistances::Make(  0.f,   0.f,   0.f,   0.f, -15.f,  20.f,   0.f));
	// Bare bones: points pass between them, weight breaks them, and there is no flesh to rot or freeze.
	AddCreature(TEXT("Enemy_Skeleton"),       FDADamageResistances::Make( 35.f,  50.f, -35.f,   0.f,   0.f,  60.f,  75.f));
	AddCreature(TEXT("Enemy_Barrow_Warrior"), FDADamageResistances::Make( 20.f,  50.f, -25.f,   0.f,   0.f,  60.f,  75.f));
	AddCreature(TEXT("Boss_BarrowWight"),     FDADamageResistances::Make( 10.f,  35.f, -10.f,   0.f, -25.f,  75.f,  60.f));
	// All root, no beast: nothing vital to stab.
	AddCreature(TEXT("Enemy_Rootrot_Runner"),   FDADamageResistances::Make(-20.f, 40.f,  20.f,   0.f, -50.f,   0.f,  85.f));
	AddCreature(TEXT("Enemy_Rootrot_Rejoined"), FDADamageResistances::Make(-20.f, 40.f,  20.f,   0.f, -50.f,   0.f,  85.f));
	AddCreature(TEXT("Boss_GraftKnot"),         FDADamageResistances::Make(-20.f, 40.f,  20.f,   0.f, -50.f,   0.f,  85.f));
	// He walks out of his own fires.
	AddCreature(TEXT("Boss_PyreWarden"),      FDADamageResistances::Make(  0.f,   0.f,   0.f,   0.f,  60.f, -20.f,   0.f));
}

const FDADamageTypeSettings& FDADamageTypeSettings::Get()
{
	return GetDefault<UDACombatSettings>()->DamageTypes;
}

const FDADamageTypeRow* FDADamageTypeSettings::FindType(EDADamageType Type) const
{
	return Types.FindByPredicate([Type](const FDADamageTypeRow& Row) { return Row.Type == Type; });
}

const FDAWeaponDamageRow* FDADamageTypeSettings::FindWeapon(EDAWeaponKind Kind) const
{
	return Weapons.FindByPredicate([Kind](const FDAWeaponDamageRow& Row) { return Row.Kind == Kind; });
}

FDADamageResistances FDADamageTypeSettings::GetArmour(EDAArmourClass Armour) const
{
	const FDAArmourResistanceRow* Found = ArmourResistances.FindByPredicate([Armour](const FDAArmourResistanceRow& Row) { return Row.Armour == Armour; });
	return Found ? Found->Resistances : FDADamageResistances();
}

float FDADamageTypeSettings::GetCoverage(const FGameplayTag& EquipSlot) const
{
	const FDAArmourCoverageRow* Found = ArmourCoverage.FindByPredicate([&EquipSlot](const FDAArmourCoverageRow& Row) { return Row.Slot == EquipSlot; });
	return Found ? FMath::Clamp(Found->Coverage, 0.f, 1.f) : 0.f;
}

TConstArrayView<EDADamageType> FDADamageRules::AllTypes()
{
	static constexpr EDADamageType All[] = {EDADamageType::Slash, EDADamageType::Pierce, EDADamageType::Blunt, EDADamageType::Arcane,
		EDADamageType::Fire, EDADamageType::Cold, EDADamageType::Rot};
	return MakeArrayView(All);
}

void FDADamageRules::SetWeaponTypes(FDAWeaponStats& Stats, const FDADamageTypeSettings& Settings, TOptional<EDADamageType> Primary)
{
	const FDAWeaponDamageRow* Weapon = Settings.FindWeapon(Stats.Kind);
	if (Primary.IsSet())
	{
		Stats.DamageType = Primary.GetValue();
	}
	else if (Weapon)
	{
		Stats.DamageType = Weapon->PrimaryType;
	}

	Stats.MinorDamageShare = 0.f;
	if (Weapon && Weapon->PrimaryType == Stats.DamageType)
	{
		Stats.MinorDamageType = Weapon->MinorType;
		Stats.MinorDamageShare = Weapon->MinorShare;
	}
	else if (const FDADamageTypeRow* Type = Settings.FindType(Stats.DamageType))
	{
		Stats.MinorDamageType = Type->MinorType;
		Stats.MinorDamageShare = Type->MinorShare;
	}
	Stats.MinorDamageShare = Stats.MinorDamageType == Stats.DamageType ? 0.f
		: FMath::Clamp(Stats.MinorDamageShare, 0.f, FDAWeaponStats::MaxMinorDamageShare);
}

float FDADamageRules::HitMultiplier(EDADamageType Primary, EDADamageType Minor, float MinorShare,
	const FDADamageResistances& Resistances, const FDADamageTypeSettings& Settings)
{
	if (!Settings.bDamageTypesMatter)
	{
		return 1.f;
	}
	auto Through = [&Resistances, &Settings](EDADamageType Type)
	{
		const FDADamageTypeRow* Row = Settings.FindType(Type);
		// Max wins if the two limits ever cross.
		const float Percent = FMath::Min(FMath::Max(Resistances.Get(Type), Settings.MinResistance), Settings.MaxResistance);
		return (Row ? FMath::Max(0.f, Row->DamageScale) : 1.f) * FMath::Max(0.f, 1.f - Percent / 100.f);
	};
	const float Share = Settings.bMinorTypes ? FMath::Clamp(MinorShare, 0.f, FDAWeaponStats::MaxMinorDamageShare) : 0.f;
	return Share > 0.f ? FMath::Lerp(Through(Primary), Through(Minor), Share) : Through(Primary);
}

FDADamageResistances FDADamageRules::WornResistances(const FDAItemCatalog& Catalog, TConstArrayView<FName> ItemIds, const FDADamageTypeSettings& Settings)
{
	FDADamageResistances Out;
	float Bare = 1.f;
	for (const FName ItemId : ItemIds)
	{
		const UDAItemDefinition* Def = ItemId.IsNone() ? nullptr : Catalog.FindItemDefinition(ItemId);
		if (!Def)
		{
			continue;
		}
		Out.Add(Def->Resistances);
		if (Def->ArmourClass != EDAArmourClass::None)
		{
			const float Coverage = FMath::Min(Settings.GetCoverage(Def->EquipSlot), Bare);
			Out.Add(Settings.GetArmour(Def->ArmourClass), Coverage);
			Bare -= Coverage;
		}
	}
	Out.Add(Settings.GetArmour(EDAArmourClass::None), Bare);
	return Out;
}

FDADamageResistances FDADamageRules::CreatureResistances(EDAArmourClass Armour, TConstArrayView<FName> Names,
	const FDADamageResistances& Own, const FDADamageTypeSettings& Settings)
{
	FDADamageResistances Out = Settings.GetArmour(Armour);
	Out.Add(Own);
	for (const FName Name : Names)
	{
		const FDACreatureResistanceRow* Found = Name.IsNone() ? nullptr
			: Settings.CreatureResistances.FindByPredicate([Name](const FDACreatureResistanceRow& Row) { return Row.Creature == Name; });
		if (Found)
		{
			Out.Add(Found->Resistances);
			break;
		}
	}
	return Out;
}
