// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminBuildSubsystem.h"

#include "DAAdminBuildSettings.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"

UDAAdminBuildSubsystem* UDAAdminBuildSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAAdminBuildSubsystem>() : nullptr;
}

bool UDAAdminBuildSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UDAAdminBuildSubsystem::FAdminState& UDAAdminBuildSubsystem::GetState(const APlayerController* Admin)
{
	// Forget admins who left, so the map does not grow over a long session.
	for (auto It = States.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (FAdminState* Found = States.Find(Admin))
	{
		return *Found;
	}
	const UDAAdminBuildSettings* Settings = GetDefault<UDAAdminBuildSettings>();
	FAdminState& State = States.Add(Admin);
	State.GridSize = Settings->DefaultGridSize;
	State.YawStep = Settings->DefaultYawStep;
	return State;
}

void UDAAdminBuildSubsystem::RecordPlacement(const APlayerController* Admin, const TArray<AActor*>& Actors)
{
	TArray<TWeakObjectPtr<AActor>> Group;
	for (AActor* Actor : Actors)
	{
		Group.Add(Actor);
		AllPlaced.Add(Actor);
	}
	FAdminState& State = GetState(Admin);
	State.Placements.Add(MoveTemp(Group));
	if (State.Placements.Num() > 100)
	{
		State.Placements.RemoveAt(0);
	}

	AllPlaced.RemoveAll([](const TWeakObjectPtr<AActor>& Entry) { return !Entry.IsValid(); });
	const int32 Max = FMath::Max(1, GetDefault<UDAAdminBuildSettings>()->MaxBlocks);
	while (AllPlaced.Num() > Max)
	{
		if (AActor* Oldest = AllPlaced[0].Get())
		{
			Oldest->Destroy();
		}
		AllPlaced.RemoveAt(0);
	}
}

int32 UDAAdminBuildSubsystem::UndoLast(const APlayerController* Admin)
{
	FAdminState& State = GetState(Admin);
	while (State.Placements.Num() > 0)
	{
		const TArray<TWeakObjectPtr<AActor>> Group = State.Placements.Pop();
		int32 Removed = 0;
		for (const TWeakObjectPtr<AActor>& Entry : Group)
		{
			if (AActor* Actor = Entry.Get())
			{
				Actor->Destroy();
				++Removed;
			}
		}
		if (Removed > 0)
		{
			return Removed;
		}
	}
	return 0;
}

int32 UDAAdminBuildSubsystem::ClearAll()
{
	int32 Removed = 0;
	for (const TWeakObjectPtr<AActor>& Entry : AllPlaced)
	{
		if (AActor* Actor = Entry.Get())
		{
			Actor->Destroy();
			++Removed;
		}
	}
	AllPlaced.Reset();
	for (auto& Pair : States)
	{
		Pair.Value.Placements.Reset();
	}
	return Removed;
}

int32 UDAAdminBuildSubsystem::NumPlaced() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& Entry : AllPlaced)
	{
		Count += Entry.IsValid() ? 1 : 0;
	}
	return Count;
}
