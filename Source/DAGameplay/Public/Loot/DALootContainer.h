// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "Items/DAInventory.h"
#include "Loot/DALootRules.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DALootContainer.generated.h"

class ADAPlayerState;
class APlayerState;
class USphereComponent;
struct FDADroppedStack;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnLootContentsChanged);

/**
 * A dead player's remains: a server-owned container holding what dropped. Only the server changes its contents.
 *
 * It is created by the zone risk subsystem on death, filled before it finishes spawning, and removed when it is
 * empty or its lifetime runs out (anything left inside is gone with it). Players loot it through
 * UDALooterComponent, whose Server RPCs carry only this container and a slot index; every request is checked
 * here against range, the exclusive window for the victim, the killer and the killer's party, and the looter's inventory rules.
 *
 * Contents replicate to every client the container is relevant to, so anyone standing over the remains can see
 * what is there. Give a Blueprint subclass a mesh and set it as LootContainerClass in the zone risk config.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADALootContainer : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADALootContainer(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void LifeSpanExpired() override;

	/**
	 * Server, C++ only, before FinishSpawning: fills the container with Drops and records who may loot it first.
	 * Called once; later calls are ignored so nothing can add items to an existing container.
	 */
	void InitializeLoot(TConstArrayView<FDADroppedStack> Drops, ADAPlayerState* InVictim, ADAPlayerState* InKiller,
		EDAZoneRiskTier InTier, const FDADeathDropRules& Rules);

	// ---- Read (server and clients) ----

	UFUNCTION(BlueprintPure, Category = "Loot")
	TArray<FDAInventorySlot> GetSlots() const { return Contents.Slots; }

	const FDAInventory& GetContents() const { return Contents; }

	UFUNCTION(BlueprintPure, Category = "Loot")
	bool IsEmpty() const;

	UFUNCTION(BlueprintPure, Category = "Loot")
	EDAZoneRiskTier GetZoneTier() const { return Tier; }

	/** Server world time when anyone may loot. Compare with the game state's server world time. */
	UFUNCTION(BlueprintPure, Category = "Loot")
	double GetExclusiveUntilServerTime() const { return ExclusiveUntilServerTime; }

	UFUNCTION(BlueprintPure, Category = "Loot")
	float GetLootRange() const { return LootRange; }

	// ---- Server ----

	/** Server: whether Looter may loot this container right now (range, alive, exclusive window). */
	EDALootResult CheckAccess(const ADAPlayerState* Looter) const;

	/** Server: moves the whole stack in SlotIndex into Looter's inventory, all or nothing. */
	EDALootResult ServerTakeSlot(ADAPlayerState* Looter, int32 SlotIndex);

	/** Server: moves every stack that fits into Looter's inventory. */
	EDALootResult ServerTakeAll(ADAPlayerState* Looter);

	/** Fires on the server and on clients when the contents change. */
	UPROPERTY(BlueprintAssignable, Category = "Loot")
	FDAOnLootContentsChanged OnContentsChanged;

	// IDAInteractable: the E prompt opens the loot window; taking items still goes through UDALooterComponent.
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return LootRange * 0.8f; }
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable: inspecting the remains (how long ago, by what, which way the killer went). Taking items
	// never goes this way.
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;
	virtual float GetServerInteractRange() const override { return LootRange + 50.f; }

protected:
	/** Query-only sphere the interaction prompt can find (blocks only the Visibility channel). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Loot")
	TObjectPtr<USphereComponent> InteractShape;

	/** Furthest a looter's body may be from the container, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loot|Tuning", meta = (ClampMin = "50.0", UIMin = "50.0", Units = "cm"))
	float LootRange = 300.f;

private:
	UFUNCTION()
	void OnRep_Contents();

	/** Server: copies Updated over the contents, notifies, and removes the container once it is empty. */
	void CommitContents(const FDAInventory& Updated);

	/** Server: the line marked gear gets when Looter takes it. Unset for the victim, or when switched off. */
	FDAProvenanceEvent MakePlunderEvent(const ADAPlayerState& Looter) const;

	double GetServerNow() const;

	/**
	 * Server: tells the law that Looter came upon these remains (an unseen killing may come to light) and took
	 * StacksTaken stacks (theft, inside a town).
	 */
	void NoteRemainsFound(const ADAPlayerState* Looter, int32 StacksTaken) const;

	/** Authoritative on the server; replicated to clients the container is relevant to. */
	UPROPERTY(ReplicatedUsing = OnRep_Contents)
	FDAInventory Contents;

	UPROPERTY(Replicated)
	EDAZoneRiskTier Tier = EDAZoneRiskTier::Safe;

	UPROPERTY(Replicated)
	double ExclusiveUntilServerTime = 0.0;

	/** Server only: who gets the exclusive window. Weak, so a player leaving does not keep their state alive. */
	TWeakObjectPtr<const APlayerState> Victim;
	TWeakObjectPtr<const APlayerState> Killer;

	/** Server only: kept because the victim may be gone by the time someone loots. */
	FString VictimName;

	bool bLootInitialized = false;
};
