// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAWeaponTypes.h"
#include "Combat/DADamageTypes.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemTags.h"
#include "Items/DAItemTypes.h"

float FDAWeaponRules::ArmourMultiplier(EDADamageType Type, EDAArmourClass Armour)
{
	const FDADamageTypeSettings& Settings = FDADamageTypeSettings::Get();
	return FDADamageRules::HitMultiplier(Type, Type, 0.f, Settings.GetArmour(Armour), Settings);
}

FDAWeaponStats FDAWeaponRules::MakePreset(EDAWeaponKind Kind)
{
	// First-pass tuning. The trade-off is reach and damage against speed and stamina; DPS stays within about 25%
	// across the melee kinds so that no weapon is simply better, and armour decides which one fits a fight.
	FDAWeaponStats S;
	S.Kind = Kind;
	switch (Kind)
	{
	case EDAWeaponKind::Dagger:
		S.BaseDamage = 12.f; S.Reach = 110.f; S.Radius = 45.f;
		S.HitDelay = 0.2f; S.SwingDuration = 0.45f; S.StaminaCost = 6.f;
		break;
	case EDAWeaponKind::Sword:
		S.BaseDamage = 20.f; S.Reach = 150.f; S.Radius = 60.f;
		S.HitDelay = 0.35f; S.SwingDuration = 0.8f; S.StaminaCost = 10.f;
		break;
	case EDAWeaponKind::Axe:
		S.BaseDamage = 30.f; S.Reach = 140.f; S.Radius = 65.f;
		S.HitDelay = 0.5f; S.SwingDuration = 1.1f; S.StaminaCost = 15.f;
		break;
	case EDAWeaponKind::Spear:
		S.BaseDamage = 22.f; S.Reach = 240.f; S.Radius = 35.f;
		S.HitDelay = 0.4f; S.SwingDuration = 0.9f; S.StaminaCost = 12.f;
		break;
	case EDAWeaponKind::Bow:
		S.BaseDamage = 24.f; S.Reach = 4000.f; S.Radius = 12.f;
		S.HitDelay = 0.6f; S.SwingDuration = 1.2f; S.StaminaCost = 8.f;
		S.bRanged = true; S.AmmoItemId = TEXT("Item_Arrow");
		break;
	case EDAWeaponKind::Staff:
		S.BaseDamage = 18.f; S.Reach = 190.f; S.Radius = 55.f;
		S.HitDelay = 0.4f; S.SwingDuration = 0.85f; S.StaminaCost = 9.f;
		break;
	case EDAWeaponKind::Unarmed:
	default:
		S.Kind = EDAWeaponKind::Unarmed;
		S.BaseDamage = 8.f; S.Reach = 120.f; S.Radius = 50.f;
		S.HitDelay = 0.3f; S.SwingDuration = 0.6f; S.StaminaCost = 6.f;
		break;
	}
	FDADamageRules::SetWeaponTypes(S, FDADamageTypeSettings::Get());
	return S;
}

FString FDAWeaponRules::Validate(const FDAWeaponStats& Stats)
{
	if (Stats.BaseDamage < 0.f)
	{
		return TEXT("BaseDamage is negative");
	}
	if (Stats.Reach < 50.f)
	{
		return TEXT("Reach is under 50 cm");
	}
	if (Stats.Radius <= 0.f)
	{
		return TEXT("Radius must be positive");
	}
	if (Stats.HitDelay <= 0.f || Stats.SwingDuration < Stats.HitDelay)
	{
		return TEXT("SwingDuration must be at least HitDelay, and HitDelay positive");
	}
	if (Stats.StaminaCost < 0.f)
	{
		return TEXT("StaminaCost is negative");
	}
	if (Stats.MinorDamageShare < 0.f || Stats.MinorDamageShare > FDAWeaponStats::MaxMinorDamageShare)
	{
		return TEXT("MinorDamageShare must be between 0 and 0.5");
	}
	if (Stats.MinorDamageShare > 0.f && Stats.MinorDamageType == Stats.DamageType)
	{
		return TEXT("MinorDamageType is the same as DamageType");
	}
	if (!Stats.bRanged && !Stats.AmmoItemId.IsNone())
	{
		return TEXT("Only ranged weapons use ammo");
	}
	return FString();
}

FGameplayTag FDAWeaponRules::DamageTypeTag(EDADamageType Type)
{
	switch (Type)
	{
	case EDADamageType::Slash: return DAItemTags::Damage_Type_Slash;
	case EDADamageType::Pierce: return DAItemTags::Damage_Type_Pierce;
	case EDADamageType::Blunt: return DAItemTags::Damage_Type_Blunt;
	case EDADamageType::Arcane: return DAItemTags::Damage_Type_Arcane;
	case EDADamageType::Fire: return DAItemTags::Damage_Type_Fire;
	case EDADamageType::Cold: return DAItemTags::Damage_Type_Cold;
	case EDADamageType::Rot: return DAItemTags::Damage_Type_Rot;
	}
	return FGameplayTag();
}

bool FDAWeaponRules::FindDamageType(const FGameplayTagContainer& Tags, EDADamageType& OutType)
{
	for (const EDADamageType Type : FDADamageRules::AllTypes())
	{
		if (Tags.HasTagExact(DamageTypeTag(Type)))
		{
			OutType = Type;
			return true;
		}
	}
	return false;
}

FGameplayTag FDAWeaponRules::ArmourClassTag(EDAArmourClass Armour)
{
	switch (Armour)
	{
	case EDAArmourClass::Cloth: return DAItemTags::Armour_Class_Cloth;
	case EDAArmourClass::Leather: return DAItemTags::Armour_Class_Leather;
	case EDAArmourClass::Mail: return DAItemTags::Armour_Class_Mail;
	case EDAArmourClass::Plate: return DAItemTags::Armour_Class_Plate;
	case EDAArmourClass::None: break;
	}
	return FGameplayTag();
}

EDAArmourClass FDAWeaponRules::ArmourFromTags(const FGameplayTagContainer& Tags)
{
	// Heaviest first.
	for (const EDAArmourClass Armour : {EDAArmourClass::Plate, EDAArmourClass::Mail, EDAArmourClass::Leather, EDAArmourClass::Cloth})
	{
		if (Tags.HasTagExact(ArmourClassTag(Armour)))
		{
			return Armour;
		}
	}
	return EDAArmourClass::None;
}

EDAArmourClass FDAWeaponRules::HeaviestArmour(const FDAItemCatalog& Catalog, TConstArrayView<FName> ItemIds)
{
	EDAArmourClass Heaviest = EDAArmourClass::None;
	for (const FName ItemId : ItemIds)
	{
		const UDAItemDefinition* Def = ItemId.IsNone() ? nullptr : Catalog.FindItemDefinition(ItemId);
		if (Def && static_cast<uint8>(Def->ArmourClass) > static_cast<uint8>(Heaviest))
		{
			Heaviest = Def->ArmourClass;
		}
	}
	return Heaviest;
}
