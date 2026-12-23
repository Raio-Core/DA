// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonLockoutSubsystem.h"
#include "Dungeon/DADungeonSettings.h"
#include "Engine/World.h"
#include "Misc/DateTime.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "World/DAWorldEnvironment.h"

UDADungeonLockoutSubsystem* UDADungeonLockoutSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDADungeonLockoutSubsystem>() : nullptr;
}

bool UDADungeonLockoutSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return Super::ShouldCreateSubsystem(Outer) && World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDADungeonLockoutSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (!Persistence)
	{
		return;
	}
	const TWeakObjectPtr<UDADungeonLockoutSubsystem> WeakThis(this);
	Persistence->RegisterWorldSection(TEXT("DADungeonLockouts"), FDADungeonLockoutLedger::SectionVersion,
		[WeakThis](TArray<uint8>& OutData)
		{
			UDADungeonLockoutSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return false;
			}
			const UDADungeonSettings* Settings = GetDefault<UDADungeonSettings>();
			Self->Ledger.Prune(Self->GetNow(), [Settings](FName DungeonId) -> const FDADungeonLockoutRules& { return Settings->GetLockoutRules(DungeonId); });
			Self->Ledger.Write(OutData);
			return true;
		},
		[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDADungeonLockoutSubsystem* Self = WeakThis.Get();
			return Self && Self->Ledger.Read(SavedVersion, Data, OutError);
		});
}

FDADungeonLockoutTime UDADungeonLockoutSubsystem::GetNow() const
{
	FDADungeonLockoutTime Now;
	Now.Real = FDateTime::UtcNow().ToUnixTimestamp();
	const UDAWorldEnvironmentSubsystem* Environments = UDAWorldEnvironmentSubsystem::Get(this);
	if (const ADAWorldEnvironment* Environment = Environments ? Environments->GetEnvironment() : nullptr)
	{
		Now.World = FMath::FloorToInt64(Environment->GetWorldSeconds());
		Now.WorldPerReal = Environment->GetTimeRatio();
	}
	return Now;
}

double UDADungeonLockoutSubsystem::GetSecondsLeft(const FDAPlayerKey& Player, FName DungeonId) const
{
	const FDADungeonBossKill* Kill = Ledger.Find(Player, DungeonId);
	return Kill ? Kill->SecondsLeft(GetDefault<UDADungeonSettings>()->GetLockoutRules(DungeonId), GetNow()) : 0.0;
}
