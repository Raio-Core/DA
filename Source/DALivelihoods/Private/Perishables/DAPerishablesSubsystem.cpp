// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Perishables/DAPerishablesSubsystem.h"
#include "Performance/DAServerStats.h"
#include "DALivelihoodPersistence.h"
#include "DALivelihoodSettings.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "TimerManager.h"
#include "Weather/DAWeatherEffectsSubsystem.h"

DECLARE_CYCLE_STAT(TEXT("Perishables: pass"), STAT_DAPerishablesPass, STATGROUP_DAServer);

UDAPerishablesSubsystem* UDAPerishablesSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAPerishablesSubsystem>() : nullptr;
}

bool UDAPerishablesSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAPerishablesSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// A player's ledger is saved in their own file next to the inventory it describes; NPC ledgers go in the world
	// checkpoint. Both are on the world clock, which is saved too, so food keeps ageing across a restart.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAPerishablesSubsystem> WeakThis(this);
		Persistence->RegisterPlayerSection(DALivelihoodPersistence::PlayerPerishablesSectionId, DALivelihoodPersistence::PlayerPerishablesSectionVersion,
			[WeakThis](const APlayerState& Player, TArray<uint8>& OutData)
			{
				const UDAPerishablesSubsystem* Self = WeakThis.Get();
				const FDAPerishableLedger* Ledger = Self ? Self->PlayerLedgers.Find(&Player) : nullptr;
				if (!Ledger || Ledger->Batches.IsEmpty())
				{
					return false;
				}
				DALivelihoodPersistence::WriteLedger(*Ledger, OutData);
				return true;
			},
			[WeakThis](APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAPerishablesSubsystem* Self = WeakThis.Get();
				FDAPerishableLedger Ledger;
				if (!Self || !DALivelihoodPersistence::ReadLedger(SavedVersion, Data, Ledger, OutError))
				{
					return false;
				}
				Self->ClampToNow(Ledger);
				Self->PlayerLedgers.Add(&Player, MoveTemp(Ledger));
				return true;
			});
		Persistence->RegisterWorldSection(DALivelihoodPersistence::NpcPerishablesSectionId, DALivelihoodPersistence::NpcPerishablesSectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAPerishablesSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DALivelihoodPersistence::WriteNpcLedgers(Self->NpcLedgers, OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAPerishablesSubsystem* Self = WeakThis.Get();
				TMap<FDANpcId, FDAPerishableLedger> Loaded;
				if (!Self || !DALivelihoodPersistence::ReadNpcLedgers(SavedVersion, Data, Loaded, OutError))
				{
					return false;
				}
				for (TPair<FDANpcId, FDAPerishableLedger>& Pair : Loaded)
				{
					Self->ClampToNow(Pair.Value);
				}
				Self->NpcLedgers = MoveTemp(Loaded);
				return true;
			});
	}

	const UDALivelihoodSettings* Settings = GetDefault<UDALivelihoodSettings>();
	if (Settings->bPerishablesEnabled)
	{
		InWorld.GetTimerManager().SetTimer(PassTimer, this, &UDAPerishablesSubsystem::RunPass, FMath::Max(1.f, Settings->PerishablesCheckSeconds), true);
	}
}

void UDAPerishablesSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PassTimer);
	}
	PlayerLedgers.Reset();
	NpcLedgers.Reset();
	Super::Deinitialize();
}

void UDAPerishablesSubsystem::ClampToNow(FDAPerishableLedger& Ledger) const
{
	// A save from a clock ahead of this one (e.g. a test map on the fallback clock) must not make food immortal.
	const double Now = GetWorldHours();
	for (FDAPerishableBatch& Batch : Ledger.Batches)
	{
		Batch.AcquiredWorldHours = FMath::Min(Batch.AcquiredWorldHours, Now);
	}
}

double UDAPerishablesSubsystem::GetWorldHours() const
{
	return DALivelihoodTime::GetWorldHours(this);
}

void UDAPerishablesSubsystem::RunPass()
{
	DA_SERVER_SCOPE(STAT_DAPerishablesPass, PerishablesPass);
	UWorld* World = GetWorld();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!World || !Catalog)
	{
		return;
	}
	const double Now = GetWorldHours();
	const double ElapsedHours = LastPassHours.IsSet() ? Now - LastPassHours.GetValue() : 0.0;
	LastPassHours = Now;
	const UDAWeatherEffectsSubsystem* WeatherEffects = UDAWeatherEffectsSubsystem::Get(this);

	// Players.
	TSet<const APlayerState*> Seen;
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
			UDAInventoryComponent* Inventory = Player ? Player->GetInventoryComponent() : nullptr;
			if (!Inventory)
			{
				continue;
			}
			Seen.Add(Player);
			FDAInventory Copy = Inventory->GetInventory();
			FDAPerishableLedger& Ledger = PlayerLedgers.FindOrAdd(Player);
			if (const APawn* Pawn = Player->GetPawn(); Pawn && WeatherEffects)
			{
				WeatherEffects->AgeFood(Ledger, Pawn->GetActorLocation(), ElapsedHours, Now);
			}
			const FDASpoilResult Result = FDAPerishables::Process(*Catalog, Copy, Ledger, Now);
			if (Result.bChanged && Inventory->CommitServerInventory(Copy) != EDAInventoryResult::Success)
			{
				// The commit refuses only a different layout; leave the inventory alone and retry next pass.
				UE_LOG(LogDALivelihoods, Warning, TEXT("Perishables: could not commit %s's inventory"), *Player->GetPlayerName());
			}
			for (const FDAItemAmount& Spoiled : Result.Spoiled)
			{
				UE_LOG(LogDALivelihoods, Verbose, TEXT("Perishables: %d %s spoiled for %s"), Spoiled.Count, *Spoiled.GetItemId().ToString(), *Player->GetPlayerName());
			}
		}
	}
	for (auto It = PlayerLedgers.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !Seen.Contains(It.Key().Get()))
		{
			It.RemoveCurrent();
		}
	}

	// NPC stock.
	if (!GetDefault<UDALivelihoodSettings>()->bSpoilNpcStock)
	{
		return;
	}
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning())
	{
		return;
	}
	for (const FDANpcRecord& Record : Sim->GetSimulation().GetNpcs())
	{
		if (!Record.IsAlive())
		{
			NpcLedgers.Remove(Record.Id);
			continue;
		}
		if (FDAInventory* Stock = Sim->GetMutableNpcInventory(Record.Id))
		{
			FDAPerishables::Process(*Catalog, *Stock, NpcLedgers.FindOrAdd(Record.Id), Now);
		}
	}
}

double UDAPerishablesSubsystem::GetHoursUntilSpoil(const APlayerState* Player, FName ItemId) const
{
	const FDAPerishableLedger* Ledger = PlayerLedgers.Find(Player);
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	const UDAItemDefinition* Def = Catalog ? Catalog->FindItemDefinition(ItemId) : nullptr;
	if (!Ledger || !Def || !Def->IsPerishable())
	{
		return -1.0;
	}
	return Ledger->HoursUntilNextSpoil(ItemId, GetWorldHours(), Def->SpoilsAfterWorldHours);
}
