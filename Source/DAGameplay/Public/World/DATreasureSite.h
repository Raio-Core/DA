// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "World/DADowsable.h"
#include "World/DATreasureTypes.h"
#include "DATreasureSite.generated.h"

class APlayerState;
class UStaticMeshComponent;
struct FDADiceRollResult;

/**
 * Something shut that a skilled hand can get into: a barrow chest, a buried bell. The player makes a d20 check with
 * their own skill; on success the contents are rolled once and go into their bags, all or nothing. With full bags the
 * site stays open with its contents waiting, so nothing is lost and nothing is rolled again.
 *
 * It holds items, never coin (nothing in the world would be paying it) and never weapons or armour (crafters make
 * those). Being emptied is saved with the world, by the ID the site was given when it was placed in the level.
 */
UCLASS(Abstract)
class DAGAMEPLAY_API ADATreasureSite : public AActor, public IDAInteractable, public IDAServerInteractable, public IDADowsable
{
	GENERATED_BODY()

public:
	ADATreasureSite();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnConstruction(const FTransform& Transform) override;
#if WITH_EDITOR
	virtual void PostDuplicate(EDuplicateMode::Type DuplicateMode) override;
#endif

	UFUNCTION(BlueprintPure, Category = "Treasure")
	EDATreasureState GetTreasureState() const { return State; }

	/** What saves know this site by. None for one spawned while playing, which is not saved. */
	FName GetSiteId() const;

	/** Server: a save says this was already emptied. SecondsLeft <= 0 = for good. */
	void RestoreEmptied(float SecondsLeft);

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

	// IDADowsable
	virtual bool CanBeDowsed() const override { return bCanBeDowsed && State != EDATreasureState::Empty; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Rolls the try. bOutToolSpent = the RequiredItemId was used up or broke. */
	virtual FDADiceRollResult RollToOpen(int32 Modifier, FRandomStream& Stream, bool& bOutToolSpent) const;

	/** The prompt while shut, for example "Pick the lock". */
	virtual FText GetClosedPrompt() const { return FText::GetEmpty(); }
	/** The prompt while open with things still inside. */
	virtual FText GetOpenPrompt() const { return FText::GetEmpty(); }
	/** What the check is called in the line the player sees. */
	virtual FText GetCheckName() const { return FText::GetEmpty(); }

	/** Cosmetic, on every machine: raise the lid, show the dug-up bell, play a sound. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Treasure")
	void OnTreasureStateChanged(EDATreasureState NewState);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Treasure")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** What the d20 must reach. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure|Check", meta = (ClampMin = "1", ClampMax = "35"))
	int32 DifficultyClass = 12;

	/** The skill that adds to the roll. None = luck alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure|Check")
	FName SkillId;

	/** What a try is reported as, for skills to train on ("Check.Lockpick", "Gather.Rock"). None = teaches nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure|Check")
	FName TrainsActivity;

	/** An item the player must carry to try, such as a set of picks. None = bare hands will do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure|Check")
	FName RequiredItemId;

	/** One player's wait between tries. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure|Check", meta = (ClampMin = "0.5", Units = "s"))
	float PerPlayerCooldownSeconds = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure")
	TArray<FDATreasureItem> Contents;

	/** Real seconds until it is shut and full again. 0 = once, for good. Counts on while the server is down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure", meta = (ClampMin = "0.0", Units = "s"))
	float RefillSeconds = 0.f;

	/** A dowsing rod can point here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure")
	bool bCanBeDowsed = true;

private:
	UFUNCTION()
	void OnRep_State();

	void SetState(EDATreasureState NewState);
	void Refill();
	/** Moves everything waiting inside into Player's bags, or nothing. */
	EDAInteractResult GiveContents(ADAPlayerState& Player);

	UPROPERTY(ReplicatedUsing = OnRep_State)
	EDATreasureState State = EDATreasureState::Closed;

	/** Saved with the level; never edit by hand. */
	UPROPERTY(VisibleAnywhere, Category = "Treasure", AdvancedDisplay)
	FGuid SiteGuid;

	/** Server only: what the opener found, until somebody has room for it. */
	TArray<FDAItemAmount> Waiting;
	uint32 AttemptCounter = 0;
	TMap<TWeakObjectPtr<const APlayerState>, double> LastAttemptByPlayer;
	FTimerHandle RefillTimer;
};
