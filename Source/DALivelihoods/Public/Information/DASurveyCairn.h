// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DASurveyCairn.generated.h"

class APlayerState;
class UStaticMeshComponent;

/**
 * A vantage point to survey from: a hilltop cairn, a watchtower, a crag. A player holding a blank survey sheet uses it
 * to draw a map of the veins, salt, herbs, fords, Rootrot, camps and springs within Radius, as they are right now; how
 * much is marked and how exactly comes from their Cartography. Without a sheet, they read the maps they carry instead.
 */
UCLASS(Blueprintable, meta = (DisplayName = "DA Survey Cairn"))
class DALIVELIHOODS_API ADASurveyCairn : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADASurveyCairn();

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Survey")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** The name maps give this spot ("north-east of Coldford Ridge"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey")
	FText PlaceName = NSLOCTEXT("DALivelihoods", "DefaultCairn", "the cairn");

	/** How far a survey from here reaches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1000.0", Units = "cm"))
	float Radius = 150000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "0.5", Units = "s"))
	float PerPlayerCooldownSeconds = 10.f;

private:
	TMap<TWeakObjectPtr<const APlayerState>, double> LastUseByPlayer;
};
