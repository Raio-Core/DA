// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Art/DAStationLifeSettings.h"
#include "Engine/TimerHandle.h"
#include "Math/RandomStream.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAStationLifeSubsystem.generated.h"

class AActor;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USoundAttenuation;
class USoundBase;

/**
 * Brings crafting stations (and anything else UDAStationLifeSettings names) to life on screen: a flickering light,
 * looping flames and smoke, a crackle or an anvil now and then, and the station's own materials glowing with the light.
 *
 * Looks and sound only, on clients and listen servers in game and play-in-editor; a dedicated server skips it. Every
 * part is a transient child with no collision, so the station's prompt, collision, crafting checks, saving and
 * replication are exactly as before. Runs after DarkAge Placeholder Art has dressed the station, so flames sit on the
 * pack mesh rather than on the engine cube.
 */
UCLASS()
class UDAStationLifeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Adds the row's light, effects and sounds to this actor now. Safe to call twice. Returns how many parts were added. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Art")
	int32 BringToLife(AActor* Actor);

	/** Stations brought to life so far, for the admin tools and tests. */
	int32 GetLivingCount() const { return Living.Num(); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FResolvedRow
	{
		FDAStationLife Life;
		TWeakObjectPtr<UClass> ActorClass;
		TArray<TWeakObjectPtr<UObject>> Effects;
		TArray<TWeakObjectPtr<USoundBase>> Sounds;
		TArray<TWeakObjectPtr<USoundAttenuation>> Attenuations;
		int32 ClassDepth = 0;
	};

	struct FAccent
	{
		TWeakObjectPtr<UAudioComponent> Audio;
		FVector2D EverySeconds = FVector2D::ZeroVector;
		double NextAt = 0.0;
	};

	struct FLiving
	{
		TWeakObjectPtr<AActor> Actor;
		int32 Row = INDEX_NONE;
		uint32 Seed = 0;
		TWeakObjectPtr<UPointLightComponent> Light;
		TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Glows;
		TArray<FAccent> Sounds;
	};

	void ResolveRows();
	int32 FindRow(const AActor& Actor) const;
	void LiveNextTick(AActor* Actor);
	/** Flicker, glow and sounds, a few times a second, for stations near the camera. */
	void Pulse();
	void AddGlows(AActor& Actor, const FDAStationGlow& Glow, FLiving& Out) const;

	TArray<FResolvedRow> Rows;
	TArray<FLiving> Living;
	/** Keeps the loaded classes, effects and sounds alive for as long as the world runs. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> KeepLoaded;
	TSet<TWeakObjectPtr<AActor>> Done;
	FDelegateHandle SpawnHandle;
	FTimerHandle PulseTimer;
	FRandomStream Stream;
	float MaxDistance = 6000.f;
	bool bActive = false;
};
