// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DADamageTypes.h"
#include "Combat/DACombatSettings.h"
#include "Combat/DADamageTableSubsystem.h"
#include "DAGameplay.h"
#include "Engine/Engine.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemTypes.h"

namespace DADamageTypesPrivate
{
	TSoftObjectPtr<UDataTable> TableAt(const TCHAR* Path)
	{
		return TSoftObjectPtr<UDataTable>(FSoftObjectPath(Path));
	}

	template <typename RowType>
	bool HoldsRows(const UDataTable* Table)
	{
		if (!Table)
		{
			return false;
		}
		if (Table->GetRowStruct() && Table->GetRowStruct()->IsChildOf(RowType::StaticStruct()))
		{
			return true;
		}
		UE_LOG(LogDAGameplay, Warning, TEXT("Damage table %s does not hold rows of type %s and is ignored."), *Table->GetPathName(), *RowType::StaticStruct()->GetName());
		return false;
	}

	/** Reads rows named after the values of an enum. */
	template <typename RowType, typename KeyType, typename ValueType>
	void ReadByEnum(const UDataTable* Table, TMap<KeyType, ValueType>& Out, TFunctionRef<TOptional<KeyType>(FName)> FindKey)
	{
		if (!HoldsRows<RowType>(Table))
		{
			return;
		}
		Table->ForeachRow<RowType>(TEXT("Damage tables"), [Table, &Out, &FindKey](const FName& RowName, const RowType& Row)
		{
			if (const TOptional<KeyType> Key = FindKey(RowName))
			{
				Out.Add(Key.GetValue(), Row);
			}
			else
			{
				UE_LOG(LogDAGameplay, Warning, TEXT("Damage table %s: nothing is called '%s', row ignored."), *Table->GetPathName(), *RowName.ToString());
			}
		});
	}

	template <typename KeyType>
	TOptional<KeyType> EnumByName(FName RowName)
	{
		const int64 Value = StaticEnum<KeyType>()->GetValueByNameString(RowName.ToString());
		return Value == INDEX_NONE ? TOptional<KeyType>() : TOptional<KeyType>(static_cast<KeyType>(Value));
	}

	TOptional<EDAArmourClass> ArmourByName(FName RowName)
	{
		// A table row can't be called None.
		static const FName Bare(TEXT("Bare"));
		return RowName == Bare ? TOptional<EDAArmourClass>(EDAArmourClass::None) : EnumByName<EDAArmourClass>(RowName);
	}
}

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
	// Made from Data/Combat/*.csv by scripts/editor/build_damage_tables.py. The numbers below are the same as in those files.
	using DADamageTypesPrivate::TableAt;
	TypeTable = TableAt(TEXT("/Game/DarkAge/Combat/DT_DamageTypes.DT_DamageTypes"));
	ArmourTable = TableAt(TEXT("/Game/DarkAge/Combat/DT_ArmourResistances.DT_ArmourResistances"));
	BodyTable = TableAt(TEXT("/Game/DarkAge/Combat/DT_BodyResistances.DT_BodyResistances"));
	CreatureTable = TableAt(TEXT("/Game/DarkAge/Combat/DT_CreatureResistances.DT_CreatureResistances"));

	auto AddType = [this](EDADamageType Type, EDADamageType Minor, float Share)
	{
		FDADamageTypeRow& Row = Types.Add(Type);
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
		ArmourResistances.Add(Armour, Resistances);
	};
	//                                                                Slash  Pierce  Blunt  Arcane  Fire   Cold    Rot
	AddArmour(EDAArmourClass::None,    FDADamageResistances::Make(-15.f,   0.f,  10.f,   0.f,   0.f, -10.f,   0.f));
	AddArmour(EDAArmourClass::Cloth,   FDADamageResistances::Make(-10.f,  -5.f,   5.f,   0.f, -10.f,  20.f,   5.f));
	AddArmour(EDAArmourClass::Leather, FDADamageResistances::Make(  0.f, -10.f,   0.f,   0.f,  10.f,  15.f,  10.f));
	AddArmour(EDAArmourClass::Mail,    FDADamageResistances::Make( 30.f,   0.f, -10.f,   0.f,   5.f,  -5.f,  10.f));
	AddArmour(EDAArmourClass::Plate,   FDADamageResistances::Make( 50.f,  30.f, -20.f,   0.f,  10.f, -15.f,  20.f));

	// Flesh burns and festers (cuts and cold are bare skin's business, above). Fur is warm and catches fire. Points pass between
	// bare bones, weight breaks them, and there is nothing on them to rot or freeze. Wood splits under an edge but has nothing
	// vital to stab.
	//                                                                     Slash  Pierce  Blunt  Arcane  Fire   Cold    Rot
	BodyResistances.Add(EDABodySurface::Flesh, FDADamageResistances::Make(  0.f,   0.f,   0.f,   0.f, -10.f,   0.f, -10.f));
	BodyResistances.Add(EDABodySurface::Hide,  FDADamageResistances::Make(  0.f,   0.f,   0.f,   0.f, -15.f,  20.f,   0.f));
	BodyResistances.Add(EDABodySurface::Bone,  FDADamageResistances::Make( 20.f,  50.f, -25.f,   0.f,   0.f,  60.f,  75.f));
	BodyResistances.Add(EDABodySurface::Wood,  FDADamageResistances::Make(-10.f,  25.f,  20.f,   0.f, -10.f,   0.f,  10.f));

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
		CreatureResistances.Add(FName(Creature), Resistances);
	};
	// On top of the body. Fire drives the Rootrot down and edges cut roots; it has nothing to fear from rot.
	//                                                                     Slash  Pierce  Blunt  Arcane  Fire   Cold    Rot
	AddCreature(TEXT("Rootrot"),              FDADamageResistances::Make(-10.f,  15.f,   0.f,   0.f, -40.f,   0.f,  75.f));
	AddCreature(TEXT("Undead"),               FDADamageResistances::Make(  0.f,  25.f,   0.f,   0.f, -20.f,  50.f,  50.f));
	// Their bones say the rest, so these replace the Undead row with little or nothing.
	AddCreature(TEXT("Enemy_Skeleton"),       FDADamageResistances::Make( 15.f,   0.f, -10.f,   0.f,   0.f,   0.f,   0.f));
	AddCreature(TEXT("Enemy_Barrow_Warrior"), FDADamageResistances::Make(  0.f,   0.f,   0.f,   0.f,   0.f,   0.f,   0.f));
	AddCreature(TEXT("Boss_BarrowWight"),     FDADamageResistances::Make( 10.f,  35.f, -10.f,   0.f, -15.f,  75.f,  70.f));
	// He walks out of his own fires.
	AddCreature(TEXT("Boss_PyreWarden"),      FDADamageResistances::Make(  0.f,   0.f,   0.f,   0.f,  70.f, -20.f,   0.f));
}

const FDADamageTypeSettings& FDADamageTypeSettings::Get()
{
	UDADamageTableSubsystem* Tables = GEngine ? GEngine->GetEngineSubsystem<UDADamageTableSubsystem>() : nullptr;
	return Tables ? Tables->GetSettings() : GetDefault<UDACombatSettings>()->DamageTypes;
}

void FDADamageTypeSettings::ReadTables(const UDataTable* TypeRows, const UDataTable* ArmourRows, const UDataTable* BodyRows, const UDataTable* CreatureRows)
{
	using namespace DADamageTypesPrivate;
	ReadByEnum<FDADamageTypeRow, EDADamageType>(TypeRows, Types, &EnumByName<EDADamageType>);
	ReadByEnum<FDAResistanceRow, EDAArmourClass>(ArmourRows, ArmourResistances, &ArmourByName);
	ReadByEnum<FDAResistanceRow, EDABodySurface>(BodyRows, BodyResistances, &EnumByName<EDABodySurface>);
	if (HoldsRows<FDAResistanceRow>(CreatureRows))
	{
		CreatureResistances.Reset();
		CreatureRows->ForeachRow<FDAResistanceRow>(TEXT("Damage tables"), [this](const FName& RowName, const FDAResistanceRow& Row)
		{
			CreatureResistances.Add(RowName, Row);
		});
	}
}

const FDADamageTypeRow* FDADamageTypeSettings::FindType(EDADamageType Type) const
{
	return Types.Find(Type);
}

const FDAWeaponDamageRow* FDADamageTypeSettings::FindWeapon(EDAWeaponKind Kind) const
{
	return Weapons.FindByPredicate([Kind](const FDAWeaponDamageRow& Row) { return Row.Kind == Kind; });
}

FDADamageResistances FDADamageTypeSettings::GetArmour(EDAArmourClass Armour) const
{
	return ArmourResistances.FindRef(Armour);
}

FDADamageResistances FDADamageTypeSettings::GetBody(EDABodySurface Body) const
{
	return bBodiesResist ? BodyResistances.FindRef(Body) : FDADamageResistances();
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

FDADamageResistances FDADamageRules::CreatureResistances(EDAArmourClass Armour, EDABodySurface Body, TConstArrayView<FName> Names,
	const FDADamageResistances& Own, const FDADamageTypeSettings& Settings)
{
	FDADamageResistances Out = Settings.GetArmour(Armour);
	Out.Add(Settings.GetBody(Body));
	Out.Add(Own);
	for (const FName Name : Names)
	{
		const FDADamageResistances* Found = Name.IsNone() ? nullptr : Settings.CreatureResistances.Find(Name);
		if (Found)
		{
			Out.Add(*Found);
			break;
		}
	}
	return Out;
}
