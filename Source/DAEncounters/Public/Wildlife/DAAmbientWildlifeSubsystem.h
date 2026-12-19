// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAAmbientWildlifeSubsystem.generated.h"

class ADAAmbientBird;
class APawn;

/**
 * Keeps a few flocks of ambient birds around the local player: they fly in, land, peck about, scatter when someone
 * comes close and land again further off, and are removed once far behind. Runs only where there is a screen (never
 * on a dedicated server); every player sees their own birds. Tuning: Project Settings > DarkAge Wildlife > Ambient
 * Birds. Bird kinds: the Birds list in Content/DarkAge/Data/CreatureLooks.json.
 */
UCLASS()
class DAENCOUNTERS_API UDAAmbientWildlifeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	int32 NumBirds() const;

private:
	struct FFlock
	{
		TArray<TWeakObjectPtr<ADAAmbientBird>> Birds;
		FVector Centre = FVector::ZeroVector;
	};

	APawn* GetLocalPawn() const;
	bool FindGround(const FVector& Near, FVector& OutGround) const;
	void SpawnFlock(const FVector& Around);
	/** The whole flock lifts off away from Threat, and lands again further off (or leaves). */
	void Scatter(FFlock& Flock, const FVector& Threat);
	void ClearAll();

	TArray<FFlock> Flocks;
	float SecondsSinceCheck = 0.f;
	float SecondsSinceScareCheck = 0.f;
	uint32 Roll = 0x2545F491u;
};
