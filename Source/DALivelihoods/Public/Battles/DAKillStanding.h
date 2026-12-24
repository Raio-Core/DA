// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAKillStanding.generated.h"

/**
 * Standing earned for killing the enemies a power cares about. Outside battles, the powers notice who clears their
 * roads: an outlaw or deserter a power shed counts with that power, and the Rootrot's creatures count with the powers
 * that fight it. Deltas grow with the enemy's level, so a deserter (a level or two above his power's outlaw) counts
 * for more, and a boss counts BossMultiplier times over. Standing runs -100..100 like battle standing (same ledger).
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAKillStandingRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kill Standing")
	bool bEnabled = true;

	/** Standing with the power an outlaw or deserter came from, per enemy level. Level 3 outlaw: 0.6. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kill Standing", meta = (ClampMin = "0.0"))
	float OriginStandingPerLevel = 0.2f;

	/**
	 * Standing per enemy level for killing anything Rootrot-touched, by faction. Default: the Order of the Ashen Bell,
	 * who keep the reckoning of the burnings; the Rootwise, who drown taken ground; the Wellkeepers, whose wells it fouls.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kill Standing")
	TMap<FName, float> RootrotStandingPerLevel = {
		{TEXT("Faction_GreyCloister"), 0.15f},
		{TEXT("Faction_Rootwise"), 0.1f},
		{TEXT("Faction_Wellkeepers"), 0.05f},
	};

	/** Bosses count this many times over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kill Standing", meta = (ClampMin = "1.0"))
	float BossMultiplier = 5.f;

	/** Most standing one kill can give with one power, so a high-level boss never jumps a player across tiers at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kill Standing", meta = (ClampMin = "0.0"))
	float MaxPerKill = 15.f;

	/** What one kill is worth, by faction, to each player who helped. Pure. Empty if disabled or nobody cares. */
	static void Compute(const FDAKillStandingRules& Rules, FName OriginFaction, bool bRootrotTouched, int32 Level, bool bBoss, TMap<FName, float>& OutDeltas);
};

/**
 * Standing lost with the faction whose land a crime was done in, once the law knows of it, and part of it won back by
 * serving a locked-up sentence there. Scales with the crime's severity (FDAJusticeRules), so a theft costs a little
 * and a murder a lot. Same -100..100 standing as battles.
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDACrimeStandingRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crime Standing")
	bool bEnabled = true;

	/** Standing lost per point of severity (theft 3 = -3, murder 8 = -8). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crime Standing", meta = (ClampMin = "0.0"))
	float LossPerSeverity = 1.f;

	/** Crimes inside a town cost this many times over (done in front of everyone). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crime Standing", meta = (ClampMin = "1.0"))
	float TownMultiplier = 1.5f;

	/** Standing won back per point of severity of the crime a locked-up sentence was for, when it is served. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crime Standing", meta = (ClampMin = "0.0"))
	float ServedGainPerSeverity = 0.5f;

	/** Most one crime can cost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crime Standing", meta = (ClampMin = "0.0"))
	float MaxLossPerCrime = 15.f;

	/** Standing change for a known crime of Severity (negative), 0 when off or in no one's land. */
	static float ForCrime(const FDACrimeStandingRules& Rules, FName Jurisdiction, int32 Severity, bool bInTown);

	/** Standing change for serving a locked-up sentence for a crime of Severity (positive), 0 when off or no land. */
	static float ForServedSentence(const FDACrimeStandingRules& Rules, FName Land, int32 Severity);
};
