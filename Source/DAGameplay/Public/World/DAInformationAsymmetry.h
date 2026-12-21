// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAInformationAsymmetry.generated.h"

/** Disguise state for a player wearing a faction tabard or false colours. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADisguiseState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry")
	FName ApparentFactionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry")
	float Suspicion = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry")
	bool bBlown = false;
};

/** A forged travel writ or merchant pass that can be inspected at gates or checkpoints. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAForgedWrit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry")
	FName IssuingFactionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry", meta = (ClampMin = "0", ClampMax = "20"))
	int32 ForgeryQuality = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry", meta = (ClampMin = "0"))
	int32 UsesRemaining = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry")
	bool bConfiscated = false;
};

/** A planted tavern rumour that shifts local expectations or diverts patrols. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPlantedRumour
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry")
	FName RegionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry")
	FName TargetFactionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry")
	FString RumourText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Credibility = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InformationAsymmetry")
	double ExpiresAtSimHours = 24.0;
};

/** Outcome of attempting to smuggle goods past a gate toll. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASmuggleAttemptResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "InformationAsymmetry")
	bool bPassed = false;

	UPROPERTY(BlueprintReadOnly, Category = "InformationAsymmetry")
	int64 TollAvoided = 0;

	UPROPERTY(BlueprintReadOnly, Category = "InformationAsymmetry")
	int64 FineOwed = 0;
};

/** Pure deterministic Information Asymmetry rules. */
struct DAGAMEPLAY_API FDAInformationAsymmetryLogic
{
	static void EquipDisguise(FDADisguiseState& State, FName FactionId);
	static void ClearDisguise(FDADisguiseState& State);
	static bool AddSuspicion(FDADisguiseState& State, float Delta);
	static FName GetPerceivedFaction(const FDADisguiseState& State, FName TrueFactionId);

	static bool InspectWrit(FDAForgedWrit& Writ, int32 InspectorDC, FRandomStream& Stream);

	static void PruneExpiredRumours(TArray<FDAPlantedRumour>& Rumours, double NowSimHours);

	static FDASmuggleAttemptResult EvaluateGateSmuggle(int32 ConcealmentMod, int32 GuardPerceptionDC,
		int64 ContrabandValue, int64 BaseTollCoin, FRandomStream& Stream);
};
