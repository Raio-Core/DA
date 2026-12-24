// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonGarrison.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "Chat/DAChatSubsystem.h"
#include "DAEncounters.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Dungeon/DADungeon.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyLoot.h"
#include "Enemies/DAEnemyPresets.h"
#include "Enemies/DAEnemySpawning.h"
#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDataImport.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Loot/DADeathDrop.h"
#include "TimerManager.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DADungeonGarrisonPrivate
{
	constexpr float WatchSeconds = 0.5f;
	/** How soon to look again when a dungeon is due to refill but someone is still inside. */
	constexpr float RefillRetrySeconds = 30.f;

	/** Made by crafters, so never dropped whole. */
	bool IsFinishedGear(const UDAItemDefinition& Item)
	{
		return Item.IsEquippable() || Item.bIsWeapon || Item.ArmourClass != EDAArmourClass::None;
	}

	void AddAssetNames(const FPrimaryAssetType& Type, TArray<FString>& Names)
	{
		if (UAssetManager::IsInitialized())
		{
			TArray<FPrimaryAssetId> Ids;
			UAssetManager::Get().GetPrimaryAssetIdList(Type, Ids);
			for (const FPrimaryAssetId& Id : Ids)
			{
				Names.AddUnique(Id.PrimaryAssetName.ToString());
			}
		}
	}

	/** Items from code and data files that may drop. They do not change while the editor runs. */
	const TArray<FString>& BuiltInDrops()
	{
		static const TArray<FString> Drops = []()
		{
			TArray<FString> Names;
			const TStrongObjectPtr<UPackage> Package(NewObject<UPackage>(nullptr, TEXT("/Temp/DADungeonDropOptions"), RF_Transient));
			for (const FName Id : DAItemPresets::GetItemIds())
			{
				const UDAItemDefinition* Item = DAItemPresets::CreateItem(Id, Package.Get());
				if (Item && !IsFinishedGear(*Item))
				{
					Names.AddUnique(Id.ToString());
				}
			}
			for (const FDAItemDataRow& Row : DAItemDataImport::LoadProjectItems())
			{
				if (Row.EquipSlot.IsEmpty() && Row.WeaponKind == EDAWeaponKind::Unarmed && Row.ArmourClass == EDAArmourClass::None)
				{
					Names.AddUnique(Row.Id.ToString());
				}
			}
			return Names;
		}();
		return Drops;
	}
}

UDADungeonGarrison::UDADungeonGarrison()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ADADungeon* UDADungeonGarrison::GetDungeon() const
{
	return Cast<ADADungeon>(GetOwner());
}

void UDADungeonGarrison::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// With the floor gone they would fall out of the sky. When the whole world goes, it takes them along.
	if (EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld)
	{
		Clear();
	}
	Super::EndPlay(EndPlayReason);
}

void UDADungeonGarrison::Populate()
{
	const ADADungeon* Dungeon = GetDungeon();
	const UWorld* World = GetWorld();
	if (!Dungeon || !Dungeon->HasAuthority() || !World || !World->IsGameWorld())
	{
		return;
	}
	Clear();
	if (!Rules.bEnemies)
	{
		return;
	}
	const FDADungeonLayout& Layout = Dungeon->GetLayout();
	Seed = FDADropRandom(static_cast<uint64>(static_cast<uint32>(Layout.DressingSeed))).Next();

	const TArray<FDADungeonSpawn> Packs = FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, Seed);
	bBossComing = !bBossAway && !FDADungeonGarrisonPlanner::PlanBoss(Layout, Rules, Seed).IsEmpty();
	WavesSent.Init(false, Rules.Boss.Waves.Num());
	Spawn(Packs);
	for (const FResident& Resident : Residents)
	{
		PackTotal += Resident.Role == EDADungeonEnemyRole::Pack ? 1 : 0;
	}
	UE_LOG(LogDAEncounters, Log, TEXT("%s: %d enemies in its rooms, boss: %s"), *Dungeon->GetName(), PackTotal,
		bBossComing ? *Rules.Boss.Boss.ToString() : bBossAway ? TEXT("kept away") : TEXT("none"));

	if (bBossComing)
	{
		if (!Rules.Boss.bRisesWhenEntered && FDADungeonGarrisonPlanner::KilledEnough(Rules.Boss, 0, PackTotal))
		{
			RaiseBoss();
		}
		if (bBossComing || !WavesSent.IsEmpty())
		{
			World->GetTimerManager().SetTimer(WatchTimer, this, &UDADungeonGarrison::Watch, DADungeonGarrisonPrivate::WatchSeconds, true);
		}
	}
}

void UDADungeonGarrison::Clear()
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WatchTimer);
		World->GetTimerManager().ClearTimer(RefillTimer);
	}
	const TArray<FResident> Leaving = MoveTemp(Residents);
	Residents.Reset();
	Boss.Reset();
	WavesSent.Reset();
	PackTotal = 0;
	PackKilled = 0;
	bBossComing = false;
	bBossDefeated = false;
	for (const FResident& Resident : Leaving)
	{
		if (ADAEnemyCharacter* Enemy = Resident.Enemy.Get())
		{
			Enemy->OnDiedNative.RemoveAll(this);
			Enemy->Destroy();
		}
	}
}

void UDADungeonGarrison::Spawn(const TArray<FDADungeonSpawn>& Spawns)
{
	ADADungeon* Dungeon = GetDungeon();
	UWorld* World = GetWorld();
	if (!Dungeon || !World)
	{
		return;
	}
	const FTransform& Place = Dungeon->GetActorTransform();
	for (const FDADungeonSpawn& Entry : Spawns)
	{
		const UDAEnemyDefinition* Definition = FDAEnemySpawning::FindUsable(Entry.Enemy);
		if (!Definition)
		{
			continue;
		}
		LoadedDefinitions.AddUnique(const_cast<UDAEnemyDefinition*>(Definition));

		FDALootTable Loot;
		if (Entry.Role != EDADungeonEnemyRole::Wave || Rules.Boss.bWavesDropLoot)
		{
			Loot = FDADungeonGarrisonPlanner::LootFor(Definition->Loot, Entry.Enemy, Entry.Role == EDADungeonEnemyRole::Boss, Rules.Loot);
			StripGear(Loot, Entry.Enemy);
			if (!Rules.bCoin)
			{
				Loot.MinCoins = 0;
				Loot.MaxCoins = 0;
			}
		}
		const uint64 EnemySeed = FDADropRandom(Seed + static_cast<uint64>(Residents.Num())).Next();
		ADAEnemyCharacter* Enemy = FDAEnemySpawning::Spawn(*World, *Definition, Place.TransformPosition(Entry.Floor),
			static_cast<float>(Place.Rotator().Yaw) + Entry.Yaw, Rules.Region, EnemySeed, Dungeon, [this, Dungeon, &Loot](ADAEnemyCharacter& Spawned)
		{
			Spawned.SetDungeon(Dungeon);
			Spawned.SetLootOverride(Loot);
			Spawned.OnDiedNative.AddUObject(this, &UDADungeonGarrison::HandleEnemyDied);
		});
		if (!Enemy)
		{
			continue;
		}
		FResident& Resident = Residents.AddDefaulted_GetRef();
		Resident.Enemy = Enemy;
		Resident.Role = Entry.Role;
		if (Entry.Role == EDADungeonEnemyRole::Boss)
		{
			Boss = Enemy;
		}
	}
}

void UDADungeonGarrison::StripGear(FDALootTable& Table, FName Enemy) const
{
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	for (int32 Index = Table.Entries.Num() - 1; Index >= 0; --Index)
	{
		FDALootEntry& Entry = Table.Entries[Index];
		const UDAItemDefinition* Item = Catalog ? Catalog->FindItemDefinition(Entry.Item.GetItemId()) : nullptr;
		if (!Item || !DADungeonGarrisonPrivate::IsFinishedGear(*Item) || Rules.Salvage.Convert(Entry, *Item))
		{
			continue;
		}
		if (!Rules.Salvage.bSalvage)
		{
			UE_LOG(LogDAEncounters, Warning, TEXT("%s: %s will not drop %s. Finished gear is made by crafters."), *GetNameSafe(GetOwner()), *Enemy.ToString(),
				*Entry.Item.GetItemId().ToString());
		}
		Table.Entries.RemoveAt(Index);
	}
}

void UDADungeonGarrison::RaiseBoss()
{
	const ADADungeon* Dungeon = GetDungeon();
	if (!bBossComing || !Dungeon)
	{
		return;
	}
	bBossComing = false;
	Spawn(FDADungeonGarrisonPlanner::PlanBoss(Dungeon->GetLayout(), Rules, Seed));
	if (ADAEnemyCharacter* Risen = Boss.Get())
	{
		// In a dungeon that has just been made there is nobody to tell.
		TellPlayersInside(Rules.Boss.RisingMessage);
		OnBossAppeared.Broadcast(Risen);
	}
}

void UDADungeonGarrison::Watch()
{
	const ADADungeon* Dungeon = GetDungeon();
	if (!Dungeon)
	{
		return;
	}
	if (bBossComing)
	{
		if (FDADungeonGarrisonPlanner::KilledEnough(Rules.Boss, PackKilled, PackTotal)
			&& (!Rules.Boss.bRisesWhenEntered || IsLivingPlayerIn(FDADungeonGarrisonPlanner::FindBossRoom(Dungeon->GetLayout()))))
		{
			RaiseBoss();
		}
		return;
	}

	const ADAEnemyCharacter* Fighting = Boss.Get();
	if (!Fighting || Fighting->IsDead())
	{
		GetWorld()->GetTimerManager().ClearTimer(WatchTimer);
		return;
	}
	const float Health = Fighting->GetHealthFraction() * 100.f;
	bool bMoreToCome = false;
	for (int32 Wave = 0; Wave < WavesSent.Num() && Rules.Boss.Waves.IsValidIndex(Wave); ++Wave)
	{
		if (!WavesSent[Wave] && Health <= Rules.Boss.Waves[Wave].BossHealth)
		{
			WavesSent[Wave] = true;
			Spawn(FDADungeonGarrisonPlanner::PlanWave(Dungeon->GetLayout(), Rules, Wave, Seed));
		}
		bMoreToCome |= !WavesSent[Wave];
	}
	if (!bMoreToCome)
	{
		GetWorld()->GetTimerManager().ClearTimer(WatchTimer);
	}
}

void UDADungeonGarrison::HandleEnemyDied(ADAEnemyCharacter* Enemy)
{
	const FResident* Resident = Residents.FindByPredicate([Enemy](const FResident& Entry) { return Entry.Enemy.Get() == Enemy; });
	if (!Resident)
	{
		return;
	}
	if (Resident->Role == EDADungeonEnemyRole::Pack)
	{
		++PackKilled;
	}
	else if (Resident->Role == EDADungeonEnemyRole::Boss)
	{
		bBossDefeated = true;
		OnBossDefeated.Broadcast(Enemy);
	}
	// A listener may have filled or cleared the dungeon again.
	if (bBossComing || Residents.IsEmpty() || GetNumAlive() > 0)
	{
		return;
	}
	if (Rules.RefillSeconds > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(RefillTimer, this, &UDADungeonGarrison::Refill, Rules.RefillSeconds, false);
	}
	OnCleared.Broadcast();
}

void UDADungeonGarrison::Refill()
{
	if (IsAnyPlayerInside())
	{
		GetWorld()->GetTimerManager().SetTimer(RefillTimer, this, &UDADungeonGarrison::Refill, DADungeonGarrisonPrivate::RefillRetrySeconds, false);
		return;
	}
	Populate();
}

int32 UDADungeonGarrison::GetNumAlive() const
{
	int32 Alive = 0;
	for (const FResident& Resident : Residents)
	{
		Alive += Resident.Enemy.IsValid() && !Resident.Enemy->IsDead() ? 1 : 0;
	}
	return Alive;
}

bool UDADungeonGarrison::IsBossToFight() const
{
	return bBossComing || (Boss.IsValid() && !Boss->IsDead());
}

bool UDADungeonGarrison::IsLivingPlayerIn(int32 Room) const
{
	const ADADungeon* Dungeon = GetDungeon();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		const UAbilitySystemComponent* ASC = Pawn ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn) : nullptr;
		if (ASC && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead) && Room != INDEX_NONE && Dungeon->GetRoomAt(Pawn->GetActorLocation()) == Room)
		{
			return true;
		}
	}
	return false;
}

bool UDADungeonGarrison::IsAnyPlayerInside() const
{
	const ADADungeon* Dungeon = GetDungeon();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (Pawn && Dungeon->IsInside(Pawn->GetActorLocation()))
		{
			return true;
		}
	}
	return false;
}

void UDADungeonGarrison::TellPlayersInside(const FText& Message) const
{
	const ADADungeon* Dungeon = GetDungeon();
	UDAChatSubsystem* Chat = GetWorld()->GetSubsystem<UDAChatSubsystem>();
	if (!Chat || Message.IsEmpty())
	{
		return;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		ADAPlayerState* Player = Pawn ? Pawn->GetPlayerState<ADAPlayerState>() : nullptr;
		if (Player && Dungeon->IsInside(Pawn->GetActorLocation()))
		{
			Chat->SendSystemMessage(Player, Message.ToString());
		}
	}
}

TArray<FString> UDADungeonGarrison::GetEnemyOptions()
{
	TArray<FString> Names;
	for (const FName Id : DAEnemyPresets::GetAllIds())
	{
		Names.AddUnique(Id.ToString());
	}
	DADungeonGarrisonPrivate::AddAssetNames(UDAEnemyDefinition::AssetType, Names);
	Names.Sort();
	Names.Insert(FName(NAME_None).ToString(), 0);
	return Names;
}

TArray<FString> UDADungeonGarrison::GetDropOptions()
{
	TArray<FString> Names = DADungeonGarrisonPrivate::BuiltInDrops();
	DADungeonGarrisonPrivate::AddAssetNames(UDAItemDefinition::ItemAssetType, Names);
	Names.Sort();
	Names.Insert(FName(NAME_None).ToString(), 0);
	return Names;
}
