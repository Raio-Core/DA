// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAChronicleRecorder.generated.h"

struct FDABountyClaim;
struct FDAChronicleFeat;
struct FDAEnemyKillEvent;
struct FDAPlayerKey;
struct FDATerritoryEvent;

/**
 * Writes what players do into the Living Chronicle, on the server: bosses slain, bounties collected, land claimed and
 * sieges ended. The Chronicle itself lives in DASimulation, which cannot see enemies; this module sees both sides.
 * What counts is set in Project Settings > DarkAge Chronicle (FDAChronicleRules).
 */
UCLASS()
class DALIVELIHOODS_API UDAChronicleRecorder : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	void HandleEnemyKilled(const FDAEnemyKillEvent& Event);
	void HandleBountyClaimed(const FDABountyClaim& Claim, int64 TotalCoinsPaid);
	void HandleTerritoryEvent(const FDATerritoryEvent& Event);

	/** Fills in place and faction (from the nearest settlement when Region is None) and writes the deed, unless it is a repeat. */
	void Write(const FDAChronicleFeat& Feat, FName Region, const FVector* Location);

	/** The connected player with this key, or null. */
	const class ADAPlayerState* FindPlayer(const FDAPlayerKey& Key) const;

	FDelegateHandle KilledHandle;
	FDelegateHandle BountyHandle;
	FDelegateHandle TerritoryHandle;
};
