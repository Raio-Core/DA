// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Discovery/DADiscoveryTypes.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DADiscoverySite.generated.h"

class UStaticMeshComponent;

/**
 * The thing you walk up to and press E on. UDADiscoverySubsystem puts one at each place in Discoveries.json when a
 * player comes near. To set one by hand (on a real ruin, say), place this actor or a Blueprint of it and pick the
 * Site Id: it then decides where that place is.
 */
UCLASS(Blueprintable)
class DAEXPLORATION_API ADADiscoverySite : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADADiscoverySite();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Discovery")
	FName GetSiteId() const { return SiteId; }

	/** Server, before the actor finishes spawning. */
	void SetSiteId(FName InSiteId) { SiteId = InSiteId; }

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return 350.f; }
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;
	virtual float GetServerInteractRange() const override { return 420.f; }

protected:
	virtual void BeginPlay() override;

	/** Cosmetic: the place is known and the plain marker is up. Swap in effects or a better scene here. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Discovery")
	void OnSiteReady(EDADiscoveryKind Kind);

	/** The place's Id in Data/World/discoveries_source.json, for example Disc_SunkenChapel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_SiteId, Category = "Discovery")
	FName SiteId;

	/** Keep the mesh set on this actor instead of the look from Project Settings > DarkAge Exploration. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Discovery")
	bool bKeepOwnMesh = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Discovery")
	TObjectPtr<UStaticMeshComponent> Mesh;

private:
	UFUNCTION()
	void OnRep_SiteId();

	void ApplyLook();
};
