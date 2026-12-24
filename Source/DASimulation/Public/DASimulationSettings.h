// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DANpcMarketEconomy.h"
#include "DANpcJustice.h"
#include "DANpcMemory.h"
#include "DANpcNaming.h"
#include "SimulationNpc/DANpcGlance.h"
#include "SimulationNpc/DANpcGreeting.h"
#include "DASimulationSettings.generated.h"

class UAnimInstance;
class UAnimSequenceBase;
class USkeletalMesh;

/** Which NPCs a look is for. */
UENUM(BlueprintType)
enum class EDANpcLookSex : uint8
{
	Any,
	Female,
	Male,
};

/** One look an NPC body can have when its archetype sets none: a body, its animation, and clothes worn over it. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcBodyLook
{
	GENERATED_BODY()

	/** The body. Empty in a look rule = the default body (DefaultBodyLooks) for the NPC's sex. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/**
	 * Animation Blueprint for Mesh's skeleton. It should read speed from the character's movement. Leave empty to use
	 * IdleAnim/WalkAnim/RunAnim instead: no Blueprint needed, and cheaper for crowds.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies")
	TSoftClassPtr<UAnimInstance> AnimClass;

	/** Played standing still when AnimClass is empty. Must be for Mesh's skeleton. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Animation")
	TSoftObjectPtr<UAnimSequenceBase> IdleAnim;

	/** Played walking when AnimClass is empty. Sped up or slowed to match the body's real speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Animation")
	TSoftObjectPtr<UAnimSequenceBase> WalkAnim;

	/** Played above halfway between WalkAnimSpeed and RunAnimSpeed. Empty = keep walking, just faster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Animation")
	TSoftObjectPtr<UAnimSequenceBase> RunAnim;

	/** How fast the feet move in WalkAnim at normal play rate. Tune until the feet stop sliding. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Animation", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkAnimSpeed = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Animation", meta = (ClampMin = "1.0", Units = "cm/s"))
	float RunAnimSpeed = 350.f;

	/**
	 * Place Mesh in the capsule with MeshHeight and MeshYaw instead of the character's own placement (feet at -96,
	 * facing -90: right for the template mannequins). For packs whose meshes are built facing another way.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Placement")
	bool bSetMeshPlacement = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Placement", meta = (EditCondition = "bSetMeshPlacement", Units = "cm"))
	float MeshHeight = -96.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Placement", meta = (EditCondition = "bSetMeshPlacement", Units = "deg"))
	float MeshYaw = -90.f;

	/** Higher = picked more often among the looks. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies", meta = (ClampMin = "0", UIMax = "10"))
	int32 Weight = 1;

	/** Only NPCs of this sex get this look. If none of a rule's looks fit an NPC, any of them can be used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies")
	EDANpcLookSex Sex = EDANpcLookSex::Any;

	/**
	 * Clothes and armour worn over the body (shirt, trousers, boots, cloak...). Each piece follows the body's
	 * animation by bone name (leader pose), so pieces must be skinned to a skeleton with the body's bone names.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies")
	TArray<TSoftObjectPtr<USkeletalMesh>> Outfit;
};

/**
 * What NPC bodies cost to draw, animate, move and send. Every body near a player pays these, so they decide how many
 * townsfolk a scene can hold. Read when a body spawns.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcBodyPerformance
{
	GENERATED_BODY()

	/** Distant bodies animate at a lower rate (Update Rate Optimizations). Big saving in crowds; barely visible. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance")
	bool bUpdateRateOptimizations = true;

	/** Skip all bone updates for bodies no camera can see (behind you, behind walls). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance")
	bool bOnlyAnimateWhenSeen = true;

	/** Bodies farther than this from the camera are not drawn. 0 = no limit (they still despawn at the proxy radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance", meta = (ClampMin = "0.0", Units = "cm"))
	float BodyDrawDistance = 6000.f;

	/** Clothes farther than this are not drawn. 0 = same as BodyDrawDistance. Smaller saves draw calls but shows bare bodies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance", meta = (ClampMin = "0.0", Units = "cm"))
	float OutfitDrawDistance = 0.f;

	/** Never use detail levels finer than this (0 = full detail up close). 1 or 2 halves the triangles of every body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance", meta = (ClampMin = "0", ClampMax = "7"))
	int32 MinLOD = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance")
	bool bBodiesCastShadows = true;

	/** Off saves a shadow pass per clothing piece; the body's own shadow still shows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance")
	bool bOutfitsCastShadows = true;

	/** Cloth physics on cloaks and robes. Costly per body: off by default for townsfolk (they still move with the body). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance")
	bool bClothSimulation = false;

	/** Use the mesh's fixed bounds instead of recomputing them every frame. Cheaper; rare pop-out at screen edges. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance")
	bool bFixedBounds = true;

	/** Bodies farther than this from every player check their errands less often. 0 = never throttle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance", meta = (ClampMin = "0.0", Units = "cm"))
	float FarDistance = 2500.f;

	/**
	 * Also tick far bodies' movement less often on the server. Saves server time but makes distant walkers move in
	 * visible steps for anyone who can still see them, so it is off by default.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance")
	bool bThrottleFarMovement = false;

	/** Seconds between ticks for far bodies (errand checks; movement too if bThrottleFarMovement). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance", meta = (ClampMin = "0.0", UIMax = "2.0", Units = "s"))
	float FarTickInterval = 0.4f;

	/** How often a body sends its position to players. Walking townsfolk look fine at 5-10. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance", meta = (ClampMin = "1.0", UIMax = "30.0"))
	float NetUpdateFrequency = 10.f;

	/** Players farther than this are not sent the body at all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies|Performance", meta = (ClampMin = "0.0", Units = "cm"))
	float NetCullDistance = 7000.f;
};

/**
 * Looks for NPCs of one faction and/or trade. The most specific matching rule wins: faction and trade, then trade
 * alone, then faction alone. Rules come from Content/DarkAge/Data/NpcLooks.json and from LookRules in Project Settings
 * (which win over the file at the same specificity).
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcLookRule
{
	GENERATED_BODY()

	/** "Faction_Wyrdkin" or "Wyrdkin". None = any faction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies")
	FName Faction;

	/** A preset trade (Carpenter, Smith, Tanner, Cook, Soldier, Labourer) or an archetype asset's name. None = any. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies")
	FName Role;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies")
	TArray<FDANpcBodyLook> Looks;
};

/**
 * Project Settings > Game > DarkAge Simulation. Saved to Config/DefaultGame.ini.
 * Tuning only: the rules themselves are C++ (FDANpcSimulation) and per-archetype data (UDANpcArchetype).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Simulation"))
class DASIMULATION_API UDASimulationSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDASimulationSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Sim seconds per real second. 4 means a sim day lasts six real hours. */
	UPROPERTY(Config, EditAnywhere, Category = "Time", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "60.0"))
	float TimeRatio = 4.f;

	/** Length of one fixed simulation step, in sim seconds. Shorter is finer but costs more CPU. */
	UPROPERTY(Config, EditAnywhere, Category = "Time", meta = (ClampMin = "1.0", UIMin = "1.0", Units = "s"))
	float StepSimSeconds = 60.f;

	/** Most steps run in one server frame. Time past this after a hitch is dropped, not queued. */
	UPROPERTY(Config, EditAnywhere, Category = "Time", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxStepsPerFrame = 8;

	/**
	 * Server frames one step is spread over: each frame runs about 1/N of the NPC records, so a large world never
	 * spends a whole step in one frame. 1 runs every step whole, as before. The result is the same either way
	 * (each NPC's step reads only its own record); see Docs/TDD/27-Server-Budgets-and-Profiling.md.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Time", meta = (ClampMin = "1", ClampMax = "60", UIMin = "1", UIMax = "30"))
	int32 StepSliceFrames = 10;

	/** Turn the simulation off without removing anything, e.g. for combat test maps. */
	UPROPERTY(Config, EditAnywhere, Category = "Simulation")
	bool bSimulationEnabled = true;

	/**
	 * Lets NPCs whose archetype has TradePolicy.bTrades list and buy on the regional markets.
	 * Leave OFF on a persistent server until NPC records are saved: market orders and claims are saved, so an NPC
	 * that is not would leave its escrowed coin and goods behind with no owner after a restart.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Simulation")
	bool bNpcTradingEnabled = false;

	/**
	 * Neighbours feed each other: after every step, a hungry NPC with no food takes a unit from a neighbour in its home
	 * region who holds more than its own stock (FDANpcSharing). No coin moves and nothing is created. Without it,
	 * soldiers and craftsmen starve beside full stores once their coin is spent.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Simulation")
	bool bNpcFoodSharing = true;

	/**
	 * What all NPCs together may do in one region's market per sim day, so they can't flood a market with goods or
	 * drain it of goods and coin. Players are never limited by this. 0 = no cap.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Simulation", meta = (EditCondition = "bNpcTradingEnabled"))
	FDANpcMarketLimits NpcMarketLimits = FDANpcMarketLimits::Defaults();
	/** Seeds generated NPC names (and, later, other world rolls). Same seed and same birth order give the same names. */
	UPROPERTY(Config, EditAnywhere, Category = "Simulation")
	int64 WorldSeed = 20261217;

	/** Replaces the built-in names for a faction (matched by Faction). Factions not listed keep the built-ins. */
	UPROPERTY(Config, EditAnywhere, Category = "Naming")
	TArray<FDANamingProfile> NamingProfiles;

	// ---- NPC Bodies ----

	/**
	 * Gives simulated NPCs near players a visible body (ADASimulationNpc, or the class set on
	 * DASimulationNpcProxySubsystem.SimulationNpcClass). Off = the NPCs still live, unseen.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "NPC Bodies")
	bool bNpcBodiesEnabled = true;

	/**
	 * Looks for bodies whose archetype has no Mesh (every code-preset archetype). Picked per NPC from its ID, so the
	 * same NPC always looks the same on every machine. Defaults are the template mannequins; point these at a
	 * purchased character pack's meshes (in Content/ThirdParty, not committed) to dress the world.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "NPC Bodies")
	TArray<FDANpcBodyLook> DefaultBodyLooks;

	/** Per-faction and per-trade looks, on top of Content/DarkAge/Data/NpcLooks.json (these win when equally specific). */
	UPROPERTY(Config, EditAnywhere, Category = "NPC Bodies")
	TArray<FDANpcLookRule> LookRules;

	/**
	 * Bodies spawn on the ground found by a trace from this far above to GroundTraceDown below their home point. Keep it
	 * below a house's height: a trace that starts inside a building passes through it to the floor instead of landing on
	 * the roof. If nothing is found, a second trace looks down from GroundTraceDown above (for steep hillsides).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "NPC Bodies", meta = (ClampMin = "0.0", Units = "cm"))
	float GroundTraceUp = 300.f;

	UPROPERTY(Config, EditAnywhere, Category = "NPC Bodies", meta = (ClampMin = "0.0", Units = "cm"))
	float GroundTraceDown = 5000.f;

	/** How far bodies stroll from home in a region with no settlement to give them a work area and market. */
	UPROPERTY(Config, EditAnywhere, Category = "NPC Bodies", meta = (ClampMin = "0.0", Units = "cm"))
	float HomelessWanderRadius = 1000.f;

	/** Drawing, animation, ticking and network cost of every NPC body. */
	UPROPERTY(Config, EditAnywhere, Category = "NPC Bodies|Performance", meta = (ShowOnlyInnerProperties))
	FDANpcBodyPerformance BodyPerformance;

	/** Bodies glance at players passing by: who, how far, how long, and how far the head and eyes turn. Client side. */
	UPROPERTY(Config, EditAnywhere, Category = "NPC Bodies|Glance", meta = (ShowOnlyInnerProperties))
	FDANpcGlanceSettings Glance;

	/** Bodies greet players passing by, chosen on the server from mood, needs, memories and infamy. */
	UPROPERTY(Config, EditAnywhere, Category = "NPC Bodies|Greetings", meta = (ShowOnlyInnerProperties))
	FDANpcGreetingTuning Greetings;

	/** Pickpocketing villagers, assaulting them, and sentences as village news. */
	UPROPERTY(Config, EditAnywhere, Category = "Justice", meta = (ShowOnlyInnerProperties))
	FDANpcJusticeRules Justice;

	/** The look for an NPC with this ID from DefaultBodyLooks, or null if there are none. */
	const FDANpcBodyLook* PickDefaultBodyLook(int64 NpcIdValue) const;

	/** Memory capacity and fading, witnesses, and how rumours spread and degrade. Read when the world starts. */
	UPROPERTY(Config, EditAnywhere, Category = "Memory and Rumour", meta = (ShowOnlyInnerProperties))
	FDANpcSocialRules Social;
};
