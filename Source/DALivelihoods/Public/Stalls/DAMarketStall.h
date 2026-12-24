// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DAMarketStall.generated.h"

class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnStallKeepersChanged);

/**
 * A market stall in a town. Using one opens the stall screen for that town: every stall in a town shows the same market.
 *
 * Towns put up their own (UDAStallSubsystem), and any placed in a level by hand are numbered first. The stall holds no
 * goods or coin; it only shows who sells there. Listings live in FDAStallMarket on the server.
 */
UCLASS(Blueprintable, meta = (DisplayName = "DA Market Stall"))
class DALIVELIHOODS_API ADAMarketStall : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADAMarketStall();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The town this stall belongs to. On the server also worked out from the nearest settlement when Town is not set. */
	UFUNCTION(BlueprintPure, Category = "Market Stall")
	FName GetTown() const { return Town; }

	/** From 0, or -1 when the town has more stalls standing than it is allowed. Such a stall still opens the market. */
	UFUNCTION(BlueprintPure, Category = "Market Stall")
	int32 GetStallNumber() const { return StallNumber; }

	/** Players selling from this stall now. */
	UFUNCTION(BlueprintPure, Category = "Market Stall")
	const TArray<FString>& GetKeepers() const { return Keepers; }

	/** Server: before FinishSpawning, for a stall the town puts up. */
	void ConfigureStall(FName InTown) { Town = InTown; }
	/** Server: takes the nearest settlement when Town is not set. False if there is none yet. */
	bool FindTown();
	/** Server: which stall this is, and so which mesh it wears. */
	void SetStallNumber(int32 Number);
	/** Server: who sells here. Sent to clients only when it changes. */
	void SetKeepers(const TArray<FString>& Names);

	/** Fires on every machine when sellers come or go, for signs and goods on the counter. */
	UPROPERTY(BlueprintAssignable, Category = "Market Stall")
	FDAOnStallKeepersChanged OnKeepersChanged;

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return InteractionRange; }
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;
	virtual float GetServerInteractRange() const override { return InteractionRange + 100.f; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market Stall")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Region of the settlement this stall serves. None = the nearest settlement. */
	UPROPERTY(EditInstanceOnly, Replicated, BlueprintReadOnly, Category = "Market Stall")
	FName Town;

	/** On = wear one of the meshes from Project Settings > DarkAge Economy. Off = keep the mesh set on this actor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Market Stall")
	bool bUseSettingsMesh = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Market Stall", meta = (ClampMin = "100.0", Units = "cm"))
	float InteractionRange = 350.f;

private:
	UFUNCTION()
	void OnRep_StallNumber();

	UFUNCTION()
	void OnRep_Keepers();

	void ApplyMesh();

	UPROPERTY(ReplicatedUsing = OnRep_StallNumber)
	int32 StallNumber = INDEX_NONE;

	UPROPERTY(ReplicatedUsing = OnRep_Keepers)
	TArray<FString> Keepers;
};
