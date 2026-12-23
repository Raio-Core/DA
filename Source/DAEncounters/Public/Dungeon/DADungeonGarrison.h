// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Dungeon/DADungeonGarrisonTypes.h"
#include "Engine/TimerHandle.h"
#include "DADungeonGarrison.generated.h"

class ADADungeon;
class ADAEnemyCharacter;
class UDAEnemyDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDADungeonBossEvent, ADAEnemyCharacter*, Boss);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDADungeonClearedEvent);

/**
 * The enemies of one dungeon. Every ADADungeon has one: select it in the dungeon's component list to change who lives there,
 * how many, what they drop and what brings on the boss. Server only; clients just see the enemies.
 */
UCLASS(ClassGroup = "DarkAge", HideCategories = (Activation, AssetUserData, Collision, Cooking, ComponentTick, ComponentReplication, Tags, Replication, Navigation))
class DAENCOUNTERS_API UDADungeonGarrison : public UActorComponent
{
	GENERATED_BODY()

public:
	UDADungeonGarrison();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: takes away whoever is left and fills the dungeon again. The dungeon does this when it starts or changes. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Dungeon")
	void Populate();

	/** Server: takes away every enemy, without drops. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Dungeon")
	void Clear();

	/** Server: brings the boss on now, whatever its conditions. Does nothing if it has already appeared. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Dungeon")
	void RaiseBoss();

	/** Server: everyone alive, the boss included. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	int32 GetNumAlive() const;

	/** Server: the boss, once it has appeared and until its body is gone. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	ADAEnemyCharacter* GetBoss() const { return Boss.Get(); }

	UFUNCTION(BlueprintPure, Category = "Dungeon")
	bool IsBossDefeated() const { return bBossDefeated; }

	/** Server: the boss is there and alive, or still to appear. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	bool IsBossToFight() const;

	/**
	 * Server: on = no boss, retinue or waves the next time the dungeon is filled. Whoever is there now stays. Gates use it for
	 * parties that are locked out.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Dungeon")
	void SetBossAway(bool bAway) { bBossAway = bAway; }

	/** Server: the boss is being kept away. Then OnCleared comes without a boss fight, so check this before rewarding one. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	bool IsBossAway() const { return bBossAway; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ShowOnlyInnerProperties))
	FDADungeonGarrisonRules Rules;

	// ---- Server only, for doors, chests, music and scripted moments ----

	UPROPERTY(BlueprintAssignable, Category = "Dungeon")
	FDADungeonBossEvent OnBossAppeared;

	UPROPERTY(BlueprintAssignable, Category = "Dungeon")
	FDADungeonBossEvent OnBossDefeated;

	/** Nobody is left alive and no boss is still to come. */
	UPROPERTY(BlueprintAssignable, Category = "Dungeon")
	FDADungeonClearedEvent OnCleared;

	/** Choices for the enemy lists in the details panel. */
	UFUNCTION()
	static TArray<FString> GetEnemyOptions();

	/** Choices for the drop lists: every item but finished gear. */
	UFUNCTION()
	static TArray<FString> GetDropOptions();

private:
	ADADungeon* GetDungeon() const;
	void Spawn(const TArray<FDADungeonSpawn>& Spawns);
	void HandleEnemyDied(ADAEnemyCharacter* Enemy);
	/** While a boss or one of its waves is still to come. */
	void Watch();
	void Refill();
	bool IsLivingPlayerIn(int32 Room) const;
	bool IsAnyPlayerInside() const;
	void TellPlayersInside(const FText& Message) const;

	/** Turns finished gear in a table into salvage, or takes it out with a warning if Rules.Salvage is off. */
	void StripGear(FDALootTable& Table, FName Enemy) const;

	struct FResident
	{
		TWeakObjectPtr<ADAEnemyCharacter> Enemy;
		EDADungeonEnemyRole Role = EDADungeonEnemyRole::Pack;
	};

	/** Keeps the loaded definitions alive: spawned enemies point at them. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDAEnemyDefinition>> LoadedDefinitions;

	TArray<FResident> Residents;
	TWeakObjectPtr<ADAEnemyCharacter> Boss;
	/** One per entry in Rules.Boss.Waves. */
	TArray<bool> WavesSent;
	int32 PackTotal = 0;
	int32 PackKilled = 0;
	uint64 Seed = 0;
	bool bBossComing = false;
	bool bBossDefeated = false;
	/** Not touched by Clear and Populate. */
	bool bBossAway = false;
	FTimerHandle WatchTimer;
	FTimerHandle RefillTimer;
};
