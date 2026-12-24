// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemDataImport.h"
#include "DAGameplay.h"
#include "GameplayTagsManager.h"
#include "Items/DAItemDefinition.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

bool DAItemDataImport::ParseItemsJson(const FString& Json, TArray<FDAItemDataRow>& OutRows, FString& OutError)
{
	OutRows.Reset();
	TArray<FDAItemDataRow> Parsed;
	if (!FJsonObjectConverter::JsonArrayStringToUStruct(Json, &Parsed, 0, 0))
	{
		OutError = TEXT("Item data is not a JSON array of items.");
		return false;
	}
	for (FDAItemDataRow& Row : Parsed)
	{
		if (!Row.Id.IsNone())
		{
			OutRows.Add(MoveTemp(Row));
		}
	}
	return true;
}

TArray<FDAItemDataRow> DAItemDataImport::LoadProjectItems()
{
	// Items.json comes from the world-content converter; ItemsExploration.json is written by hand (finds and keepsakes).
	TArray<FDAItemDataRow> Rows;
	for (const TCHAR* FileName : {TEXT("Items.json"), TEXT("ItemsExploration.json")})
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data") / FileName;
		FString Json;
		if (!FFileHelper::LoadFileToString(Json, *Path))
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Item catalog: no world-content items at %s."), *Path);
			continue;
		}
		TArray<FDAItemDataRow> FileRows;
		FString Error;
		if (!ParseItemsJson(Json, FileRows, Error))
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Item catalog: %s: %s"), *Path, *Error);
			continue;
		}
		Rows.Append(MoveTemp(FileRows));
	}
	return Rows;
}

FDAWeaponStats DAItemDataImport::MakeWeaponStats(const FDAItemDataRow& Row)
{
	FDAWeaponStats Stats = FDAWeaponRules::MakePreset(Row.WeaponKind);
	const float Damage = FMath::Clamp(Row.DamageScale, 0.25f, 3.f);
	const float Speed = FMath::Clamp(Row.SpeedScale, 0.5f, 2.f);
	const float Reach = FMath::Clamp(Row.ReachScale, 0.5f, 2.f);
	FDADamageRules::SetWeaponTypes(Stats, FDADamageTypeSettings::Get(), Row.DamageType);
	if (Row.MinorDamageShare >= 0.f)
	{
		Stats.MinorDamageType = Row.MinorDamageType;
		Stats.MinorDamageShare = Row.MinorDamageType == Row.DamageType ? 0.f : FMath::Min(Row.MinorDamageShare, FDAWeaponStats::MaxMinorDamageShare);
	}
	Stats.BaseDamage *= Damage;
	Stats.HitDelay = FMath::Max(0.05f, Stats.HitDelay * Speed);
	Stats.SwingDuration = FMath::Max(Stats.HitDelay, Stats.SwingDuration * Speed);
	Stats.StaminaCost *= Speed;
	Stats.Reach = FMath::Max(50.f, Stats.Reach * Reach);
	return Stats;
}

UDAItemDefinition* DAItemDataImport::CreateItem(const FDAItemDataRow& Row, UObject* Outer)
{
	if (Row.Id.IsNone() || !Outer)
	{
		return nullptr;
	}
	UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Outer, Row.Id, RF_Transient);
	Def->DisplayName = FText::FromString(Row.Name);
	Def->Description = FText::FromString(Row.Description);
	Def->MaxStack = FMath::Max(1, Row.MaxStack);
	Def->Weight = FMath::Max(0.f, Row.Weight);
	UGameplayTagsManager& Tags = UGameplayTagsManager::Get();
	for (const FString& TagName : Row.Tags)
	{
		const FGameplayTag Tag = Tags.RequestGameplayTag(FName(*TagName), /*ErrorIfNotFound*/ false);
		if (Tag.IsValid())
		{
			Def->ItemTags.AddTag(Tag);
		}
		else
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Item %s: unknown tag %s skipped."), *Row.Id.ToString(), *TagName);
		}
	}
	if (!Row.EquipSlot.IsEmpty())
	{
		Def->EquipSlot = Tags.RequestGameplayTag(FName(*Row.EquipSlot), /*ErrorIfNotFound*/ false);
	}
	Def->bIsWeapon = Row.WeaponKind != EDAWeaponKind::Unarmed && Def->EquipSlot.IsValid();
	if (Def->bIsWeapon)
	{
		Def->Weapon = MakeWeaponStats(Row);
	}
	Def->Consumable = FDAConsumables::MakePreset(Row.Id, Def->ItemTags, Def->Weight);
	Def->ArmourClass = Row.ArmourClass;
	Def->Resistances = Row.Resistances;
	Def->SpoilsAfterWorldHours = FMath::Max(0.f, Row.SpoilHours);
	return Def;
}
