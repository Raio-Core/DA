// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "DADodgeTurn.generated.h"

struct FDACombatTuningSettings;

/**
 * Turns a body into a dodge and, if asked, back again. Yaw only, in degrees.
 * It works from the world clock rather than frame steps, so moves the client replays after a correction don't turn it twice.
 */
struct DAGAMEPLAY_API FDADodgeTurn
{
	/** The roll begins: turn from FromYaw to RollYaw over Seconds, then stay there. */
	void Start(double Now, float FromYaw, float RollYaw, float Seconds);

	/** The roll is over: turn from CurrentYaw to TargetYaw over the same time, then let go. */
	void TurnBack(double Now, float CurrentYaw, float TargetYaw);

	/** Lets go at once. */
	void Stop() { Phase = EPhase::Idle; }

	/** Moves the goal of a turn already under way, for a view that is still moving. */
	void SetTargetYaw(float Yaw) { ToYaw = Yaw; }

	bool IsActive() const { return Phase != EPhase::Idle; }
	bool IsTurningBack() const { return Phase == EPhase::TurningBack; }
	/** True once a turn back has arrived. A roll holds its direction until told otherwise. */
	bool IsFinished(double Now) const;

	float GetYaw(double Now) const;
	/** Where the body faced when the roll began. */
	float GetOriginalYaw() const { return OriginalYaw; }

private:
	enum class EPhase : uint8
	{
		Idle,
		Rolling,
		TurningBack
	};

	/** 0 to 1. */
	float GetAlpha(double Now) const;

	EPhase Phase = EPhase::Idle;
	double StartTime = 0.0;
	float TurnSeconds = 0.f;
	float OriginalYaw = 0.f;
	float FromYaw = 0.f;
	float ToYaw = 0.f;
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UDADodgeTurner : public UInterface
{
	GENERATED_BODY()
};

/** A character whose body can turn into its dodge. Called by UDAGA_Dodge on the server and on the owning client. */
class DAGAMEPLAY_API IDADodgeTurner
{
	GENERATED_BODY()

public:
	/** A roll along Direction (horizontal, unit length) has begun. */
	virtual void BeginDodgeTurn(const FVector& Direction, const FDACombatTuningSettings& Tuning) = 0;

	/** The roll is over. bCutShort: something interrupted it, so the body is let go at once. */
	virtual void EndDodgeTurn(bool bCutShort) = 0;
};
