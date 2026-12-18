// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DACreatureBodyComponent.generated.h"

class ACharacter;
class UAnimSequenceBase;
struct FDACreatureLook;

/**
 * Dresses an animal (or any enemy) from CreatureLooks.json and animates it from C++: idles while still, walk and run
 * matched to its speed, attack clips when an attack starts, a death clip when it dies. No Animation Blueprint needed.
 * Does nothing if the character's mesh is already set (a Blueprint subclass with its own look wins).
 * Mesh and capsule on every machine; clips only where there is a screen.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAENCOUNTERS_API UDACreatureBodyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDACreatureBodyComponent();

	/** Takes the look for CreatureId picked with Seed (same seed, same look everywhere). False if there is none. */
	bool ApplyLook(FName CreatureId, uint32 Seed);

	/** Plays the clip for an attack by name. False if the look has none. */
	bool PlayAttack(FName AttackName);

	/** Plays the death clip and holds its last frame. False if the look has none (the caller ragdolls instead). */
	bool PlayDeath();

	bool HasLook() const { return bHasLook; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Below this speed the animal plays its idles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature Body", meta = (ClampMin = "0.0", Units = "cm/s"))
	float IdleSpeedThreshold = 15.f;

	/** Walk and run clips are sped up or slowed to match the animal's speed, within these limits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature Body", meta = (ClampMin = "0.1"))
	float MinAnimPlayRate = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature Body", meta = (ClampMin = "0.1"))
	float MaxAnimPlayRate = 1.8f;

private:
	ACharacter* GetCharacter() const;
	void UpdateLocomotion();
	void Play(UAnimSequenceBase* Clip, bool bLoop, float Rate, bool bRandomStart);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequenceBase>> IdleAnims;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> WalkAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> RunAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> DeathAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> CurrentClip;

	/** Attack name -> clip, loaded with the look. */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UAnimSequenceBase>> AttackAnims;

	float WalkAnimSpeed = 150.f;
	float RunAnimSpeed = 600.f;
	bool bHasLook = false;
	bool bAnimate = false;
	bool bDead = false;
	/** World time the current one-shot (attack) or idle clip ends. */
	double ClipEndsAt = 0.0;
	bool bInAction = false;
	uint32 IdleRoll = 0;
};
