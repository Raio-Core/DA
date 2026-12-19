// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DACreatureBodyComponent.generated.h"

class ACharacter;
class UAnimSequenceBase;
class UDALocomotionAnimInstance;

/**
 * Dresses an animal (or any enemy) from CreatureLooks.json and animates it with UDALocomotionAnimInstance: idles
 * cross-fading, walk and run blended by speed and kept in step, attack and death clips faded over the top. Also gives
 * it gentle acceleration and turning so it doesn't start, stop or spin instantly. No Animation Blueprint needed.
 * Does nothing if the character's mesh is already set (a Blueprint subclass with its own look wins).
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

	/** Fade between standing and moving, seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature Body", meta = (ClampMin = "0.0", Units = "s"))
	float BlendTime = 0.3f;

	/** How quickly the animation follows the animal's real speed. Lower = smoother. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature Body", meta = (ClampMin = "0.5"))
	float SpeedSmoothing = 5.f;

	/** Walk and run clips are sped up or slowed to match the animal's speed, within these limits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature Body", meta = (ClampMin = "0.1"))
	float MinAnimPlayRate = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature Body", meta = (ClampMin = "0.1"))
	float MaxAnimPlayRate = 1.8f;

private:
	ACharacter* GetCharacter() const;
	UDALocomotionAnimInstance* GetAnim() const;

	/** Attack name -> clip, loaded with the look. */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UAnimSequenceBase>> AttackAnims;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> DeathAnim;

	bool bHasLook = false;
	bool bAnimate = false;
};
