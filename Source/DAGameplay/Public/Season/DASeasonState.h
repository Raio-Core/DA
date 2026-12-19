// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "Season/DASeasonTypes.h"
#include "DASeasonState.generated.h"

/**
 * Carries the season to every client. The server's UDASeasonSubsystem spawns one per world and is the only thing
 * that writes it; clients read it through UDASeasonSubsystem::GetActiveSeason. There is no RPC and no setter a
 * client can reach.
 */
UCLASS(NotPlaceable, ClassGroup = (DA), meta = (DisplayName = "DA Season State"))
class DAGAMEPLAY_API ADASeasonState : public AInfo
{
	GENERATED_BODY()

public:
	ADASeasonState();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const FDASeasonSnapshot& GetSnapshot() const { return Snapshot; }

	/** Server only: publish a new snapshot. Ignored anywhere else. */
	void SetSnapshot(const FDASeasonSnapshot& NewSnapshot);

private:
	UFUNCTION()
	void OnRep_Snapshot();

	UPROPERTY(ReplicatedUsing = OnRep_Snapshot)
	FDASeasonSnapshot Snapshot;
};
