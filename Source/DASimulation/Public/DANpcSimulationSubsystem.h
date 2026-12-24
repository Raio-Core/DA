// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DANpcJustice.h"
#include "DANpcMarketEconomy.h"
#include "Interaction/DAServerInteraction.h"
#include "DANpcNaming.h"
#include "DAPlayerPersons.h"
#include "DANpcSimulation.h"
#include "DANpcSocial.h"
#include "DANpcTypes.h"
#include "DASimClock.h"
#include "DANpcSimulationSubsystem.generated.h"

class APlayerState;
class ADAPlayerState;
class AActor;
struct FDASentenceNews;

class UDANpcArchetype;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDANpcEventSignature, const FDANpcEvent&, Event);

/** What the simulation cost on the game thread lately. Measured for da.Perf.Budgets and the slow-frame warning only. */
struct FDANpcSimFrameCost
{
	/** Whole simulation frame (step slices, food sharing, market visits) of the last frame that did simulation work. */
	double LastFrameMs = 0.0;
	/** Steps that frame finished (0 while a step is spread over frames, more than one after a hitch). */
	int32 LastSteps = 0;
	/** NPC records that frame ran. With StepSliceFrames above 1 this is about 1/N of all records. */
	int32 LastFrameNpcs = 0;
	/** Mean time of one whole step (needs, actions, gossip), added up over its slices and smoothed over recent steps. */
	double AverageStepMs = 0.0;
	/** Frames since the server started whose simulation work went past UDAServerBudgetSettings::NpcSimFrameWarnMs. */
	int32 FramesOverBudget = 0;
};

/**
 * Runs the living NPC world on the server. Owns the FDANpcSimulation, feeds it fixed steps from an
 * FDASimClock (default 4 sim seconds per real second), and loads every UDANpcArchetype at begin play.
 *
 * Server only: on a client world it exists but never ticks and every call is refused, so nothing a client
 * does can create, kill or change an NPC. Items move only through the shared FDAInventory rules.
 *
 * Actors: none are spawned. GetAliveNpcsNear and OnNpcEvent are the hooks a later proxy system will use to
 * spawn stand-in actors around players and keep them in step with the records.
 */
UCLASS()
class DASIMULATION_API UDANpcSimulationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem for WorldContextObject's world, or null. */
	static UDANpcSimulationSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem / UWorldSubsystem
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;

	/** True on the server once begin play has run and the simulation is enabled. */
	UFUNCTION(BlueprintPure, Category = "DA|Simulation")
	bool IsSimulationRunning() const { return bRunning; }

	/** Creates an NPC. Server only; returns an invalid ID on clients or for an unknown archetype. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation")
	FDANpcId AddNpc(const FDANpcSpawnParams& Params);

	/**
	 * Kills an NPC for good, at home, with no known killer. Server only. False if unknown, already dead, or on a client.
	 * Neighbours and relatives still remember the death.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation")
	bool KillNpc(FDANpcId Id, EDANpcDeathCause Cause = EDANpcDeathCause::Killed);

	/**
	 * Kills an NPC for good and records who did it and where. Living NPCs of the region near Location witness it
	 * and remember the killer; the victim's relatives remember the death; rumour does the rest. Server only.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Memory")
	bool KillNpcBy(FDANpcId Id, const FDAPersonRef& Killer, const FVector& Location, EDANpcDeathCause Cause = EDANpcDeathCause::Killed);

	/**
	 * Records something NPCs could see: a robbery, an assault, a kindness. Returns the new fact's ID, or 0 if refused.
	 * Fact.SimTime 0 means now. Use KillNpcBy for killings of NPCs, which reports the fact itself. Server only.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Memory")
	int64 ReportIncident(const FDANpcFact& Fact);

	/**
	 * Server: Player tries to pick Npc's purse, in Scene (what the villager's body sees). The odds come from the
	 * thief's skills, gear and record, the villager's state and beliefs, and the light, weather and crowd
	 * (FDAPickpocket). A clean lift moves coins into the player's wallet; a fumble takes nothing; a caught hand is a
	 * theft for the law and the village. Every try trains Pickpocketing, more against harder marks.
	 * Called from the body's steal interaction; the client only names the body.
	 */
	EDAInteractResult TryPickpocket(ADAPlayerState& Player, FDANpcId Npc, const FDAPickpocketScene& Scene);

	/** Server: the context a try by Player on Npc would be judged on right now (for TryPickpocket, logs and tools). */
	bool BuildPickpocketContext(ADAPlayerState& Player, FDANpcId Npc, const FDAPickpocketScene& Scene, FDAPickpocketContext& Out);

	/**
	 * What the living NPCs whose home is in Region believe about Person: the hook for infamy and bounties.
	 * Reflects rumour, not server truth. Server only; empty on clients.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Memory")
	FDAPersonBeliefs GetBeliefsAbout(FName Region, const FDAPersonRef& Person, EDABeliefRole Role = EDABeliefRole::AsActor, float MinConfidence = 0.f) const;

	/** Family links, two-way, kept after death. Server only. See FDANpcSimulation for the rules. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Family")
	bool LinkParentChild(FDANpcId Parent, FDANpcId Child);

	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Family")
	bool LinkSpouses(FDANpcId A, FDANpcId B);

	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Family")
	bool LinkSiblings(FDANpcId A, FDANpcId B);

	/** What Other is to Id. Server only. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Family")
	EDAKinship GetKinship(FDANpcId Id, FDANpcId Other) const;

	/** Id's immediate family, living or dead. Server only. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Family")
	TArray<FDANpcId> GetRelatives(FDANpcId Id) const;

	/**
	 * The NPC's name and calling for a nameplate or dialogue: "Edda Wainwright, Barrow tanner". Empty for an unknown
	 * NPC or on a client. Server only: send the text to clients that need it, never trust a client's own.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Identity")
	FText GetNpcTitle(FDANpcId Id) const;

	/**
	 * Gives one NPC a routine from Project Settings > DarkAge NPCs, over every preset. None gives them back their usual
	 * one. Saved with the world. Server only; false on a client, for an unknown or dead NPC, or for a name no routine has.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Routine")
	bool SetNpcRoutine(FDANpcId Id, FName RoutineId);

	/** The routine an NPC follows now, or None. Server only. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Routine")
	FName GetNpcRoutine(FDANpcId Id) const;

	/** What an NPC's routine has them doing now. Server only. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Routine")
	EDANpcRoutineActivity GetNpcActivity(FDANpcId Id) const;

	/** Copies an NPC's record. Server only. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation")
	bool GetNpc(FDANpcId Id, FDANpcRecord& OutRecord) const;

	/** Living NPCs whose home is within Radius of Origin. Server only. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation")
	TArray<FDANpcId> GetAliveNpcsNear(FVector Origin, float Radius) const;

	UFUNCTION(BlueprintPure, Category = "DA|Simulation")
	double GetSimTimeSeconds() const { return Simulation.GetSimTimeSeconds(); }

	UFUNCTION(BlueprintPure, Category = "DA|Simulation")
	int32 NumNpcs() const { return Simulation.NumNpcs(); }

	UFUNCTION(BlueprintPure, Category = "DA|Simulation")
	int32 NumAliveNpcs() const { return Simulation.NumAlive(); }

	/** Everything that happened in the last steps (ate, crafted, died...). Server only; fires after each frame's steps. */
	UPROPERTY(BlueprintAssignable, Category = "DA|Simulation")
	FDANpcEventSignature OnNpcEvent;

	const UDANpcArchetype* FindArchetype(FName ArchetypeId) const;

	/** Native read access for server systems (save, proxies, debug). */
	const FDANpcSimulation& GetSimulation() const { return Simulation; }

	/** Server-only access to a living NPC's inventory, for trades and rewards through the shared rules. */
	FDAInventory* GetMutableNpcInventory(FDANpcId Id);

	/**
	 * Server-only access to a living NPC's whole record (coin for quest escrow and wages, inventory). Null for unknown or
	 * dead NPCs, and always null on a client. C++ only; never reachable from an RPC.
	 */
	FDANpcRecord* GetMutableLivingNpc(FDANpcId Id);

	const FDASimClock& GetClock() const { return Clock; }

	/**
	 * Server: changes world seconds per real second while running (0 pauses the world). The project setting is the
	 * starting value; this is the runtime valve. Used by the admin suite ("da timescale").
	 */
	void SetTimeRatio(double NewRatio);

	/**
	 * Server: world seconds minus simulation seconds, kept by the world environment (an admin skip or a restored save
	 * moves the world clock without running the simulation). NPC schedules (work shifts) read the hour from the world
	 * clock through this, so they follow the same sun the players see. A jump of more than a sim step also ends any
	 * shift work under way, so NPCs react to "da time" and "da skip" at once instead of finishing their block.
	 */
	void SetWorldClockOffset(double OffsetSeconds);

	double GetWorldClockOffset() const { return WorldClockOffsetSeconds; }

	/** Native read access to memories, rumour and their per-tick stats. */
	const FDANpcSocialSystem& GetSocial() const { return Social; }

	/** Runs a gossip tick now (debug). Server only. */
	void RunGossipTickNow();

	/**
	 * Who this player is to NPC memory: a person number tied to their online-ID key for good, so NPCs remember the
	 * same player across reconnects and restarts. Use it for every fact, memory or belief about a player; never the
	 * per-session APlayerState::GetPlayerId. Server only; an invalid ref for null.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation|Memory")
	FDAPersonRef GetPlayerPerson(const APlayerState* PlayerState);

	const FDAPlayerPersonRegistry& GetPlayerPersons() const { return PlayerPersons; }

	/** Game-thread cost of recent simulation frames. See Docs/TDD/27-Server-Budgets-and-Profiling.md. */
	const FDANpcSimFrameCost& GetFrameCost() const { return FrameCost; }

private:
	void LoadArchetypes();
	/** Server: gives infamy NPC eyes and gossip (who saw a player kill, how far word has spread). */
	void InstallCrimeWitnesses();
	/** A sentence began: the village where it happened remembers who was locked up (jail or prison). */
	void HandleSentenceStarted(const FDASentenceNews& News);
	/** Any hit: a player hitting a villager is assault (once per cooldown per pair). */
	void HandleDamageTaken(AActor* Victim, AActor* InstigatorActor, float Damage);
	/** Adds DANpcArchetypePresets for every preset ID no asset claimed. */
	void AddPresetArchetypes();
	FDANpcSimContext MakeContext(const FDAItemCatalog& Catalog, const FDANpcArchetypeSource& ArchetypeSource) const;
	bool KillNpcInternal(FDANpcId Id, EDANpcDeathCause Cause, const FDAPersonRef& Killer, const FVector* Location);

	FDANpcSimulation Simulation;
	FDANpcSocialSystem Social;
	/** Copied from UDASimulationSettings at Initialize. */
	FDANpcSocialRules SocialRules;
	/** Copied from UDASimulationSettings at Initialize. */
	uint64 WorldSeed = 0;
	TArray<FDANamingProfile> NamingOverrides;

	/** NPC ID -> routine set in play (SetNpcRoutine, a settlement's Roles). Saved as its own world section. */
	TMap<int64, FName> RoutineOverrides;

	/** See SetWorldClockOffset. */
	double WorldClockOffsetSeconds = 0.0;
	FDASimClock Clock;
	bool bRunning = false;
	/** Player key -> person number, saved as its own world section. */
	FDAPlayerPersonRegistry PlayerPersons;

	/** Copied from UDASimulationSettings at Initialize. */
	FDANpcJusticeRules JusticeRules;
	/** Villager -> how wary they are after recent tries on their purse (decays). Not saved. */
	TMap<int64, FDAPickpocketWariness> PurseWariness;
	/** Player person -> how much talk there is of their recent tries (decays). Not saved. */
	TMap<int64, FDAPickpocketWariness> ThiefHeat;
	/** (Villager, player person) -> world time of the last try, for the spam guard. Not saved. */
	TMap<TPair<int64, int64>, double> LastPickpocketTry;
	/** (Villager, player person) -> world time more hits stop counting as another assault until. Not saved. */
	TMap<TPair<int64, int64>, double> AssaultCooldowns;
	FDelegateHandle SentenceStartedHandle;
	FDelegateHandle DamageHandle;

	/** Copied from UDASimulationSettings at Initialize. */
	bool bNpcTrading = false;
	/** Copied from UDASimulationSettings at Initialize. */
	bool bNpcFoodSharing = true;
	/** Copied from UDASimulationSettings at Initialize. */
	FDANpcMarketLimits NpcMarketLimits;
	/** NPC bookkeeping per region (today's caps, remembered prices). Plain data, not saved. */
	TMap<FName, FDANpcRegionTradeState> RegionTrade;

	/** Persistence section writer and reader. See DANpcPersistence.h. */
	bool ExportSaved(TArray<uint8>& OutData) const;
	bool ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);

	/** Sends every NPC that is due to its home region's market. Server only; deterministic (NPC ID order). */
	void RunMarketVisits(const FDAItemCatalog& Catalog, const FDANpcArchetypeSource& ArchetypeSource);

	/** Events from the current frame's steps, broadcast and cleared at the end of Tick. */
	TArray<FDANpcEvent> PendingEvents;

	/** See GetFrameCost. */
	FDANpcSimFrameCost FrameCost;
	/** Real time (FPlatformTime::Seconds) of the last slow-frame warning, so a slow server logs once a minute, not every step. */
	double LastSlowFrameWarnSeconds = -1.0e9;
	/** Measures the frame and warns when it is over budget. Changes nothing in the simulation. */
	void RecordFrameCost(double FrameStartSeconds, double CompletedStepsSeconds, int32 Steps, int32 NpcsRun);

	/** Steps the clock has handed out that have not begun yet. Capped at MaxStepsPerFrame, as the clock caps a hitch. */
	int32 PendingSteps = 0;
	/** Copied from UDASimulationSettings at Initialize. */
	int32 StepSliceFrames = 1;
	/** Events of the step in progress, kept until the step finishes so memories and gossip see the whole step at once. */
	TArray<FDANpcEvent> StepEvents;
	/** Real seconds spent so far on the step in progress, across its slices. */
	double InProgressStepSeconds = 0.0;

	/** Records to run this frame: all of them when StepSliceFrames is 1, otherwise about 1/StepSliceFrames of them. */
	int32 GetSliceBudget() const;
	/** After the last slice of a step: memories and gossip for the step, then its events join this frame's broadcast. */
	void CompleteStep();
	/** Runs the rest of a step in progress now, so a save never holds a half-stepped world. Server only. */
	void FinishStepInProgress();

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UDANpcArchetype>> Archetypes;
};
