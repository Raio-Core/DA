// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAHerdSubsystem.generated.h"

class ADAEnemyCharacter;

/**
 * Keeps track of the living wild animals in a world so herds can find each other: grazing together and passing an
 * alarm along. A herd is simply the animals of one kind within HerdRadius of each other; nothing is assigned.
 * Server only. Linear scans: fine for the hundreds of animals a zone holds, revisit if that becomes thousands.
 */
UCLASS()
class DAENCOUNTERS_API UDAHerdSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAHerdSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	void Register(ADAEnemyCharacter* Animal);
	void Unregister(ADAEnemyCharacter* Animal);

	/** Average position of the living animals of Animal's kind within Radius, not counting Animal. False if there are none. */
	bool GetHerdCentre(const ADAEnemyCharacter& Animal, float Radius, FVector& OutCentre) const;

	/** Tells the living animals of Source's kind within Radius that something at Threat scared Source. Returns how many heard. */
	int32 RaiseAlarm(const ADAEnemyCharacter& Source, const FVector& Threat, double Now, float Radius);

	int32 NumAnimals() const { return Animals.Num(); }

private:
	TArray<TWeakObjectPtr<ADAEnemyCharacter>> Animals;
};
