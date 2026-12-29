// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADialogue.h"
#include "DAEscort.h"
#include "DAQuestTypes.h"
#include "DAQuestOfferSource.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAQuestSubsystem.generated.h"

class ADAPlayerState;
class ADASimulationNpc;
class AGameModeBase;
class APlayerController;
class APlayerState;
class IDAQuestNpcPurse;
class UDAQuestComponent;
struct FDAEnemyKillEvent;
struct FDAQuestRules;

/** One escort on the road, as the server runs it. Not saved: after a restart the player talks to the NPC to set off again. */
struct FDAActiveEscort
{
	int64 QuestId = 0;
	TWeakObjectPtr<ADAPlayerState> Player;
	TWeakObjectPtr<ADASimulationNpc> Body;
	FDAEscortState State;
	EDAEscortStage Stage = EDAEscortStage::Following;
	/** Straight-line length of the whole walk, from the NPC's home to the destination. */
	double RouteCm = 0.0;
	/** Percent of the way last shown to the player. */
	int32 Percent = 0;
	/** World seconds when they set off. */
	double StartedAt = 0.0;
};

/** Fired on the server when a player finished a quest and was paid. GiverFaction is None when the giver is unknown. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnQuestCompletedNative, ADAPlayerState& /*Player*/, const FDAQuest& /*Quest*/, FName /*GiverFaction*/);

/**
 * Server-side quest board and referee. Reads the living NPC simulation to put quests on each region's board, hands
 * them to players on request, counts enemy kills for hunt quests, and checks and pays out completion.
 *
 * Exists only on a server or standalone world. Clients never create or change a quest: they send IDs through
 * UDAQuestComponent and the answer is decided here.
 *
 * Rewards come out of the asking NPC's own purse (IDAQuestNpcPurse): reserved from them when a player accepts,
 * paid to the player's wallet on turn-in, given back if the quest is abandoned, fails or expires. No coin is created.
 * FDAQuestRules::MaxRewardCoins still caps any single reward.
 */
UCLASS()
class DAQUESTS_API UDAQuestSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAQuestSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Refills every region's board from the simulation and rechecks every player's quests. Runs on a timer; callable for debugging. */
	void Refresh();

	/** Views of Region's board (server). Empty if the region is unknown or has no offers. */
	TArray<FDAQuestView> MakeBoardViews(FName Region) const;

	EDAQuestResult Accept(ADAPlayerState* Player, int64 QuestId);
	EDAQuestResult TurnIn(ADAPlayerState* Player, int64 QuestId);
	EDAQuestResult Abandon(ADAPlayerState* Player, int64 QuestId);

	/**
	 * Sets off with Npc if Player has accepted their escort and stands with their body. Called when a player talks to an
	 * NPC. EscortStarted on success, UnknownQuest if Player has no escort to walk for them, AlreadyTaken if they are
	 * already walking together; anything else says why not.
	 */
	EDAQuestResult StartEscort(ADAPlayerState* Player, FDANpcId Npc);

	/** Moves every escort on by DeltaSeconds: follow, wait, give up, or arrive and be paid. The escort timer calls this. */
	void StepEscorts(float DeltaSeconds);

	/** The escort on the road for this quest, or null. */
	const FDAActiveEscort* FindEscort(int64 QuestId) const;

	/** What Npc says to Player, built from the NPC's state and memories. False if the NPC is unknown or dead. */
	bool BuildDialogue(const ADAPlayerState* Player, FDANpcId Npc, FDADialogueResult& Out) const;

	/** The text view of a quest, built from fixed templates and the simulation's current state. */
	FDAQuestView MakeView(const FDAQuest& Quest) const;

	FDAOnQuestCompletedNative OnQuestCompletedNative;

	/** Where quest coin comes from. Until the simulation adapter is set, every NPC is broke and no quest is offered. */
	void SetPurse(TSharedPtr<IDAQuestNpcPurse> InPurse);

	const TMap<FName, TArray<FDAQuest>>& GetBoards() const { return Boards; }

	/**
	 * Server: another system's quests go on the boards beside the simulation's own (village plight, for one). The source
	 * decides what it offers, whether its quests are still needed and who may take them; rewards, escrow, turn-in and saving
	 * work exactly as for every other quest.
	 */
	void AddOfferSource(TSharedPtr<IDAQuestOfferSource> Source);
	void RemoveOfferSource(const TSharedPtr<IDAQuestOfferSource>& Source);

private:
	const FDAQuestRules& GetRules() const;
	UDAQuestComponent* EnsureComponent(APlayerState* PlayerState);
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);
	void HandleEnemyKilled(const FDAEnemyKillEvent& Event);
	void HandleNpcTalk(ADAPlayerState& Player, FDANpcId Npc);
	void RebuildView(UDAQuestComponent& Component) const;
	void CollectBusyGivers(TSet<FDANpcId>& OutGivers) const;
	/** Every enemy spawn region in the world with what it fields, for hunt targets. */
	void GatherSpawnRegions(TArray<struct FDAQuestNearbySpawn>& Out) const;
	bool IsStillNeeded(const FDAQuest& Quest) const;
	FDAQuest* FindOffer(int64 QuestId, FName* OutRegion = nullptr);

	/** Ends the walk (not the quest): the NPC's body goes back to its own errands. Does nothing if they are not walking. */
	void StopEscort(int64 QuestId);

	/** The NPC reached the door: settles them there, then pays the player. */
	void CompleteEscort(ADAPlayerState& Player, UDAQuestComponent& Component, int64 QuestId);

	/** Ends every quest in the player's log that the world no longer needs, telling the player. Returns true if any ended. */
	bool DropUnneededQuests(UDAQuestComponent& Component);

	/** Gives the reserved reward back to the giver. */
	void RefundEscrow(const FDAQuest& Quest);

	/** The registered source that made Quest, or null for the simulation's own quests. */
	IDAQuestOfferSource* FindSource(const FDAQuest& Quest) const;

	/** Tells Quest's source, if any, how it left a player's log. */
	void NotifyEnded(APlayerState* Owner, const FDAQuest& Quest, EDAQuestEnd How) const;

	TArray<TSharedPtr<IDAQuestOfferSource>> OfferSources;
	TSharedPtr<IDAQuestNpcPurse> Purse;
	TMap<FName, TArray<FDAQuest>> Boards;
	int64 NextQuestId = 1;
	TArray<FDAActiveEscort> Escorts;
	FTimerHandle RefreshTimer;
	/** Runs only while someone is being escorted. */
	FTimerHandle EscortTimer;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle KilledHandle;
	FDelegateHandle TalkHandle;
};
