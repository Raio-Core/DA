// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DAHearsayTeller.generated.h"

class APlayerState;
class UStaticMeshComponent;

/**
 * Someone who passes on prices from other markets: a tavern-keeper, a caravan camp's cook, a toll-keeper. Place one in
 * a market town (a Blueprint of it can carry an NPC mesh). A player who asks hears the newest word this town has had of
 * prices elsewhere, as chat lines with how old each price is. The server decides everything; it only hears which
 * teller the player asked.
 */
UCLASS(Blueprintable, meta = (DisplayName = "DA Hearsay Teller"))
class DALIVELIHOODS_API ADAHearsayTeller : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADAHearsayTeller();

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hearsay")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** The name the lines are spoken under. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay")
	FText TellerName = NSLOCTEXT("DALivelihoods", "DefaultTeller", "Tavern-keeper");

	/**
	 * Whose news this is: a DAMarketRegion asset name. None = the market region the asking player stands in, so a
	 * teller placed inside a town's region volume needs no setting.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay")
	FName Region;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "0.5", Units = "s"))
	float PerPlayerCooldownSeconds = 5.f;

private:
	TMap<TWeakObjectPtr<const APlayerState>, double> LastAskByPlayer;
};
