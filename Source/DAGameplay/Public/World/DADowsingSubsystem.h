// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DADowsingSubsystem.generated.h"

/**
 * Server: where the things a rod can find are. Keeps a list of every IDADowsable actor, looked up again at most once
 * a minute and only while people dowse, so a try never walks the whole world.
 */
UCLASS()
class DAGAMEPLAY_API UDADowsingSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDADowsingSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	/** Locations of what can be dowsed now within RangeCm (measured flat). */
	TArray<FVector> FindNear(const FVector& Origin, float RangeCm);

private:
	TArray<TWeakObjectPtr<AActor>> Known;
	double LastScanTime = -1.0e9;
};
