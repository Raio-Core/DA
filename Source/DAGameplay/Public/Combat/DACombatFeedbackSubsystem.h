// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "Combat/DACombatFeedback.h"
#include "Subsystems/WorldSubsystem.h"
#include "DACombatFeedbackSubsystem.generated.h"

class APlayerController;
class USkeletalMeshComponent;
struct FStreamableHandle;

/** The player's hit shake. One at a time: a new blow takes over only if it is stronger than what is left of the last. */
UCLASS()
class DAGAMEPLAY_API UDAHitShakeModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	void Shake(const FDAShakeTierSettings& Tier, float Scale);

	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;

private:
	FDAShakeTierSettings Active;
	float ActiveScale = 0.f;
	float Elapsed = 0.f;
};

/** Plays hits on this machine: effects, sound, camera shake and hit stop. Never exists on a dedicated server. */
UCLASS()
class DAGAMEPLAY_API UDACombatFeedbackSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Plays Hit as Viewer, a local player, should see it. */
	void Play(const FDAHitFeedback& Hit, APlayerController& Viewer);

	/** The player's own camera shake setting: 0 = off, 1 = as designed. */
	void SetPlayerShakeScale(float NewScale) { PlayerShakeScale = FMath::Max(0.f, NewScale); }

	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnHit, const FDAHitFeedback&, bool /*bTaken: the viewer was hit*/);
	/** After a hit has played. The damage numbers listen to this. */
	FOnHit OnHit;

private:
	/** A body whose animation is held still. Times are real seconds. */
	struct FFrozenBody
	{
		TWeakObjectPtr<USkeletalMeshComponent> Mesh;
		float NormalRate = 1.f;
		double Start = 0.0;
		double End = 0.0;
	};

	void PlayEffect(EDAFeedbackEffect Which, const FDAHitFeedback& Hit, const FVector& Listener);
	void PlayShake(const FDAHitFeedback& Hit, bool bIsTarget, bool bIsAttacker, APlayerController& Viewer);
	void Freeze(const AActor* Actor, float Seconds);
	static void Thaw(const FFrozenBody& Body);

	/** Keeps the effects and sounds loaded, so the first blow of a fight doesn't stall. */
	TArray<TSharedPtr<FStreamableHandle>> Loads;
	TArray<FFrozenBody> Frozen;
	float PlayerShakeScale = 1.f;
};
