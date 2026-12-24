// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/DAEnemyLoot.h"
#include "GameplayTagContainer.h"
#include "DAGathering.generated.h"

class FDAItemCatalog;

/** A kind of gathering node, with preset tuning. Custom = the node's own rules. */
UENUM(BlueprintType)
enum class EDAGatherNodeKind : uint8
{
	/** Logs. Needs an axe. */
	Tree,
	/** Stone, sometimes iron ore. Needs a pickaxe. */
	Rock,
	/** Iron ore. Needs a pickaxe. */
	IronVein,
	/** Wild herbs. Bare hands. */
	HerbPatch,
	/** Rock salt, for keeping meat. Needs a pickaxe. */
	SaltDeposit,
	Custom,
	/** Black oak logs. Needs an axe and a seasoned woodcutter. */
	BlackOak,
	/** Barrow yew logs. Needs an axe and a master woodcutter. */
	BarrowYew,
	/** Deep iron ore. Needs a pickaxe and a seasoned miner. */
	DeepVein,
	/** Pale ore. Needs a pickaxe and a master miner. */
	PaleVein,
	/** Moonwort. Bare hands and a seasoned eye. */
	MoonwortPatch,
	/** Mandrake root. Bare hands and a master herbalist. */
	MandrakePatch,
};

/** How a gathering node works: what it gives, what it needs, how often. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAGatherNodeRules
{
	GENERATED_BODY()

	/** "Fell", "Mine", "Pick": the prompt reads "{Verb} {NodeName}". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering")
	FText Verb;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering")
	FText NodeName;

	/** A tool tag (Item.Tool.*) the wielded main-hand item must carry. Empty = bare hands will do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering", meta = (Categories = "Item.Tool"))
	FGameplayTag RequiredTool;

	/** A skill (for example Skill_Mining) the player needs at RequiredSkillLevel to work this node. None = anyone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering")
	FName RequiredSkill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering", meta = (ClampMin = "0", UIMax = "100"))
	int32 RequiredSkillLevel = 0;

	/** Rolled once per use. Coin is ignored: nature does not pay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering")
	FDALootTable Yield;

	/** Uses before the node is spent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering", meta = (ClampMin = "1"))
	int32 Charges = 5;

	/** World hours (the simulation clock) a spent node takes to grow back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering", meta = (ClampMin = "0.0"))
	float RegrowWorldHours = 12.f;

	/** Real seconds between one player's uses: the swing, not world time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering", meta = (ClampMin = "0.0", Units = "s"))
	float UseCooldownSeconds = 2.5f;

	/** Empty if usable, otherwise the first problem. */
	FString Validate() const;
};

/** A node's server state. */
struct DALIVELIHOODS_API FDAGatherNodeState
{
	int32 ChargesLeft = 0;
	/** World hour the node is whole again; only meaningful while ChargesLeft is 0. */
	double RegrowAtHours = 0.0;
	/** Uses so far, for seeding yields. */
	uint64 Uses = 0;
};

enum class EDAGatherCheck : uint8
{
	Ok,
	Depleted,
	MissingTool,
	NotSkilled,
	TooSoon,
};

/** Gathering rules as pure functions over plain data. */
struct DALIVELIHOODS_API FDAGatherLogic
{
	/** Starting tuning for a kind of node. Custom returns default rules. */
	static FDAGatherNodeRules MakePreset(EDAGatherNodeKind Kind);

	/** A full node. */
	static FDAGatherNodeState MakeFull(const FDAGatherNodeRules& Rules);

	/** Grows a spent node back once its time has come. */
	static void Refresh(FDAGatherNodeState& State, const FDAGatherNodeRules& Rules, double NowHours);

	/**
	 * Whether a use may happen: node not spent, tool in hand, skilled enough, and the player's cooldown over. Changes nothing.
	 * ToolSpeed is how fast this player's tool works (FDAQualityEffects::GatherSpeed): 2 halves the cooldown. It plays no
	 * part where bare hands will do.
	 */
	static EDAGatherCheck Check(const FDAGatherNodeState& State, const FDAGatherNodeRules& Rules, bool bHasTool, double SecondsSinceLastUse, bool bSkilled = true,
		float ToolSpeed = 1.f);

	/** Spends one charge; a node that runs out starts regrowing from NowHours. */
	static void Consume(FDAGatherNodeState& State, const FDAGatherNodeRules& Rules, double NowHours);

	/** True if Required is empty, or the wielded item carries it. */
	static bool HasTool(const FDAItemCatalog& Catalog, FName WieldedItem, const FGameplayTag& Required);
};
