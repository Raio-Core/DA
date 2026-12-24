// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAUnderwaterSubsystem.generated.h"

class APhysicsVolume;
class UMaterialInstanceDynamic;
class UPostProcessComponent;

/**
 * Makes water look like water from inside: while the player's eye is in a water volume, the view closes in to a murk that is
 * green in rivers and lakes and bright blue in the sea by day, and near black by night. Players' machines only. The material is made by scripts/editor/water_material.py and
 * named in Project Settings > DarkAge Sky; without it nothing changes.
 */
UCLASS()
class DA_API UDAUnderwaterSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** True while the local player's eye is under water. */
	bool IsUnderwater() const { return Under.IsValid(); }

	/** The water volume Point is in, or null. */
	static APhysicsVolume* FindWater(const UWorld& World, const FVector& Point);

	/** True if water whose surface is this high belongs to the sea, which is clear and blue. */
	static bool IsSea(double SurfaceHeight);

private:
	void Build();

	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> Murk;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	TWeakObjectPtr<APhysicsVolume> Under;
	bool bBuilt = false;
};
