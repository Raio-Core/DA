// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADuelsRansomAndRelics.generated.h"

/** A wagered 1v1 champion duel between two players or champions. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAChampionDuel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Duels")
	int64 DuelId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Duels")
	FString ChallengerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Duels")
	FString DefenderName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Duels", meta = (ClampMin = "0"))
	int64 StakeCoin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Duels")
	bool bAccepted = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Duels")
	bool bResolved = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Duels")
	FString WinnerName;
};

/** A downed/captured prisoner held for ransom with a hard anti-griefing expiry. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACaptiveRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Ransom")
	int64 CaptiveId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Ransom")
	FString CaptorName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Ransom")
	FString PrisonerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Ransom", meta = (ClampMin = "0"))
	int64 RansomCoin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Ransom")
	double ExpiresAtSimHours = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Ransom")
	bool bReleased = false;
};

/** A contested world relic site that guilds or factions neutralize and capture. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAContestedRelicSite
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Relics")
	FName SiteId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Relics")
	FName ControllingFactionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Relics", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CaptureProgress = 0.f;
};

/** Pure deterministic rules for Champion Duels, Capture/Ransom, and Contested Relic Sites. */
struct DAGAMEPLAY_API FDADuelsRansomAndRelicsLogic
{
	static bool AcceptDuel(FDAChampionDuel& Duel, const FString& AccepterName);
	static bool ResolveDuel(FDAChampionDuel& Duel, const FString& WinnerName, int64& OutPotCoin);

	static bool PayRansom(FDACaptiveRecord& Record, int64 PayerCoin);
	static bool CheckEscapeOrExpiry(FDACaptiveRecord& Record, double NowSimHours);

	static void StepRelicCapture(FDAContestedRelicSite& Site, FName AttackerFactionId, float DeltaProgress);
};
