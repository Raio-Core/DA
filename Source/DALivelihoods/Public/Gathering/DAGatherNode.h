// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gathering/DAGathering.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "World/DADowsable.h"
#include "DAGatherNode.generated.h"

class APlayerState;
class UStaticMeshComponent;

/**
 * A tree, rock, vein or herb patch a player can work for materials. Place it in the level (or make a Blueprint of it
 * with a mesh from the purchased packs) and pick its Kind; tuning comes from the preset unless bCustomRules is set.
 *
 * Server: checks the wielded tool, a per-player cooldown and the charges left, rolls the yield into the player's
 * inventory all or nothing, and regrows on the world clock. Clients see only the charges left (for the prompt and to
 * swap to a stump or spent look in OnChargesChanged).
 */
UCLASS(Blueprintable)
class DALIVELIHOODS_API ADAGatherNode : public AActor, public IDAInteractable, public IDAServerInteractable, public IDADowsable
{
	GENERATED_BODY()

public:
	ADAGatherNode();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Preset or custom, whichever this node uses. */
	const FDAGatherNodeRules& GetRules() const;

	UFUNCTION(BlueprintPure, Category = "Gathering")
	int32 GetChargesLeft() const { return ReplicatedCharges; }

	/** Server/populator setup for runtime-spawned nodes. */
	void SetKind(EDAGatherNodeKind InKind) { Kind = InKind; }

	EDAGatherNodeKind GetKind() const { return Kind; }

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

	// IDADowsable
	virtual bool CanBeDowsed() const override;

protected:
	virtual void BeginPlay() override;

	/** Cosmetic: charges changed (0 = spent). Swap meshes, play a falling-tree effect. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Gathering")
	void OnChargesChanged(int32 ChargesLeft);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gathering")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Sent once, so a node the server makes at runtime reads right on clients ("Pick Herbs", not "Fell Tree"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Gathering")
	EDAGatherNodeKind Kind = EDAGatherNodeKind::Tree;

	/** Use CustomRules instead of the preset for Kind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering", meta = (ScriptName = "bUseCustomRules"))
	bool bCustomRules = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering", meta = (EditCondition = "bCustomRules"))
	FDAGatherNodeRules CustomRules;

	/** A dowsing rod can find it when it is an ore vein (iron, deep iron, pale ore) or a salt deposit. Off = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gathering")
	bool bCanBeDowsed = true;

private:
	UFUNCTION()
	void OnRep_Charges();

	/** Server: grows the node back if its time has come and pushes the count to clients. */
	void RefreshServerState();

	UPROPERTY(ReplicatedUsing = OnRep_Charges)
	int32 ReplicatedCharges = 0;

	FDAGatherNodeState State;
	mutable TOptional<FDAGatherNodeRules> CachedRules;
	TMap<TWeakObjectPtr<const APlayerState>, double> LastUseByPlayer;
	FTimerHandle RegrowTimer;
};
