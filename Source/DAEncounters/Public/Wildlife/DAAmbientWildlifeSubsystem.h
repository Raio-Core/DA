// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Wildlife/DACrowAttraction.h"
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

	/**
	 * Places that draw crows (village health sets these from settlement distress). With attractors set, the bird count
	 * follows FDACrowAttraction::DensityAt and new flocks prefer to land at a nearby attractor; with none ever set, birds
	 * behave exactly as before. Client-side and cosmetic: nothing here touches the server.
	 */
	void SetCrowAttractors(const TArray<FDACrowAttractor>& InAttractors, const FDACrowRules& InRules);

	/** Back to plain ambient birds. */
	void ClearCrowAttractors();

	/** The bird cap right now: MaxBirds, scaled by crow density when attractors are set. */
	int32 GetEffectiveMaxBirds(const FVector& PlayerLocation) const;

private:
	struct FFlock
	{
		TArray<TWeakObjectPtr<ADAAmbientBird>> Birds;
		FVector Centre = FVector::ZeroVector;
	};

	APawn* GetLocalPawn() const;
	bool FindGround(const FVector& Near, FVector& OutGround) const;
	/** Lands one flock near Around. BirdCap is the cap where the player stands, the same one the caller checked. */
	void SpawnFlock(const FVector& Around, int32 BirdCap);
	/** The whole flock lifts off away from Threat, and lands again further off (or leaves). */
	void Scatter(FFlock& Flock, const FVector& Threat);
	void ClearAll();

	TArray<FFlock> Flocks;
	TArray<FDACrowAttractor> CrowAttractors;
	FDACrowRules CrowRules;
	bool bHasCrowAttractors = false;
	float SecondsSinceCheck = 0.f;
	float SecondsSinceScareCheck = 0.f;
	uint32 Roll = 0x2545F491u;
};
