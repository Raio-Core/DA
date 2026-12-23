// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "Combat/DACombatFeedback.h"
#include "Templates/SubclassOf.h"
#include "DAHitCameraShake.generated.h"

/** Moves the camera as the owning UDAHitCameraShake's tier says in the feedback settings. Holds no numbers of its own. */
UCLASS()
class DAGAMEPLAY_API UDAHitCameraShakePattern : public UCameraShakePattern
{
	GENERATED_BODY()

private:
	virtual void GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const override;
	virtual void StartShakePatternImpl(const FCameraShakePatternStartParams& Params) override;
	virtual void UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult) override;
	virtual bool IsFinishedImpl() const override;

	/** Null if the owner has no tier. */
	const FDAShakeTierSettings* FindTier() const;

	float Elapsed = 0.f;
};

/** Camera shake of a landed blow, one subclass per weight. The values are in the feedback asset, under Camera Shake. */
UCLASS(Abstract)
class DAGAMEPLAY_API UDAHitCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UDAHitCameraShake(const FObjectInitializer& ObjectInitializer);

	EDAShakeTier GetTier() const { return Tier; }

	/** Null for None. */
	static TSubclassOf<UCameraShakeBase> ClassFor(EDAShakeTier Which);

protected:
	EDAShakeTier Tier = EDAShakeTier::None;
};

UCLASS(meta = (DisplayName = "Hit Shake: Light"))
class DAGAMEPLAY_API UDALightHitCameraShake : public UDAHitCameraShake
{
	GENERATED_BODY()

public:
	UDALightHitCameraShake(const FObjectInitializer& ObjectInitializer);
};

UCLASS(meta = (DisplayName = "Hit Shake: Medium"))
class DAGAMEPLAY_API UDAMediumHitCameraShake : public UDAHitCameraShake
{
	GENERATED_BODY()

public:
	UDAMediumHitCameraShake(const FObjectInitializer& ObjectInitializer);
};

UCLASS(meta = (DisplayName = "Hit Shake: Heavy"))
class DAGAMEPLAY_API UDAHeavyHitCameraShake : public UDAHitCameraShake
{
	GENERATED_BODY()

public:
	UDAHeavyHitCameraShake(const FObjectInitializer& ObjectInitializer);
};
