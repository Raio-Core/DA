// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DANpcMarketEconomy.h"
#include "DANpcMemory.h"
#include "DANpcNaming.h"
#include "DASimulationSettings.generated.h"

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

	/** Memory capacity and fading, witnesses, and how rumours spread and degrade. Read when the world starts. */
	UPROPERTY(Config, EditAnywhere, Category = "Memory and Rumour", meta = (ShowOnlyInnerProperties))
	FDANpcSocialRules Social;
};
