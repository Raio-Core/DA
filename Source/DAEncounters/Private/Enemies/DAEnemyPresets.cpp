// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemyPresets.h"
#include "Boss/DABossDefinition.h"
#include "Engine/AssetManager.h"
#include "Enemies/DAEnemyCombatWeight.h"
#include "Enemies/DAEnemyDamageTypes.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyLorePresets.h"
#include "Enemies/DAEnemyPresetBuilders.h"
#include "Enemies/DASpawnTable.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"

namespace DAEnemyPresets
{
	const FName BossTrophyItemId(TEXT("Item_WarlordBanner"));

	namespace
	{
		using namespace DAEnemyPresetBuilders;

		const FName Wolf(TEXT("Enemy_Wolf"));
		const FName Bandit(TEXT("Enemy_Bandit"));
		const FName Skeleton(TEXT("Enemy_Skeleton"));
		const FName Brute(TEXT("Enemy_Brute"));
		const FName Warlord(TEXT("Boss_Warlord"));
		const FName Deer(TEXT("Animal_Deer"));
		const FName Hare(TEXT("Animal_Hare"));
		const FName Boar(TEXT("Animal_Boar"));
		const FName Bear(TEXT("Animal_Bear"));
		const FName Fox(TEXT("Animal_Fox"));
		const FName Horse(TEXT("Animal_Horse"));
		const FName Soldier(TEXT("Enemy_Soldier"));

		void Build(UDAEnemyDefinition& Def, FName Id)
		{
			if (Id == Wolf)
			{
				Fill(Def, TEXT("Wolf"), TEXT("Beasts"), 1, 45.f, 0.f, 650.f, 1, 6);
				Def.Aggro.AggroRadius = 1500.f;
				Def.Attacks.Add(MakeAttack(TEXT("Bite"), EDAAttackShapeKind::Cone, 170.f, 8.f, 0.6f, 0.6f, 1.2f, 160.f, 0.f, 70.f));
				Def.Attacks.Add(MakeAttack(TEXT("Lunge"), EDAAttackShapeKind::Line, 450.f, 11.f, 0.8f, 0.9f, 4.f, 450.f, 220.f, 90.f, 160.f));
				// Wolves hunt people, but they are still animals: no coin, a pelt and some meat.
				MakeAnimal(Def, EDAAnimalTemperament::Aggressive, EDAArmourClass::Leather,
					{Yield(TEXT("Item_Fur"), 1, 1), Yield(TEXT("Item_RawMeat"), 1, 2), Yield(TEXT("Item_Bone"), 1, 2), Yield(TEXT("Item_Sinew"), 1, 1, 5000)});
				Def.Animal.HerdRadius = 0.f;
			}
			else if (Id == Deer)
			{
				Fill(Def, TEXT("Red Deer"), TEXT("Wildlife"), 1, 50.f, 0.f, 500.f, 0, 0);
				// Only fights if cornered: a hoof strike when a hunter is right on top of it.
				Def.Attacks.Add(MakeAttack(TEXT("Kick"), EDAAttackShapeKind::Cone, 150.f, 6.f, 0.6f, 0.8f, 3.f, 140.f, 0.f, 80.f));
				MakeAnimal(Def, EDAAnimalTemperament::Skittish, EDAArmourClass::Leather,
					{Yield(TEXT("Item_RawMeat"), 3, 5), Yield(TEXT("Item_Hide"), 1, 2), Yield(TEXT("Item_Bone"), 1, 2),
					 Yield(TEXT("Item_Sinew"), 1, 2), Yield(TEXT("Item_Antler"), 1, 2, 5000)});
				Def.Animal.StartleRadius = 1800.f;
				Def.Animal.FleeDistance = 4000.f;
				Def.Animal.FleeSpeed = 800.f;
				Def.Animal.HerdRadius = 2500.f;
			}
			else if (Id == Hare)
			{
				Fill(Def, TEXT("Hare"), TEXT("Wildlife"), 1, 12.f, 0.f, 400.f, 0, 0);
				Def.Attacks.Add(MakeAttack(TEXT("Scratch"), EDAAttackShapeKind::Cone, 100.f, 2.f, 0.6f, 0.6f, 3.f, 90.f, 0.f, 60.f));
				MakeAnimal(Def, EDAAnimalTemperament::Skittish, EDAArmourClass::None,
					{Yield(TEXT("Item_RawMeat"), 1, 1), Yield(TEXT("Item_Hide"), 1, 1, 4000)});
				Def.Animal.StartleRadius = 900.f;
				Def.Animal.FleeDistance = 2000.f;
				Def.Animal.FleeSpeed = 850.f;
				Def.Animal.HerdRadius = 0.f;
				Def.Animal.GrazeRadius = 400.f;
			}
			else if (Id == Fox)
			{
				Fill(Def, TEXT("Red Fox"), TEXT("Wildlife"), 1, 20.f, 0.f, 600.f, 0, 0);
				Def.Attacks.Add(MakeAttack(TEXT("Bite"), EDAAttackShapeKind::Cone, 120.f, 4.f, FDAEnemyAttack::MinWindupSeconds, 0.6f, 2.f, 110.f, 0.f, 60.f));
				MakeAnimal(Def, EDAAnimalTemperament::Skittish, EDAArmourClass::None,
					{Yield(TEXT("Item_Fur"), 1, 1), Yield(TEXT("Item_RawMeat"), 1, 1, 5000)});
				Def.Animal.StartleRadius = 1200.f;
				Def.Animal.FleeDistance = 3000.f;
				Def.Animal.FleeSpeed = 900.f;
				Def.Animal.HerdRadius = 0.f;
				Def.Animal.GrazeRadius = 800.f;
			}
			else if (Id == Horse)
			{
				// Never chases: ChaseSpeed only sets the grazing walk (35% of it, about 1.1 m/s, the pace of the walk clip).
				Fill(Def, TEXT("Wild Horse"), TEXT("Wildlife"), 2, 110.f, 0.f, 320.f, 0, 0);
				Def.Attacks.Add(MakeAttack(TEXT("Kick"), EDAAttackShapeKind::Cone, 200.f, 14.f, 0.6f, 0.9f, 3.f, 190.f, 0.f, 80.f));
				MakeAnimal(Def, EDAAnimalTemperament::Skittish, EDAArmourClass::Leather,
					{Yield(TEXT("Item_RawMeat"), 5, 7), Yield(TEXT("Item_Hide"), 2, 3), Yield(TEXT("Item_Bone"), 2, 3), Yield(TEXT("Item_Sinew"), 1, 2)});
				Def.Animal.StartleRadius = 2200.f;
				Def.Animal.FleeDistance = 6000.f;
				Def.Animal.FleeSpeed = 1200.f;
				Def.Animal.GrazeRadius = 1200.f;
				Def.Animal.GrazeStepSeconds = 9.f;
				Def.Animal.HerdRadius = 3500.f;
				Def.Animal.CarcassSeconds = 180.f;
			}
			else if (Id == Boar)
			{
				Fill(Def, TEXT("Wild Boar"), TEXT("Wildlife"), 2, 90.f, 0.f, 520.f, 0, 0);
				Def.Aggro.GiveUpSeconds = 8.f;
				Def.Attacks.Add(MakeAttack(TEXT("Gore"), EDAAttackShapeKind::Cone, 170.f, 12.f, 0.7f, 0.8f, 1.8f, 160.f, 0.f, 80.f));
				Def.Attacks.Add(MakeAttack(TEXT("Charge"), EDAAttackShapeKind::Line, 600.f, 16.f, 0.9f, 1.2f, 6.f, 600.f, 250.f, 90.f, 140.f));
				MakeAnimal(Def, EDAAnimalTemperament::Defensive, EDAArmourClass::Leather,
					{Yield(TEXT("Item_RawMeat"), 3, 4), Yield(TEXT("Item_Hide"), 1, 1), Yield(TEXT("Item_Bone"), 1, 2)});
				Def.Animal.FleeBelowHealth = 0.15f;
				Def.Animal.HerdRadius = 1500.f;
			}
			else if (Id == Bear)
			{
				Fill(Def, TEXT("Brown Bear"), TEXT("Wildlife"), 5, 320.f, 5.f, 560.f, 0, 0);
				Def.Aggro.GiveUpSeconds = 14.f;
				Def.Aggro.LeashRadius = 4000.f;
				Def.Attacks.Add(MakeAttack(TEXT("Maul"), EDAAttackShapeKind::Cone, 220.f, 22.f, 0.8f, 1.0f, 2.f, 200.f, 0.f, 100.f));
				Def.Attacks.Add(MakeAttack(TEXT("Rear and Slam"), EDAAttackShapeKind::Circle, 300.f, 30.f, 1.2f, 1.4f, 7.f, 260.f));
				MakeAnimal(Def, EDAAnimalTemperament::Defensive, EDAArmourClass::Mail,
					{Yield(TEXT("Item_RawMeat"), 6, 8), Yield(TEXT("Item_Fur"), 1, 2), Yield(TEXT("Item_Bone"), 2, 3), Yield(TEXT("Item_Sinew"), 1, 2)});
				Def.Animal.FleeBelowHealth = 0.1f;
				Def.Animal.HerdRadius = 0.f;
				Def.Animal.CarcassSeconds = 240.f;
			}
			else if (Id == Bandit)
			{
				Fill(Def, TEXT("Bandit"), TEXT("Bandits"), 2, 80.f, 0.f, 450.f, 8, 40);
				Def.Attacks.Add(MakeAttack(TEXT("Swing"), EDAAttackShapeKind::Cone, 210.f, 12.f, 0.8f, 0.9f, 1.5f, 190.f, 0.f, 100.f));
			}
			else if (Id == Soldier)
			{
				// A faction soldier fielded in a battle. Its faction is set per battle; it carries no coin, because
				// what a war pays is standing and ground, not a minted purse.
				Fill(Def, TEXT("Soldier"), NAME_None, 3, 120.f, 5.f, 470.f, 0, 0);
				Def.ArmourClass = EDAArmourClass::Mail;
				Def.Aggro.AggroRadius = 2500.f;
				Def.Aggro.LeashRadius = 5000.f;
				Def.Attacks.Add(MakeAttack(TEXT("Cut"), EDAAttackShapeKind::Cone, 220.f, 14.f, 0.7f, 0.8f, 1.4f, 200.f, 0.f, 100.f));
				Def.Attacks.Add(MakeAttack(TEXT("Thrust"), EDAAttackShapeKind::Line, 300.f, 16.f, 0.8f, 0.9f, 3.f, 280.f, 0.f, 90.f, 120.f));
			}
			else if (Id == Skeleton)
			{
				Fill(Def, TEXT("Skeleton"), TEXT("Undead"), 2, 60.f, 0.f, 380.f, 3, 20);
				Def.BodySurface = EDABodySurface::Bone;
				Def.Attacks.Add(MakeAttack(TEXT("Slash"), EDAAttackShapeKind::Cone, 230.f, 10.f, 0.9f, 1.0f, 1.8f, 210.f, 0.f, 140.f));
			}
			else if (Id == Brute)
			{
				Fill(Def, TEXT("Brute"), TEXT("Bandits"), 4, 220.f, 10.f, 400.f, 30, 120);
				Def.Aggro.GiveUpSeconds = 14.f;
				Def.Attacks.Add(MakeAttack(TEXT("Heavy Swing"), EDAAttackShapeKind::Cone, 260.f, 18.f, 0.9f, 1.1f, 2.f, 240.f, 0.f, 110.f));
				Def.Attacks.Add(MakeAttack(TEXT("Ground Slam"), EDAAttackShapeKind::Circle, 320.f, 25.f, 1.2f, 1.4f, 5.f, 300.f));
			}
			else if (Id == Warlord)
			{
				UDABossDefinition& Boss = static_cast<UDABossDefinition&>(Def);
				Fill(Boss, TEXT("The Hollow Warlord"), TEXT("Bandits"), 8, 700.f, 15.f, 480.f, 600, 1400);
				Boss.Aggro.AggroRadius = 2200.f;
				Boss.Aggro.LeashRadius = 4500.f;
				Boss.Aggro.GiveUpSeconds = 20.f;
				Boss.CorpseSeconds = 30.f;
				Boss.LootExclusiveSeconds = 30.f;
				Boss.MinContributionShare = 0.05f;
				Boss.Attacks.Add(MakeAttack(TEXT("Cleave"), EDAAttackShapeKind::Cone, 330.f, 25.f, 0.9f, 1.0f, 2.f, 300.f, 0.f, 120.f));
				Boss.Attacks.Add(MakeAttack(TEXT("Ground Slam"), EDAAttackShapeKind::Circle, 450.f, 35.f, 1.3f, 1.5f, 6.f, 400.f));
				Boss.Attacks.Add(MakeAttack(TEXT("Charge"), EDAAttackShapeKind::Line, 1000.f, 30.f, 1.1f, 1.6f, 8.f, 900.f, 450.f, 90.f, 240.f));
				Boss.Attacks.Add(MakeAttack(TEXT("Whirlwind"), EDAAttackShapeKind::Circle, 380.f, 20.f, 0.8f, 1.2f, 7.f, 350.f));

				Boss.Phases.Reset();
				FDABossPhase Opening;
				Opening.StartsAtHealthPercent = 100.f;
				Opening.AttackIndices = { 0, 1 };
				FDABossPhase Charging;
				Charging.StartsAtHealthPercent = 60.f;
				Charging.AttackIndices = { 0, 1, 2 };
				Charging.DamageMultiplier = 1.15f;
				Charging.SpeedMultiplier = 1.1f;
				FDABossPhase Frenzy;
				Frenzy.StartsAtHealthPercent = 30.f;
				Frenzy.AttackIndices = { 0, 1, 2, 3 };
				Frenzy.DamageMultiplier = 1.3f;
				Frenzy.SpeedMultiplier = 1.2f;
				Frenzy.CooldownMultiplier = 0.8f;
				Boss.Phases = { Opening, Charging, Frenzy };

				FDALootEntry Trophy;
				Trophy.Item = FDAItemAmount(BossTrophyItemId, 1);
				Trophy.MaxCount = 1;
				Trophy.ChanceBasisPoints = 10000;
				Boss.Loot.Entries.Add(Trophy);
				Boss.Loot.Entries.Add(Yield(TEXT("Item_MailShirt"), 1, 1, 1500));
				Boss.Loot.Entries.Add(Yield(TEXT("Item_Sword"), 1, 1, 2000));
				Boss.Description = FText::FromString(TEXT("A captain of the old order's last muster who never stopped fighting the war that ended. His camp flies a banner no living power owns."));
			}
			else
			{
				DAEnemyLorePresets::Build(Def, Id);
			}
		}

		bool IsBoss(FName Id) { return Id == Warlord || DAEnemyLorePresets::IsBoss(Id); }

		TMap<FName, TStrongObjectPtr<UDAEnemyDefinition>>& SharedPresets()
		{
			static TMap<FName, TStrongObjectPtr<UDAEnemyDefinition>> Presets;
			return Presets;
		}
	}

	TArray<FName> GetAllIds()
	{
		TArray<FName> Ids = { Wolf, Bandit, Skeleton, Brute, Warlord, Deer, Hare, Boar, Bear, Fox, Horse, Soldier };
		Ids.Append(DAEnemyLorePresets::GetIds());
		return Ids;
	}

	UDAEnemyDefinition* Create(FName Id, UObject* Outer)
	{
		if (!GetAllIds().Contains(Id))
		{
			return nullptr;
		}
		UClass* Class = IsBoss(Id) ? UDABossDefinition::StaticClass() : UDAEnemyDefinition::StaticClass();
		UDAEnemyDefinition* Def = NewObject<UDAEnemyDefinition>(DAEnemyPresetBuilders::OuterForPreset(Outer, Id), Class, Id, RF_Transient);
		Build(*Def, Id);
		DAEnemyCombatWeight::Apply(*Def, Id);
		DAEnemyDamageTypes::Apply(*Def);
		return Def;
	}

	const UDAEnemyDefinition* FindPreset(FName Id)
	{
		TMap<FName, TStrongObjectPtr<UDAEnemyDefinition>>& Presets = SharedPresets();
		if (const TStrongObjectPtr<UDAEnemyDefinition>* Found = Presets.Find(Id))
		{
			return Found->Get();
		}
		UDAEnemyDefinition* Def = Create(Id, GetTransientPackage());
		if (Def)
		{
			Presets.Add(Id, TStrongObjectPtr<UDAEnemyDefinition>(Def));
		}
		return Def;
	}

	const UDAEnemyDefinition* FindDefinition(FName Id)
	{
		if (Id.IsNone())
		{
			return nullptr;
		}
		if (UAssetManager::IsInitialized())
		{
			const FSoftObjectPath Path = UAssetManager::Get().GetPrimaryAssetPath(FPrimaryAssetId(UDAEnemyDefinition::AssetType, Id));
			if (Path.IsValid())
			{
				if (const UDAEnemyDefinition* Asset = Cast<UDAEnemyDefinition>(Path.TryLoad()))
				{
					return Asset;
				}
			}
		}
		return FindPreset(Id);
	}

	UDASpawnTable* CreateWildsTable(UObject* Outer)
	{
		UDASpawnTable* Table = NewObject<UDASpawnTable>(DAEnemyPresetBuilders::OuterForPreset(Outer, TEXT("SpawnTable_Wilds")), TEXT("SpawnTable_Wilds"), RF_Transient);
		auto AddEntry = [Table](FName Id, int32 Min, int32 Max, float Respawn)
		{
			FDASpawnEntry Entry;
			Entry.Enemy = FPrimaryAssetId(UDAEnemyDefinition::AssetType, Id);
			Entry.MinCount = Min;
			Entry.MaxCount = Max;
			Entry.RespawnSeconds = Respawn;
			Table->Entries.Add(Entry);
		};
		AddEntry(Wolf, 2, 3, 90.f);
		AddEntry(Bandit, 2, 4, 120.f);
		AddEntry(Skeleton, 1, 3, 120.f);
		AddEntry(Brute, 1, 1, 240.f);
		return Table;
	}

	UDASpawnTable* CreateStarterTable(EDAStarterSpawnTable Kind, FName Faction, FName Boss, UObject* Outer)
	{
		switch (Kind)
		{
		case EDAStarterSpawnTable::HuntingGrounds:
			return CreateHuntingGroundsTable(Outer);
		case EDAStarterSpawnTable::Uplands:
			return CreateUplandsTable(Outer);
		case EDAStarterSpawnTable::Rootrot:
			return CreateRootrotTable(Outer);
		case EDAStarterSpawnTable::OutlawCamp:
			return CreateOutlawCampTable(Faction, Outer);
		case EDAStarterSpawnTable::BossLair:
			return CreateBossLairTable(Boss, Outer);
		case EDAStarterSpawnTable::WildHerds:
			return CreateWildHerdsTable(Outer);
		case EDAStarterSpawnTable::Wilds:
		default:
			return CreateWildsTable(Outer);
		}
	}

	UDASpawnTable* CreateHuntingGroundsTable(UObject* Outer)
	{
		UDASpawnTable* Table = NewObject<UDASpawnTable>(DAEnemyPresetBuilders::OuterForPreset(Outer, TEXT("SpawnTable_HuntingGrounds")), TEXT("SpawnTable_HuntingGrounds"), RF_Transient);
		auto AddEntry = [Table](FName Id, int32 Min, int32 Max, float Respawn)
		{
			FDASpawnEntry Entry;
			Entry.Enemy = FPrimaryAssetId(UDAEnemyDefinition::AssetType, Id);
			Entry.MinCount = Min;
			Entry.MaxCount = Max;
			Entry.RespawnSeconds = Respawn;
			Table->Entries.Add(Entry);
		};
		AddEntry(Deer, 4, 6, 180.f);
		AddEntry(Hare, 2, 4, 90.f);
		AddEntry(Boar, 1, 3, 240.f);
		AddEntry(Bear, 0, 1, 900.f);
		AddEntry(Wolf, 0, 2, 300.f);
		AddEntry(Fox, 1, 2, 180.f);
		// Herds graze together; spacing keeps them from spawning stacked.
		Table->MinSpacing = 300.f;
		return Table;
	}

	UDASpawnTable* CreateUplandsTable(UObject* Outer)
	{
		UDASpawnTable* Table = NewObject<UDASpawnTable>(DAEnemyPresetBuilders::OuterForPreset(Outer, TEXT("SpawnTable_Uplands")), TEXT("SpawnTable_Uplands"), RF_Transient);
		auto AddEntry = [Table](FName Id, int32 Min, int32 Max, float Respawn)
		{
			FDASpawnEntry Entry;
			Entry.Enemy = FPrimaryAssetId(UDAEnemyDefinition::AssetType, Id);
			Entry.MinCount = Min;
			Entry.MaxCount = Max;
			Entry.RespawnSeconds = Respawn;
			Table->Entries.Add(Entry);
		};
		AddEntry(Wolf, 2, 4, 240.f);
		AddEntry(Deer, 2, 4, 240.f);
		AddEntry(Fox, 0, 2, 180.f);
		AddEntry(Bear, 0, 1, 900.f);
		Table->MinSpacing = 300.f;
		return Table;
	}

	UDASpawnTable* CreateWildHerdsTable(UObject* Outer)
	{
		UDASpawnTable* Table = NewObject<UDASpawnTable>(DAEnemyPresetBuilders::OuterForPreset(Outer, TEXT("SpawnTable_WildHerds")), TEXT("SpawnTable_WildHerds"), RF_Transient);
		auto AddEntry = [Table](FName Id, int32 Min, int32 Max, float Respawn)
		{
			FDASpawnEntry Entry;
			Entry.Enemy = FPrimaryAssetId(UDAEnemyDefinition::AssetType, Id);
			Entry.MinCount = Min;
			Entry.MaxCount = Max;
			Entry.RespawnSeconds = Respawn;
			Table->Entries.Add(Entry);
		};
		AddEntry(Horse, 5, 8, 600.f);
		AddEntry(Hare, 1, 3, 90.f);
		AddEntry(Fox, 0, 1, 180.f);
		// Horses are nearly three metres long.
		Table->MinSpacing = 500.f;
		return Table;
	}
}
