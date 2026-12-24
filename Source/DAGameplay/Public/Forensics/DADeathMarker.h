// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Forensics/DAForensicsTypes.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DADeathMarker.generated.h"

class USphereComponent;

/**
 * Something to walk up to where someone died: a grave for an NPC, bloodied ground where a player fell and their
 * remains are gone. Pressing interact asks the server to inspect it; the server answers with what the site shows.
 *
 * Server-spawned by UDADeathSiteSubsystem, removed when the site expires. Holds no facts itself: the record id
 * stays on the server and the client only sees the kind (for the prompt and the Blueprint's look).
 * Give a Blueprint subclass a mesh (a cross, a mound, a dark stain) and set it as MarkerClass in the config.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADADeathMarker : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADADeathMarker(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server, before FinishSpawning. Later calls are ignored. */
	void InitializeMarker(int64 InRecordId, EDADeathSiteKind InKind);

	/** Server only; 0 on clients. */
	int64 GetRecordId() const { return RecordId; }

	UFUNCTION(BlueprintPure, Category = "Forensics")
	EDADeathSiteKind GetSiteKind() const { return SiteKind; }

	// IDAInteractable (client)
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return 250.f; }
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable (server)
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;
	virtual float GetServerInteractRange() const override { return 350.f; }

protected:
	/** Query-only sphere the interaction prompt can find (blocks only the Visibility channel). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Forensics")
	TObjectPtr<USphereComponent> InteractShape;

private:
	UPROPERTY(Replicated)
	EDADeathSiteKind SiteKind = EDADeathSiteKind::PlayerRemains;

	int64 RecordId = 0;
	bool bMarkerInitialized = false;
};
