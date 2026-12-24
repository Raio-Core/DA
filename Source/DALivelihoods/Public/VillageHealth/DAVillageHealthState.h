// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "VillageHealth/DAVillageHealthTypes.h"
#include "DAVillageHealthState.generated.h"

/** One settlement in the replicated list. */
USTRUCT()
struct DALIVELIHOODS_API FDAVillageHealthEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY()
	FDAVillageHealth Health;
};

/** Delta-replicated: only settlements whose levels changed go over the wire. */
USTRUCT()
struct DALIVELIHOODS_API FDAVillageHealthList : public FFastArraySerializer
{
	GENERATED_BODY()

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FDAVillageHealthEntry, FDAVillageHealthList>(Entries, DeltaParms, *this);
	}

	UPROPERTY()
	TArray<FDAVillageHealthEntry> Entries;
};

template<>
struct TStructOpsTypeTraits<FDAVillageHealthList> : public TStructOpsTypeTraitsBase2<FDAVillageHealthList>
{
	enum
	{
		WithNetDeltaSerializer = true,
	};
};

/**
 * Carries every settlement's health to clients. Spawned by UDAVillageHealthSubsystem on the server; read-only on clients
 * (UDAVillageTellsSubsystem polls it). Always relevant: the list is a few bytes per settlement and changes slowly.
 */
UCLASS(NotPlaceable, NotBlueprintable)
class DALIVELIHOODS_API ADAVillageHealthState : public AInfo
{
	GENERATED_BODY()

public:
	ADAVillageHealthState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: replaces the list, sending only settlements that changed. Ignored without authority. */
	void SetVillages(const TArray<FDAVillageHealth>& NewVillages);

	/** Copies the current list (server: what was set; client: what has arrived). */
	void GetVillages(TArray<FDAVillageHealth>& OutVillages) const;

	/** The one state actor in World, or null. */
	static ADAVillageHealthState* Find(const UWorld* World);

private:
	UPROPERTY(Replicated)
	FDAVillageHealthList Villages;
};
