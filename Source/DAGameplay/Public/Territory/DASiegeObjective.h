// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Territory/DATerritoryTypes.h"
#include "DASiegeObjective.generated.h"

class ADATerritoryVolume;
class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnSiegeObjectiveChanged, class ADASiegeObjective*, Objective);

/**
 * One capture point of a territory's siege. Place one per objective the territory definition asks for, give each a
 * different ObjectiveIndex (0, 1, 2...) and point it at its territory volume.
 *
 * The server counts living, eligible attackers and defenders within Radius once a second and hands the counts to
 * the siege rules; this actor only shows the result (progress and who holds it) to everyone. A missing objective
 * counts as empty, so a siege still runs, but the server logs it.
 */
UCLASS(meta = (DisplayName = "DA Siege Objective"))
class DAGAMEPLAY_API ADASiegeObjective : public AActor
{
	GENERATED_BODY()

public:
	ADASiegeObjective(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The territory volume's id, or None when no territory is set. */
	UFUNCTION(BlueprintPure, Category = "Siege")
	FName GetTerritoryId() const;

	/** Is Location close enough to count toward this objective? */
	bool IsWithinRadius(const FVector& Location) const;

	/** 0 = defenders' (untouched), 1 = fully taken by the attackers. */
	UFUNCTION(BlueprintPure, Category = "Siege")
	float GetProgress() const { return Progress; }

	UFUNCTION(BlueprintPure, Category = "Siege")
	EDASiegeSide GetHolder() const { return Holder; }

	UFUNCTION(BlueprintPure, Category = "Siege")
	bool IsSiegeActive() const { return bSiegeActive; }

	/** Server only: written by UDAGuildSubsystem. Progress replicates in steps of 1% to keep traffic down. */
	void SetServerState(bool bActive, float NewProgress, EDASiegeSide NewHolder);

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Siege")
	TObjectPtr<ADATerritoryVolume> Territory;

	/** Which of the definition's objectives this is, from 0. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Siege", meta = (ClampMin = "0", ClampMax = "7"))
	int32 ObjectiveIndex = 0;

	/** Players within this many centimetres count toward the objective (a sphere). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Siege", meta = (ClampMin = "100.0", Units = "cm"))
	float Radius = 800.f;

	UPROPERTY(BlueprintAssignable, Category = "Siege")
	FDAOnSiegeObjectiveChanged OnObjectiveChanged;

private:
	UFUNCTION()
	void OnRep_State();

	UPROPERTY(VisibleAnywhere, Category = "Siege")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bSiegeActive = false;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	float Progress = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	EDASiegeSide Holder = EDASiegeSide::None;
};
