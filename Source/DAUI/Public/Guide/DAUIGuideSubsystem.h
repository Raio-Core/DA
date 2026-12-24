// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Guide/DAUIGuideHintQueue.h"
#include "SimulationNpc/DANpcGreeting.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAUIGuideSubsystem.generated.h"

class ADASimulationNpc;
class APawn;
class APlayerState;
class UDAGuideComponent;
class UDataTable;
struct FDADialogueResult;
struct FDAGuideHintRow;

/** What the HUD tracker shows of the first-hour guide. */
struct DAUI_API FDAUIGuideView
{
	FText Title;
	FText Detail;
	int32 Done = 0;
	int32 Total = 0;
};

/**
 * The local player's side of the first-hour guide: what the HUD tracker says, and the hints townspeople give while the
 * guide runs. Hints replace a passer-by's greeting now and then and add one line to the talk window. They are only
 * words on this machine; the server (UDAGuideSubsystem) decides what is done. All of it stops when the player turns the
 * guide off in Settings > Interface.
 */
UCLASS()
class DAUI_API UDAUIGuideSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The step to show, or false when the guide is off, finished or not started. */
	bool GetView(FDAUIGuideView& OutView) const;

	/** True once, when the last step was done this session. */
	bool TakeFinished();

	/**
	 * Lets DeltaSeconds pass for the first-time hints and returns the line to show, or empty. While a window has the mouse
	 * nothing is shown and no time passes, so a hint earned at a shop counter is still there when the shop closes.
	 */
	FText TickHint(float DeltaSeconds);

	/** The player put the hint away. */
	void DismissHint() { Hints.Dismiss(); }

	/** Lets Npc (null if their body is not on this machine) point the player at their next step. */
	void AddDialogueHint(FDADialogueResult& Dialogue, const ADASimulationNpc* Npc);

private:
	/** The local player's guide, if it is running and they want it. */
	const UDAGuideComponent* FindActiveGuide() const;
	UDAGuideComponent* FindGuide() const;

	/** What Npc would say about the current step, or empty. Heralds and trainers speak of the loop first. */
	FText MakeHint(const ADASimulationNpc* Npc);

	/** A herald's or trainer's words about the next thing in the loop the player has not done, or empty. */
	FText MakeLoopLine(const ADASimulationNpc* Npc);

	/** The hint table's rows, loaded on first use. */
	TArray<const FDAGuideHintRow*> GetRows();

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> HintTable;
	bool bTableLoaded = false;

	FDAUIGuideHintQueue Hints;

	void HandleChooseWords(const ADASimulationNpc& Npc, EDANpcGreeting Greeting, const APlayerState* Player, FText& Words);
	void HandleMerchantOpened(AActor* Target, APawn* Interactor);

	double NextPasserByHint = 0.0;
	int32 HintCount = 0;
	bool bSawUnfinished = false;

	FDelegateHandle WordsHandle;
	FDelegateHandle MerchantHandle;
};
