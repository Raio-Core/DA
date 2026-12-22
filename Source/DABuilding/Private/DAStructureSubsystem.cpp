// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureSubsystem.h"
#include "DABuilding.h"
#include "DAStructureActor.h"
#include "DAStructurePersistence.h"
#include "DAStructureSettings.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Persistence/DAPersistenceSubsystem.h"

UDAStructureSubsystem* UDAStructureSubsystem::GetServer(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAStructureSubsystem>() : nullptr;
}

bool UDAStructureSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAStructureSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAStructureSettings* Settings = GetDefault<UDAStructureSettings>();
	Ledger.Limits = Settings->Limits;
	Ledger.PartRules = Settings->Parts;

	UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (!Persistence)
	{
		return;
	}
	TWeakObjectPtr<UDAStructureSubsystem> WeakThis(this);
	Persistence->RegisterWorldSection(DAStructurePersistence::SectionId, DAStructurePersistence::SectionVersion,
		[WeakThis](TArray<uint8>& OutData)
		{
			const UDAStructureSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return false;
			}
			DAStructurePersistence::Write(Self->Ledger, OutData);
			return true;
		},
		[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDAStructureSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return false;
			}
			TArray<FDAStructureRecord> Records;
			int64 NextId = 1;
			if (!DAStructurePersistence::Read(SavedVersion, Data, Records, NextId, OutError))
			{
				Self->bLoadRefused = true;
				return false;
			}
			Self->Ledger.Restore(MoveTemp(Records), NextId);
			TArray<const FDAStructureRecord*> Restored;
			Self->Ledger.GetAll(Restored);
			for (const FDAStructureRecord* Record : Restored)
			{
				Self->Show(Record->View);
			}
			UE_LOG(LogDABuilding, Log, TEXT("Loaded %d structures (%d pieces)."), Self->Ledger.Num(), Self->Ledger.GetNumParts());
			return true;
		});
}

bool UDAStructureSubsystem::IsReady() const
{
	if (bLoadRefused)
	{
		return false;
	}
	const UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	return !Persistence || Persistence->GetState() == EDAPersistenceState::Disabled || Persistence->GetState() == EDAPersistenceState::Running;
}

double UDAStructureSubsystem::GetWorldSeconds() const
{
	if (WorldClock)
	{
		return WorldClock();
	}
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() * GetDefault<UDAStructureSettings>()->FallbackTimeRatio : 0.0;
}

EDAStructureResult UDAStructureSubsystem::RequestStructure(const FDAStructureRequest& Request, FDAStructureId& OutId)
{
	OutId = FDAStructureId();
	if (!IsReady())
	{
		return EDAStructureResult::NotReady;
	}
	const EDAStructureResult Result = Ledger.RequestStructure(Request, GetWorldSeconds(), OutId);
	if (Result == EDAStructureResult::Ok)
	{
		// Copied: a listener may change the ledger.
		const FDAStructureView View = Ledger.Find(OutId)->View;
		Show(View);
		OnStructureChanged.Broadcast(View, View.State);
	}
	return Result;
}

EDAStructureResult UDAStructureSubsystem::Change(FDAStructureId Id, TFunctionRef<EDAStructureResult()> Apply)
{
	if (!IsReady())
	{
		return EDAStructureResult::NotReady;
	}
	const FDAStructureRecord* Record = Ledger.Find(Id);
	if (!Record)
	{
		return EDAStructureResult::UnknownStructure;
	}
	const EDAStructureState OldState = Record->View.State;
	const EDAStructureResult Result = Apply();
	if (Result == EDAStructureResult::Ok)
	{
		const FDAStructureView View = Record->View;
		Show(View);
		OnStructureChanged.Broadcast(View, OldState);
	}
	return Result;
}

EDAStructureResult UDAStructureSubsystem::SetProgress(FDAStructureId Id, float NewProgress)
{
	return Change(Id, [&] { return Ledger.SetProgress(Id, NewProgress, GetWorldSeconds()); });
}

EDAStructureResult UDAStructureSubsystem::DeliverMaterials(FDAStructureId Id, const TArray<FDAItemAmount>& Offered, TArray<FDAItemAmount>& OutAccepted)
{
	OutAccepted.Reset();
	return Change(Id, [&] { return Ledger.DeliverMaterials(Id, Offered, GetWorldSeconds(), OutAccepted); });
}

EDAStructureResult UDAStructureSubsystem::SetState(FDAStructureId Id, EDAStructureState NewState)
{
	return Change(Id, [&] { return Ledger.SetState(Id, NewState, GetWorldSeconds()); });
}

EDAStructureResult UDAStructureSubsystem::ChangeIntegrity(FDAStructureId Id, float Delta, FName Cause)
{
	const EDAStructureResult Result = Change(Id, [&] { return Ledger.ChangeIntegrity(Id, Delta, GetWorldSeconds()); });
	if (Result == EDAStructureResult::Ok)
	{
		UE_LOG(LogDABuilding, Verbose, TEXT("Structure %lld integrity %+.1f (%s)."), Id.Value, Delta, *Cause.ToString());
	}
	return Result;
}

EDAStructureResult UDAStructureSubsystem::SetOwner(FDAStructureId Id, EDAStructureOwnerKind OwnerKind, const FString& OwnerKey)
{
	return Change(Id, [&] { return Ledger.SetOwner(Id, OwnerKind, OwnerKey); });
}

EDAStructureResult UDAStructureSubsystem::SetParts(FDAStructureId Id, const TArray<FDAStructurePart>& Parts, FString* OutReason)
{
	return Change(Id, [&] { return Ledger.SetParts(Id, Parts, OutReason); });
}

EDAStructureResult UDAStructureSubsystem::ClearStructure(FDAStructureId Id)
{
	if (!IsReady())
	{
		return EDAStructureResult::NotReady;
	}
	const EDAStructureResult Result = Ledger.Clear(Id);
	if (Result == EDAStructureResult::Ok)
	{
		TWeakObjectPtr<ADAStructureActor> Actor;
		if (Actors.RemoveAndCopyValue(Id, Actor) && Actor.IsValid())
		{
			Actor->Destroy();
		}
	}
	return Result;
}

bool UDAStructureSubsystem::Find(FDAStructureId Id, FDAStructureView& OutView) const
{
	const FDAStructureRecord* Record = Ledger.Find(Id);
	if (Record)
	{
		OutView = Record->View;
	}
	return Record != nullptr;
}

bool UDAStructureSubsystem::FindByKey(FName CallerKey, FDAStructureView& OutView) const
{
	const FDAStructureRecord* Record = Ledger.FindByKey(CallerKey);
	if (Record)
	{
		OutView = Record->View;
	}
	return Record != nullptr;
}

void UDAStructureSubsystem::GetInRegion(FName Region, TArray<FDAStructureView>& OutViews) const
{
	OutViews.Reset();
	TArray<const FDAStructureRecord*> Records;
	Ledger.GetInRegion(Region, Records);
	for (const FDAStructureRecord* Record : Records)
	{
		OutViews.Add(Record->View);
	}
}

bool UDAStructureSubsystem::IsFootprintClear(const FTransform& Transform, const FVector2D& HalfExtent, FName* OutBlocker) const
{
	return Ledger.IsFootprintClear(FDAFootprint(Transform, HalfExtent), OutBlocker);
}

void UDAStructureSubsystem::RegisterKeepClear(FName Key, const FTransform& Transform, const FVector2D& HalfExtent)
{
	Ledger.SetKeepClear(Key, FDAFootprint(Transform, HalfExtent));
}

void UDAStructureSubsystem::Show(const FDAStructureView& View)
{
	TWeakObjectPtr<ADAStructureActor>& Actor = Actors.FindOrAdd(View.Id);
	if (!Actor.IsValid())
	{
		UWorld* World = GetWorld();
		if (!World)
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		ADAStructureActor* Spawned = World->SpawnActor<ADAStructureActor>(ADAStructureActor::StaticClass(), View.Request.Transform, Params);
		if (!Spawned)
		{
			UE_LOG(LogDABuilding, Warning, TEXT("Structure %lld is saved but could not be shown."), View.Id.Value);
			return;
		}
		Spawned->SetNetCullDistanceSquared(FMath::Square(GetDefault<UDAStructureSettings>()->VisibleDistance));
		Actor = Spawned;
	}
	Actor->SetLooks(FDAStructureLooks::From(View));
}

#if !UE_BUILD_SHIPPING
namespace DAStructureConsole
{
	/** One house in every state, side by side in front of the first player, to look at and walk into. */
	void ShowStates(UWorld* World)
	{
		UDAStructureSubsystem* Structures = UDAStructureSubsystem::GetServer(World);
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Structures || !Pawn)
		{
			return;
		}
		const FTransform Facing(FRotator(0.0, Pawn->GetActorRotation().Yaw, 0.0), Pawn->GetActorLocation() - FVector(0.0, 0.0, 90.0));
		const float Steps[] = { 0.f, 0.1f, 0.35f, 0.6f, 0.9f, 1.f, 1.f, 1.f };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Steps); ++Index)
		{
			FDAStructureRequest Request;
			Request.CallerKey = *FString::Printf(TEXT("Debug_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Short));
			Request.Purpose = TEXT("Home");
			Request.Seed = FMath::Rand();
			// The front faces the player.
			Request.Transform = FTransform(FRotator(0.0, 180.0, 0.0), FVector(1800.0, (Index - 3.5) * 1700.0, 0.0)) * Facing;
			FDAStructureId Id;
			const EDAStructureResult Result = Structures->RequestStructure(Request, Id);
			UE_LOG(LogDABuilding, Display, TEXT("Debug house %d: %s."), Index, *UEnum::GetValueAsString(Result));
			if (Result != EDAStructureResult::Ok)
			{
				continue;
			}
			Structures->SetProgress(Id, Steps[Index]);
			if (Index >= 6)
			{
				Structures->SetState(Id, EDAStructureState::Derelict);
			}
			if (Index == 7)
			{
				Structures->SetState(Id, EDAStructureState::Ruined);
			}
		}
	}

	FAutoConsoleCommandWithWorld ShowStatesCommand(TEXT("DA.Building.ShowStates"),
		TEXT("Server: builds one house in every state in front of the first player. They are real structures and are saved."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&ShowStates));
}
#endif
