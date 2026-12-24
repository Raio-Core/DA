// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatCues.h"
#include "Combat/DADamageTypes.h"
#include "Combat/DAEnemyAttack.h"
#include "Enemies/DAAnimalBrain.h"
#include "Engine/DataAsset.h"
#include "Items/DAWeaponTypes.h"
#include "Enemies/DAEnemyLoot.h"
#include "DAEnemyDefinition.generated.h"

class ADAEnemyCharacter;
class UAnimMontage;
class USoundBase;

/** When an enemy notices players, how far it chases, and when it gives up. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDAAggroRules
{
	GENERATED_BODY()

	/** A living player this close (cm) is noticed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aggro", meta = (ClampMin = "100.0", Units = "cm"))
	float AggroRadius = 1200.f;

	/** If the enemy is ever this far from its home, it stops, drops its target and walks home (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aggro", meta = (ClampMin = "200.0", Units = "cm"))
	float LeashRadius = 3000.f;

	/** The enemy gives up if it has not been within AggroRadius of its target (and not been hurt) for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aggro", meta = (ClampMin = "1.0", Units = "s"))
	float GiveUpSeconds = 10.f;

	/** Walking home, the enemy ignores everyone and heals to full, so it cannot be kited, reset and farmed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aggro")
	bool bHealFullOnReset = true;
};

/**
 * What a kind of enemy is: stats, attacks, loot, faction, aggro and leash. Spawners and quests refer to it by ID
 * (the asset name is the stable ID: do not rename shipped enemies). Tuning lives here; logic lives in C++.
 *
 * Visuals live on the actor class: make a Blueprint of ADAEnemyCharacter with a skeletal mesh and an animation
 * Blueprint from the purchased packs, and point ActorClass at it. Attack montages go on each attack.
 */
UCLASS(BlueprintType, Const)
class DAENCOUNTERS_API UDAEnemyDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Primary asset type registered in DefaultGame.ini. */
	static const FPrimaryAssetType AssetType;

	UDAEnemyDefinition();

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UFUNCTION(BlueprintPure, Category = "Enemy")
	FName GetEnemyId() const { return GetFName(); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Empty if the definition is usable, otherwise the first problem. Shared by editor validation and tests. */
	virtual FString Validate() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Display")
	FText DisplayName;

	/** One or two sentences of lore for a bestiary, a nameplate tooltip or a quest giver. Optional. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Display", meta = (MultiLine = "true"))
	FText Description;

	/** Who this enemy belongs to ("Bandits", "Undead", "Rootrot"). Enemies of one faction never fight each other. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy")
	FName Faction;

	/**
	 * For outlaws and deserters: the power they came from (Faction_EmberCrown, Faction_Wyrdkin, ...). They fight as
	 * Bandits, but quests, rumours and standing can tell a Hearthcrown deserter from a Barrow oathbreaker. None for beasts.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy")
	FName OriginFaction;

	/**
	 * Touched by the Rootrot: blighted beasts, the root-touched and the roots themselves. Their meat is grey-veined and
	 * useless, they drop Rootrot matter, and the Order of the Ashen Bell cares that they die. Carried on the kill event.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy")
	bool bRootrotTouched = false;

	/** Shown on the nameplate and used by quests to scale their reward. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "1"))
	int32 Level = 1;

	/** Blueprint subclass of ADAEnemyCharacter with the mesh and animation. Empty = the plain C++ class (capsule only). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy")
	TSoftClassPtr<ADAEnemyCharacter> ActorClass;

	// ---- Stats ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Stats", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.f;

	/** Percent (0-100) of incoming damage removed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Stats", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float DamageReduction = 0.f;

	/**
	 * How much punishment it takes before it staggers. Every hit wears it down (heavy hits most) and so does being parried;
	 * at zero its attack is cut short and it stands open for the posture break time. 0 = never staggers.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Stats", meta = (ClampMin = "0.0"))
	float MaxPosture = 100.f;

	/**
	 * How long a parry staggers it and leaves it open to a riposte, as a multiple of the times in Project Settings >
	 * DarkAge Combat. 0 = it shrugs parries off (they still wear its posture down). Ignored if MaxPosture is 0.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Stats", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float ParryStaggerScale = 1.f;

	/** Played while it reels from a parry. Must fit its skeleton. Empty = its swing just stops. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Display")
	TSoftObjectPtr<UAnimMontage> ParryStaggerMontage;

	/** Heard when it is parried. Empty = the sound in Project Settings > DarkAge Combat. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Display")
	TSoftObjectPtr<USoundBase> ParryStaggerSound;

	/** How weapons land on it: hide counts as Leather, a bear's thick coat as Mail, a knight's harness as Plate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Stats")
	EDAArmourClass ArmourClass = EDAArmourClass::None;

/** What flies off it when it is struck: blood, bone chips or splinters. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Display")
	EDABodySurface BodySurface = EDABodySurface::Flesh;

	/** Off = by armour: mail and plate ring, anything else is flesh. Animals are always flesh unless this is on. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Sound", meta = (InlineEditConditionToggle))
	bool bOverrideHitMaterial = false;

	/** What it sounds like when struck. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Sound", meta = (EditCondition = "bOverrideHitMaterial"))
	EDAImpactMaterial HitMaterial = EDAImpactMaterial::Wood;

	/** One is picked when it dies. Empty = a voice from Project Settings > DarkAge Audio (none for animals). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Sound")
	TArray<TSoftObjectPtr<USoundBase>> DeathSounds;

	/** Walking speed while chasing, in cm/s. Players run at about 600. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Stats", meta = (ClampMin = "50.0", Units = "cm/s"))
	float ChaseSpeed = 450.f;

	/**
	 * Its own resistances, on top of its armour class, its body and its row in the creature table (by enemy ID or faction,
	 * DT_CreatureResistances).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Stats")
	FDADamageResistances Resistances;

	/** Everything it resists: armour class, body, creature table and its own. */
	FDADamageResistances GetTotalResistances() const;

	// ---- Behaviour ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Behaviour")
	FDAAggroRules Aggro;

	/** Attacks the enemy chooses from. At least one. Boss definitions pick from these by phase. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Behaviour")
	TArray<FDAEnemyAttack> Attacks;

	/** Wild animal behaviour (grazing, herds, flight) and butchery. Off for people and monsters. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Behaviour")
	FDAWildAnimalRules Animal;

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsAnimal() const { return Animal.bIsAnimal; }

	// ---- Rewards ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Loot")
	FDALootTable Loot;

	/** Seconds after the kill during which only the killer may loot the drop. 0 = anyone at once. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Loot", meta = (ClampMin = "0.0", Units = "s"))
	float LootExclusiveSeconds = 15.f;

	/** Players who did at least this share of the damage count as having helped: they share the coin and get kill credit for quests. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Loot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinContributionShare = 0.1f;

	/** How long the body stays after death, in seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "1.0", Units = "s"))
	float CorpseSeconds = 8.f;
};
