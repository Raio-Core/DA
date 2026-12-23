// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DATreasureSubsystem.h"

#include "Engine/World.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "World/DATreasureSite.h"

UDATreasureSubsystem* UDATreasureSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDATreasureSubsystem>() : nullptr;
}

bool UDATreasureSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDATreasureSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDATreasureSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(TEXT("DATreasures"), FDATreasureLedger::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				UDATreasureSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				Self->Ledger.Prune(FDateTime::UtcNow().ToUnixTimestamp());
				Self->Ledger.Write(OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDATreasureSubsystem* Self = WeakThis.Get();
				if (!Self || !Self->Ledger.Read(SavedVersion, Data, OutError))
				{
					return false;
				}
				for (const TWeakObjectPtr<ADATreasureSite>& Weak : Self->Sites)
				{
					if (ADATreasureSite* Site = Weak.Get())
					{
						Self->ApplyTo(*Site);
					}
				}
				return true;
			});
	}
}

void UDATreasureSubsystem::RegisterSite(ADATreasureSite& Site)
{
	Sites.AddUnique(&Site);
	ApplyTo(Site);
}

void UDATreasureSubsystem::UnregisterSite(ADATreasureSite& Site)
{
	Sites.Remove(&Site);
}

void UDATreasureSubsystem::NoteEmptied(const ADATreasureSite& Site, float RefillSeconds)
{
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	Ledger.MarkEmptied(Site.GetSiteId(), RefillSeconds > 0.f ? Now + FMath::Max<int64>(1, FMath::CeilToInt64(RefillSeconds)) : FDATreasureLedger::Forever);
}

void UDATreasureSubsystem::ApplyTo(ADATreasureSite& Site) const
{
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	int64 RefillsAt = 0;
	if (Ledger.IsEmpty(Site.GetSiteId(), Now, RefillsAt))
	{
		Site.RestoreEmptied(RefillsAt == FDATreasureLedger::Forever ? 0.f : static_cast<float>(RefillsAt - Now));
	}
}
