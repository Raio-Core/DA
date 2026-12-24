// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAEnemyForensicsSubsystem.generated.h"

class AActor;
class UDAEnemyDefinition;
struct FDADeathRecord;

/**
 * Tells the death-site records what a creature kill looks like: a wild animal leaves teeth, claws and paw prints;
 * outlaws and deserters leave steel and footprints; anything else (the root-touched, the restless dead) leaves wounds
 * that are neither man's nor beast's. Rootrot-touched killers mark the body. Server only; registers itself with
 * UDADeathSiteSubsystem and does nothing else.
 */
UCLASS()
class DAENCOUNTERS_API UDAEnemyForensicsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Fills Wound, TrackMaker and Rootrot on InOutRecord from Definition. Pure, for tests. */
	static void DescribeEnemy(const UDAEnemyDefinition& Definition, FDADeathRecord& InOutRecord);

private:
	int32 DescriberHandle = 0;
};
