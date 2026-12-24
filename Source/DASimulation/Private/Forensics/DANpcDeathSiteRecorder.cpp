// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DANpcDeathSiteRecorder.h"
#include "DANpcSimulationSubsystem.h"
#include "Engine/World.h"
#include "Forensics/DADeathSiteSubsystem.h"
#include "Forensics/DAForensicsTypes.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "World/DAWorldEnvironment.h"

bool UDANpcDeathSiteRecorder::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDANpcDeathSiteRecorder::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UDADeathSiteSubsystem* Sites = Collection.InitializeDependency<UDADeathSiteSubsystem>();
	Collection.InitializeDependency<UDANpcSimulationSubsystem>();
	if (!Sites)
	{
		return;
	}
	// Death sites age by the same clock the NPCs and the sun use. Negative = not running yet, use the fallback.
	TWeakObjectPtr<UDANpcDeathSiteRecorder> WeakThis(this);
	Sites->SetWorldClockProvider([WeakThis]() -> double
	{
		const UDANpcDeathSiteRecorder* Self = WeakThis.Get();
		const UDANpcSimulationSubsystem* Sim = Self ? UDANpcSimulationSubsystem::Get(Self) : nullptr;
		if (!Sim || !Sim->IsSimulationRunning())
		{
			return -1.0;
		}
		return FMath::Max(0.0, Sim->GetSimTimeSeconds() + Sim->GetWorldClockOffset());
	});
	// Rain and snow wash tracks; darkness hides them.
	Sites->SetEnvironmentProvider([WeakThis](const FVector& Location, EDAForensicWeather& OutWeather, float& OutLight) -> bool
	{
		const UDANpcDeathSiteRecorder* Self = WeakThis.Get();
		const UDAWorldEnvironmentSubsystem* EnvSub = Self ? UDAWorldEnvironmentSubsystem::Get(Self) : nullptr;
		ADAWorldEnvironment* Env = EnvSub ? EnvSub->GetEnvironment() : nullptr;
		if (!Env)
		{
			return false;
		}
		OutLight = FMath::Clamp(Env->GetSkyState().Daylight, 0.f, 1.f);
		FName Region = Self->WeatherRegion;
		if (Region.IsNone())
		{
			const TArray<FName> Regions = Env->GetWeatherRegions();
			Region = Regions.IsEmpty() ? NAME_None : Regions[0];
		}
		FDAWeatherReport Report;
		OutWeather = (!Region.IsNone() && Env->GetWeather(Region, Report)) ? MapWeather(Report.State) : EDAForensicWeather::Dry;
		return true;
	});
}

EDAForensicWeather UDANpcDeathSiteRecorder::MapWeather(EDAWeatherState State)
{
	switch (State)
	{
	case EDAWeatherState::Rain: return EDAForensicWeather::Rain;
	case EDAWeatherState::Storm: return EDAForensicWeather::Storm;
	case EDAWeatherState::Fog: return EDAForensicWeather::Fog;
	case EDAWeatherState::Snow: return EDAForensicWeather::Snow;
	case EDAWeatherState::Clear:
	case EDAWeatherState::Overcast:
	default: return EDAForensicWeather::Dry;
	}
}

void UDANpcDeathSiteRecorder::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}
	if (UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this))
	{
		Sim->OnNpcEvent.AddUniqueDynamic(this, &UDANpcDeathSiteRecorder::HandleNpcEvent);
	}
}

void UDANpcDeathSiteRecorder::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		if (UDANpcSimulationSubsystem* Sim = World->GetSubsystem<UDANpcSimulationSubsystem>())
		{
			Sim->OnNpcEvent.RemoveDynamic(this, &UDANpcDeathSiteRecorder::HandleNpcEvent);
		}
		if (UDADeathSiteSubsystem* Sites = World->GetSubsystem<UDADeathSiteSubsystem>())
		{
			Sites->SetWorldClockProvider(nullptr);
			Sites->SetEnvironmentProvider(nullptr);
		}
	}
	Super::Deinitialize();
}

FDADeathRecord UDANpcDeathSiteRecorder::MakeGraveRecord(const FDANpcRecord& Npc, const FDANpcEvent& Event, const FString& Title)
{
	FDADeathRecord Grave;
	Grave.Kind = EDADeathSiteKind::NpcGrave;
	Grave.Location = Event.Location.IsZero() ? Npc.HomeLocation : Event.Location;
	Grave.VictimLabel = Title;
	switch (Npc.DeathCause)
	{
	case EDANpcDeathCause::Starvation: Grave.Cause = EDAForensicCause::Starvation; break;
	case EDANpcDeathCause::OldAge: Grave.Cause = EDAForensicCause::OldAge; break;
	case EDANpcDeathCause::Killed: Grave.Cause = EDAForensicCause::Violence; break;
	default: Grave.Cause = EDAForensicCause::Unknown; break;
	}
	// Killed by another NPC: people with weapons, kind unknown; their trail is not followed.
	if (Grave.Cause == EDAForensicCause::Violence && Event.Instigator.IsNpc())
	{
		Grave.Wound = EDAForensicWound::Weapons;
		Grave.TrackMaker = EDAForensicTrackMaker::Person;
	}
	return Grave;
}

AActor* UDANpcDeathSiteRecorder::FindPlayerKiller(const FDAPersonRef& Person) const
{
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!Sim || !GameState || !Person.IsPlayer())
	{
		return nullptr;
	}
	for (APlayerState* Candidate : GameState->PlayerArray)
	{
		if (Candidate && Sim->GetPlayerPerson(Candidate) == Person)
		{
			return Candidate;
		}
	}
	return nullptr;
}

void UDANpcDeathSiteRecorder::HandleNpcEvent(const FDANpcEvent& Event)
{
	if (Event.Type != EDANpcEventType::Died)
	{
		return;
	}
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	UDADeathSiteSubsystem* Sites = UDADeathSiteSubsystem::Get(this);
	FDANpcRecord Npc;
	if (!Sim || !Sites || !Sim->GetNpc(Event.Npc, Npc))
	{
		return;
	}
	FDADeathRecord Grave = MakeGraveRecord(Npc, Event, Sim->GetNpcTitle(Event.Npc).ToString());
	AActor* Killer = (Grave.Cause == EDAForensicCause::Violence) ? FindPlayerKiller(Event.Instigator) : nullptr;
	Sites->RecordDeath(MoveTemp(Grave), Killer);
}
