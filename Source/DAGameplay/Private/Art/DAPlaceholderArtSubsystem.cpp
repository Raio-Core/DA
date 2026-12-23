// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DAPlaceholderArtSubsystem.h"

#include "Art/DAPlaceholderArtRules.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAGameplay.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

namespace DAPlaceholderArtPrivate
{
	int32 DepthBelowActor(const UClass* Class)
	{
		int32 Depth = 0;
		for (const UClass* Step = Class; Step && Step != AActor::StaticClass(); Step = Step->GetSuperClass())
		{
			++Depth;
		}
		return Depth;
	}

	bool PropertyMatches(const AActor& Actor, FName PropertyName, const FString& Wanted)
	{
		if (PropertyName.IsNone())
		{
			return true;
		}
		const FProperty* Property = FindFProperty<FProperty>(Actor.GetClass(), PropertyName);
		if (!Property)
		{
			return false;
		}
		FString Exported;
		Property->ExportTextItem_InContainer(Exported, &Actor, nullptr, nullptr, PPF_None);
		return FDAPlaceholderArtRules::ValueMatches(Exported, Wanted);
	}

	bool ShowsPlaceholder(const UStaticMeshComponent& Component)
	{
		const UStaticMesh* Current = Component.GetStaticMesh();
		// IsVisible is false for a component hidden in game, so a shape that was already swapped is skipped.
		return Current && Component.IsVisible()
			&& !Component.IsA<UInstancedStaticMeshComponent>()
			&& FDAPlaceholderArtRules::IsPlaceholderMeshPath(Current->GetPathName());
	}
}

bool UDAPlaceholderArtSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAPlaceholderArtSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAPlaceholderArtSettings* Settings = GetDefault<UDAPlaceholderArtSettings>();
	if (InWorld.GetNetMode() == NM_DedicatedServer || !Settings->bEnabled || Settings->Swaps.IsEmpty())
	{
		return;
	}
	ResolveSwaps();
	if (Resolved.IsEmpty())
	{
		return;
	}
	bActive = true;
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		DressActor(*It);
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UDAPlaceholderArtSubsystem::DressNextTick));
	UE_LOG(LogDAGameplay, Log, TEXT("Placeholder art: %d swap(s) ready, %d actor(s) dressed at begin play"), Resolved.Num(), DressedCount);
}

void UDAPlaceholderArtSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld(); World && SpawnHandle.IsValid())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	SpawnHandle.Reset();
	Resolved.Reset();
	KeepLoaded.Reset();
	Dressed.Reset();
	bActive = false;
	Super::Deinitialize();
}

void UDAPlaceholderArtSubsystem::ResolveSwaps()
{
	using namespace DAPlaceholderArtPrivate;
	Resolved.Reset();
	KeepLoaded.Reset();
	for (const FDAPlaceholderArt& Art : GetDefault<UDAPlaceholderArtSettings>()->Swaps)
	{
		// Loaded once here, at begin play, so no swap hitches later. A row for a class or mesh this machine does not
		// have is skipped: the engine shape keeps showing.
		UClass* Class = Art.ActorClass.LoadSynchronous();
		UStaticMesh* PackMesh = Art.Mesh.LoadSynchronous();
		if (!Class || !PackMesh)
		{
			UE_LOG(LogDAGameplay, Verbose, TEXT("Placeholder art: %s skipped (%s missing)"), *Art.Slot.ToString(), Class ? TEXT("mesh") : TEXT("class"));
			continue;
		}
		FResolvedSwap& Swap = Resolved.AddDefaulted_GetRef();
		Swap.Art = Art;
		Swap.ActorClass = Class;
		Swap.Mesh = PackMesh;
		Swap.ClassDepth = DepthBelowActor(Class);
		KeepLoaded.Add(Class);
		KeepLoaded.Add(PackMesh);
		for (const TSoftObjectPtr<UMaterialInterface>& Soft : Art.Materials)
		{
			UMaterialInterface* Material = Soft.LoadSynchronous();
			Swap.Materials.Add(Material);
			if (Material)
			{
				KeepLoaded.Add(Material);
			}
		}
	}
}

const UDAPlaceholderArtSubsystem::FResolvedSwap* UDAPlaceholderArtSubsystem::FindSwap(const AActor& Actor) const
{
	using namespace DAPlaceholderArtPrivate;
	const FResolvedSwap* Best = nullptr;
	int32 BestScore = -1;
	for (const FResolvedSwap& Swap : Resolved)
	{
		const UClass* Class = Swap.ActorClass.Get();
		if (!Class || !Actor.IsA(Class) || !PropertyMatches(Actor, Swap.Art.MatchProperty, Swap.Art.MatchValue))
		{
			continue;
		}
		const int32 Score = FDAPlaceholderArtRules::Specificity(Swap.ClassDepth, !Swap.Art.MatchProperty.IsNone());
		if (Score > BestScore)
		{
			Best = &Swap;
			BestScore = Score;
		}
	}
	return Best;
}

void UDAPlaceholderArtSubsystem::DressNextTick(AActor* Actor)
{
	// An actor spawned by replication gets its first property values (a node's Kind, a station's tag) after the spawn
	// callback, so wait a frame before deciding which swap fits.
	UWorld* World = GetWorld();
	if (!bActive || !World || !Actor)
	{
		return;
	}
	TWeakObjectPtr<AActor> WeakActor(Actor);
	TWeakObjectPtr<UDAPlaceholderArtSubsystem> WeakThis(this);
	World->GetTimerManager().SetTimerForNextTick([WeakThis, WeakActor]()
	{
		if (WeakThis.IsValid() && WeakActor.IsValid())
		{
			WeakThis->DressActor(WeakActor.Get());
		}
	});
}

int32 UDAPlaceholderArtSubsystem::DressActor(AActor* Actor)
{
	using namespace DAPlaceholderArtPrivate;
	if (!bActive || !IsValid(Actor) || Dressed.Contains(Actor))
	{
		return 0;
	}
	TInlineComponentArray<UStaticMeshComponent*> Shapes;
	Actor->GetComponents(Shapes);
	Shapes.RemoveAll([](const UStaticMeshComponent* Component) { return !Component || !ShowsPlaceholder(*Component); });
	if (Shapes.IsEmpty())
	{
		return 0;
	}
	const FResolvedSwap* Swap = FindSwap(*Actor);
	UStaticMesh* PackMesh = Swap ? Swap->Mesh.Get() : nullptr;
	if (!PackMesh)
	{
		return 0;
	}
	Dressed.Add(Actor);
	int32 Swapped = 0;
	for (UStaticMeshComponent* Shape : Shapes)
	{
		const FVector ShapeScale = Shape->GetComponentScale();
		const FTransform Dress = FDAPlaceholderArtRules::ComputeDressTransform(
			Shape->GetStaticMesh()->GetBoundingBox(), ShapeScale, PackMesh->GetBoundingBox(), Swap->Art);

		UStaticMeshComponent* Look = NewObject<UStaticMeshComponent>(Actor, NAME_None, RF_Transient | RF_TextExportTransient | RF_DuplicateTransient);
		Look->SetStaticMesh(PackMesh);
		for (int32 Index = 0; Index < Swap->Materials.Num(); ++Index)
		{
			if (UMaterialInterface* Material = Swap->Materials[Index].Get())
			{
				Look->SetMaterial(Index, Material);
			}
		}
		Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Look->SetCanEverAffectNavigation(false);
		Look->SetGenerateOverlapEvents(false);
		Look->SetMobility(Shape->Mobility);
		Look->SetupAttachment(Shape);
		Look->SetRelativeTransform(FDAPlaceholderArtRules::ToRelative(Dress, ShapeScale));
		Look->RegisterComponent();

		// Hidden, not removed: the prompt's visibility sweep and the collision keep using the shape.
		Shape->SetHiddenInGame(true, false);
		++Swapped;
	}
	++DressedCount;
	UE_LOG(LogDAGameplay, Verbose, TEXT("Placeholder art: %s dressed as %s (%d shape(s))"), *Actor->GetName(), *Swap->Art.Slot.ToString(), Swapped);
	return Swapped;
}
