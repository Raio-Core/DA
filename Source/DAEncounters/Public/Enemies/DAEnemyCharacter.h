// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Combat/DAAttackTelegraph.h"
#include "Enemies/DAAnimalBrain.h"
#include "Enemies/DAEnemyBrain.h"
#include "Enemies/DAEnemyContribution.h"
#include "Enemies/DAEnemyLoot.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "Loot/DADeathDrop.h"
#include "DAEnemyCharacter.generated.h"

class ADADungeon;
class ADALootContainer;
class ADAPlayerState;
class UDAAbilitySystemComponent;
class UDAAttributeSet;
class UDACombatCueComponent;
class UDACreatureBodyComponent;
class UDAEnemyDefinition;
class USoundBase;

/** What a kill looked like, for quests and anything else that cares. Server only. */
struct DAENCOUNTERS_API FDAEnemyKillEvent
{
	TWeakObjectPtr<const class ADAEnemyCharacter> Enemy;
	FName EnemyId;
	FName Faction;
	/** The power an outlaw or deserter came from; None for beasts and monsters. */
	FName OriginFaction;
	/** True for Rootrot-touched enemies (blighted beasts, the root-touched, the roots themselves). */
	bool bRootrotTouched = false;
	/** The region the enemy was spawned for; None for a hand-placed enemy. */
	FName Region;
	int32 Level = 1;
	FVector Location = FVector::ZeroVector;
	/** The player who landed the killing blow, if a player did. */
	TWeakObjectPtr<ADAPlayerState> Killer;
	/** Everyone who did a meaningful share of the damage, the killer included. */
	TArray<TWeakObjectPtr<ADAPlayerState>> Participants;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FDAEnemyKilledNative, const FDAEnemyKillEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FDAEnemyDiedNative, ADAEnemyCharacter*);

/**
 * A hostile creature, fully server-authoritative. It owns its own ability system (players keep theirs on the player
 * state) with the shared attribute set and damage pipeline, so player hits, shields, crits and i-frames all work on
 * it and on the damage it deals.
 *
 * Server: finds targets, chases, telegraphs, deals damage, leashes, dies, pays out loot and coin.
 * Clients: see replicated movement, health and the attack telegraph. Nothing a client sends affects any of it.
 *
 * Make a Blueprint subclass for the look (mesh, animation Blueprint from the purchased packs) and name it in the
 * enemy definition's ActorClass. Everything else comes from the UDAEnemyDefinition asset.
 */
UCLASS(Blueprintable)
class DAENCOUNTERS_API ADAEnemyCharacter : public ACharacter, public IAbilitySystemInterface, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADAEnemyCharacter();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Server, before FinishSpawning (or right after spawning): gives the enemy its definition, region and home point,
	 * applies the stats and starts thinking. Seed makes the enemy's attack choices and drops repeatable in tests and logs.
	 */
	void InitFromDefinition(const UDAEnemyDefinition* Definition, FName InRegion, const FVector& InHome, uint64 Seed);

	/**
	 * Server: the enemy lives in this dungeon. It notices players by how far they are on foot and not through rock, chases
	 * through doorways, never strikes through a wall, and leaves anyone outside alone.
	 */
	void SetDungeon(const ADADungeon* InDungeon);

	/** Server: what it drops, in place of its definition's Loot. */
	void SetLootOverride(const FDALootTable& Table) { LootOverride = Table; }

	/** The definition, loaded on first use (clients load it from the replicated ID). */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	const UDAEnemyDefinition* GetDefinition() const;

	UFUNCTION(BlueprintPure, Category = "Enemy")
	FName GetDefinitionId() const { return DefinitionId; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	FName GetRegion() const { return Region; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsDead() const;

	/** Health 0..1 for health bars. */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	float GetHealthFraction() const;

	/** Posture is broken: it can't act, and hits land for the critical window's extra damage. Replicated. */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsStaggered() const { return bStaggered; }

	/** Reeling from a parry: shorter than a posture break, and only a riposte does extra damage. Replicated. */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsParryStaggered() const;

	/** Hunting a player: chasing or attacking, until it gives up or dies. Replicated, but not whom. */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsEngaged() const { return bEngaged && !IsDead(); }

	/** The telegraph in progress or the last one. */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	const FDAAttackTelegraph& GetTelegraph() const { return Telegraph; }

	/** The actor class plays a death sound itself, so nothing else should. */
	bool HasOwnDeathSound() const { return DeathSound != nullptr; }

	/** Server: fires once per kill, with who gets credit. Listeners must filter by world. */
	static FDAEnemyKilledNative OnEnemyKilledNative;

	/** Server: fires when this enemy dies, so its spawner can schedule a replacement. */
	FDAEnemyDiedNative OnDiedNative;

	EDAEnemyBrainState GetBrainState() const { return Brain.GetState(); }

	/** Server: too far from every player to bother with (Project Settings > DarkAge Performance > Enemies and Animals). */
	bool IsAsleep() const { return bAsleep; }

	// ---- Wild animals ----

	/** Server: a herd mate was scared by something at Threat. */
	void ReceiveHerdAlarm(const FVector& Threat, double Now);

	/** A dead animal nobody has butchered yet. Works on clients (death and butchery both replicate). */
	UFUNCTION(BlueprintPure, Category = "Enemy|Animal")
	bool IsButcherable() const;

	// IDAInteractable (client prompt)
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable: butchering. Server rolls the yield into the player's inventory, all or nothing.
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

protected:
	virtual void BeginPlay() override;

	/** Cosmetic: a telegraph just started (on the server and on every client). Spawn a ground decal sized from Telegraph.Shape. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnTelegraphStarted(const FDAAttackTelegraph& NewTelegraph);

	/** Cosmetic: its posture just broke and any attack it was winding up is off. Hide the telegraph, play a stagger. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnStaggered();

	/** Cosmetic: a parry just staggered it, or that stagger ended. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnParryStaggerChanged(bool bParryStaggered);

	/** Cosmetic: the enemy died. Ragdoll, fade out, spawn effects. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnDeathCosmetic();

	/** Seconds between decisions. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|AI", meta = (ClampMin = "0.05", Units = "s"))
	float ThinkIntervalSeconds = 0.2f;

	/** Container spawned for the drops. A Blueprint subclass can give it a mesh. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Loot")
	TSubclassOf<ADALootContainer> LootContainerClass;

	/** Draw the telegraph with debug lines on clients, in non-shipping builds, until the art for it exists. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Cosmetic")
	bool bDrawDebugTelegraph = true;

	/** Optional roar/windup sound played on clients when an attack telegraph begins. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Audio")
	TObjectPtr<USoundBase> TelegraphSound;

	/** Optional death vocalization played on clients when this enemy dies. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Audio")
	TObjectPtr<USoundBase> DeathSound;

	// ---- Hooks for boss subclasses (server) ----

	/** Attacks the enemy may start right now, as indices into the definition's Attacks. Empty = all of them. */
	virtual void GetAllowedAttackIndices(TArray<int32>& OutIndices) const {}
	virtual float GetDamageMultiplier() const { return 1.f; }
	virtual float GetCooldownMultiplier() const { return 1.f; }
	virtual float GetSpeedMultiplier() const { return 1.f; }
	/** The enemy may not start an attack or move while this returns true (a boss roaring). */
	virtual bool IsBusy() const { return false; }
	/** Called every think while alive, before the brain, so a boss can react to its health. */
	virtual void OnThink() {}
	/** False keeps this enemy awake however far players are. */
	virtual bool CanSleep() const { return true; }
	/**
	 * Whether this enemy may chase and hit Pawn. Default: any live player. A battle soldier narrows it to players
	 * fighting for the other side. Always called with a live player pawn.
	 */
	virtual bool CanTargetPlayer(const APawn* Pawn) const { return true; }

	const FDAEnemyBrain& GetBrain() const { return Brain; }
	double GetServerNow() const;

private:
	UFUNCTION()
	void OnRep_DefinitionId();
	UFUNCTION()
	void OnRep_Telegraph();
	UFUNCTION()
	void OnRep_Staggered();
	UFUNCTION(NetMulticast, Reliable)
	void MulticastOnDeath();

	void Think();
	/** Idle, unhurt lately, on the ground, and every player far off. */
	bool WantsSleep() const;
	void FallAsleep();
	/** Safe to call when already awake. */
	void WakeUp();
	void SetBodyTicking(bool bTick);
	void ApplyStats();
	APawn* FindTarget(const FVector& Origin, float MaxDistance) const;
	static bool IsLivePlayerPawn(const APawn* Pawn);
	/** Whether Pawn is somewhere this enemy can get to: in its dungeon, or not far above or below it. */
	bool IsWithinReach(const APawn& Pawn) const;
	/** In a dungeon, whether stone lies between here and there. */
	bool IsWalledOff(const FVector& From, const FVector& To) const;
	void MoveTowards(const FVector& Destination, float AcceptRadius);
	/** Every frame, while there is no nav mesh to follow. */
	void StepDirectMove();
	void StopMoving();

	void StartAttack(int32 AttackIndex, const APawn* Target);
	void ResolveAttackHit();
	void FinishAttack();
	/** Whatever it was winding up never lands. */
	void CutAttackShort();
	/** Every machine: State.Staggered came or went. */
	void OnStaggerTagChanged(const FGameplayTag Tag, int32 NewCount);
	void HandlePostureBroken(AActor* PostureInstigator);
	void EndStagger();
	void SetStaggered(bool bNewStaggered);

	/** Server: grazing and flight for non-aggressive animals. True if it handled this think; false hands over to the enemy brain. */
	bool ThinkAsAnimal(const UDAEnemyDefinition& Definition, double Now);

	void HandleDamageTaken(AActor* Victim, AActor* Instigator, float Damage);
	void HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken);
	void PayOutLoot(const TArray<TWeakObjectPtr<ADAPlayerState>>& Participants, ADAPlayerState* Killer);
	void CompleteReset();

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UDAAbilitySystemComponent> AbilitySystemComponent;

	/** Mesh and clips from CreatureLooks.json when the actor has no look of its own. */
	UPROPERTY(VisibleAnywhere, Category = "Enemy|Cosmetic")
	TObjectPtr<UDACreatureBodyComponent> CreatureBody;

	/** Lets players nearby hear the blows it takes. Its own attacks are heard from the telegraph. */
	UPROPERTY(VisibleAnywhere, Category = "Enemy|Cosmetic")
	TObjectPtr<UDACombatCueComponent> CombatCues;

	/** Picks the creature look (stag or doe...), the same on every machine. */
	UPROPERTY(Replicated)
	int32 LookSeed = 0;

	void ApplyCreatureLook();

	UPROPERTY()
	TObjectPtr<UDAAttributeSet> AttributeSet;

	UPROPERTY(ReplicatedUsing = OnRep_DefinitionId)
	FName DefinitionId;

	UPROPERTY(Replicated)
	FName Region;

	UPROPERTY(ReplicatedUsing = OnRep_Telegraph)
	FDAAttackTelegraph Telegraph;

	UPROPERTY(ReplicatedUsing = OnRep_Staggered)
	bool bStaggered = false;

	/** Has a target. For clients' music and the like. */
	UPROPERTY(Replicated)
	bool bEngaged = false;

	/** The carcass has been butchered; replicated so the prompt goes away for everyone. */
	UPROPERTY(Replicated)
	bool bButchered = false;

	UPROPERTY(Transient)
	mutable TObjectPtr<const UDAEnemyDefinition> CachedDefinition;

	// ---- Server state ----
	FDAEnemyBrain Brain;
	FDAEnemyContribution Contribution;
	TMap<int32, TWeakObjectPtr<ADAPlayerState>> Contributors;
	FDADropRandom Random{1};
	uint64 SpawnSeed = 1;

	FVector HomeLocation = FVector::ZeroVector;

	TWeakObjectPtr<const ADADungeon> Dungeon;
	TOptional<FDALootTable> LootOverride;

	/** Without a nav mesh: walk straight at this until the time runs out. Each think that wants to move sets it again. */
	FVector DirectMoveGoal = FVector::ZeroVector;
	float DirectMoveAcceptRadius = 0.f;
	double DirectMoveUntil = -1.0;

	FDAAnimalBrain AnimalBrain;
	double HerdAlarmTime = -1.0e9;
	FVector HerdThreat = FVector::ZeroVector;
	double DeathTime = 0.0;
	/** Who may butcher during the exclusive window: everyone who helped kill it. */
	TArray<TWeakObjectPtr<ADAPlayerState>> CarcassOwners;
	TWeakObjectPtr<APawn> CurrentTarget;
	TWeakObjectPtr<APawn> ProvokedBy;
	double LastHurtTime = -1.0e9;

	TArray<double> AttackReadyAt;
	int32 LastAttackIndex = INDEX_NONE;
	int32 ActiveAttackIndex = INDEX_NONE;
	FVector TelegraphOrigin = FVector::ZeroVector;
	FVector TelegraphForward = FVector::ForwardVector;

	bool bDead = false;
	bool bInitialized = false;
	bool bAsleep = false;
	double AsleepSince = 0.0;

	FTimerHandle ThinkTimer;
	FTimerHandle HitTimer;
	FTimerHandle FinishTimer;
	FTimerHandle StaggerTimer;
	FDelegateHandle DamageHandle;
	FDelegateHandle OutOfHealthHandle;

	// ---- Client cosmetic ----
	double TelegraphReceivedTime = -1.0;
	int32 LastSeenTelegraphSerial = 0;
};
