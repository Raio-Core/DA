// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "DATownGuardSubsystem.generated.h"

class ADAPlayerState;
class ADASimulationNpc;
class ADATownGuard;
class APawn;
struct FDAEnemyKillEvent;

/**
 * Turns the soldiers of a town on criminals they can see. A soldier who spots a wanted player (UDARenownSubsystem::IsWantedBy)
 * swaps their everyday body for a fighting one (ADATownGuard), and swaps back when the criminal has been gone a while.
 * Only real, living soldiers do this, so a town that lost its soldiers has no watch. Server only.
 */
UCLASS()
class DALIVELIHOODS_API UDATownGuardSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Guards out right now. */
	UFUNCTION(BlueprintPure, Category = "DA|Renown")
	int32 NumGuardsOut() const { return Guards.Num(); }

private:
	struct FGuardOut
	{
		TWeakObjectPtr<ADATownGuard> Actor;
		/** World seconds when a criminal was last close enough to stay out for. */
		double LastCriminalTime = 0.0;
	};

	void Look();
	/** Sends home guards with nothing left to do, and forgets those that are gone. */
	void StandDown(const TArray<const APawn*>& Players, double Now);
	bool CanSee(const ADASimulationNpc& Body, const APawn& Pawn) const;
	bool DrawWeapon(const ADASimulationNpc& Body, const FDANpcRecord& Record, const ADAPlayerState& Criminal, double Now);
	void HandleEnemyKilled(const FDAEnemyKillEvent& Event);

	TMap<FDANpcId, FGuardOut> Guards;
	FTimerHandle LookTimer;
	FDelegateHandle KilledHandle;
};
