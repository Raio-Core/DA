// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DAHitCameraShake.h"

// ---- Pattern ----

const FDAShakeTierSettings* UDAHitCameraShakePattern::FindTier() const
{
	const UDAHitCameraShake* Owner = GetTypedOuter<UDAHitCameraShake>();
	return Owner ? FDACombatFeedbackSettings::Get().GetShake(Owner->GetTier()) : nullptr;
}

void UDAHitCameraShakePattern::GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const
{
	const FDAShakeTierSettings* Tier = FindTier();
	OutInfo.Duration = FCameraShakeDuration(Tier ? Tier->Duration : 0.f, ECameraShakeDurationType::Fixed);
}

void UDAHitCameraShakePattern::StartShakePatternImpl(const FCameraShakePatternStartParams& Params)
{
	// Instances are pooled and used again.
	Elapsed = 0.f;
}

void UDAHitCameraShakePattern::UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult)
{
	Elapsed += Params.DeltaTime;
	if (const FDAShakeTierSettings* Tier = FindTier())
	{
		// The engine applies the shake's scale and turns the movement to the camera's own axes.
		const FVector Offset = FDACombatFeedbackRules::ShakeOffset(Elapsed, *Tier);
		OutResult.Location = FVector(0.0, Offset.Y, Offset.X) * Tier->MovementCm;
		// Roll turns the stomach fastest, so it gets half.
		OutResult.Rotation = FRotator(Offset.X, Offset.Y, Offset.Z * 0.5) * Tier->RotationDegrees;
	}
}

bool UDAHitCameraShakePattern::IsFinishedImpl() const
{
	const FDAShakeTierSettings* Tier = FindTier();
	return !Tier || Elapsed >= Tier->Duration;
}

// ---- Shakes ----

UDAHitCameraShake::UDAHitCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UDAHitCameraShakePattern>(TEXT("RootShakePattern")))
{
}

TSubclassOf<UCameraShakeBase> UDAHitCameraShake::ClassFor(EDAShakeTier Which)
{
	switch (Which)
	{
	case EDAShakeTier::None: return nullptr;
	case EDAShakeTier::Light: return UDALightHitCameraShake::StaticClass();
	case EDAShakeTier::Medium: return UDAMediumHitCameraShake::StaticClass();
	case EDAShakeTier::Heavy: return UDAHeavyHitCameraShake::StaticClass();
	}
	return nullptr;
}

UDALightHitCameraShake::UDALightHitCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Tier = EDAShakeTier::Light;
}

UDAMediumHitCameraShake::UDAMediumHitCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Tier = EDAShakeTier::Medium;
}

UDAHeavyHitCameraShake::UDAHeavyHitCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Tier = EDAShakeTier::Heavy;
}
