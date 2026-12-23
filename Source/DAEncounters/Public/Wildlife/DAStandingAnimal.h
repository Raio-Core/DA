// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "DAStandingAnimal.generated.h"

class UCapsuleComponent;
class USkeletalMeshComponent;

/**
 * A town animal that stays where it is put: a horse at the rail, a pig in the lane, a rat by the midden. Scenery with a
 * body you can't walk through: no health, no brain, nothing replicated (it is placed in the level, so every machine has
 * its own). It wears a look from CreatureLooks.json by CreatureId and plays that look's idle clips.
 *
 * Far from every player it sleeps: no animation, and nobody bumps into it (Project Settings > DarkAge Performance > Town
 * Animals).
 *
 * The actor's origin is at the animal's feet. Animals that roam, flee and can be hunted are ADAEnemyCharacter.
 */
UCLASS(meta = (DisplayName = "DA Standing Animal"))
class DAENCOUNTERS_API ADAStandingAnimal : public AActor
{
	GENERATED_BODY()

public:
	ADAStandingAnimal();

	/** An Id in CreatureLooks.json: Stand_Horse, Stand_SaddledHorse, Stand_Pig, Stand_Rat, or any other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal")
	FName CreatureId = TEXT("Stand_Horse");

	/** Too far from this machine's players to bother with. On a server, from every player. */
	bool IsAsleep() const { return bAsleep; }

protected:
	virtual void BeginPlay() override;

private:
	/** On a timer: sleeps or wakes by how far the nearest player is. */
	void CheckSleep();
	void SetAsleep(bool bSleep);

	/** Keeps people from walking through it. Sized from the look; off for looks without a capsule (rats). */
	UPROPERTY(VisibleAnywhere, Category = "Animal")
	TObjectPtr<UCapsuleComponent> Blocker;

	UPROPERTY(VisibleAnywhere, Category = "Animal")
	TObjectPtr<USkeletalMeshComponent> Body;

	bool bAsleep = false;
	FTimerHandle SleepTimer;
};
