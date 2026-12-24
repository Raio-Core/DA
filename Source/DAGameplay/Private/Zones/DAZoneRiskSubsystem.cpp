// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Zones/DAZoneRiskSubsystem.h"
#include "Combat/DADeathSummary.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Loot/DADeathDrop.h"
#include "Loot/DALootContainer.h"
#include "Zones/DAZoneRiskVolume.h"

UDAZoneRiskSubsystem* UDAZoneRiskSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAZoneRiskSubsystem>() : nullptr;
}

bool UDAZoneRiskSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAZoneRiskSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// Small assets; load now so a death never waits on disk.
	LoadedDefaultProfile = DefaultProfile.IsNull() ? nullptr : DefaultProfile.LoadSynchronous();
	LoadedContainerClass = LootContainerClass.IsNull() ? nullptr : LootContainerClass.LoadSynchronous();
	if (!DefaultProfile.IsNull() && !LoadedDefaultProfile)
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("Zone risk: DefaultProfile %s did not load; using DefaultTier"), *DefaultProfile.ToString());
	}
}

void UDAZoneRiskSubsystem::Deinitialize()
{
	Volumes.Reset();
	OnPlayerDiedNative.Clear();
	OnPlayerDied.Clear();
	PowerRatingProvider = nullptr;
	DeathDropRulesModifier = nullptr;
	Super::Deinitialize();
}

void UDAZoneRiskSubsystem::RegisterVolume(ADAZoneRiskVolume* Volume)
{
	if (Volume)
	{
		Volumes.AddUnique(Volume);
	}
}

void UDAZoneRiskSubsystem::UnregisterVolume(ADAZoneRiskVolume* Volume)
{
	Volumes.RemoveAll([Volume](const TWeakObjectPtr<ADAZoneRiskVolume>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == Volume;
	});
}

// ---- Lookup ----

FDAZoneRiskInfo UDAZoneRiskSubsystem::GetDefaultZone() const
{
	FDAZoneRiskInfo Info;
	Info.bIsDefault = true;
	if (LoadedDefaultProfile)
	{
		Info.Tier = LoadedDefaultProfile->Tier;
		Info.Rules = LoadedDefaultProfile->Rules;
		Info.DisplayName = LoadedDefaultProfile->DisplayName;
	}
	else
	{
		Info.Tier = DefaultTier;
		Info.Rules = FDADeathDropRules::MakeDefault(DefaultTier);
	}
	return Info;
}

#if !UE_BUILD_SHIPPING
void UDAZoneRiskSubsystem::DevSetTierOverride(bool bEnable, EDAZoneRiskTier Tier)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	bDevTierOverride = bEnable;
	DevTierOverride = Tier;
	UE_LOG(LogDAGameplay, Warning, TEXT("Zone risk: DEV tier override %s"), bEnable ? *StaticEnum<EDAZoneRiskTier>()->GetNameStringByValue(static_cast<int64>(Tier)) : TEXT("off"));
}

bool UDAZoneRiskSubsystem::DevGetTierOverride(EDAZoneRiskTier& OutTier) const
{
	OutTier = DevTierOverride;
	return bDevTierOverride;
}
#endif

FDAZoneRiskInfo UDAZoneRiskSubsystem::GetZoneAt(const FVector& Location) const
{
#if !UE_BUILD_SHIPPING
	if (bDevTierOverride)
	{
		FDAZoneRiskInfo Forced;
		Forced.Tier = DevTierOverride;
		Forced.Rules = FDADeathDropRules::MakeDefault(DevTierOverride);
		return Forced;
	}
#endif
	TArray<FDAZoneCandidate, TInlineAllocator<4>> Candidates;
	TArray<FDAZoneRiskInfo, TInlineAllocator<4>> Infos;

	for (const TWeakObjectPtr<ADAZoneRiskVolume>& Entry : Volumes)
	{
		const ADAZoneRiskVolume* Volume = Entry.Get();
		if (!Volume || !Volume->ContainsPoint(Location))
		{
			continue;
		}
		const FDAZoneRiskInfo Info = Volume->GetZoneInfo();
		FDAZoneCandidate Candidate;
		Candidate.Tier = Info.Tier;
		Candidate.Priority = Volume->GetPriority();
		Candidates.Add(Candidate);
		Infos.Add(Info);
	}

	const int32 Picked = FDAZoneResolver::PickZone(Candidates);
	return Infos.IsValidIndex(Picked) ? Infos[Picked] : GetDefaultZone();
}

// ---- Death ----

ADAPlayerState* UDAZoneRiskSubsystem::ResolvePlayerState(AActor* Actor)
{
	if (ADAPlayerState* PlayerState = Cast<ADAPlayerState>(Actor))
	{
		return PlayerState;
	}
	if (const APawn* Pawn = Cast<APawn>(Actor))
	{
		return Pawn->GetPlayerState<ADAPlayerState>();
	}
	if (const AController* Controller = Cast<AController>(Actor))
	{
		return Controller->GetPlayerState<ADAPlayerState>();
	}
	return nullptr;
}

uint64 UDAZoneRiskSubsystem::MakeDropSeed(const ADAPlayerState& Victim)
{
	// Unpredictable to players (frame and per-world death count), but logged with the death so it can be replayed.
	++DeathCounter;
	const uint64 PlayerPart = static_cast<uint64>(static_cast<uint32>(Victim.GetPlayerId()));
	return (PlayerPart << 32) ^ (DeathCounter * 0x9E3779B97F4A7C15ull) ^ static_cast<uint64>(GFrameCounter);
}

ADALootContainer* UDAZoneRiskSubsystem::HandlePlayerDeath(ADAPlayerState* Victim, AActor* InstigatorActor, const FVector& DeathLocation)
{
	if (!Victim || !Victim->HasAuthority())
	{
		return nullptr;
	}

	FDAPlayerDeathEvent Event;
	Event.Victim = Victim;
	Event.InstigatorActor = InstigatorActor;
	Event.Location = DeathLocation;

	ADAPlayerState* Killer = ResolvePlayerState(InstigatorActor);
	Event.Killer = (Killer != Victim) ? Killer : nullptr;

	FDAZoneRiskInfo Zone = GetZoneAt(DeathLocation);
	Event.ZoneTier = Zone.Tier;
	if (DeathDropRulesModifier)
	{
		// Seasonal tuning of this one drop; the tier stays the hard rule.
		DeathDropRulesModifier(Zone.Tier, Zone.Rules);
	}

	if (Event.Killer && PowerRatingProvider)
	{
		Event.bHasPowerGap = true;
		Event.KillerPower = PowerRatingProvider(*Event.Killer);
		Event.VictimPower = PowerRatingProvider(*Victim);
		Event.PowerGap = Event.KillerPower - Event.VictimPower;
	}

	const uint64 Seed = MakeDropSeed(*Victim);
	Event.DropSeed = static_cast<int64>(Seed);
	int32 ItemsDropped = 0;
	Event.LootContainer = DropLoot(*Victim, Event.Killer, Zone, DeathLocation, Seed, ItemsDropped);
	Event.ItemsDropped = ItemsDropped;

	FDADeathSummary Summary;
	Summary.DeathLocation = DeathLocation;
	Summary.bHasRemains = Event.LootContainer != nullptr;
	Summary.RemainsLocation = Event.LootContainer ? Event.LootContainer->GetActorLocation() : DeathLocation;
	Summary.ZoneTier = Zone.Tier;
	Summary.ItemsDroppedCount = ItemsDropped;
	Summary.KillerName = Event.Killer ? Event.Killer->GetPlayerName() : FString();
	Victim->SetLastDeathSummary(Summary);

	UE_LOG(LogDAGameplay, Log, TEXT("Death: %s killed by %s in %s zone; dropped %d items (seed %llu)"),
		*GetNameSafe(Victim), Event.Killer ? *GetNameSafe(Event.Killer) : TEXT("no player"),
		*UEnum::GetValueAsString(Zone.Tier), ItemsDropped, Seed);

	OnPlayerDiedNative.Broadcast(Event);
	OnPlayerDied.Broadcast(Event);
	return Event.LootContainer;
}

ADALootContainer* UDAZoneRiskSubsystem::DropLoot(ADAPlayerState& Victim, ADAPlayerState* Killer, const FDAZoneRiskInfo& Zone,
	const FVector& Location, uint64 Seed, int32& OutItemsDropped)
{
	OutItemsDropped = 0;
	if (Zone.Tier == EDAZoneRiskTier::Safe)
	{
		return nullptr;
	}
	const FDAItemCatalog* Catalog = UDAItemCatalogSubsystem::Get(this);
	UWorld* World = GetWorld();
	if (!Catalog || !World)
	{
		return nullptr;
	}

	UDAInventoryComponent* InventoryComponent = Victim.GetInventoryComponent();
	UDAEquipmentComponent* EquipmentComponent = Victim.GetEquipmentComponent();
	const FDAInventory Inventory = InventoryComponent ? InventoryComponent->GetInventory() : FDAInventory();
	const FDAEquipmentLayout Layout = EquipmentComponent ? EquipmentComponent->GetLayout() : FDAEquipmentLayout();
	const FDAEquipment Equipment = EquipmentComponent ? EquipmentComponent->GetEquipment() : FDAEquipment();

	const FDADeathDropResult Drop = FDADeathDrop::Compute(*Catalog, Zone.Tier, Zone.Rules, Inventory, Layout, Equipment, Seed);
	if (!Drop.HasDrops())
	{
		return nullptr;
	}

	// Spawn first, deferred: if it fails, nothing has been taken from the player.
	UClass* ContainerClass = LoadedContainerClass ? LoadedContainerClass.Get() : ADALootContainer::StaticClass();
	const FTransform SpawnTransform(FRotator::ZeroRotator, Location);
	ADALootContainer* Container = World->SpawnActorDeferred<ADALootContainer>(ContainerClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Container)
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Death: could not spawn loot container for %s; nothing dropped"), *GetNameSafe(&Victim));
		return nullptr;
	}

	// Take the items out of the player. Only what actually left the player goes into the container.
	TArray<FDADroppedStack> Moved;
	if (InventoryComponent && Drop.NumInventoryItemsDropped() > 0)
	{
		if (InventoryComponent->CommitServerInventory(Drop.InventoryAfter) == EDAInventoryResult::Success)
		{
			for (const FDADroppedStack& Stack : Drop.Drops)
			{
				if (!Stack.bFromEquipment)
				{
					Moved.Add(Stack);
				}
			}
		}
		else
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Death: inventory of %s refused the drop; carried items kept"), *GetNameSafe(&Victim));
		}
	}
	if (EquipmentComponent)
	{
		for (const FDADroppedStack& Stack : Drop.Drops)
		{
			if (!Stack.bFromEquipment)
			{
				continue;
			}
			FName Removed;
			int32 Wear = 0;
			FDAItemProvenance Provenance;
			// bAllowProtected false: even a bug upstream cannot take Tether gear here.
			if (EquipmentComponent->RemoveFromSlot(Stack.SourceSlot, Removed, false, &Wear, &Provenance) == EDAEquipmentResult::Success && !Removed.IsNone())
			{
				Moved.Emplace(true, Stack.SourceSlot, Removed, 1, Wear, Provenance);
			}
		}
	}

	Container->InitializeLoot(Moved, &Victim, Killer, Zone.Tier, Zone.Rules);
	Container->FinishSpawning(SpawnTransform);

	if (Moved.IsEmpty())
	{
		Container->Destroy();
		return nullptr;
	}
	for (const FDADroppedStack& Stack : Moved)
	{
		OutItemsDropped += Stack.Count;
	}
	return Container;
}
