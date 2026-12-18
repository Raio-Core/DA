// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DANpcMemory.h"
#include "DANpcNaming.h"
#include "DASimulationSettings.generated.h"

class UAnimInstance;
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

	/** Animation Blueprint for Mesh's skeleton. It should read speed from the character's movement. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Bodies")
	TSoftClassPtr<UAnimInstance> AnimClass;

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

	/** The look for an NPC with this ID from DefaultBodyLooks, or null if there are none. */
	const FDANpcBodyLook* PickDefaultBodyLook(int64 NpcIdValue) const;

	/** Memory capacity and fading, witnesses, and how rumours spread and degrade. Read when the world starts. */
	UPROPERTY(Config, EditAnywhere, Category = "Memory and Rumour", meta = (ShowOnlyInnerProperties))
	FDANpcSocialRules Social;
};
