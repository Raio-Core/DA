// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "DALoreMarker.generated.h"

class UStaticMeshComponent;

/**
 * Interactive world-building landmark (Waystone, Battle Memorial, Rootrot Ward).
 * Players can read its inscription to uncover Sundered Reach history and faction lore.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADALoreMarker : public AActor, public IDAInteractable
{
	GENERATED_BODY()

public:
	ADALoreMarker();

	UFUNCTION(BlueprintPure, Category = "Lore")
	FText FormatInscription() const;

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return InteractionRange; }
	virtual void OnInteractLocal(APawn* Interactor) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lore")
	FText MarkerTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lore", meta = (MultiLine = "true"))
	FText InscriptionText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lore")
	FName RegionName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lore")
	FName FactionId;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lore")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore", meta = (ClampMin = "50.0", Units = "cm"))
	float InteractionRange = 250.f;
};
