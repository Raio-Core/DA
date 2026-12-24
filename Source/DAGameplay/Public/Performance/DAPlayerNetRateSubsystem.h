// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAPlayerNetRateSubsystem.generated.h"

class ADAPlayerState;

/**
 * Server only. Sends each player state as often as it needs: PlayerStateActiveRate while its ability system is busy
 * (an ability activates, an effect is added or removed, an attribute changes), PlayerStateIdleRate after a few quiet
 * seconds. The first change after a quiet spell goes out at once (ForceNetUpdate), so idle never delays a hit, a heal
 * or a stamina change. Rates live in Project Settings > DarkAge Server Budgets; Docs/TDD/27 says why.
 *
 * Kept outside ADAPlayerState so the player state class stays as it is; the subsystem finds player states itself.
 */
UCLASS()
class DAGAMEPLAY_API UDAPlayerNetRateSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Server: something happened to this player. Back to the active rate and sent now if it was idle. */
	void NoteActivity(ADAPlayerState* PlayerState);

	/** Player states being watched, idle ones included. For tests and the profiling pass. */
	int32 NumWatched() const { return Watched.Num(); }
	int32 NumIdle() const;

private:
	struct FWatchedPlayer
	{
		TWeakObjectPtr<ADAPlayerState> PlayerState;
		double LastActivitySeconds = 0.0;
		float AppliedRate = 0.f;
	};

	/** Finds new player states, forgets gone ones and lowers the rate of the quiet ones. Runs twice a second. */
	void Refresh();
	void Watch(ADAPlayerState& PlayerState);
	void ApplyRate(FWatchedPlayer& Entry, double Now, bool bSendNow);
	double GetNow() const;

	TArray<FWatchedPlayer> Watched;
	FTimerHandle RefreshTimer;
};
