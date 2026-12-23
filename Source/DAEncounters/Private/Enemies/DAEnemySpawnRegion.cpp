// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemySpawnRegion.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "DAEncounters.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Engine/World.h"
#include "Loot/DADeathDrop.h"
#include "Enemies/DASpawnRegionSubsystem.h"
#include "TimerManager.h"

ADAEnemySpawnRegion::ADAEnemySpawnRegion()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false; // The region is a server-side placer; clients only need the enemies it spawns.
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

int32 ADAEnemySpawnRegion::GetNumAlive() const
{
	int32 Count = 0;
	for (const FSlotState& State : Slots)
	{
		if (State.Enemy.IsValid() && !State.Enemy->IsDead())
		{
			++Count;
		}
	}
	return Count;
}

void ADAEnemySpawnRegion::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && GetNetMode() != NM_Client)
	{
		PopulateRegion();
	}
}

void ADAEnemySpawnRegion::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDASpawnRegionSubsystem* Regions = UDASpawnRegionSubsystem::Get(this))
	{
		Regions->Unregister(this);
	}
	for (FSlotState& State : Slots)
	{
		GetWorldTimerManager().ClearTimer(State.RespawnTimer);
		if (ADAEnemyCharacter* Enemy = State.Enemy.Get())
		{
			Enemy->OnDiedNative.RemoveAll(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

uint64 ADAEnemySpawnRegion::MakeSeed(int32 SlotIndex, int32 Spawns) const
{
	const uint64 Base = (static_cast<uint64>(GetTypeHash(RegionName)) << 32) ^ static_cast<uint64>(static_cast<uint32>(LayoutSeed));
	return Base ^ (static_cast<uint64>(SlotIndex + 1) * 0x9E3779B97F4A7C15ull) ^ (static_cast<uint64>(Spawns) * 0xBF58476D1CE4E5B9ull);
}

TArray<FName> ADAEnemySpawnRegion::GetEnemyIds() const
{
	TArray<FName> Ids;
	if (Table)
	{
		for (const FDASpawnEntry& Entry : Table->Entries)
		{
			if (Entry.MaxCount > 0)
			{
				Ids.AddUnique(Entry.GetEnemyId());
			}
		}
	}
	return Ids;
}

void ADAEnemySpawnRegion::PopulateRegion()
{
	Table = SpawnTable.IsNull() ? nullptr : SpawnTable.LoadSynchronous();
	if (!Table && bUseStarterTableWhenEmpty)
	{
		Table = DAEnemyPresets::CreateStarterTable(StarterTable, StarterFaction, StarterBoss, this);
		if (!Table)
		{
			UE_LOG(LogDAEncounters, Warning, TEXT("%s: the outlaw camp needs a known StarterFaction and the boss lair a known StarterBoss"), *GetName());
		}
	}
	if (!Table)
	{
		UE_LOG(LogDAEncounters, Warning, TEXT("%s: no spawn table set; the region stays empty"), *GetName());
		return;
	}

	TArray<FDASpawnSlot> Planned;
	FDASpawnPlanner::Plan(Table->Entries, Radius, Table->MinSpacing, MakeSeed(-1, 0), Planned);
	Slots.SetNum(Planned.Num());
	for (int32 Index = 0; Index < Planned.Num(); ++Index)
	{
		Slots[Index].Slot = Planned[Index];
	}
	UE_LOG(LogDAEncounters, Log, TEXT("%s (%s): %d enemies planned from %s"), *GetName(), *RegionName.ToString(), Slots.Num(), *Table->GetName());

	// Planned now, so quests know what lives here; created when a player comes near.
	if (UDASpawnRegionSubsystem* Regions = UDASpawnRegionSubsystem::Get(this))
	{
		Regions->Register(this);
	}
}

bool ADAEnemySpawnRegion::HasVacancy() const
{
	return Slots.ContainsByPredicate([](const FSlotState& State) { return State.bVacant; });
}

void ADAEnemySpawnRegion::SpawnNextVacant()
{
	const int32 SlotIndex = Slots.IndexOfByPredicate([](const FSlotState& State) { return State.bVacant; });
	if (SlotIndex != INDEX_NONE)
	{
		// Before trying: one that cannot be spawned is not tried again every frame.
		Slots[SlotIndex].bVacant = false;
		SpawnSlot(SlotIndex);
	}
}

void ADAEnemySpawnRegion::DespawnEnemies()
{
	for (FSlotState& State : Slots)
	{
		if (GetWorldTimerManager().TimerExists(State.RespawnTimer))
		{
			continue; // Killed: leaving and coming back must not bring it back sooner.
		}
		ADAEnemyCharacter* Enemy = State.Enemy.Get();
		if (Enemy && !Enemy->IsDead())
		{
			Enemy->OnDiedNative.RemoveAll(this);
			Enemy->Destroy();
			--State.Spawns; // The same one comes back: same seed, same look.
		}
		State.Enemy.Reset();
		State.bVacant = true;
	}
}

bool ADAEnemySpawnRegion::HasEnemyNear(TConstArrayView<FVector> Places, double Distance) const
{
	const double DistanceSq = FMath::Square(Distance);
	for (const FSlotState& State : Slots)
	{
		const ADAEnemyCharacter* Enemy = State.Enemy.Get();
		if (!Enemy || Enemy->IsDead())
		{
			continue;
		}
		const FVector Location = Enemy->GetActorLocation();
		for (const FVector& Place : Places)
		{
			if (FVector::DistSquared(Location, Place) <= DistanceSq)
			{
				return true;
			}
		}
	}
	return false;
}

void ADAEnemySpawnRegion::HandleRespawnDue(int32 SlotIndex)
{
	if (Slots.IsValidIndex(SlotIndex))
	{
		Slots[SlotIndex].bVacant = true;
	}
}

bool ADAEnemySpawnRegion::FindGround(const FVector2D& Offset, FVector& OutLocation) const
{
	const FVector Centre = GetActorLocation();
	const FVector Top(Centre.X + Offset.X, Centre.Y + Offset.Y, Centre.Z + 2000.0);
	const FVector Bottom(Top.X, Top.Y, Centre.Z - 5000.0);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Top, Bottom, ECC_Visibility))
	{
		OutLocation = Hit.ImpactPoint;
		return true;
	}
	OutLocation = FVector(Top.X, Top.Y, Centre.Z);
	return false;
}

void ADAEnemySpawnRegion::SpawnSlot(int32 SlotIndex)
{
	if (!Slots.IsValidIndex(SlotIndex) || !Table)
	{
		return;
	}
	FSlotState& State = Slots[SlotIndex];
	const FName EnemyId = State.Slot.EnemyId;
	const UDAEnemyDefinition* Definition = DAEnemyPresets::FindDefinition(EnemyId);
	if (!Definition)
	{
		UE_LOG(LogDAEncounters, Error, TEXT("%s: enemy definition '%s' not found; slot %d stays empty"), *GetName(), *EnemyId.ToString(), SlotIndex);
		return;
	}
	const FString Problem = Definition->Validate();
	if (!Problem.IsEmpty())
	{
		UE_LOG(LogDAEncounters, Error, TEXT("%s: enemy '%s' is not valid (%s); not spawned"), *GetName(), *EnemyId.ToString(), *Problem);
		return;
	}
	// Keep the definition alive for as long as the region exists; enemies refer to it.
	LoadedDefinitions.AddUnique(const_cast<UDAEnemyDefinition*>(Definition));

	UClass* ActorClass = Definition->ActorClass.IsNull() ? nullptr : Definition->ActorClass.LoadSynchronous();
	if (!ActorClass)
	{
		ActorClass = ADAEnemyCharacter::StaticClass();
	}

	FVector Location;
	FindGround(State.Slot.Offset, Location);
	if (const ACharacter* Default = Cast<ACharacter>(ActorClass->GetDefaultObject()))
	{
		Location.Z += Default->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}

	const FTransform SpawnTransform(FRotator(0.f, State.Slot.YawDegrees, 0.f), Location);
	ADAEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<ADAEnemyCharacter>(ActorClass, SpawnTransform, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		UE_LOG(LogDAEncounters, Error, TEXT("%s: could not spawn '%s'"), *GetName(), *EnemyId.ToString());
		return;
	}
	FDADropRandom SeedSource(MakeSeed(SlotIndex, State.Spawns));
	Enemy->InitFromDefinition(Definition, RegionName, Location, SeedSource.Next());
	Enemy->OnDiedNative.AddUObject(this, &ADAEnemySpawnRegion::HandleEnemyDied);
	Enemy->FinishSpawning(SpawnTransform);

	State.Enemy = Enemy;
	++State.Spawns;
}

void ADAEnemySpawnRegion::HandleEnemyDied(ADAEnemyCharacter* Enemy)
{
	const int32 SlotIndex = Slots.IndexOfByPredicate([Enemy](const FSlotState& State) { return State.Enemy.Get() == Enemy; });
	if (SlotIndex == INDEX_NONE || !Table || !Table->Entries.IsValidIndex(Slots[SlotIndex].Slot.EntryIndex))
	{
		return;
	}
	FSlotState& State = Slots[SlotIndex];
	Enemy->OnDiedNative.RemoveAll(this);

	// The replacement appears somewhere else in the region, away from the living.
	TArray<FVector2D> Living;
	for (int32 Other = 0; Other < Slots.Num(); ++Other)
	{
		if (Other != SlotIndex && Slots[Other].Enemy.IsValid() && !Slots[Other].Enemy->IsDead())
		{
			Living.Add(Slots[Other].Slot.Offset);
		}
	}
	State.Slot.Offset = FDASpawnPlanner::PickOffset(Radius, Table->MinSpacing, Living, MakeSeed(SlotIndex, State.Spawns));

	const float Delay = Table->Entries[State.Slot.EntryIndex].RespawnSeconds;
	GetWorldTimerManager().SetTimer(State.RespawnTimer, FTimerDelegate::CreateUObject(this, &ADAEnemySpawnRegion::HandleRespawnDue, SlotIndex), Delay, false);
}
