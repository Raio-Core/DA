// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAWeaponTypes.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemTags.h"
#include "Items/DAItemTypes.h"

float FDAWeaponRules::ArmourMultiplier(EDADamageType Type, EDAArmourClass Armour)
{
	// Rows: damage type. Columns: None, Cloth, Leather, Mail, Plate.
	static constexpr float Table[4][5] = {
		/* Slash  */ {1.15f, 1.10f, 1.00f, 0.70f, 0.50f},
		/* Pierce */ {1.00f, 1.05f, 1.10f, 1.00f, 0.70f},
		/* Blunt  */ {0.90f, 0.95f, 1.00f, 1.10f, 1.20f},
		/* Arcane */ {1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
	};
	const int32 Row = FMath::Clamp(static_cast<int32>(Type), 0, 3);
	const int32 Column = FMath::Clamp(static_cast<int32>(Armour), 0, 4);
	return Table[Row][Column];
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
		S.DamageType = EDADamageType::Slash;
		S.BaseDamage = 12.f; S.Reach = 110.f; S.Radius = 45.f;
		S.HitDelay = 0.2f; S.SwingDuration = 0.45f; S.StaminaCost = 6.f;
		break;
	case EDAWeaponKind::Sword:
		S.DamageType = EDADamageType::Slash;
		S.BaseDamage = 20.f; S.Reach = 150.f; S.Radius = 60.f;
		S.HitDelay = 0.35f; S.SwingDuration = 0.8f; S.StaminaCost = 10.f;
		break;
	case EDAWeaponKind::Axe:
		S.DamageType = EDADamageType::Slash;
		S.BaseDamage = 30.f; S.Reach = 140.f; S.Radius = 65.f;
		S.HitDelay = 0.5f; S.SwingDuration = 1.1f; S.StaminaCost = 15.f;
		break;
	case EDAWeaponKind::Spear:
		S.DamageType = EDADamageType::Pierce;
		S.BaseDamage = 22.f; S.Reach = 240.f; S.Radius = 35.f;
		S.HitDelay = 0.4f; S.SwingDuration = 0.9f; S.StaminaCost = 12.f;
		break;
	case EDAWeaponKind::Bow:
		S.DamageType = EDADamageType::Pierce;
		S.BaseDamage = 24.f; S.Reach = 4000.f; S.Radius = 12.f;
		S.HitDelay = 0.6f; S.SwingDuration = 1.2f; S.StaminaCost = 8.f;
		S.bRanged = true; S.AmmoItemId = TEXT("Item_Arrow");
		break;
	case EDAWeaponKind::Staff:
		S.DamageType = EDADamageType::Blunt;
		S.BaseDamage = 18.f; S.Reach = 190.f; S.Radius = 55.f;
		S.HitDelay = 0.4f; S.SwingDuration = 0.85f; S.StaminaCost = 9.f;
		break;
	case EDAWeaponKind::Unarmed:
	default:
		S.Kind = EDAWeaponKind::Unarmed;
		S.DamageType = EDADamageType::Blunt;
		S.BaseDamage = 8.f; S.Reach = 120.f; S.Radius = 50.f;
		S.HitDelay = 0.3f; S.SwingDuration = 0.6f; S.StaminaCost = 6.f;
		break;
	}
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
	}
	return FGameplayTag();
}

bool FDAWeaponRules::FindDamageType(const FGameplayTagContainer& Tags, EDADamageType& OutType)
{
	for (const EDADamageType Type : {EDADamageType::Slash, EDADamageType::Pierce, EDADamageType::Blunt, EDADamageType::Arcane})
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
