// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DATrailSign.generated.h"

/**
 * One mark along a killer's trail that a good tracker found: a broken stem, a heel print. Spawned by the server for
 * one reader and replicated to that reader alone (owner-only relevance), so nobody else sees where it leads. Gone
 * after a short while. Give a Blueprint subclass a small mesh or decal and set it as TrailSignClass in the config.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADATrailSign : public AActor
{
	GENERATED_BODY()

public:
	ADATrailSign(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** 0 for the mark nearest the site, counting up along the trail. */
	UFUNCTION(BlueprintPure, Category = "Forensics")
	int32 GetStep() const { return Step; }

	/** Server, before FinishSpawning. */
	void InitializeSign(int32 InStep) { Step = InStep; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(Replicated)
	int32 Step = 0;
};
