// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The enemies drawn from the world lore: Rootrot beasts and roots, an outlaw and a deserter per power, the bosses and
// their trophies, the loot items they name, and the spawn tables built from them. Pure: no world or actor.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Encounters.Lore;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Boss/DABossDefinition.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Enemies/DASpawnTable.h"
#include "Items/DAItemDataImport.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DAItemTags.h"
#include "Items/DARecipeDefinition.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DALoreEnemyTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Every item ID a loot table may name: code presets plus the world pack's Items.json. */
	TSet<FName> KnownItemIds()
	{
		TSet<FName> Ids(DAItemPresets::GetItemIds());
		for (const FDAItemDataRow& Row : DAItemDataImport::LoadProjectItems())
		{
			Ids.Add(Row.Id);
		}
		return Ids;
	}

	bool Drops(const FDALootTable& Table, FName ItemId)
	{
		return Table.Entries.ContainsByPredicate([ItemId](const FDALootEntry& Entry) { return Entry.Item.GetItemId() == ItemId; });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoreIdsUniqueTest, "DA.Encounters.Lore.IdsUniqueAndBuild", DALoreEnemyTests::Flags)
bool FDALoreIdsUniqueTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Ids = DAEnemyPresets::GetAllIds();
	TSet<FName> Seen;
	for (const FName Id : Ids)
	{
		TestFalse(*FString::Printf(TEXT("%s listed once"), *Id.ToString()), Seen.Contains(Id));
		Seen.Add(Id);
		TStrongObjectPtr<UDAEnemyDefinition> Def(DAEnemyPresets::Create(Id, GetTransientPackage()));
		if (!TestNotNull(*FString::Printf(TEXT("%s builds"), *Id.ToString()), Def.Get()))
		{
			continue;
		}
		TestFalse(*FString::Printf(TEXT("%s has a display name"), *Id.ToString()), Def->DisplayName.IsEmpty());
		TestTrue(*FString::Printf(TEXT("%s has a faction"), *Id.ToString()), !Def->Faction.IsNone() || Id == FName(TEXT("Enemy_Soldier")));
	}
	// 12 starter presets (with the fox and the horse) + 9 Rootrot + 20 outlaws/deserters + 2 barrow dead + 5 lore bosses.
	TestEqual(TEXT("Preset count"), Ids.Num(), 48);
	TestNull(TEXT("Unknown ID builds nothing"), DAEnemyPresets::Create(TEXT("Enemy_NotAThing"), GetTransientPackage()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoreOutlawsTest, "DA.Encounters.Lore.EveryPowerHasOutlawAndDeserter", DALoreEnemyTests::Flags)
bool FDALoreOutlawsTest::RunTest(const FString& Parameters)
{
	const TArray<FName>& Powers = DAEnemyPresets::GetPowerFactionIds();
	TestEqual(TEXT("Ten powers"), Powers.Num(), 10);
	for (const FName Power : Powers)
	{
		const TArray<FName> Ids = DAEnemyPresets::GetOutlawIds(Power);
		if (!TestEqual(*FString::Printf(TEXT("%s has an outlaw and a deserter"), *Power.ToString()), Ids.Num(), 2))
		{
			continue;
		}
		TestTrue(TEXT("Outlaw first"), Ids[0].ToString().StartsWith(TEXT("Enemy_Outlaw_")));
		TestTrue(TEXT("Deserter second"), Ids[1].ToString().StartsWith(TEXT("Enemy_Deserter_")));
		const UDAEnemyDefinition* Outlaw = DAEnemyPresets::FindPreset(Ids[0]);
		const UDAEnemyDefinition* Deserter = DAEnemyPresets::FindPreset(Ids[1]);
		if (!TestNotNull(TEXT("Outlaw preset"), Outlaw) || !TestNotNull(TEXT("Deserter preset"), Deserter))
		{
			continue;
		}
		for (const UDAEnemyDefinition* Def : {Outlaw, Deserter})
		{
			const FString Name = Def->GetEnemyId().ToString();
			TestEqual(*FString::Printf(TEXT("%s fights as an outlaw"), *Name), Def->Faction, DAEnemyPresets::OutlawFaction);
			TestEqual(*FString::Printf(TEXT("%s remembers its power"), *Name), Def->OriginFaction, Power);
			TestFalse(*FString::Printf(TEXT("%s is a person, not an animal"), *Name), Def->IsAnimal());
			TestFalse(*FString::Printf(TEXT("%s is not Rootrot"), *Name), Def->bRootrotTouched);
			TestFalse(*FString::Printf(TEXT("%s has lore"), *Name), Def->Description.IsEmpty());
			TestFalse(*FString::Printf(TEXT("%s drops something"), *Name), Def->Loot.Entries.IsEmpty());
			TestTrue(*FString::Printf(TEXT("%s has two attacks"), *Name), Def->Attacks.Num() == 2);
		}
		TestTrue(*FString::Printf(TEXT("%s deserter is at least as tough"), *Power.ToString()),
			Deserter->Level >= Outlaw->Level && Deserter->MaxHealth >= Outlaw->MaxHealth - 30.f);
	}
	TestEqual(TEXT("Unknown power has none"), DAEnemyPresets::GetOutlawIds(TEXT("Faction_Nobody")).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoreRootrotTest, "DA.Encounters.Lore.RootrotIsBlighted", DALoreEnemyTests::Flags)
bool FDALoreRootrotTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Ids = DAEnemyPresets::GetRootrotIds();
	TestTrue(TEXT("A real roster"), Ids.Num() >= 8);
	int32 Beasts = 0;
	for (const FName Id : Ids)
	{
		const UDAEnemyDefinition* Def = DAEnemyPresets::FindPreset(Id);
		if (!TestNotNull(*Id.ToString(), Def))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s is Rootrot-touched"), *Id.ToString()), Def->bRootrotTouched);
		TestEqual(*FString::Printf(TEXT("%s is of the Rootrot"), *Id.ToString()), Def->Faction, DAEnemyPresets::RootrotFaction);
		TestEqual(*FString::Printf(TEXT("%s carries no coin worth the name"), *Id.ToString()), Def->Loot.MaxCoins <= 10, true);
		if (Def->IsAnimal())
		{
			++Beasts;
			const FDALootTable& Yield = Def->Animal.ButcheryYield;
			TestTrue(*FString::Printf(TEXT("%s is hostile, not shy"), *Id.ToString()), Def->Animal.Temperament == EDAAnimalTemperament::Aggressive);
			TestTrue(*FString::Printf(TEXT("%s yields grey-veined meat"), *Id.ToString()), DALoreEnemyTests::Drops(Yield, TEXT("Item_BlightedMeat")));
			TestFalse(*FString::Printf(TEXT("%s never yields good meat"), *Id.ToString()), DALoreEnemyTests::Drops(Yield, TEXT("Item_RawMeat")));
		}
		else
		{
			TestTrue(*FString::Printf(TEXT("%s drops pale root"), *Id.ToString()), DALoreEnemyTests::Drops(Def->Loot, TEXT("Item_PaleRoot")));
		}
	}
	TestTrue(TEXT("Rootrot beasts exist"), Beasts >= 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoreBossesTest, "DA.Encounters.Lore.BossesHavePhasesAndTrophies", DALoreEnemyTests::Flags)
bool FDALoreBossesTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Bosses = DAEnemyPresets::GetBossIds();
	TestTrue(TEXT("The Warlord and at least two new bosses"), Bosses.Num() >= 3);
	TestEqual(TEXT("Warlord first"), Bosses[0], FName(TEXT("Boss_Warlord")));
	const TSet<FName> PresetItems(DAItemPresets::GetItemIds());
	TStrongObjectPtr<UPackage> Package(NewObject<UPackage>(nullptr, TEXT("/Temp/DALoreBossTrophies"), RF_Transient));
	for (const FName Id : Bosses)
	{
		const UDABossDefinition* Boss = Cast<UDABossDefinition>(DAEnemyPresets::FindPreset(Id));
		if (!TestNotNull(*FString::Printf(TEXT("%s is a boss definition"), *Id.ToString()), Boss))
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s phases valid"), *Id.ToString()), FDABossPhaseRules::Validate(Boss->Phases, Boss->Attacks.Num()), FString());
		TestTrue(*FString::Printf(TEXT("%s has at least three phases"), *Id.ToString()), Boss->Phases.Num() >= 3);
		TestTrue(*FString::Printf(TEXT("%s opens with fewer attacks than it ends with"), *Id.ToString()),
			Boss->Phases[0].AttackIndices.Num() < Boss->Phases.Last().AttackIndices.Num());
		TestTrue(*FString::Printf(TEXT("%s uses every attack by the last phase"), *Id.ToString()), Boss->Phases.Last().AttackIndices.Num() == Boss->Attacks.Num());

		const FName Trophy = DAEnemyPresets::GetTrophyItemId(Id);
		if (!TestFalse(*FString::Printf(TEXT("%s has a trophy"), *Id.ToString()), Trophy.IsNone()))
		{
			continue;
		}
		const FDALootEntry* Entry = Boss->Loot.Entries.FindByPredicate([Trophy](const FDALootEntry& E) { return E.Item.GetItemId() == Trophy; });
		if (TestNotNull(*FString::Printf(TEXT("%s drops %s"), *Id.ToString(), *Trophy.ToString()), Entry))
		{
			TestEqual(TEXT("Trophy always drops"), Entry->ChanceBasisPoints, 10000);
			TestEqual(TEXT("Exactly one trophy"), FMath::Max(Entry->Item.Count, Entry->MaxCount), 1);
		}
		// The trophy is a real DAItem before any asset exists, so it never drops into the "unknown item" warning.
		TestTrue(*FString::Printf(TEXT("%s is a DAItem preset"), *Trophy.ToString()), PresetItems.Contains(Trophy));
		const UDAItemDefinition* Item = DAItemPresets::CreateItem(Trophy, Package.Get());
		if (TestNotNull(*FString::Printf(TEXT("%s builds"), *Trophy.ToString()), Item))
		{
			TestTrue(*FString::Printf(TEXT("%s is tagged a trophy"), *Trophy.ToString()), Item->ItemTags.HasTagExact(DAItemTags::Item_Trophy));
		}
	}
	TestEqual(TEXT("Warlord banner is the trophy constant"), DAEnemyPresets::GetTrophyItemId(TEXT("Boss_Warlord")), DAEnemyPresets::BossTrophyItemId);
	TestTrue(TEXT("Not a boss, no trophy"), DAEnemyPresets::GetTrophyItemId(TEXT("Enemy_Wolf")).IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoreLootItemsTest, "DA.Encounters.Lore.LootNamesKnownItems", DALoreEnemyTests::Flags)
bool FDALoreLootItemsTest::RunTest(const FString& Parameters)
{
	const TSet<FName> Known = DALoreEnemyTests::KnownItemIds();
	if (!TestTrue(TEXT("Items.json loaded with the presets"), Known.Num() > 590))
	{
		return false;
	}
	for (const FName Id : DAEnemyPresets::GetAllIds())
	{
		const UDAEnemyDefinition* Def = DAEnemyPresets::FindPreset(Id);
		if (!Def)
		{
			continue;
		}
		for (const FDALootTable* Table : {&Def->Loot, &Def->Animal.ButcheryYield})
		{
			for (const FDALootEntry& Entry : Table->Entries)
			{
				TestTrue(*FString::Printf(TEXT("%s drops a known item: %s"), *Id.ToString(), *Entry.Item.GetItemId().ToString()), Known.Contains(Entry.Item.GetItemId()));
				TestTrue(TEXT("Chance in range"), Entry.ChanceBasisPoints > 0 && Entry.ChanceBasisPoints <= 10000);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoreSpawnTablesTest, "DA.Encounters.Lore.SpawnTables", DALoreEnemyTests::Flags)
bool FDALoreSpawnTablesTest::RunTest(const FString& Parameters)
{
	auto CheckTable = [this](const UDASpawnTable* Table, const TCHAR* What)
	{
		if (!TestNotNull(What, Table))
		{
			return;
		}
		TestFalse(*FString::Printf(TEXT("%s has entries"), What), Table->Entries.IsEmpty());
		for (const FDASpawnEntry& Entry : Table->Entries)
		{
			TestNotNull(*FString::Printf(TEXT("%s: %s is a preset"), What, *Entry.GetEnemyId().ToString()), DAEnemyPresets::FindPreset(Entry.GetEnemyId()));
			TestTrue(*FString::Printf(TEXT("%s: counts ordered"), What), Entry.MinCount <= Entry.MaxCount);
		}
		TArray<FDASpawnSlot> A, B;
		FDASpawnPlanner::Plan(Table->Entries, 3000.f, Table->MinSpacing, 11, A);
		FDASpawnPlanner::Plan(Table->Entries, 3000.f, Table->MinSpacing, 11, B);
		TestEqual(*FString::Printf(TEXT("%s: seeded layout"), What), A.Num(), B.Num());
		TestTrue(*FString::Printf(TEXT("%s: spawns something"), What), A.Num() > 0);
	};

	CheckTable(DAEnemyPresets::CreateRootrotTable(GetTransientPackage()), TEXT("Rootrot"));
	for (const FName Power : DAEnemyPresets::GetPowerFactionIds())
	{
		CheckTable(DAEnemyPresets::CreateOutlawCampTable(Power, GetTransientPackage()), *FString::Printf(TEXT("Camp %s"), *Power.ToString()));
	}
	TestNull(TEXT("No camp for an unknown power"), DAEnemyPresets::CreateOutlawCampTable(TEXT("Faction_Nobody"), GetTransientPackage()));

	for (const FName Boss : DAEnemyPresets::GetBossIds())
	{
		const UDASpawnTable* Lair = DAEnemyPresets::CreateBossLairTable(Boss, GetTransientPackage());
		CheckTable(Lair, *FString::Printf(TEXT("Lair %s"), *Boss.ToString()));
		if (Lair)
		{
			int32 BossEntries = 0;
			for (const FDASpawnEntry& Entry : Lair->Entries)
			{
				if (Entry.GetEnemyId() == Boss)
				{
					++BossEntries;
					TestTrue(TEXT("Exactly one boss alive"), Entry.MinCount == 1 && Entry.MaxCount == 1);
					TestTrue(TEXT("Boss respawn is long"), Entry.RespawnSeconds >= 900.f);
				}
				else
				{
					TestFalse(TEXT("Only one boss per lair"), DAEnemyPresets::GetBossIds().Contains(Entry.GetEnemyId()));
				}
			}
			TestEqual(TEXT("The boss is in its lair"), BossEntries, 1);
		}
	}
	TestNull(TEXT("No lair for a non-boss"), DAEnemyPresets::CreateBossLairTable(TEXT("Enemy_Wolf"), GetTransientPackage()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoreItemsTest, "DA.Encounters.Lore.RootrotItemsAndRecipe", DALoreEnemyTests::Flags)
bool FDALoreItemsTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UPackage> Package(NewObject<UPackage>(nullptr, TEXT("/Temp/DALoreItems"), RF_Transient));
	const UDAItemDefinition* Banner = DAItemPresets::CreateItem(TEXT("Item_WarlordBanner"), Package.Get());
	if (TestNotNull(TEXT("Item_WarlordBanner exists"), Banner))
	{
		TestEqual(TEXT("One banner a stack"), Banner->MaxStack, 1);
		TestFalse(TEXT("Banner is not a weapon"), Banner->bIsWeapon);
	}
	const UDAItemDefinition* Root = DAItemPresets::CreateItem(TEXT("Item_PaleRoot"), Package.Get());
	if (TestNotNull(TEXT("Item_PaleRoot exists"), Root))
	{
		TestTrue(TEXT("Pale root is Rootrot matter"), Root->ItemTags.HasTagExact(DAItemTags::Item_Material_Rootrot));
	}
	const UDAItemDefinition* Meat = DAItemPresets::CreateItem(TEXT("Item_BlightedMeat"), Package.Get());
	if (TestNotNull(TEXT("Item_BlightedMeat exists"), Meat))
	{
		TestTrue(TEXT("Grey-veined meat counts as spoiled"), Meat->ItemTags.HasTagExact(DAItemTags::Item_Spoiled));
		TestFalse(TEXT("Grey-veined meat is not food"), Meat->ItemTags.HasTag(DAItemTags::Item_Food));
	}
	for (const TCHAR* Weapon : {TEXT("Item_GraftingKnife"), TEXT("Item_RootHook")})
	{
		const UDAItemDefinition* Def = DAItemPresets::CreateItem(Weapon, Package.Get());
		if (TestNotNull(Weapon, Def))
		{
			TestTrue(*FString::Printf(TEXT("%s is a weapon"), Weapon), Def->bIsWeapon);
		}
	}
	const UDARecipeDefinition* Tan = DAItemPresets::CreateRecipe(TEXT("Recipe_TanBlightedHide"), Package.Get());
	if (TestNotNull(TEXT("Recipe_TanBlightedHide exists"), Tan))
	{
		TestTrue(TEXT("Well formed"), Tan->IsWellFormed());
		TestTrue(TEXT("Salt is what makes a grey hide usable"), Tan->Inputs.ContainsByPredicate([](const FDAItemAmount& A) { return A.GetItemId() == FName(TEXT("Item_Salt")); }));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoreBuiltInTablesTest, "DA.Encounters.Lore.StarterTablePicker", DALoreEnemyTests::Flags)
bool FDALoreBuiltInTablesTest::RunTest(const FString& Parameters)
{
	UObject* Outer = GetTransientPackage();
	const FName Power(TEXT("Faction_LastWard"));
	const FName Boss(TEXT("Boss_SealEater"));
	TestNotNull(TEXT("Wilds"), DAEnemyPresets::CreateStarterTable(EDAStarterSpawnTable::Wilds, NAME_None, NAME_None, Outer));
	TestNotNull(TEXT("Hunting grounds"), DAEnemyPresets::CreateStarterTable(EDAStarterSpawnTable::HuntingGrounds, NAME_None, NAME_None, Outer));
	TestNotNull(TEXT("Uplands"), DAEnemyPresets::CreateStarterTable(EDAStarterSpawnTable::Uplands, NAME_None, NAME_None, Outer));
	TestNotNull(TEXT("Wild herds"), DAEnemyPresets::CreateStarterTable(EDAStarterSpawnTable::WildHerds, NAME_None, NAME_None, Outer));
	TestNotNull(TEXT("Rootrot"), DAEnemyPresets::CreateStarterTable(EDAStarterSpawnTable::Rootrot, NAME_None, NAME_None, Outer));

	const UDASpawnTable* Camp = DAEnemyPresets::CreateStarterTable(EDAStarterSpawnTable::OutlawCamp, Power, Boss, Outer);
	if (TestNotNull(TEXT("Outlaw camp for a known power"), Camp))
	{
		TestTrue(TEXT("Camp holds that power's outlaws"), Camp->Entries.ContainsByPredicate([](const FDASpawnEntry& E) { return E.GetEnemyId() == FName(TEXT("Enemy_Outlaw_LastWard")); }));
	}
	TestNull(TEXT("Outlaw camp needs a faction"), DAEnemyPresets::CreateStarterTable(EDAStarterSpawnTable::OutlawCamp, NAME_None, Boss, Outer));

	const UDASpawnTable* Lair = DAEnemyPresets::CreateStarterTable(EDAStarterSpawnTable::BossLair, Power, Boss, Outer);
	if (TestNotNull(TEXT("Boss lair for a known boss"), Lair))
	{
		TestTrue(TEXT("Lair holds the boss"), Lair->Entries.ContainsByPredicate([Boss](const FDASpawnEntry& E) { return E.GetEnemyId() == Boss; }));
	}
	TestNull(TEXT("Boss lair needs a boss"), DAEnemyPresets::CreateStarterTable(EDAStarterSpawnTable::BossLair, Power, NAME_None, Outer));
	return true;
}

#endif
