// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DASpentArtSubsystem.h"

#include "Art/DAArtFx.h"
#include "Art/DAPlaceholderArtRules.h"
#include "Art/DAPlaceholderArtSubsystem.h"
#include "Art/DASpentArtRules.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAGameplay.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace DASpentArtPrivate
{
	/** The component the spent mesh is measured against and hung from: the root shape, else the first static mesh. */
	UStaticMeshComponent* ReferenceShape(AActor& Actor)
	{
		if (UStaticMeshComponent* Root = Cast<UStaticMeshComponent>(Actor.GetRootComponent()); Root && Root->GetStaticMesh())
		{
			return Root;
		}
		TInlineComponentArray<UStaticMeshComponent*> Meshes;
		Actor.GetComponents(Meshes);
		for (UStaticMeshComponent* Candidate : Meshes)
		{
			if (Candidate && Candidate->GetStaticMesh() && !Candidate->IsA<UInstancedStaticMeshComponent>())
			{
				return Candidate;
			}
		}
		return nullptr;
	}
}

bool UDASpentArtSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDASpentArtSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDASpentArtSettings* Settings = GetDefault<UDASpentArtSettings>();
	if (InWorld.GetNetMode() == NM_DedicatedServer || !Settings->bEnabled || Settings->Rows.IsEmpty())
	{
		return;
	}
	MomentDistance = Settings->MomentDistance;
	ResolveRows();
	if (Rows.IsEmpty())
	{
		return;
	}
	bActive = true;
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		WatchNextTick(*It);
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UDASpentArtSubsystem::WatchNextTick));
	InWorld.GetTimerManager().SetTimer(CheckTimer, FTimerDelegate::CreateUObject(this, &UDASpentArtSubsystem::CheckNow), Settings->CheckSeconds, true);
	UE_LOG(LogDAGameplay, Log, TEXT("Spent art: %d look(s) ready"), Rows.Num());
}

void UDASpentArtSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		if (SpawnHandle.IsValid())
		{
			World->RemoveOnActorSpawnedHandler(SpawnHandle);
		}
		World->GetTimerManager().ClearTimer(CheckTimer);
	}
	SpawnHandle.Reset();
	Rows.Reset();
	Watched.Reset();
	KeepLoaded.Reset();
	Seen.Reset();
	bActive = false;
	Super::Deinitialize();
}

void UDASpentArtSubsystem::ResolveRows()
{
	Rows.Reset();
	KeepLoaded.Reset();
	for (const FDASpentArt& Row : GetDefault<UDASpentArtSettings>()->Rows)
	{
		// A row for a class or mesh this machine does not have is skipped: the live look stays.
		UClass* Class = Row.ActorClass.LoadSynchronous();
		UStaticMesh* SpentMesh = Row.Mesh.LoadSynchronous();
		if (!Class || !SpentMesh || Row.StateProperty.IsNone())
		{
			UE_LOG(LogDAGameplay, Verbose, TEXT("Spent art: %s skipped (%s)"), *Row.Slot.ToString(),
				!Class ? TEXT("class missing") : (!SpentMesh ? TEXT("mesh missing") : TEXT("no state property")));
			continue;
		}
		FResolvedRow& Resolved = Rows.AddDefaulted_GetRef();
		Resolved.Row = Row;
		Resolved.ActorClass = Class;
		Resolved.Mesh = SpentMesh;
		Resolved.ClassDepth = FDAArtFx::ClassDepth(Class);
		KeepLoaded.Add(Class);
		KeepLoaded.Add(SpentMesh);
		for (const TSoftObjectPtr<UMaterialInterface>& Soft : Row.Materials)
		{
			UMaterialInterface* Material = Soft.LoadSynchronous();
			Resolved.Materials.Add(Material);
			if (Material)
			{
				KeepLoaded.Add(Material);
			}
		}
		if (UObject* Effect = Row.SpentEffect.LoadSynchronous(); FDAArtFx::IsEffectAsset(Effect))
		{
			Resolved.Effect = Effect;
			KeepLoaded.Add(Effect);
		}
		if (USoundBase* Sound = Row.SpentSound.LoadSynchronous())
		{
			Resolved.Sound = Sound;
			KeepLoaded.Add(Sound);
		}
	}
}

int32 UDASpentArtSubsystem::FindRow(const AActor& Actor) const
{
	int32 Best = INDEX_NONE;
	int32 BestScore = -1;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FResolvedRow& Resolved = Rows[Index];
		const UClass* Class = Resolved.ActorClass.Get();
		if (!Class || !Actor.IsA(Class) || !FDAArtFx::PropertyMatches(Actor, Resolved.Row.MatchProperty, Resolved.Row.MatchValue))
		{
			continue;
		}
		const int32 Score = FDAPlaceholderArtRules::Specificity(Resolved.ClassDepth, !Resolved.Row.MatchProperty.IsNone());
		if (Score > BestScore)
		{
			Best = Index;
			BestScore = Score;
		}
	}
	return Best;
}

void UDASpentArtSubsystem::WatchNextTick(AActor* Actor)
{
	// A frame late, so replicated Kind and state have arrived and the placeholder swap has run.
	UWorld* World = GetWorld();
	if (!bActive || !World || !Actor)
	{
		return;
	}
	TWeakObjectPtr<AActor> WeakActor(Actor);
	TWeakObjectPtr<UDASpentArtSubsystem> WeakThis(this);
	World->GetTimerManager().SetTimerForNextTick([WeakThis, WeakActor]()
	{
		if (WeakThis.IsValid() && WeakActor.IsValid())
		{
			WeakThis->Watch(WeakActor.Get());
		}
	});
}

bool UDASpentArtSubsystem::Watch(AActor* Actor)
{
	if (!bActive || !IsValid(Actor) || Seen.Contains(Actor))
	{
		return false;
	}
	Seen.Add(Actor);
	const int32 RowIndex = FindRow(*Actor);
	if (RowIndex == INDEX_NONE)
	{
		return false;
	}
	const FDASpentArt& Row = Rows[RowIndex].Row;
	if (!Row.BlueprintEvent.IsNone() && Actor->GetClass()->IsFunctionImplementedInScript(Row.BlueprintEvent))
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("Spent art: %s left alone (its Blueprint implements %s)"), *Actor->GetName(), *Row.BlueprintEvent.ToString());
		return false;
	}
	if (!DASpentArtPrivate::ReferenceShape(*Actor))
	{
		return false;
	}
	if (UDAPlaceholderArtSubsystem* Placeholders = GetWorld()->GetSubsystem<UDAPlaceholderArtSubsystem>())
	{
		// Dress first, so the live look this system hides is the pack mesh and the engine shape never comes back.
		Placeholders->DressActor(Actor);
	}
	FWatched& Entry = Watched.AddDefaulted_GetRef();
	Entry.Actor = Actor;
	Entry.Row = RowIndex;
	return true;
}

void UDASpentArtSubsystem::CheckNow()
{
	for (int32 Index = Watched.Num() - 1; Index >= 0; --Index)
	{
		FWatched& Entry = Watched[Index];
		const AActor* Actor = Entry.Actor.Get();
		if (!Actor || !Rows.IsValidIndex(Entry.Row))
		{
			Watched.RemoveAtSwap(Index);
			continue;
		}
		const FDASpentArt& Row = Rows[Entry.Row].Row;
		bool bFound = false;
		bool bNumeric = false;
		double Number = 0.0;
		const FString Text = FDAArtFx::ReadProperty(*Actor, Row.StateProperty, bFound, bNumeric, Number);
		if (!bFound)
		{
			continue;
		}
		const bool bNowSpent = FDASpentArtRules::IsSpent(Row.Test, Text, bNumeric, Number, Row.SpentValue);
		if (!Entry.bChecked || bNowSpent != Entry.bSpent)
		{
			// The crash and the dust only for a change seen while watching, not for the state found on arrival.
			SetSpent(Entry, bNowSpent, Entry.bChecked);
			Entry.bChecked = true;
		}
	}
}

int32 UDASpentArtSubsystem::GetSpentCount() const
{
	int32 Count = 0;
	for (const FWatched& Entry : Watched)
	{
		Count += Entry.bSpent ? 1 : 0;
	}
	return Count;
}

void UDASpentArtSubsystem::SetSpent(FWatched& Entry, bool bSpent, bool bMoment)
{
	AActor* Actor = Entry.Actor.Get();
	if (!Actor || !Rows.IsValidIndex(Entry.Row) || Entry.bSpent == bSpent)
	{
		Entry.bSpent = bSpent;
		return;
	}
	const FResolvedRow& Resolved = Rows[Entry.Row];
	Entry.bSpent = bSpent;
	if (bSpent)
	{
		if (!Resolved.Row.bKeepLiveLook)
		{
			TInlineComponentArray<UStaticMeshComponent*> Meshes;
			Actor->GetComponents(Meshes);
			for (UStaticMeshComponent* Mesh : Meshes)
			{
				// Only what is drawn, and never our own spent mesh. Hidden in game only: collision stays.
				if (Mesh && Mesh != Entry.SpentLook.Get() && Mesh->IsVisible() && !Mesh->IsA<UInstancedStaticMeshComponent>())
				{
					Mesh->SetHiddenInGame(true, false);
					Entry.Hidden.Add(Mesh);
				}
			}
		}
		UStaticMeshComponent* SpentLook = Entry.SpentLook.Get();
		if (!SpentLook)
		{
			SpentLook = MakeSpentLook(*Actor, Resolved);
			Entry.SpentLook = SpentLook;
		}
		if (SpentLook)
		{
			SpentLook->SetHiddenInGame(false, false);
		}
		if (bMoment)
		{
			PlayMoment(*Actor, Resolved);
		}
	}
	else
	{
		if (UStaticMeshComponent* SpentLook = Entry.SpentLook.Get())
		{
			SpentLook->SetHiddenInGame(true, false);
		}
		for (const TWeakObjectPtr<UStaticMeshComponent>& Weak : Entry.Hidden)
		{
			if (UStaticMeshComponent* Mesh = Weak.Get())
			{
				Mesh->SetHiddenInGame(false, false);
			}
		}
		Entry.Hidden.Reset();
	}
}

UStaticMeshComponent* UDASpentArtSubsystem::MakeSpentLook(AActor& Actor, const FResolvedRow& Resolved) const
{
	UStaticMeshComponent* Shape = DASpentArtPrivate::ReferenceShape(Actor);
	UStaticMesh* SpentMesh = Resolved.Mesh.Get();
	if (!Shape || !SpentMesh)
	{
		return nullptr;
	}
	const FVector ShapeScale = Shape->GetComponentScale();
	const FTransform Dress = FDAPlaceholderArtRules::ComputeDressTransform(
		Shape->GetStaticMesh()->GetBoundingBox(), ShapeScale, SpentMesh->GetBoundingBox(), FDASpentArtRules::AsPlacement(Resolved.Row));

	UStaticMeshComponent* Look = NewObject<UStaticMeshComponent>(&Actor, NAME_None, RF_Transient | RF_TextExportTransient | RF_DuplicateTransient);
	Look->SetStaticMesh(SpentMesh);
	for (int32 Slot = 0; Slot < Resolved.Materials.Num(); ++Slot)
	{
		if (UMaterialInterface* Material = Resolved.Materials[Slot].Get())
		{
			Look->SetMaterial(Slot, Material);
		}
	}
	Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look->SetCanEverAffectNavigation(false);
	Look->SetGenerateOverlapEvents(false);
	Look->SetMobility(Shape->Mobility);
	Look->SetupAttachment(Shape);
	Look->SetRelativeTransform(FDAPlaceholderArtRules::ToRelative(Dress, ShapeScale));
	Look->RegisterComponent();
	return Look;
}

void UDASpentArtSubsystem::PlayMoment(AActor& Actor, const FResolvedRow& Resolved) const
{
	UObject* Effect = Resolved.Effect.Get();
	USoundBase* Sound = Resolved.Sound.Get();
	UWorld* World = GetWorld();
	if ((!Effect && !Sound) || !World || !Actor.GetRootComponent())
	{
		return;
	}
	if (const APlayerController* Controller = World->GetFirstPlayerController(); Controller && Controller->PlayerCameraManager)
	{
		if (FVector::DistSquared(Controller->PlayerCameraManager->GetCameraLocation(), Actor.GetActorLocation()) > FMath::Square(static_cast<double>(MomentDistance)))
		{
			return;
		}
	}
	FVector Origin = FVector::ZeroVector;
	FVector Extent = FVector::ZeroVector;
	Actor.GetActorBounds(false, Origin, Extent);
	if (Effect)
	{
		FDAArtFx::SpawnEffect(Effect, Actor.GetRootComponent(), Origin, FVector::OneVector, true);
	}
	if (UAudioComponent* Audio = FDAArtFx::MakeSound(Sound, nullptr, Actor.GetRootComponent(), Origin, Resolved.Row.SoundVolume, Resolved.Row.SoundFalloff, true))
	{
		Audio->Play();
	}
}
