// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DANpcDeathSiteRecorder.h"
#include "DANpcSimulationSubsystem.h"
#include "Engine/World.h"
#include "Forensics/DADeathSiteSubsystem.h"
#include "Forensics/DAForensicsTypes.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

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
