// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureSubsystem.h"
#include "DABuilding.h"
#include "DAStructureActor.h"
#include "DAStructurePersistence.h"
#include "DAStructureSettings.h"
#include "DATestCastle.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
			int64 UpkeepClock = 0;
			if (!DAStructurePersistence::Read(SavedVersion, Data, Records, NextId, OutError, &UpkeepClock))
			{
				Self->bLoadRefused = true;
				return false;
			}
			Self->Ledger.Restore(MoveTemp(Records), NextId, UpkeepClock);
			TArray<const FDAStructureRecord*> Restored;
			Self->Ledger.GetAll(Restored);
			for (const FDAStructureRecord* Record : Restored)
			{
				Self->Show(*Record);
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
		const FDAStructureRecord* Record = Ledger.Find(OutId);
		const FDAStructureView View = Record->View;
		Show(*Record);
		OnStructureChanged.Broadcast(View, View.State);
	}
	return Result;
}

EDAStructureResult UDAStructureSubsystem::Change(FDAStructureId Id, TFunctionRef<EDAStructureResult()> Apply, bool bNewParts)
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
		Show(*Record, bNewParts);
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
	return Change(Id, [&] { return Ledger.SetParts(Id, Parts, OutReason); }, /*bNewParts*/ true);
}

EDAStructureResult UDAStructureSubsystem::AddPart(FDAStructureId Id, const FDAStructurePart& NewPart, EDAPartProblem* OutProblem)
{
	return Change(Id, [&] { return Ledger.AddPart(Id, NewPart, GetWorldSeconds(), OutProblem); }, /*bNewParts*/ true);
}

EDAStructureResult UDAStructureSubsystem::RemovePart(FDAStructureId Id, uint32 PackedPart, EDAPartProblem* OutProblem)
{
	return Change(Id, [&] { return Ledger.RemovePart(Id, PackedPart, GetWorldSeconds(), OutProblem); }, /*bNewParts*/ true);
}

EDAStructureResult UDAStructureSubsystem::SetUpkeepPaidUntil(FDAStructureId Id, int64 PaidUntil)
{
	return Change(Id, [&] { return Ledger.SetUpkeepPaidUntil(Id, PaidUntil); });
}

void UDAStructureSubsystem::AdvanceUpkeepClock(int64 Now, int64 MaxGap)
{
	if (IsReady())
	{
		Ledger.AdvanceUpkeepClock(Now, MaxGap);
	}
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

void UDAStructureSubsystem::Show(const FDAStructureRecord& Record, bool bNewParts)
{
	const FDAStructureView& View = Record.View;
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
		bNewParts = true;
	}
	Actor->SetStructure(FDAStructureLooks::From(View, Record.Parts.Num()), bNewParts ? &Record.Parts : nullptr);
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

	/** A castle of so many pieces in front of the first player, with how long each step took. */
	void TestCastle(const TArray<FString>& Args, UWorld* World)
	{
		UDAStructureSubsystem* Structures = UDAStructureSubsystem::GetServer(World);
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Structures || !Pawn)
		{
			UE_LOG(LogDABuilding, Warning, TEXT("DA.Building.TestCastle needs a server with a player on it."));
			return;
		}
		const int32 Count = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 3000;
		const float Progress = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 1.f;
		TArray<FDAStructurePart> Parts;
		FDATestCastle::Make(Count, Parts);

		const double Half = (FDATestCastle::HalfCells + 0.5) * Structures->GetLedger().PartRules.CellSize + 100.0;
		const FTransform Facing(FRotator(0.0, Pawn->GetActorRotation().Yaw, 0.0), Pawn->GetActorLocation() - FVector(0.0, 0.0, 90.0));
		FDAStructureRequest Request;
		Request.CallerKey = *FString::Printf(TEXT("Debug_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Short));
		Request.Purpose = TEXT("Castle");
		Request.PlotHalfExtent = FVector2D(Half, Half);
		// The gate faces the player.
		Request.Transform = FTransform(FRotator(0.0, 180.0, 0.0), FVector(Half + 1000.0, 0.0, 0.0)) * Facing;
		FDAStructureId Id;
		EDAStructureResult Result = Structures->RequestStructure(Request, Id);
		FString Reason;
		const double Start = FPlatformTime::Seconds();
		if (Result == EDAStructureResult::Ok)
		{
			Result = Structures->SetParts(Id, Parts, &Reason);
		}
		const double Placed = FPlatformTime::Seconds();
		if (Result != EDAStructureResult::Ok)
		{
			UE_LOG(LogDABuilding, Warning, TEXT("Test castle refused: %s %s"), *UEnum::GetValueAsString(Result), *Reason);
			Structures->ClearStructure(Id);
			return;
		}
		Structures->SetProgress(Id, Progress);
		UE_LOG(LogDABuilding, Display, TEXT("Test castle: %d pieces, about %.1f KB to each player. Checking and storing %.2f ms, building it on the server %.2f ms."),
			Parts.Num(), Parts.Num() * sizeof(uint32) / 1024.0, (Placed - Start) * 1000.0, (FPlatformTime::Seconds() - Placed) * 1000.0);
	}

	/** What this machine has built, server or client. */
	void Measure(UWorld* World)
	{
		if (!World)
		{
			return;
		}
		FDAStructureDrawStats Total;
		int32 Num = 0;
		for (TActorIterator<ADAStructureActor> It(World); It; ++It)
		{
			const FDAStructureDrawStats& Stats = It->GetDrawStats();
			++Num;
			Total.Shown += Stats.Shown;
			Total.WithoutMesh += Stats.WithoutMesh;
			Total.Boxes += Stats.Boxes;
			Total.MeshCopies += Stats.MeshCopies;
			Total.Milliseconds = FMath::Max(Total.Milliseconds, Stats.Milliseconds);
			if (It->GetLooks().NumParts > 0)
			{
				UE_LOG(LogDABuilding, Display, TEXT("Structure %lld: %d of %d pieces received, %d shown, %d without a kit mesh, %d boxes, %d mesh copies, last built in %.2f ms."),
					It->GetLooks().Id, It->GetNumPartsReceived(), static_cast<int32>(It->GetLooks().NumParts), Stats.Shown, Stats.WithoutMesh, Stats.Boxes,
					Stats.MeshCopies, Stats.Milliseconds);
			}
		}
		UE_LOG(LogDABuilding, Display, TEXT("%d structures here: %d pieces shown, %d without a kit mesh, %d boxes, %d mesh copies, slowest build %.2f ms."),
			Num, Total.Shown, Total.WithoutMesh, Total.Boxes, Total.MeshCopies, Total.Milliseconds);
	}

	/** Takes away what the two commands above built, and nothing else. */
	void ClearDebug(UWorld* World)
	{
		UDAStructureSubsystem* Structures = UDAStructureSubsystem::GetServer(World);
		if (!Structures)
		{
			return;
		}
		TArray<const FDAStructureRecord*> Records;
		Structures->GetLedger().GetAll(Records);
		TArray<FDAStructureId> Ids;
		for (const FDAStructureRecord* Record : Records)
		{
			if (Record->View.Request.CallerKey.ToString().StartsWith(TEXT("Debug_")))
			{
				Ids.Add(Record->View.Id);
			}
		}
		int32 Cleared = 0;
		for (const FDAStructureId& Id : Ids)
		{
			// Only stakes and ruins can be cleared; for those two this changes nothing.
			Structures->ChangeIntegrity(Id, -100.f, TEXT("Debug"));
			Cleared += Structures->ClearStructure(Id) == EDAStructureResult::Ok ? 1 : 0;
		}
		UE_LOG(LogDABuilding, Display, TEXT("Cleared %d of %d debug structures."), Cleared, Ids.Num());
	}

	FAutoConsoleCommandWithWorldAndArgs TestCastleCommand(TEXT("DA.Building.TestCastle"),
		TEXT("Server: [pieces=3000] [progress=1]. Builds a castle in front of the first player and logs how long it took. It is a real structure and is saved."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TestCastle));

	FAutoConsoleCommandWithWorld MeasureCommand(TEXT("DA.Building.Measure"),
		TEXT("Server or client: logs how many pieces, boxes and mesh copies this machine has built, and how long that took."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Measure));

	FAutoConsoleCommandWithWorld ClearDebugCommand(TEXT("DA.Building.ClearDebug"),
		TEXT("Server: removes every structure made by DA.Building.ShowStates and DA.Building.TestCastle."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&ClearDebug));
}
#endif
