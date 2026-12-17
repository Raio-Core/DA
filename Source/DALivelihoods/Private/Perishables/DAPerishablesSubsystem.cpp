// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Perishables/DAPerishablesSubsystem.h"
#include "DALivelihoodSettings.h"
#include "DALivelihoods.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "TimerManager.h"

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

double UDAPerishablesSubsystem::GetWorldHours() const
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (Sim && Sim->IsSimulationRunning())
	{
		return Sim->GetSimTimeSeconds() / 3600.0;
	}
	const UWorld* World = GetWorld();
	const double Ratio = GetDefault<UDALivelihoodSettings>()->FallbackTimeRatio;
	return World ? World->GetTimeSeconds() * Ratio / 3600.0 : 0.0;
}

void UDAPerishablesSubsystem::RunPass()
{
	UWorld* World = GetWorld();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!World || !Catalog)
	{
		return;
	}
	const double Now = GetWorldHours();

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
			const FDASpoilResult Result = FDAPerishables::Process(*Catalog, Copy, PlayerLedgers.FindOrAdd(Player), Now);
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
