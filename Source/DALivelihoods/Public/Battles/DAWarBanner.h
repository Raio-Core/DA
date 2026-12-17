// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Battles/DABattleTypes.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DAWarBanner.generated.h"

class UCapsuleComponent;
class UStaticMeshComponent;

/**
 * One side's banner on a battlefield, spawned by UDABattleSubsystem. Interact (E) to fight for that side. Clients see
 * the side's faction, the phase and both sides' numbers; the server decides who may join.
 */
UCLASS()
class DALIVELIHOODS_API ADAWarBanner : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADAWarBanner();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return 400.f; }
	virtual void OnInteractLocal(APawn* Interactor) override;
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;
	virtual float GetServerInteractRange() const override { return 500.f; }

	/** Server: which battle and side this banner stands for. */
	void SetSide(int64 InBattleId, int32 InSide, FName InFactionId);

	/** Server: refresh what clients see. */
	void SetStatus(EDABattlePhase InPhase, int32 InFriendly, int32 InEnemy, int32 InWinner);

	UFUNCTION(BlueprintPure, Category = "Battle")
	FName GetFactionId() const { return FactionId; }

	UFUNCTION(BlueprintPure, Category = "Battle")
	EDABattlePhase GetPhase() const { return Phase; }

	/** For Blueprint art: raise, tatter or lower the flag. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Battle")
	void OnStatusChanged();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	TObjectPtr<UCapsuleComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	TObjectPtr<UStaticMeshComponent> Mesh;

private:
	UFUNCTION()
	void OnRep_Status();

	UPROPERTY(Replicated)
	int64 BattleId = 0;

	UPROPERTY(Replicated)
	int32 Side = -1;

	UPROPERTY(Replicated)
	FName FactionId;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	EDABattlePhase Phase = EDABattlePhase::Mustering;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	int32 FriendlyCount = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	int32 EnemyCount = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	int32 Winner = -1;
};
