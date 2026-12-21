// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DARootrotAndCrises.generated.h"

UENUM(BlueprintType)
enum class EDARootrotSiteKind : uint8
{
	BoundaryLine,
	RoadVerge,
	Drain,
	WellRing,
};

UENUM(BlueprintType)
enum class EDAWorldCrisisKind : uint8
{
	None,
	WarlordRises,
	HardWinter,
	SeasonalDrought,
	RootrotSurge,
};

/** One node in a parish's Rootrot spread network (boundary line, verge, drain, or well-ring). */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDARootrotNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Rootrot")
	FName NodeId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Rootrot")
	EDARootrotSiteKind Kind = EDARootrotSiteKind::RoadVerge;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Rootrot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Infestation = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Rootrot")
	bool bSalted = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Rootrot")
	TArray<FName> Neighbors;
};

/** An active world or regional crisis event (Warlord, Hard Winter, Drought, Rootrot Surge). */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAWorldCrisisEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Crises")
	int64 CrisisId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Crises")
	EDAWorldCrisisKind Kind = EDAWorldCrisisKind::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Crises")
	FName RegionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Crises", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Severity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Crises")
	float ProgressToResolve = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Crises")
	bool bResolved = false;
};

/** Pure deterministic Rootrot node-graph spread and world crisis resolution rules. */
struct DASIMULATION_API FDARootrotAndCrisesLogic
{
	static void StepRootrotGraph(TMap<FName, FDARootrotNode>& Nodes, float SpreadRate, float DaysElapsed);
	static void SaltNode(FDARootrotNode& Node, bool bEnableSalt);
	static void BurnNode(FDARootrotNode& Node, float BurnAmount, bool bCompleteBurn);

	static bool AdvanceCrisisResolution(FDAWorldCrisisEvent& Crisis, float Contribution);
};
