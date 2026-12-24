// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DAStationLifeSubsystem.h"

#include "Art/DAArtFx.h"
#include "Art/DAPlaceholderArtRules.h"
#include "Art/DAPlaceholderArtSubsystem.h"
#include "Art/DAStationLifeRules.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAGameplay.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "MaterialTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace DAStationLifePrivate
{
	/** How often lights flicker and sounds are checked. Twenty times a second is smooth enough for firelight. */
	constexpr float PulseSeconds = 0.05f;
}

bool UDAStationLifeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAStationLifeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAStationLifeSettings* Settings = GetDefault<UDAStationLifeSettings>();
	if (InWorld.GetNetMode() == NM_DedicatedServer || !Settings->bEnabled || Settings->Stations.IsEmpty())
	{
		return;
	}
	MaxDistance = Settings->MaxDistance;
	ResolveRows();
	if (Rows.IsEmpty())
	{
		return;
	}
	bActive = true;
	Stream.Initialize(static_cast<int32>(FDAStationLifeRules::SeedFor(InWorld.GetName())));
	// A frame late, like the placeholder swaps, so stations are dressed (and replicated tags have arrived) first.
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		LiveNextTick(*It);
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UDAStationLifeSubsystem::LiveNextTick));
	InWorld.GetTimerManager().SetTimer(PulseTimer, FTimerDelegate::CreateUObject(this, &UDAStationLifeSubsystem::Pulse),
		DAStationLifePrivate::PulseSeconds, true);
	UE_LOG(LogDAGameplay, Log, TEXT("Living stations: %d kind(s) ready"), Rows.Num());
}

void UDAStationLifeSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		if (SpawnHandle.IsValid())
		{
			World->RemoveOnActorSpawnedHandler(SpawnHandle);
		}
		World->GetTimerManager().ClearTimer(PulseTimer);
	}
	SpawnHandle.Reset();
	Rows.Reset();
	Living.Reset();
	KeepLoaded.Reset();
	Done.Reset();
	bActive = false;
	Super::Deinitialize();
}

void UDAStationLifeSubsystem::ResolveRows()
{
	Rows.Reset();
	KeepLoaded.Reset();
	for (const FDAStationLife& Life : GetDefault<UDAStationLifeSettings>()->Stations)
	{
		// Loaded once, at begin play, so nothing hitches later. A row for a class this machine does not have is skipped;
		// a missing effect or sound only leaves that part out.
		UClass* Class = Life.ActorClass.LoadSynchronous();
		if (!Class)
		{
			UE_LOG(LogDAGameplay, Verbose, TEXT("Living stations: %s skipped (class missing)"), *Life.Slot.ToString());
			continue;
		}
		FResolvedRow& Row = Rows.AddDefaulted_GetRef();
		Row.Life = Life;
		Row.ActorClass = Class;
		Row.ClassDepth = FDAArtFx::ClassDepth(Class);
		KeepLoaded.Add(Class);
		for (const FDAStationEffect& Effect : Life.Effects)
		{
			UObject* Asset = Effect.Effect.LoadSynchronous();
			const bool bUsable = FDAArtFx::IsEffectAsset(Asset);
			Row.Effects.Add(bUsable ? Asset : nullptr);
			if (bUsable)
			{
				KeepLoaded.Add(Asset);
			}
			else if (!Effect.Effect.IsNull())
			{
				UE_LOG(LogDAGameplay, Verbose, TEXT("Living stations: %s effect %s left out (missing, or Niagara is off)"), *Life.Slot.ToString(), *Effect.Effect.ToString());
			}
		}
		for (const FDAStationSound& Entry : Life.Sounds)
		{
			USoundBase* Sound = Entry.Sound.LoadSynchronous();
			USoundAttenuation* Attenuation = Entry.Attenuation.LoadSynchronous();
			Row.Sounds.Add(Sound);
			Row.Attenuations.Add(Attenuation);
			if (Sound)
			{
				KeepLoaded.Add(Sound);
			}
			if (Attenuation)
			{
				KeepLoaded.Add(Attenuation);
			}
		}
	}
}

int32 UDAStationLifeSubsystem::FindRow(const AActor& Actor) const
{
	int32 Best = INDEX_NONE;
	int32 BestScore = -1;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FResolvedRow& Row = Rows[Index];
		const UClass* Class = Row.ActorClass.Get();
		if (!Class || !Actor.IsA(Class) || !FDAArtFx::PropertyMatches(Actor, Row.Life.MatchProperty, Row.Life.MatchValue))
		{
			continue;
		}
		const int32 Score = FDAPlaceholderArtRules::Specificity(Row.ClassDepth, !Row.Life.MatchProperty.IsNone());
		if (Score > BestScore)
		{
			Best = Index;
			BestScore = Score;
		}
	}
	return Best;
}

void UDAStationLifeSubsystem::LiveNextTick(AActor* Actor)
{
	UWorld* World = GetWorld();
	if (!bActive || !World || !Actor)
	{
		return;
	}
	TWeakObjectPtr<AActor> WeakActor(Actor);
	TWeakObjectPtr<UDAStationLifeSubsystem> WeakThis(this);
	World->GetTimerManager().SetTimerForNextTick([WeakThis, WeakActor]()
	{
		if (WeakThis.IsValid() && WeakActor.IsValid())
		{
			WeakThis->BringToLife(WeakActor.Get());
		}
	});
}

int32 UDAStationLifeSubsystem::BringToLife(AActor* Actor)
{
	if (!bActive || !IsValid(Actor) || Done.Contains(Actor) || !Actor->GetRootComponent())
	{
		return 0;
	}
	const int32 RowIndex = FindRow(*Actor);
	if (RowIndex == INDEX_NONE)
	{
		return 0;
	}
	Done.Add(Actor);
	// Dress first (safe if already dressed), so the bounds and the glow use the pack mesh, not the engine cube.
	if (UDAPlaceholderArtSubsystem* Placeholders = GetWorld()->GetSubsystem<UDAPlaceholderArtSubsystem>())
	{
		Placeholders->DressActor(Actor);
	}

	const FResolvedRow& Row = Rows[RowIndex];
	const FDAStationLife& Life = Row.Life;
	USceneComponent* Root = Actor->GetRootComponent();
	const FTransform ActorToWorld = Actor->GetActorTransform();
	const FBox LocalBox = Actor->CalculateComponentsBoundingBoxInLocalSpace(true, false);
	auto WorldPoint = [&ActorToWorld, &LocalBox](EDAStationAnchor Anchor, const FVector& Offset)
	{
		// Anchor in the actor's own (unscaled) space, offset in centimetres along the actor's axes.
		return ActorToWorld.TransformPosition(FDAStationLifeRules::AnchorPoint(LocalBox, Anchor, FVector::ZeroVector))
			+ ActorToWorld.GetRotation().RotateVector(Offset);
	};

	FLiving& Entry = Living.AddDefaulted_GetRef();
	Entry.Actor = Actor;
	Entry.Row = RowIndex;
	Entry.Seed = FDAStationLifeRules::SeedFor(Actor->GetName());
	int32 Parts = 0;

	if (Life.Light.bEnabled)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(Actor, NAME_None, RF_Transient | RF_TextExportTransient | RF_DuplicateTransient);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(Life.Light.Intensity);
		Light->SetLightColor(Life.Light.Color);
		Light->SetAttenuationRadius(Life.Light.AttenuationRadius);
		Light->SetSourceRadius(Life.Light.SourceRadius);
		Light->SetCastShadows(Life.Light.bCastShadows);
		Light->MaxDrawDistance = MaxDistance;
		Light->MaxDistanceFadeRange = FMath::Min(1000.f, MaxDistance * 0.2f);
		Light->SetupAttachment(Root);
		Light->RegisterComponent();
		Light->SetWorldLocation(WorldPoint(Life.Light.Anchor, Life.Light.Offset));
		Entry.Light = Light;
		++Parts;
	}

	for (int32 Index = 0; Index < Life.Effects.Num(); ++Index)
	{
		const FDAStationEffect& Effect = Life.Effects[Index];
		UObject* Asset = Row.Effects.IsValidIndex(Index) ? Row.Effects[Index].Get() : nullptr;
		if (Asset && FDAArtFx::SpawnEffect(Asset, Root, WorldPoint(Effect.Anchor, Effect.Offset), Effect.Scale, false))
		{
			++Parts;
		}
	}

	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Life.Sounds.Num(); ++Index)
	{
		const FDAStationSound& SoundEntry = Life.Sounds[Index];
		USoundBase* Sound = Row.Sounds.IsValidIndex(Index) ? Row.Sounds[Index].Get() : nullptr;
		USoundAttenuation* Attenuation = Row.Attenuations.IsValidIndex(Index) ? Row.Attenuations[Index].Get() : nullptr;
		UAudioComponent* Audio = FDAArtFx::MakeSound(Sound, Attenuation, Root, WorldPoint(SoundEntry.Anchor, SoundEntry.Offset),
			SoundEntry.Volume, SoundEntry.FalloffDistance, false);
		if (!Audio)
		{
			continue;
		}
		FAccent& Accent = Entry.Sounds.AddDefaulted_GetRef();
		Accent.Audio = Audio;
		Accent.EverySeconds = SoundEntry.EverySeconds;
		const float Delay = FDAStationLifeRules::NextAccentDelay(SoundEntry.EverySeconds, Stream);
		// Accents start at a random point in their wait, so a street of forges does not ring at once.
		Accent.NextAt = Delay < 0.f ? 0.0 : Now + Stream.FRandRange(0.f, Delay);
		++Parts;
	}

	if (!Life.Glow.Parameter.IsNone())
	{
		AddGlows(*Actor, Life.Glow, Entry);
		Parts += Entry.Glows.Num();
	}

	UE_LOG(LogDAGameplay, Verbose, TEXT("Living stations: %s brought to life as %s (%d part(s))"), *Actor->GetName(), *Life.Slot.ToString(), Parts);
	return Parts;
}

void UDAStationLifeSubsystem::AddGlows(AActor& Actor, const FDAStationGlow& Glow, FLiving& Out) const
{
	TInlineComponentArray<UStaticMeshComponent*> Meshes;
	Actor.GetComponents(Meshes);
	const FHashedMaterialParameterInfo ParameterInfo(Glow.Parameter);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		// Only what is drawn: the pack mesh, not the hidden engine shape under it. Instanced meshes are shared, so left alone.
		if (!Mesh || !Mesh->IsVisible() || Mesh->IsA<UInstancedStaticMeshComponent>())
		{
			continue;
		}
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* Material = Mesh->GetMaterial(Slot);
			float Current = 0.f;
			if (Material && Material->GetScalarParameterValue(ParameterInfo, Current))
			{
				if (UMaterialInstanceDynamic* Dynamic = Mesh->CreateDynamicMaterialInstance(Slot, Material))
				{
					Out.Glows.Add(Dynamic);
				}
			}
		}
	}
}

void UDAStationLifeSubsystem::Pulse()
{
	UWorld* World = GetWorld();
	if (!bActive || !World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	// In Simulate there is no player: everything counts as near, so screenshot tours see the light.
	bool bHasView = false;
	FVector View = FVector::ZeroVector;
	if (const APlayerController* Controller = World->GetFirstPlayerController(); Controller && Controller->PlayerCameraManager)
	{
		View = Controller->PlayerCameraManager->GetCameraLocation();
		bHasView = true;
	}
	const double MaxDistanceSquared = FMath::Square(static_cast<double>(MaxDistance));

	for (int32 Index = Living.Num() - 1; Index >= 0; --Index)
	{
		FLiving& Entry = Living[Index];
		const AActor* Actor = Entry.Actor.Get();
		if (!Actor || !Rows.IsValidIndex(Entry.Row))
		{
			Living.RemoveAtSwap(Index);
			continue;
		}
		const FDAStationLife& Life = Rows[Entry.Row].Life;
		const bool bNear = !bHasView || FVector::DistSquared(View, Actor->GetActorLocation()) <= MaxDistanceSquared;

		for (FAccent& Accent : Entry.Sounds)
		{
			UAudioComponent* Audio = Accent.Audio.Get();
			if (!Audio)
			{
				continue;
			}
			if (FDAStationLifeRules::IsLoop(Accent.EverySeconds))
			{
				// A loop that is not set to loop in its asset is started again; far away it is stopped to free the voice.
				if (bNear && !Audio->IsPlaying())
				{
					Audio->Play(Accent.NextAt <= 0.0 ? Stream.FRandRange(0.f, 3.f) : 0.f);
					Accent.NextAt = Now;
				}
				else if (!bNear && Audio->IsPlaying())
				{
					Audio->Stop();
				}
			}
			else if (Now >= Accent.NextAt)
			{
				if (bNear)
				{
					Audio->Play();
				}
				Accent.NextAt = Now + FMath::Max(0.25f, FDAStationLifeRules::NextAccentDelay(Accent.EverySeconds, Stream));
			}
		}

		if (!bNear)
		{
			continue;
		}
		const float Flicker = FDAStationLifeRules::Flicker(Now, Entry.Seed, Life.Light.Flicker, Life.Light.FlickerSpeed);
		if (UPointLightComponent* Light = Entry.Light.Get())
		{
			Light->SetIntensity(Life.Light.Intensity * Flicker);
		}
		for (const TWeakObjectPtr<UMaterialInstanceDynamic>& Weak : Entry.Glows)
		{
			if (UMaterialInstanceDynamic* Dynamic = Weak.Get())
			{
				Dynamic->SetScalarParameterValue(Life.Glow.Parameter, Life.Glow.Strength * Flicker);
			}
		}
	}
}
