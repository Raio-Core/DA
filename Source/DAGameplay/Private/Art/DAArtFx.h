// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UAudioComponent;
class UClass;
class UObject;
class USceneComponent;
class USoundAttenuation;
class USoundBase;

/**
 * Small helpers shared by the look-only art systems (living stations, spent-state art): which row fits an actor, and
 * making effects and sounds on it. Kept in DAGameplay without a Niagara dependency: a Niagara system is started through
 * the Niagara component class found by name, so DAGameplay.Build.cs is unchanged and a machine with the Niagara plugin
 * off just shows no effect.
 */
struct FDAArtFx
{
	/** Steps from AActor down to Class (AActor itself is 0). */
	static int32 ClassDepth(const UClass* Class);

	/**
	 * The named property of Actor as exported text ("Station.Forge" tags come out as (TagName="Station.Forge"), enums
	 * as their name). Private properties count. bOutFound is false when the class has no such property. For numbers,
	 * bOutNumeric is true and OutNumber holds the value.
	 */
	static FString ReadProperty(const AActor& Actor, FName PropertyName, bool& bOutFound, bool& bOutNumeric, double& OutNumber);

	/** True when PropertyName is None, or the property's text contains Wanted (case ignored; empty Wanted = any). */
	static bool PropertyMatches(const AActor& Actor, FName PropertyName, const FString& Wanted);

	/** True for a Niagara system or a Cascade particle system. */
	static bool IsEffectAsset(const UObject* Asset);

	/**
	 * Starts Asset (Niagara or Cascade) as a transient child of Parent, at a world location, turned like Parent, with
	 * Scale in the world (Parent's own scale is ignored, so a stretched engine cube does not stretch the flame).
	 * bOneShot: the effect removes itself when it ends. Null when Asset is not an effect or Niagara is not loaded.
	 */
	static USceneComponent* SpawnEffect(UObject* Asset, USceneComponent* Parent, const FVector& WorldLocation, const FVector& Scale, bool bOneShot);

	/**
	 * A transient 3D sound on Parent at a world location, not playing yet. Without an Attenuation asset it fades out
	 * over FalloffCm. bAutoDestroy removes it after one play.
	 */
	static UAudioComponent* MakeSound(USoundBase* Sound, USoundAttenuation* Attenuation, USceneComponent* Parent, const FVector& WorldLocation,
		float Volume, float FalloffCm, bool bAutoDestroy);
};
