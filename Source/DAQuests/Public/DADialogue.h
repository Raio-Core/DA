// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "DAQuestTypes.h"
#include "DADialogue.generated.h"

class FDANpcSimulation;

UENUM(BlueprintType)
enum class EDADialogueTopic : uint8
{
	Greeting,
	/** The NPC believes the listener did something bad. */
	Accusation,
	/** The NPC believes the listener helped someone. */
	Thanks,
	/** Hunger, tiredness or fear. */
	Need,
	/** Something that happened, as this NPC knows it: seen, lived, or only heard. */
	Memory,
	/** A quest this NPC is offering. */
	Quest,
};

/** One spoken line. FactId links a Memory line to the story it tells (0 otherwise). */
USTRUCT(BlueprintType)
struct DAQUESTS_API FDADialogueLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	EDADialogueTopic Topic = EDADialogueTopic::Greeting;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	FString Text;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	int64 FactId = 0;
};

/** What a player is shown when they talk to an NPC. */
USTRUCT(BlueprintType)
struct DAQUESTS_API FDADialogueResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	FString NpcName;

	/** Who is speaking, so the dialogue window can send follow-up requests (hire, accept) about the same NPC. */
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	FDANpcId Npc;

	/** Their calling as shown to players ("Smith", "Soldier of the Ember Crown"); empty if they have none. */
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	FString NpcTitle;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	TArray<FDADialogueLine> Lines;

	/** Quests this NPC is offering; the player accepts them from the board by ID. */
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	TArray<int64> OfferedQuestIds;
};

/**
 * Every sentence an NPC can say, as fixed templates with {Tokens}. Nothing is generated at runtime by a model: the
 * variety comes from the NPC's real state and memories, and from picking between a few wordings with a seeded roll.
 * Tokens: {Actor} {Target} {Place} {When} {Teller} {Region} {Count} {Item} {Reward} {Enemies} {Kin} {Destination}.
 * Edit in Project Settings > Game > DarkAge Quests.
 */
USTRUCT(BlueprintType)
struct DAQUESTS_API FDADialogueTemplates
{
	GENERATED_BODY()

	FDADialogueTemplates();

	UPROPERTY(EditAnywhere, Category = "Greeting") TArray<FString> GreetingDay;
	UPROPERTY(EditAnywhere, Category = "Greeting") TArray<FString> GreetingNight;

	UPROPERTY(EditAnywhere, Category = "Need") TArray<FString> Hungry;
	UPROPERTY(EditAnywhere, Category = "Need") TArray<FString> Tired;
	UPROPERTY(EditAnywhere, Category = "Need") TArray<FString> Afraid;

	/** How the NPC knows it. */
	UPROPERTY(EditAnywhere, Category = "Memory|Intro") TArray<FString> IntroWitnessed;
	UPROPERTY(EditAnywhere, Category = "Memory|Intro") TArray<FString> IntroInvolved;
	UPROPERTY(EditAnywhere, Category = "Memory|Intro") TArray<FString> IntroFamily;
	UPROPERTY(EditAnywhere, Category = "Memory|Intro") TArray<FString> IntroToldBy;
	UPROPERTY(EditAnywhere, Category = "Memory|Intro") TArray<FString> IntroRumour;

	/** What happened, by kind. */
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Killed;
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Assaulted;
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Robbed;
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Helped;
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Traded;
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Died;
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Jailed;
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Imprisoned;
	/** Village plight: someone walked past a village's pleas or dropped one; someone sold to it at a gouging price. */
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Abandoned;
	UPROPERTY(EditAnywhere, Category = "Memory|Body") TArray<FString> Profiteered;

	UPROPERTY(EditAnywhere, Category = "Memory|Outro") FString Unsure;
	UPROPERTY(EditAnywhere, Category = "Memory|Outro") FString SeverityLow;
	UPROPERTY(EditAnywhere, Category = "Memory|Outro") FString SeverityHigh;

	/** The NPC believes the listener did it. */
	UPROPERTY(EditAnywhere, Category = "Listener") TArray<FString> AccuseKilled;
	UPROPERTY(EditAnywhere, Category = "Listener") TArray<FString> AccuseAssaulted;
	UPROPERTY(EditAnywhere, Category = "Listener") TArray<FString> AccuseRobbed;
	UPROPERTY(EditAnywhere, Category = "Listener") TArray<FString> ThanksHelped;
	/** The NPC heard the listener was locked up (and believes nothing worse of them). */
	UPROPERTY(EditAnywhere, Category = "Listener") TArray<FString> KnowsJailed;
	UPROPERTY(EditAnywhere, Category = "Listener") TArray<FString> KnowsImprisoned;
	/** The NPC heard the listener left a village in need to its trouble, or gouged it (and believes nothing worse of them). */
	UPROPERTY(EditAnywhere, Category = "Listener") TArray<FString> ReproachAbandoned;
	UPROPERTY(EditAnywhere, Category = "Listener") TArray<FString> ReproachProfiteered;

	UPROPERTY(EditAnywhere, Category = "Quest") TArray<FString> AskDeliver;
	UPROPERTY(EditAnywhere, Category = "Quest") TArray<FString> AskHunt;
	/** Escorts also have {Kin} (who they are going to) and {Destination} (that person's region). */
	UPROPERTY(EditAnywhere, Category = "Quest") TArray<FString> AskEscortVisit;
	UPROPERTY(EditAnywhere, Category = "Quest") TArray<FString> AskEscortRefuge;

	/** Said to the player walking them: as they set off, and when spoken to on the road. */
	UPROPERTY(EditAnywhere, Category = "Escort") TArray<FString> EscortSettingOff;
	UPROPERTY(EditAnywhere, Category = "Escort") TArray<FString> EscortOnTheRoad;
};

/** What an escort has to do with a conversation. */
enum class EDAEscortTalk : uint8
{
	None,
	/** This talk is what got them walking. */
	SettingOff,
	/** They are already following the listener. */
	OnTheRoad,
};

/** Everything the builder reads. Passed in so it works the same in game and in tests. */
struct DAQUESTS_API FDADialogueContext
{
	FDADialogueContext(const FDANpcSimulation& InSim, FDANpcId InNpc, const FDAPersonRef& InListener)
		: Sim(InSim), Npc(InNpc), Listener(InListener)
	{
	}

	const FDANpcSimulation& Sim;
	FDANpcId Npc;
	/** Who is talking to them. */
	FDAPersonRef Listener;

	/** Varies the choice between wordings. Same seed, same words. */
	uint64 Seed = 0;
	/** Most memory lines to speak. */
	int32 MaxMemoryLines = 2;

	/** Quests this NPC is offering. */
	TArray<FDAQuest> Offers;

	/** While the listener walks this NPC somewhere they only talk about that. */
	EDAEscortTalk EscortTalk = EDAEscortTalk::None;

	/** Recent Living Chronicle lines relevant to this NPC's region/faction, spoken when personal memories leave room. */
	TArray<FString> ChronicleLines;

	/** Display names. Optional: players default to "a traveller", items and enemies to their IDs. */
	TFunction<FString(const FDAPersonRef&)> PlayerName;
	TFunction<FString(FName)> ItemName;
	TFunction<FString(FName)> EnemyName;
};

/** Builds what an NPC says from their actual state and memories. Pure over the simulation's records. */
struct DAQUESTS_API FDADialogueBuilder
{
	static void Build(const FDADialogueContext& Context, const FDADialogueTemplates& Templates, FDADialogueResult& Out);

	/** Replaces each {Key} in Template with its value. Unknown tokens are left as they are. */
	static FString Render(const FString& Template, const TMap<FString, FString>& Tokens);

	/** How long ago, in words, for a memory with the NPC's own doubt about the time. */
	static FString DescribeWhen(double NowSimSeconds, double FactSimSeconds, double UncertaintySeconds);
};
