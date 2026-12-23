// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADialogue.h"
#include "DAQuestTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAQuestSubsystem.generated.h"

class ADAPlayerState;
class AGameModeBase;
class APlayerController;
class APlayerState;
class IDAQuestNpcPurse;
class UDAQuestComponent;
struct FDAEnemyKillEvent;
struct FDAQuestRules;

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

	/** What Npc says to Player, built from the NPC's state and memories. False if the NPC is unknown or dead. */
	bool BuildDialogue(const ADAPlayerState* Player, FDANpcId Npc, FDADialogueResult& Out) const;

	/** The text view of a quest, built from fixed templates and the simulation's current state. */
	FDAQuestView MakeView(const FDAQuest& Quest) const;

	FDAOnQuestCompletedNative OnQuestCompletedNative;

	/** Where quest coin comes from. Until the simulation adapter is set, every NPC is broke and no quest is offered. */
	void SetPurse(TSharedPtr<IDAQuestNpcPurse> InPurse);

	const TMap<FName, TArray<FDAQuest>>& GetBoards() const { return Boards; }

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

	/** Gives the reserved reward back to the giver. */
	void RefundEscrow(const FDAQuest& Quest);

	TSharedPtr<IDAQuestNpcPurse> Purse;
	TMap<FName, TArray<FDAQuest>> Boards;
	int64 NextQuestId = 1;
	FTimerHandle RefreshTimer;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle KilledHandle;
	FDelegateHandle TalkHandle;
};
