// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Infamy/DAInfamyTypes.h"
#include "UObject/SoftObjectPtr.h"
#include "DANpcGreeting.generated.h"

class UAnimSequenceBase;

/**
 * How an NPC greets a player passing by. Chosen on the server from the NPC's record (needs, grief, what it believes the
 * player has done) and the player's infamy, then sent to nearby clients as one byte plus a line number. Order is part of
 * the network format: add new kinds at the end.
 */
UENUM(BlueprintType)
enum class EDANpcGreeting : uint8
{
	None,
	/** A nod and nothing said: a neutral stranger. */
	Nod,
	/** A plain hello to a stranger. */
	Friendly,
	/** Someone the NPC thinks well of (fair trades, small kindnesses). */
	Warm,
	/** Someone the NPC owes: they helped it or its family. */
	Grateful,
	/** Worn out. */
	Weary,
	/** Hungry, and it shows. */
	Hungry,
	/** A relative died recently. */
	Grieving,
	/** Has heard bad things about the player, or the player is wanted. */
	Wary,
	/** The player is notorious, or has hurt people and the NPC feels unsafe. */
	Fearful,
	/** The NPC believes the player hurt it or its family, and stands its ground. */
	Hostile,
	/** Has heard the player is a thief: watches its purse and its stall. */
	Watchful,
	/** Has heard the player was locked up (jail or prison) and believes nothing worse. */
	Released,
	/** Believes the player is a killer and won't speak or trade with them. Also the line when they refuse to talk. */
	Shunning,
};

/** An animation a body plays when it greets this way: the gesture hook. Empty by default; fill it once clips exist. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcGreetingGesture
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings")
	EDANpcGreeting Greeting = EDANpcGreeting::Nod;

	/** Played once over the walk or idle (C++ animated bodies). Must fit the body's skeleton or it is skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings")
	TSoftObjectPtr<UAnimSequenceBase> Clip;
};

/** When and how NPC bodies greet players. Project Settings > Game > DarkAge Simulation > NPC Bodies > Greetings. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcGreetingTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings")
	bool bEnabled = true;

	/** A player this close, in front of the NPC, can be greeted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings", meta = (ClampMin = "0.0", Units = "cm"))
	float GreetRadius = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
	float GreetHalfAngle = 75.f;

	/** Skip players the NPC can't see (one line trace per greeting, not per check). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings")
	bool bNeedLineOfSight = true;

	/** Seconds between each body's checks for someone to greet. Server only; checks are spread across bodies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings", meta = (ClampMin = "0.1", Units = "s"))
	float CheckInterval = 1.f;

	/** After greeting anyone, an NPC waits this long before greeting again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings", meta = (ClampMin = "0.0", Units = "s"))
	float NpcCooldownSeconds = 15.f;

	/** An NPC greets (or decides not to greet) the same player at most this often. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings", meta = (ClampMin = "0.0", Units = "s"))
	float PerPlayerCooldownSeconds = 120.f;

	/** Players each NPC remembers for PerPlayerCooldownSeconds. Oldest forgotten first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings", meta = (ClampMin = "1", UIMax = "32"))
	int32 RememberedPlayers = 8;

	/** Chance a passing player is greeted at all. A miss still counts for the per-player cooldown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GreetChance = 0.6f;

	/** Chance a neutral stranger only gets a nod, no words. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NodOnlyChance = 0.35f;

	/** How long a spoken greeting stays over the NPC's head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings", meta = (ClampMin = "0.5", Units = "s"))
	float BarkSeconds = 4.f;

	// ---- Mood ----

	/** Hunger below this and the greeting is about food. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Mood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HungryBelow = 0.25f;

	/** Rest below this (or resting) and the greeting is tired. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Mood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WearyBelow = 0.2f;

	/** Safety below this and an NPC that would stand up to a player is afraid of them instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Mood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FearfulSafetyBelow = 0.3f;

	/** An NPC grieves for this many sim hours after learning a relative died... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Mood", meta = (ClampMin = "0.0"))
	float GriefSimHours = 72.f;

	/** ...while the memory still matters this much to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Mood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GriefMinSalience = 0.3f;

	// ---- Opinion of the player (from what the NPC remembers or has heard) ----

	/** Memories believed less than this are ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinConfidence = 0.3f;

	/** Weight of each thing the player did, times confidence and salience. Negative = bad. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float KilledWeight = -3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float AssaultedWeight = -1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float RobbedWeight = -1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float HelpedWeight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float TradedWeight = 0.3f;

	/** Weight of hearing the player was locked up in jail, or sent to prison. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float JailedWeight = -0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float ImprisonedWeight = -0.5f;

	/** Weight of hearing the player left a village in need to its trouble, or sold to it at a gouging price (village plight). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float AbandonedWeight = -0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float ProfiteeredWeight = -1.2f;

	/**
	 * Villagers who believe the player killed someone (anyone, not only kin) won't talk or trade with them, unless
	 * they think well of them overall. Off = only greetings change.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	bool bShunKillers = true;

	/** Done to the NPC itself counts this many times over... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion", meta = (ClampMin = "0.0"))
	float SelfMultiplier = 2.f;

	/** ...and done to its family this many times. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion", meta = (ClampMin = "0.0"))
	float KinMultiplier = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float HostileBelow = -1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float WaryBelow = -0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float WarmAbove = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	float GratefulAbove = 1.5f;

	/** A player of this infamy tier or worse is greeted warily... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	EDAInfamyTier WaryFromTier = EDAInfamyTier::Wanted;

	/** ...and of this tier or worse fearfully. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Opinion")
	EDAInfamyTier FearfulFromTier = EDAInfamyTier::Notorious;

	/** Animations played with each greeting (the gesture hook). Empty = no gesture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Greetings|Gestures")
	TArray<FDANpcGreetingGesture> Gestures;
};

/** What one NPC thinks of one player, from its memories. */
struct DASIMULATION_API FDANpcPlayerOpinion
{
	/** Sum of weighted memories. 0 = no view. */
	float Score = 0.f;
	/** The NPC remembers the player doing anything at all. */
	bool bKnown = false;
	/** The NPC believes the player killed, hurt or robbed it or a relative. */
	bool bHarmedSelfOrKin = false;
	/** What the NPC believes the player did to anyone, at MinConfidence or more: the kind of person it takes them for. */
	bool bBelievesKiller = false;
	bool bBelievesViolent = false;
	bool bBelievesThief = false;
	/** The NPC heard the player was locked up (jail or prison). */
	bool bBelievesServedTime = false;
};

/** Everything a greeting is chosen from. Built on the server; never from anything a client sends. */
struct DASIMULATION_API FDANpcGreetingContext
{
	FDANeedValues Needs;
	EDANpcAction Action = EDANpcAction::Idle;
	bool bGrieving = false;
	FDANpcPlayerOpinion Opinion;
	EDAInfamyTier Infamy = EDAInfamyTier::Clean;
};

struct DASIMULATION_API FDANpcGreetingChoice
{
	EDANpcGreeting Kind = EDANpcGreeting::None;
	/** Which line of that kind (see FDANpcGreetingRules::NumLines). 0 for kinds with no words. */
	uint8 Line = 0;
};

/** Per-NPC greeting cooldowns: when it may greet anyone, and who it greeted recently. Server only, never saved. */
struct DASIMULATION_API FDANpcGreetCooldowns
{
	double NextAnyTime = 0.0;
	/** Player key and the time they may be greeted again. */
	TArray<TPair<int64, double>> Recent;

	/** True if the NPC may greet PlayerKey at Now. */
	bool CanGreet(int64 PlayerKey, double Now) const;

	/** The NPC greeted PlayerKey at Now (bGreeted) or decided not to (only the per-player cooldown starts). */
	void Note(int64 PlayerKey, double Now, bool bGreeted, const FDANpcGreetingTuning& Tuning);
};

/** The rules that pick a greeting. Plain C++, no actors, deterministic, unit tested. */
struct DASIMULATION_API FDANpcGreetingRules
{
	/** What Npc thinks of Player from what it remembers or believes (rumours included), weighted by the tuning. */
	static FDANpcPlayerOpinion OpinionOf(const FDANpcRecord& Npc, const FDAPersonRef& Player, const FDANpcGreetingTuning& Tuning);

	/** True if Npc learned of a relative's death in the last GriefSimHours and it still matters to it. */
	static bool IsGrieving(const FDANpcRecord& Npc, double NowSimSeconds, const FDANpcGreetingTuning& Tuning);

	/**
	 * The kind of greeting, in priority order: hostile (or fearful if the NPC feels unsafe) to someone it believes hurt it
	 * or its family; fearful of the notorious; wary of the disliked or wanted; grief; gratitude; hunger; tiredness;
	 * warmth; then a nod (NodRoll below NodOnlyChance) or a plain hello.
	 */
	static EDANpcGreeting ChooseKind(const FDANpcGreetingContext& Context, const FDANpcGreetingTuning& Tuning, float NodRoll);

	/** ChooseKind plus a line, both from Seed. Same seed and context, same greeting. */
	static FDANpcGreetingChoice Choose(const FDANpcGreetingContext& Context, const FDANpcGreetingTuning& Tuning, uint32 Seed);

	/** Lines each kind has (0 for None and Nod, which say nothing). */
	static int32 NumLines(EDANpcGreeting Kind);

	/** Whether an NPC with this opinion refuses to talk or trade (believes a killer and doesn't think well of them). */
	static bool RefusesToTalk(const FDANpcPlayerOpinion& Opinion, const FDANpcGreetingTuning& Tuning);

	static bool IsSpoken(EDANpcGreeting Kind) { return NumLines(Kind) > 0; }

	/** Mixes values into a seed (NPC, player, how many greetings so far...). */
	static uint32 MakeSeed(int64 A, int64 B, int64 C);

	/** The words for a greeting, localizable. Empty for kinds with no words or a line out of range. Clients use this. */
	static FText GetLine(EDANpcGreeting Kind, uint8 Line);
};
