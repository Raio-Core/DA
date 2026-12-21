// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAHousingAndAlliances.generated.h"

/** A player-owned housing plot in a settlement or town. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAHousingPlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Housing")
	FName PlotId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Housing")
	FName RegionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Housing")
	FString OwnerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Housing", meta = (ClampMin = "1"))
	int32 MaxFurniture = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Housing", meta = (ClampMin = "0"))
	int32 PlacedFurnitureCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Housing", meta = (ClampMin = "0"))
	int64 WeeklyUpkeepCoin = 25;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Housing")
	int32 MissedUpkeepWeeks = 0;
};

/** A guild's heraldry crest and alliance membership (max 3 guilds / 300 combined members). */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGuildHeraldry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guilds|Heraldry")
	FName PrimaryColor = FName("Crimson");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guilds|Heraldry")
	FName SecondaryColor = FName("Ash");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guilds|Heraldry")
	FName ChargeIcon = FName("Bell");
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGuildAlliance
{
	GENERATED_BODY()

	static constexpr int32 MaxGuilds = 3;
	static constexpr int32 MaxCombinedMembers = 300;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guilds|Alliance")
	FName AllianceId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guilds|Alliance")
	TArray<FName> MemberGuildIds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guilds|Alliance")
	int32 CombinedMemberCount = 0;
};

/**
 * Pure deterministic rules for:
 * - Uncapped logarithmic skill mastery + muscle-memory rust above the comfort floor.
 * - Player housing plot claiming, furniture caps, and upkeep foreclosure.
 * - Guild heraldry & alliances (3 guilds / 300 members max).
 */
struct DAGAMEPLAY_API FDAProgressionAndSocialLogic
{
	static float ComputeUncappedEffectivePower(float SkillLevel, float ComfortFloor = 100.f);
	static float ApplyMuscleMemoryRust(float SkillLevel, float DaysInactive, float ComfortFloor = 100.f);

	static bool ClaimPlot(FDAHousingPlot& Plot, const FString& PlayerName);
	static bool PlaceFurniture(FDAHousingPlot& Plot, int32 Count = 1);
	static bool ProcessWeeklyUpkeep(FDAHousingPlot& Plot, int64 PaidCoin);

	static bool TryJoinAlliance(FDAGuildAlliance& Alliance, FName GuildId, int32 GuildMemberCount);
};
