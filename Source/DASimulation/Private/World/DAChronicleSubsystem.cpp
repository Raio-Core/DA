// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAChronicleSubsystem.h"

#include "DANpcSimulationSubsystem.h"
#include "DASimulation.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Persistence/DAPersistenceSubsystem.h"

UDAChronicleSubsystem* UDAChronicleSubsystem::GetServer(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}
	return World->GetSubsystem<UDAChronicleSubsystem>();
}

bool UDAChronicleSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UDAChronicleSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}

	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(&InWorld))
	{
		TWeakObjectPtr<UDAChronicleSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(
			TEXT("DAChronicle"),
			FDAChronicleLog::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAChronicleSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				Self->Log.WriteBytes(OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAChronicleSubsystem* Self = WeakThis.Get();
				return Self && Self->Log.ReadBytes(SavedVersion, Data, OutError);
			});
	}

#if !UE_BUILD_SHIPPING
	ConsoleCommands.Add(IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("DA.Chronicle.Dump"),
		TEXT("Logs recent Living Chronicle entries on the server."),
		FConsoleCommandDelegate::CreateWeakLambda(this, [this]()
		{
			const TArray<FDAChronicleEntry>& Entries = Log.GetEntries();
			UE_LOG(LogDASimulation, Log, TEXT("Chronicle: %d entries (NextId=%lld)"), Entries.Num(), Log.GetNextEntryId());
			for (const FDAChronicleEntry& E : Entries)
			{
				UE_LOG(LogDASimulation, Log, TEXT("  #%lld: %s"), E.EntryId, *FDAChronicleLog::FormatStoryLine(E));
			}
		}),
		ECVF_Cheat));
#endif
}

void UDAChronicleSubsystem::Deinitialize()
{
	for (IConsoleObject* Cmd : ConsoleCommands)
	{
		IConsoleManager::Get().UnregisterConsoleObject(Cmd);
	}
	ConsoleCommands.Reset();
	Super::Deinitialize();
}

int64 UDAChronicleSubsystem::RecordFeat(EDAChronicleKind Kind, const FString& ActorName, const FString& SubjectName,
	FName Region, FName FactionId, bool bMilestone)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return 0;
	}
	double SimTime = 0.0;
	if (const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(World))
	{
		SimTime = Sim->GetSimTimeSeconds();
	}
	return Log.Record(Kind, ActorName, SubjectName, Region, FactionId, SimTime, bMilestone);
}

TArray<FDAChronicleEntry> UDAChronicleSubsystem::QueryRecentEntries(FName Region, FName FactionId, int32 MaxCount) const
{
	return Log.QueryRecent(Region, FactionId, MaxCount);
}

TArray<FString> UDAChronicleSubsystem::GetRecentStoriesForNpc(FName Region, FName FactionId, int32 MaxCount) const
{
	TArray<FString> Out;
	const TArray<FDAChronicleEntry> Recent = Log.QueryRecent(Region, FactionId, MaxCount);
	Out.Reserve(Recent.Num());
	for (const FDAChronicleEntry& Entry : Recent)
	{
		Out.Add(FDAChronicleLog::FormatStoryLine(Entry));
	}
	return Out;
}
