// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DADialogue.h"
#include "DAQuestTypes.h"
#include "DAQuestComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnQuestsChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnQuestBoard, FName, Region, const TArray<FDAQuestView>&, Offers);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnDialogue, const FDADialogueResult&, Dialogue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnQuestResult, int64, QuestId, EDAQuestResult, Result);

/**
 * A player's quest log and their way to talk to the quest system. Created on each player state by UDAQuestSubsystem when
 * the player logs in. The server holds the real quests; the owning client gets a text-only view of them.
 *
 * Authority: every request carries only an ID. The server looks the quest up, checks it, and does the work; a client
 * cannot create, complete or pay for a quest, or name an item or an amount.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAQUESTS_API UDAQuestComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAQuestComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---- Client requests (each is validated and rate limited on the server) ----

	/** Ask for the offers on Region's board. The answer arrives through OnBoardReceived. */
	UFUNCTION(BlueprintCallable, Category = "Quests")
	void RequestBoard(FName Region);

	UFUNCTION(BlueprintCallable, Category = "Quests")
	void RequestAccept(int64 QuestId);

	UFUNCTION(BlueprintCallable, Category = "Quests")
	void RequestTurnIn(int64 QuestId);

	UFUNCTION(BlueprintCallable, Category = "Quests")
	void RequestAbandon(int64 QuestId);

	/**
	 * Talk to an NPC. The answer arrives through OnDialogueReceived. Setting off on an escort is not asked for here: it happens
	 * on the server when the player interacts with the NPC's body, which checks range. Like the board, this does not need the NPC in range yet (no NPC actors exist). */
	UFUNCTION(BlueprintCallable, Category = "Quests")
	void RequestTalk(FDANpcId Npc);

	// ---- Read (owner client and server) ----

	UFUNCTION(BlueprintPure, Category = "Quests")
	const TArray<FDAQuestView>& GetActiveView() const { return ActiveView; }

	UPROPERTY(BlueprintAssignable, Category = "Quests")
	FDAOnQuestsChanged OnQuestsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Quests")
	FDAOnQuestBoard OnBoardReceived;

	UPROPERTY(BlueprintAssignable, Category = "Quests")
	FDAOnQuestResult OnQuestResult;

	UPROPERTY(BlueprintAssignable, Category = "Quests")
	FDAOnDialogue OnDialogueReceived;

	// ---- Server only, C++ only: used by UDAQuestSubsystem ----

	TArray<FDAQuest>& GetServerQuests() { return Quests; }
	const TArray<FDAQuest>& GetServerQuests() const { return Quests; }
	FDAQuest* FindServerQuest(int64 QuestId);

	/** Rebuilds the replicated view from the server quests. */
	void SetView(TArray<FDAQuestView>&& NewView);

	void SendResult(int64 QuestId, EDAQuestResult Result);

private:
	bool PassesRateLimit();

	UFUNCTION(Server, Reliable)
	void Server_RequestBoard(FName Region);
	UFUNCTION(Server, Reliable)
	void Server_RequestAccept(int64 QuestId);
	UFUNCTION(Server, Reliable)
	void Server_RequestTurnIn(int64 QuestId);
	UFUNCTION(Server, Reliable)
	void Server_RequestAbandon(int64 QuestId);

	UFUNCTION(Server, Reliable)
	void Server_RequestTalk(FDANpcId Npc);
	UFUNCTION(Client, Reliable)
	void Client_ReceiveDialogue(const FDADialogueResult& Dialogue);
	UFUNCTION(Client, Reliable)
	void Client_ReceiveBoard(FName Region, const TArray<FDAQuestView>& Offers);
	UFUNCTION(Client, Reliable)
	void Client_ReceiveResult(int64 QuestId, EDAQuestResult Result);

	UFUNCTION()
	void OnRep_ActiveView();

	/** Server truth. Never replicated. */
	TArray<FDAQuest> Quests;

	/** Owner-only text view of the log. */
	UPROPERTY(ReplicatedUsing = OnRep_ActiveView)
	TArray<FDAQuestView> ActiveView;

	double LastRequestTime = -1.0e9;
};
