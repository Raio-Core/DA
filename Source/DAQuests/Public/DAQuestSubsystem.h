// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAQuestTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAQuestSubsystem.generated.h"

class ADAPlayerState;
class AGameModeBase;
class APlayerController;
class UDAQuestComponent;
struct FDAEnemyKillEvent;
struct FDAQuestRules;

/**
 * Server-side quest board and referee. Reads the living NPC simulation to put quests on each region's board, hands
 * them to players on request, counts enemy kills for hunt quests, and checks and pays out completion.
 *
 * Exists only on a server or standalone world. Clients never create or change a quest: they send IDs through
 * UDAQuestComponent and the answer is decided here.
 *
 * Rewards: coin is added to the player's wallet. It is created, not taken from anyone (NPCs have no purse yet), so
 * FDAQuestRules::MaxRewardCoins and the offer formulas are the dials that keep the faucet small.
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

	/** The text view of a quest, built from fixed templates and the simulation's current state. */
	FDAQuestView MakeView(const FDAQuest& Quest) const;

	const TMap<FName, TArray<FDAQuest>>& GetBoards() const { return Boards; }

private:
	const FDAQuestRules& GetRules() const;
	UDAQuestComponent* EnsureComponent(APlayerController* Controller);
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);
	void HandleEnemyKilled(const FDAEnemyKillEvent& Event);
	void RebuildView(UDAQuestComponent& Component) const;
	void CollectBusyGivers(TSet<FDANpcId>& OutGivers) const;
	bool IsStillNeeded(const FDAQuest& Quest) const;
	FDAQuest* FindOffer(int64 QuestId, FName* OutRegion = nullptr);

	TMap<FName, TArray<FDAQuest>> Boards;
	int64 NextQuestId = 1;
	FTimerHandle RefreshTimer;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle KilledHandle;
};
