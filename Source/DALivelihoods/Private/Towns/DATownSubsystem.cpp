// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownSubsystem.h"
#include "DALivelihoods.h"
#include "DANpcArchetype.h"
#include "DANpcSimulationSubsystem.h"
#include "Engine/World.h"
#include "Farming/DAFarmSubsystem.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "TimerManager.h"
#include "Towns/DATownCensusTaker.h"
#include "Towns/DATownPersistence.h"
#include "Towns/DATownSettings.h"
#include "Towns/DATownTaxSource.h"
#include "World/DAWorldEnvironmentSettings.h"

namespace DATownSubsystemPrivate
{
	/** A count looks back for deaths no further than this, so an old save's graves are not all one bad day. */
	constexpr double MaxDeathLookBackSimSeconds = 1.5 * 86400.0;

	class FTownArchetypes final : public FDANpcArchetypeSource
	{
	public:
		explicit FTownArchetypes(const UDANpcSimulationSubsystem& InSim) : Sim(InSim) {}
		virtual const UDANpcArchetype* FindArchetype(FName ArchetypeId) const override { return Sim.FindArchetype(ArchetypeId); }

	private:
		const UDANpcSimulationSubsystem& Sim;
	};
}

UDATownSubsystem* UDATownSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDATownSubsystem>() : nullptr;
}

bool UDATownSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDATownSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDATownSettings* Settings = GetDefault<UDATownSettings>();
	Rules = Settings->Rules;

	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDATownSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DATownPersistence::SectionId, DATownPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDATownSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DATownPersistence::Write(Self->Ledger.GetTowns(), OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDATownSubsystem* Self = WeakThis.Get();
				TArray<FDATownState> Saved;
				if (!Self || !DATownPersistence::Read(SavedVersion, Data, Saved, OutError))
				{
					return false;
				}
				Self->Ledger.RestoreSaved(MoveTemp(Saved));
				return true;
			});
		Persistence->RegisterWorldSection(FDATownTreasury::SectionId, FDATownTreasury::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDATownSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				Self->Treasury.Write(OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDATownSubsystem* Self = WeakThis.Get();
				return Self && Self->Treasury.Read(SavedVersion, Data, OutError);
			});
	}

	if (UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
	{
		Guilds->SetTaxSource(MakeShared<FDATownTaxSource>(*this));
	}
	if (Settings->bTownLedgerEnabled)
	{
		InWorld.GetTimerManager().SetTimer(CheckTimer, this, &UDATownSubsystem::CheckClock, FMath::Max(1.f, Settings->CheckRealSeconds), true);
	}
}

void UDATownSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckTimer);
	}
	Super::Deinitialize();
}

bool UDATownSubsystem::RegisterTown(FName TownRegion, FName FactionId, const FDATownLand& Land)
{
	return Ledger.Register(TownRegion, FactionId, Land);
}

bool UDATownSubsystem::MarkFounded(FName TownRegion, int32 People)
{
	return Ledger.MarkFounded(TownRegion, People);
}

TMap<FName, FDATownCensus> UDATownSubsystem::CountNow() const
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning())
	{
		return {};
	}
	const UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this);
	const DATownSubsystemPrivate::FTownArchetypes Archetypes(*Sim);
	const double Oldest = Sim->GetSimTimeSeconds() - DATownSubsystemPrivate::MaxDeathLookBackSimSeconds;
	return FDATownCensusTaker::CountAll(Sim->GetSimulation(), Archetypes, Farms ? &Farms->GetFarms() : nullptr,
		[this, Oldest](FName TownRegion)
		{
			const FDATownState* Town = Ledger.Find(TownRegion);
			return Town && Town->LastCountDay >= 0 ? FMath::Max(Oldest, Town->LastCountSimSeconds) : Oldest;
		},
		Rules);
}

void UDATownSubsystem::CheckClock()
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning())
	{
		return;
	}
	// The same calendar NPC schedules follow, so midday here is midday for them.
	const double SimSeconds = Sim->GetSimTimeSeconds();
	const int64 Day = FDATownLedger::CountDayAt(GetDefault<UDAWorldEnvironmentSettings>()->Time.ToCalendarSeconds(SimSeconds) + Sim->GetWorldClockOffset(), Rules.CountHour);
	const bool bFirstLook = LastSeenDay < 0;
	const bool bSameDay = Day == LastSeenDay;
	LastSeenDay = Day;
	if (bFirstLook || bSameDay || Day < 0)
	{
		return;
	}

	const TMap<FName, FDATownCensus> Counts = CountNow();
	TArray<FName> Regions;
	for (const FDATownState& Town : Ledger.GetTowns())
	{
		Regions.Add(Town.Region);
	}
	int32 NumEmpty = 0;
	int32 NumPeople = 0;
	for (const FName TownRegion : Regions)
	{
		const FDATownCensus* Counted = Counts.Find(TownRegion);
		const FDATownCensus Census = Counted ? *Counted : FDATownCensus();
		Ledger.ApplyCount(TownRegion, Day, SimSeconds, Census, Rules);
		NumPeople += Census.People;
		NumEmpty += Census.People == 0 ? 1 : 0;
	}
	UE_LOG(LogDALivelihoods, Log, TEXT("Town count, day %lld: %d people in %d towns, %d empty"), Day, NumPeople, Regions.Num(), NumEmpty);
	OnTownsCounted.Broadcast(Ledger);
}
