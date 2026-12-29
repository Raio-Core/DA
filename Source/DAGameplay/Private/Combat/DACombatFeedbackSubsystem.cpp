// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DACombatFeedbackSubsystem.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "CascadeFunctionLibrary.h"
#include "Combat/DAHitCameraShake.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "FXSystemAsset.h"
#include "FXSystemComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

bool UDACombatFeedbackSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return Super::ShouldCreateSubsystem(Outer) && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

bool UDACombatFeedbackSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDACombatFeedbackSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDACombatFeedbackSubsystem, STATGROUP_Tickables);
}

void UDACombatFeedbackSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	if (!Settings.bEnabled || InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	TSet<FSoftObjectPath> Wanted;
	for (const EDAFeedbackEffect Which : { EDAFeedbackEffect::Blood, EDAFeedbackEffect::BoneChips, EDAFeedbackEffect::WoodChips,
		EDAFeedbackEffect::HitSparks, EDAFeedbackEffect::GuardClang, EDAFeedbackEffect::GuardThud, EDAFeedbackEffect::ParryClang,
		EDAFeedbackEffect::GroundDust })
	{
		const FDAFeedbackEffect& Effect = Settings.GetEffect(Which);
		Wanted.Add(Effect.Effect.ToSoftObjectPath());
		if (Settings.bImpactSounds)
		{
			Wanted.Add(Effect.Sound.ToSoftObjectPath());
		}
	}
	for (const EDAShakeTier Tier : { EDAShakeTier::Light, EDAShakeTier::Medium, EDAShakeTier::Heavy })
	{
		Wanted.Add(Settings.GetShake(Tier)->CustomShake.ToSoftObjectPath());
	}
	Wanted.Add(Settings.DamageNumberTable.ToSoftObjectPath());
	for (const FSoftObjectPath& Path : Wanted)
	{
		// The packs live only on some machines. A missing one leaves its slot quiet instead of logging on every hit.
		if (Path.IsValid() && FPackageName::DoesPackageExist(Path.GetLongPackageName()))
		{
			TArray<FSoftObjectPath> One = { Path };
			Loads.Add(UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(One), FStreamableDelegate()));
		}
	}
}

void UDACombatFeedbackSubsystem::Deinitialize()
{
	for (const FFrozenBody& Body : Frozen)
	{
		Thaw(Body);
	}
	Frozen.Reset();
	Loads.Reset();
	Super::Deinitialize();
}

void UDACombatFeedbackSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Frozen.IsEmpty())
	{
		return;
	}
	const double Now = GetWorld()->GetRealTimeSeconds();
	for (int32 Index = Frozen.Num() - 1; Index >= 0; --Index)
	{
		if (Now >= Frozen[Index].End || !Frozen[Index].Mesh.IsValid())
		{
			Thaw(Frozen[Index]);
			Frozen.RemoveAtSwap(Index);
		}
	}
}

void UDACombatFeedbackSubsystem::Play(const FDAHitFeedback& Hit, APlayerController& Viewer)
{
	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	if (!Settings.bEnabled)
	{
		return;
	}
	const APawn* Pawn = Viewer.GetPawn();
	const bool bIsTarget = Pawn && Pawn == Hit.Target.Get();
	const bool bIsAttacker = Pawn && Pawn == Hit.Attacker.Get();

	FVector ViewLocation;
	FRotator ViewRotation;
	Viewer.GetPlayerViewPoint(ViewLocation, ViewRotation);
	for (const EDAFeedbackEffect Which : FDACombatFeedbackRules::SelectEffects(Hit, Settings))
	{
		PlayEffect(Which, Hit, ViewLocation);
	}
	PlayShake(Hit, bIsTarget, bIsAttacker, Viewer);

	const float Stop = FDACombatFeedbackRules::HitStopSeconds(Hit, Settings);
	if (Stop > 0.f && (bIsTarget || bIsAttacker || !Settings.bHitStopOnlyOwnFights))
	{
		Freeze(Hit.Attacker, Stop);
		Freeze(Hit.Target, Stop);
	}
	OnHit.Broadcast(Hit, bIsTarget);
}

void UDACombatFeedbackSubsystem::PlayEffect(EDAFeedbackEffect Which, const FDAHitFeedback& Hit, const FVector& Listener)
{
	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	const FDAFeedbackEffect& Slot = Settings.GetEffect(Which);
	const FVector Location = Hit.Location;

	// Get(), not LoadSynchronous: whatever hasn't finished loading is skipped rather than waited for.
	const float Scale = FDACombatFeedbackRules::EffectScale(Which, Hit, Settings);
	if (UFXSystemAsset* Asset = Scale > 0.f ? Slot.Effect.Get() : nullptr)
	{
		const FRotator Rotation = FVector(Hit.Normal).Rotation();
		UFXSystemComponent* Spawned = nullptr;
		if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(Asset))
		{
			Spawned = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Niagara, Location, Rotation, FVector(Scale));
		}
		else if (UParticleSystem* Cascade = Cast<UParticleSystem>(Asset))
		{
			Spawned = UCascadeFunctionLibrary::SpawnEmitterAtLocation(this, Cascade, Location, Rotation, FVector(Scale));
		}
		if (Spawned && Settings.MaxEffectSeconds > 0.f)
		{
			FTimerHandle Unused;
			GetWorld()->GetTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(Spawned, [Spawned]() { Spawned->Deactivate(); }),
				Settings.MaxEffectSeconds, false);
		}
	}

	if (USoundBase* Sound = Settings.bImpactSounds ? Slot.Sound.Get() : nullptr)
	{
		// Pack sounds may carry no attenuation of their own, so distance is worked out here.
		const float Near = 1.f - static_cast<float>(FVector::Dist(Listener, Location)) / FMath::Max(1.f, Settings.SoundRange);
		if (Near > 0.f && Slot.Volume > 0.f)
		{
			const float Pitch = Slot.Pitch * (1.f + FMath::FRandRange(-Settings.PitchVariation, Settings.PitchVariation));
			UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, Slot.Volume * Near, Pitch);
		}
	}
}

void UDACombatFeedbackSubsystem::PlayShake(const FDAHitFeedback& Hit, bool bIsTarget, bool bIsAttacker, APlayerController& Viewer)
{
	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	const EDAShakeTier Which = FDACombatFeedbackRules::SelectShake(Hit, Settings);
	const FDAShakeTierSettings* Tier = Settings.GetShake(Which);
	APlayerCameraManager* Camera = Viewer.PlayerCameraManager;
	if (!Tier || !Camera)
	{
		return;
	}
	// From the body, not the camera, so a far-back camera feels the same blow.
	const APawn* Pawn = Viewer.GetPawn();
	const FVector Feet = Pawn ? Pawn->GetActorLocation() : Camera->GetCameraLocation();
	const float Scale = PlayerShakeScale
		* FDACombatFeedbackRules::ShakeScale(Hit, bIsTarget, bIsAttacker, static_cast<float>(FVector::Dist(Feet, Hit.Location)), Settings);
	if (Scale <= 0.f)
	{
		return;
	}
	if (UClass* Custom = Tier->CustomShake.Get())
	{
		Camera->StartCameraShake(Custom, Scale);
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (const FDAShakeTierSettings* Last = Settings.GetShake(ShakeTier))
	{
		const float Left = ShakeScale * Last->RotationDegrees * FDACombatFeedbackRules::ShakeStrength(static_cast<float>(Now - ShakeStart), *Last);
		if (Tier->RotationDegrees * Scale < Left)
		{
			return;
		}
		if (UCameraShakeBase* Old = Shake.Get())
		{
			Camera->StopCameraShake(Old, /*bImmediately*/ true);
		}
	}
	Shake = Camera->StartCameraShake(UDAHitCameraShake::ClassFor(Which), Scale);
	ShakeTier = Which;
	ShakeScale = Scale;
	ShakeStart = Now;
}

void UDACombatFeedbackSubsystem::Freeze(const AActor* Actor, float Seconds)
{
	if (!Actor)
	{
		return;
	}
	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	const double Now = GetWorld()->GetRealTimeSeconds();
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Actor);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		if (FFrozenBody* Already = Frozen.FindByPredicate([Mesh](const FFrozenBody& Body) { return Body.Mesh == Mesh; }))
		{
			Already->End = FDACombatFeedbackRules::ExtendHitStop(Already->Start, Already->End, Now, Seconds, Settings.MaxHitStop);
			continue;
		}
		FFrozenBody& Body = Frozen.AddDefaulted_GetRef();
		Body.Mesh = Mesh;
		Body.NormalRate = Mesh->GlobalAnimRateScale;
		Body.Start = Now;
		Body.End = Now + Seconds;
		// Only the animation: dilating the actor's time would put a predicted player out of step with the server.
		Mesh->GlobalAnimRateScale = Body.NormalRate * Settings.HitStopAnimationSpeed;
	}
}

void UDACombatFeedbackSubsystem::Thaw(const FFrozenBody& Body)
{
	if (USkeletalMeshComponent* Mesh = Body.Mesh.Get())
	{
		Mesh->GlobalAnimRateScale = Body.NormalRate;
	}
}
