// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Discovery/DADiscoveryLogic.h"
#include "DADiscoveryComponent.generated.h"

class APawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnJournalChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDAOnDiscoveryNotice, EDADiscoveryNotice, Notice, FName, Id, int32, Count);

/**
 * One player's journal of the places they have found. Created on ADAPlayerState by UDADiscoverySubsystem.
 *
 * There is nothing here a client can call: finding comes from where the server sees the pawn, studying goes through
 * UDAInteractionComponent. Only the owning client receives the journal, and only what its player knows.
 */
UCLASS(ClassGroup = (DA))
class DAEXPLORATION_API UDADiscoveryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDADiscoveryComponent();

	/** The journal of the player controlling Pawn (local client or server), or null. */
	static UDADiscoveryComponent* FindFor(const APawn* Pawn);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Everything this player knows, in catalog order. */
	UFUNCTION(BlueprintPure, Category = "Discovery")
	const TArray<FDADiscoveryEntry>& GetEntries() const { return Entries; }

	/** Null if this player has no trace of the place. */
	const FDADiscoveryEntry* FindEntry(FName Id) const;

	/** The journal changed (owning client, and the server for its own local player). */
	UPROPERTY(BlueprintAssignable, Category = "Discovery")
	FDAOnJournalChanged OnJournalChanged;

	/** Something to tell the player at once. */
	UPROPERTY(BlueprintAssignable, Category = "Discovery")
	FDAOnDiscoveryNotice OnNotice;

	// ---- Server ----

	const FDADiscoveryRecord& GetRecord() const { return Record; }
	/** Replaces the record and sends the owner their new journal. */
	void SetRecord(const FDADiscoveryRecord& NewRecord, const TArray<FDADiscoveryEntry>& View);

	UFUNCTION(Client, Reliable)
	void Client_Notice(EDADiscoveryNotice Notice, FName Id, int32 Count);

	/** The riddle this player was last told they are near, so they are told once and not every second. */
	FName LastClose;

private:
	UFUNCTION()
	void OnRep_Entries();

	UPROPERTY(ReplicatedUsing = OnRep_Entries)
	TArray<FDADiscoveryEntry> Entries;

	FDADiscoveryRecord Record;
};
