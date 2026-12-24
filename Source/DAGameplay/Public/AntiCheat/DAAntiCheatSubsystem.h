// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "AntiCheat/DAAntiCheatTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAAntiCheatSubsystem.generated.h"

/**
 * The one place gameplay code asks "could this really have happened?". Server only: client builds don't create it,
 * and GetServer returns null on a client.
 *
 * STUB: the hooks below are not called yet and always allow. The design, the order they get filled in and the CPU
 * budget are in Docs/TDD/19-AntiCheat.md; the places that will call them are marked TODO(AntiCheat).
 */
UCLASS()
class DAGAMEPLAY_API UDAAntiCheatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The world's anti-cheat on the server, or null on clients and in worlds without one. */
	static UDAAntiCheatSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Hooks (stubs) ----

	/** Speed, teleport, fell-through-the-world and nav mesh checks. At most once per player per server tick. */
	EDACheatVerdict ValidateMovement(const FDAMovementSample& Move);

	/** Reach, angle, swing rate, damage ceiling and impossible criticals. Once per hit. */
	EDACheatVerdict ValidateHit(const FDAHitSample& Hit);

	/** Duplicated items and coins, order sanity, crafts nobody paid for, skill gains. Once per transaction. */
	EDACheatVerdict ValidateTransaction(const FDATransactionSample& Transaction);

	/**
	 * Adds one outcome to a player's rolling score and returns the score: standard deviations above what was expected.
	 * Observed is what happened (1 or 0 for a win or a hit, or an amount); Expected and Variance are what the server's
	 * own rules say it should have been. High scores are reported for review and never act on their own.
	 */
	double ScoreAnomaly(const AActor* Player, EDAAnomalyMetric Metric, double Observed, double Expected, double Variance);

	// ---- Reports ----

	/** Keeps a report, and passes it to the third-party anti-cheat if there is one. */
	void SubmitReport(const FDACheatReport& Report);

	const FDACheatReportRing& GetReports() const { return Reports; }

private:
	bool IsServerWorld() const;

	FDACheatReportRing Reports;
	bool bProviderStarted = false;
};
