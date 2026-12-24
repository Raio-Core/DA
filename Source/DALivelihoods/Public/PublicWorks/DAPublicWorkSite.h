// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PublicWorks/DAPublicWorksSabotage.h"
#include "PublicWorks/DAPublicWorksTypes.h"
#include "DAPublicWorkSite.generated.h"

class UBoxComponent;
class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnPublicWorkChanged, class ADAPublicWorkSite*, Site);

/**
 * One public work in the level: a bridge, ford, watermill, well or salt trench. Place it, give it a unique WorkId and the
 * region it serves, and leave the bill empty to use the kind's preset (or point it at a shared definition asset).
 *
 * The server owns the state (UDAPublicWorksSubsystem) and writes a view here that every client sees: condition,
 * integrity, the open repair board and the top names. Visuals (ruined vs standing meshes, scaffolding, smoke) hang off
 * OnWorkChanged / ReceiveConditionChanged in a Blueprint child; the rules stay in C++.
 *
 * For a bridge or ford, size CrossingBlocker to stand across the gap: it blocks pawns while the crossing is down.
 * With a dynamic navmesh it also cuts the path for NPC bodies.
 */
UCLASS(meta = (DisplayName = "DA Public Work Site"))
class DALIVELIHOODS_API ADAPublicWorkSite : public AActor
{
	GENERATED_BODY()

public:
	ADAPublicWorkSite(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The definition the server uses: the asset's (with this site's ID, region and territory) or the inline one, preset-filled. */
	FDAPublicWorkDefinitionData GetEffectiveDefinition() const;

	UFUNCTION(BlueprintPure, Category = "Public Works")
	FName GetWorkId() const;

	UFUNCTION(BlueprintPure, Category = "Public Works")
	const FDAPublicWorkView& GetView() const { return View; }

	UFUNCTION(BlueprintPure, Category = "Public Works")
	EDAPublicWorkCondition GetCondition() const { return View.Condition; }

	/** Is Location close enough to hand materials over? */
	bool IsWithinReach(const FVector& Location, float MinRangeCm) const;

	/** Server only: written by UDAPublicWorksSubsystem. */
	void SetServerView(const FDAPublicWorkView& NewView, bool bNewCrossingOpen);

	/** Set per site. WorkId must be unique in the world and must not change once players have touched it. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Public Works")
	FDAPublicWorkDefinitionData Definition;

	/** Optional shared tuning. When set, everything but WorkId, DisplayName, RegionId and TerritoryId comes from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Public Works")
	TObjectPtr<UDAPublicWorkDefinition> DefinitionAsset;

	/** Off = nobody can sabotage this work outside a siege (a quest-critical bridge, a shrine well). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Public Works|Sabotage")
	bool bCanBeSabotaged = true;

	/** What it is mostly made of; Auto = the kind's usual material. Harder materials resist smashing and weakening. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Public Works|Sabotage")
	EDAPublicWorkMaterial Material = EDAPublicWorkMaterial::Auto;

	/** Extra resistance for this site (iron-banded piers: +1; a crumbling old well: -1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Public Works|Sabotage")
	float SabotageHardnessOffset = 0.f;

	/** Players within this many centimetres can contribute. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Public Works", meta = (ClampMin = "100.0", Units = "cm"))
	float ContributeRadius = 800.f;

	UPROPERTY(BlueprintAssignable, Category = "Public Works")
	FDAOnPublicWorkChanged OnWorkChanged;

protected:
	/** For visuals only: swap meshes, start smoke, ring a bell. Runs on the server and every client. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Public Works", meta = (DisplayName = "On Condition Changed"))
	void ReceiveConditionChanged(EDAPublicWorkCondition OldCondition, EDAPublicWorkCondition NewCondition);

private:
	UFUNCTION()
	void OnRep_View();

	void ApplyCrossing();

	UPROPERTY(VisibleAnywhere, Category = "Public Works")
	TObjectPtr<USceneComponent> Root;

	/** Bridges and fords: blocks pawns while the crossing is down. Off for every other kind. */
	UPROPERTY(VisibleAnywhere, Category = "Public Works")
	TObjectPtr<UBoxComponent> CrossingBlocker;

	UPROPERTY(ReplicatedUsing = OnRep_View)
	FDAPublicWorkView View;

	UPROPERTY(ReplicatedUsing = OnRep_View)
	bool bCrossingOpen = true;

	EDAPublicWorkCondition LastShownCondition = EDAPublicWorkCondition::Broken;
	bool bHasShownCondition = false;
};
