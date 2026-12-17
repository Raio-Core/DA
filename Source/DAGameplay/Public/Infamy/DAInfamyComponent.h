// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Infamy/DAInfamyTypes.h"
#include "DAInfamyComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnInfamyNameplateChanged, EDAInfamyTier, Tier, bool, bHasBounty);

/**
 * What other players may know about this player's infamy: the tier and whether a bounty is on them. On the player
 * state so it reaches everyone (nameplates, minimap). Raw infamy, bounty sizes and funders stay on the server.
 * Only UDAInfamySubsystem writes it.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAInfamyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAInfamyComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Infamy")
	EDAInfamyTier GetInfamyTier() const { return Tier; }

	UFUNCTION(BlueprintPure, Category = "Infamy")
	bool HasBounty() const { return bHasBounty; }

	/** Server only. Replicates only when something changed. */
	void SetServerState(EDAInfamyTier NewTier, bool bNewHasBounty);

	/** Fires on every machine when the tier or bounty flag changes. */
	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnInfamyNameplateChanged OnNameplateChanged;

private:
	UFUNCTION()
	void OnRep_Nameplate();

	UPROPERTY(ReplicatedUsing = OnRep_Nameplate)
	EDAInfamyTier Tier = EDAInfamyTier::Clean;

	UPROPERTY(ReplicatedUsing = OnRep_Nameplate)
	bool bHasBounty = false;
};
