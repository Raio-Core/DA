// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Farming/DAFarmSubsystem.h"
#include "Performance/DAServerStats.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DANpcSimulationSubsystem.h"
#include "Engine/World.h"
#include "Farming/DAFarmPersistence.h"
#include "Farming/DAFarmSettings.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "TimerManager.h"
#include "World/DAWorldEnvironment.h"
#include "World/DAWorldEnvironmentSettings.h"
#include "World/DAWorldTime.h"

DECLARE_CYCLE_STAT(TEXT("Farms: pass"), STAT_DAFarmPass, STATGROUP_DAServer);

namespace DAFarmSubsystemPrivate
{
	/** Longest gap one pass will catch up, in sim hours, so a long hitch does not run a season in one frame. */
	constexpr double MaxCatchUpSimHours = 24.0 * 2.0;
	/** A farm job counts as "where they are working now" for this long. */
	constexpr double WorkSiteSimHours = 2.0;
}

UDAFarmSubsystem* UDAFarmSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAFarmSubsystem>() : nullptr;
}

bool UDAFarmSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAFarmSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAFarmSettings* Settings = GetDefault<UDAFarmSettings>();
	Rules = Settings->GetEffectiveRules();

	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAFarmSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAFarmPersistence::SectionId, DAFarmPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAFarmSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAFarmPersistence::Write(Self->Farms.GetPlots(), Self->Farms.GetPens(), OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAFarmSubsystem* Self = WeakThis.Get();
				TArray<FDAFarmPlot> Plots;
				TArray<FDAAnimalPen> Pens;
				if (!Self || !DAFarmPersistence::Read(SavedVersion, Data, Plots, Pens, OutError))
				{
					return false;
				}
				Self->Farms.RestoreSaved(MoveTemp(Plots), MoveTemp(Pens));
				return true;
			});
	}

	if (Settings->bFarmingEnabled)
	{
		InWorld.GetTimerManager().SetTimer(PassTimer, this, &UDAFarmSubsystem::RunPass, FMath::Max(0.5f, Settings->PassRealSeconds), true);
	}
}

void UDAFarmSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PassTimer);
	}
	Super::Deinitialize();
}

bool UDAFarmSubsystem::RegisterPlot(const FDAFarmPlot& Plot)
{
	return Farms.AddPlot(Plot);
}

bool UDAFarmSubsystem::RegisterPen(const FDAAnimalPen& Pen)
{
	return Farms.AddPen(Pen);
}

EDASeason UDAFarmSubsystem::GetSeason() const
{
	const UDAWorldEnvironmentSubsystem* EnvSubsystem = UDAWorldEnvironmentSubsystem::Get(this);
	const ADAWorldEnvironment* Environment = EnvSubsystem ? EnvSubsystem->GetEnvironment() : nullptr;
	if (!Environment)
	{
		return GetDefault<UDAFarmSettings>()->SeasonWithoutEnvironment;
	}
	return FDAWorldTime::SeasonAt(GetDefault<UDAWorldEnvironmentSettings>()->Time, Environment->GetWorldSeconds());
}

void UDAFarmSubsystem::RunPass()
{
	DA_SERVER_SCOPE(STAT_DAFarmPass, FarmPass);
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning() || !Catalog)
	{
		return;
	}

	const double Now = DALivelihoodTime::GetWorldHours(this);
	if (LastWorldHours < 0.0 || Now < LastWorldHours)
	{
		LastWorldHours = Now;
		return;
	}
	const double Hours = FMath::Min(Now - LastWorldHours, DAFarmSubsystemPrivate::MaxCatchUpSimHours);
	LastWorldHours = Now;
	if (Hours <= 0.0)
	{
		return;
	}

	// The farm sim writes NPC inventories through the same server-only access the market visit uses.
	FDANpcSimulation& Npcs = const_cast<FDANpcSimulation&>(Sim->GetSimulation());
	FDAFarmStepContext Context(*Catalog, Npcs, Rules, GetSeason());
	TArray<FDAFarmEvent> Events;
	Farms.Step(Context, Hours * 3600.0, &Events);

	for (const FDAFarmEvent& Event : Events)
	{
		UE_LOG(LogDALivelihoods, VeryVerbose, TEXT("Farm: %d at %s by NPC %lld (%s x%d)"), static_cast<int32>(Event.Type), *Event.Site.ToString(),
			Event.Npc.Value, *Event.Subject.ToString(), Event.Count);
		OnFarmEvent.Broadcast(Event);
	}
}

bool UDAFarmSubsystem::GetCurrentWorkSite(FDANpcId NpcId, FVector& OutLocation) const
{
	FName Site;
	return Farms.GetRecentWorkSite(NpcId, Farms.GetSimTimeSeconds(), DAFarmSubsystemPrivate::WorkSiteSimHours, OutLocation, Site);
}

bool UDAFarmSubsystem::GetPlot(FName SiteKey, FDAFarmPlot& OutPlot) const
{
	const FDAFarmPlot* Plot = Farms.FindPlot(SiteKey);
	if (Plot)
	{
		OutPlot = *Plot;
	}
	return Plot != nullptr;
}

bool UDAFarmSubsystem::GetPen(FName SiteKey, FDAAnimalPen& OutPen) const
{
	const FDAAnimalPen* Pen = Farms.FindPen(SiteKey);
	if (Pen)
	{
		OutPen = *Pen;
	}
	return Pen != nullptr;
}
