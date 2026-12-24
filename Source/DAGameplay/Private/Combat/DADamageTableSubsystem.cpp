// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DADamageTableSubsystem.h"
#include "Combat/DACombatSettings.h"
#include "DAGameplay.h"
#include "Engine/DataTable.h"
#include "Misc/PackageName.h"

void UDADamageTableSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if WITH_EDITOR
	SettingsHandle = GetMutableDefault<UDACombatSettings>()->OnSettingChanged().AddWeakLambda(this,
		[this](UObject*, FPropertyChangedEvent&) { MarkStale(); });
#endif
}

void UDADamageTableSubsystem::Deinitialize()
{
#if WITH_EDITOR
	if (UObjectInitialized())
	{
		GetMutableDefault<UDACombatSettings>()->OnSettingChanged().Remove(SettingsHandle);
	}
#endif
	StopWatching();
	Super::Deinitialize();
}

const FDADamageTypeSettings& UDADamageTableSubsystem::GetSettings()
{
	if (bStale)
	{
		Reload();
	}
	return Current;
}

void UDADamageTableSubsystem::Reload()
{
	// First, so that nothing the loads set off can come back here.
	bStale = false;
	StopWatching();
	Current = GetDefault<UDACombatSettings>()->DamageTypes;
	const UDataTable* Types = LoadTable(Current.TypeTable);
	const UDataTable* Armour = LoadTable(Current.ArmourTable);
	const UDataTable* Bodies = LoadTable(Current.BodyTable);
	const UDataTable* Creatures = LoadTable(Current.CreatureTable);
	Current.ReadTables(Types, Armour, Bodies, Creatures);
}

const UDataTable* UDADamageTableSubsystem::LoadTable(const TSoftObjectPtr<UDataTable>& Path)
{
	if (Path.IsNull())
	{
		return nullptr;
	}
	// Asked first because loading a missing asset logs an error. Until the tables are made, the starting numbers stand.
	if (!Path.IsValid() && !FPackageName::DoesPackageExist(Path.GetLongPackageName()))
	{
		UE_LOG(LogDAGameplay, Log, TEXT("No damage table at %s: using the starting numbers."), *Path.ToString());
		return nullptr;
	}
	UDataTable* Table = Path.LoadSynchronous();
	if (Table)
	{
		LoadedTables.Add(Table);
		Table->OnDataTableChanged().AddUObject(this, &UDADamageTableSubsystem::MarkStale);
	}
	return Table;
}

void UDADamageTableSubsystem::StopWatching()
{
	for (UDataTable* Table : LoadedTables)
	{
		if (Table)
		{
			Table->OnDataTableChanged().RemoveAll(this);
		}
	}
	LoadedTables.Reset();
}
