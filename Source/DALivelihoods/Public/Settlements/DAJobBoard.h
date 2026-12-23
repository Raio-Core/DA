// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "DAJobBoard.generated.h"

class UStaticMeshComponent;

/**
 * The notice board in a settlement. Pressing interact asks the server for the region's board (supply orders from
 * working NPCs who are out of something, hungry people asking for food, folk who want the roads cleared); the answer
 * arrives on the player's UDAQuestComponent::OnBoardReceived, which the UI shows. Accepting and turning in go
 * through the same component, so all the quest rules (escrow from the NPC's purse, all-or-nothing delivery) apply.
 *
 * Region: set it, or leave it None to use the nearest ADASettlement's region.
 */
UCLASS(Blueprintable)
class DALIVELIHOODS_API ADAJobBoard : public AActor, public IDAInteractable
{
	GENERATED_BODY()

public:
	ADAJobBoard();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server/populator setup before FinishSpawning. Clients have no settlements made at runtime to look it up from. */
	void SetRegion(FName InRegion) { Region = InRegion; }

	UFUNCTION(BlueprintPure, Category = "Job Board")
	FName GetBoardRegion() const;

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Job Board")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Job Board")
	FName Region;
};
