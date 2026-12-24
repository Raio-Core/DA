// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "Territory/DATerritoryTypes.h"
#include "DATerritoryVolume.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnTerritoryStatusChanged, class ADATerritoryVolume*, Territory);

/**
 * Marks the land a guild can claim. Place it in a level, size it with the brush and give it a territory definition.
 * Several volumes may share one definition to make an odd-shaped territory.
 *
 * Like the zone risk volume it is a lookup shape: it blocks and overlaps nothing. The server uses it to check that a
 * player claiming land stands on it, and to tell which territory a death happened in. All the rules live in
 * UDAGuildSubsystem; this actor only shows everyone the public part of the result (who owns it, siege timing).
 */
UCLASS(meta = (DisplayName = "DA Territory Volume"))
class DAGAMEPLAY_API ADATerritoryVolume : public AVolume
{
	GENERATED_BODY()

public:
	ADATerritoryVolume(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The definition's TerritoryId, or None when no definition is set. */
	UFUNCTION(BlueprintPure, Category = "Territory")
	FName GetTerritoryId() const;

	UFUNCTION(BlueprintPure, Category = "Territory")
	int64 GetOwnerGuildId() const { return OwnerGuildId; }

	UFUNCTION(BlueprintPure, Category = "Territory")
	const FString& GetOwnerGuildTag() const { return OwnerGuildTag; }

	UFUNCTION(BlueprintPure, Category = "Territory")
	EDASiegePhase GetSiegePhase() const { return SiegePhase; }

	UFUNCTION(BlueprintPure, Category = "Territory")
	bool HasOpenSiege() const { return bHasOpenSiege; }

	/** UTC unix seconds the open siege starts and ends; 0 without one. */
	UFUNCTION(BlueprintPure, Category = "Territory")
	int64 GetSiegeStartsAt() const { return SiegeStartsAt; }

	UFUNCTION(BlueprintPure, Category = "Territory")
	int64 GetSiegeEndsAt() const { return SiegeEndsAt; }

	UFUNCTION(BlueprintPure, Category = "Territory")
	const FString& GetAttackerGuildTag() const { return AttackerGuildTag; }

	/** Hour of the week (UTC, Monday 00:00 = 0) the owners chose for sieges. */
	UFUNCTION(BlueprintPure, Category = "Territory")
	int32 GetSiegeWindowHourOfWeek() const { return SiegeWindowHourOfWeek; }

	/** Health of the Keep here, 0 of 0 without one. */
	UFUNCTION(BlueprintPure, Category = "Territory")
	int32 GetKeepHealth() const { return KeepHealth; }

	UFUNCTION(BlueprintPure, Category = "Territory")
	int32 GetKeepMaxHealth() const { return KeepMaxHealth; }

	/** Server only: written by UDAGuildSubsystem. */
	void SetServerKeep(int32 Health, int32 MaxHealth);

	/** Server only: written by UDAGuildSubsystem. Replicates only what changed. */
	void SetServerStatus(const FDAGuildId& OwnerGuild, const FString& OwnerTag, int32 WindowHourOfWeek, const FDASiege* Siege, const FString& AttackerTag);

	/** Tuning: id, costs, objectives, default window. Required. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory")
	TObjectPtr<UDATerritoryDefinition> Definition;

	/** Fires on every machine when the owner or siege status changes. */
	UPROPERTY(BlueprintAssignable, Category = "Territory")
	FDAOnTerritoryStatusChanged OnStatusChanged;

private:
	UFUNCTION()
	void OnRep_Status();

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	int64 OwnerGuildId = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	FString OwnerGuildTag;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	int32 SiegeWindowHourOfWeek = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	bool bHasOpenSiege = false;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	EDASiegePhase SiegePhase = EDASiegePhase::Scheduled;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	int64 SiegeStartsAt = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	int64 SiegeEndsAt = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	FString AttackerGuildTag;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	int32 KeepHealth = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	int32 KeepMaxHealth = 0;
};
