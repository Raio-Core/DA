// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Misc/DateTime.h"
#include "Season/DASeasonPresets.h"
#include "Season/DASeasonRules.h"
#include "DASeasonTypes.generated.h"

class UDAPvPSeasonRule;

/**
 * One season on the calendar: its name, when it runs and which PvP rule it brings.
 * Dates are UTC. The editor's date picker shows no time zone, so type the UTC time (a 18:00 start in Denver
 * winter is 01:00 UTC the next day).
 */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDASeasonDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Stable ID for logs, the console and saves ("S1_Ashfall"). Never reuse one. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Season")
	FName SeasonId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Season")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Season", meta = (MultiLine = "true"))
	FText Description;

	/** First moment of the season, UTC (inclusive). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Season")
	FDateTime StartUtc;

	/** First moment after the season, UTC (exclusive). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Season")
	FDateTime EndUtc;

	/** The one PvP rule in force this season. Empty means a season with no rule (neutral). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Season")
	TObjectPtr<UDAPvPSeasonRule> Rule;

	FDASeasonWindow ToWindow() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** Every season in order, and what applies between them. The season subsystem reads one calendar from config. */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDASeasonCalendar : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Seasons, in any order. Windows must not overlap (data validation says so if they do). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Seasons")
	TArray<TObjectPtr<UDASeasonDefinition>> Seasons;

	/** Rule between seasons and before the first one. Empty means neutral. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Seasons")
	TObjectPtr<UDAPvPSeasonRule> OffSeasonRule;

	/** One window per Seasons entry, same order. An empty entry gives a window that never matches. */
	void BuildWindows(TArray<FDASeasonWindow>& OutWindows) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/**
 * What every client knows about the season, and what the server reports to tools. Replicated through
 * ADASeasonState, read through UDASeasonSubsystem::GetActiveSeason. Read only: nothing a client does changes it.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASeasonSnapshot
{
	GENERATED_BODY()

	/** The season in force, or None for the off-season (or when no calendar is set). */
	UPROPERTY(BlueprintReadOnly, Category = "Season")
	FName SeasonId;

	UPROPERTY(BlueprintReadOnly, Category = "Season")
	FText SeasonName;

	UPROPERTY(BlueprintReadOnly, Category = "Season")
	FText SeasonDescription;

	/** Season window as Unix seconds (UTC). Both 0 off-season and for a forced preset. */
	UPROPERTY(BlueprintReadOnly, Category = "Season")
	int64 StartUnix = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Season")
	int64 EndUnix = 0;

	/** The next season on the calendar, for a countdown. None and 0 when nothing is scheduled. */
	UPROPERTY(BlueprintReadOnly, Category = "Season")
	FName NextSeasonId;

	UPROPERTY(BlueprintReadOnly, Category = "Season")
	FText NextSeasonName;

	UPROPERTY(BlueprintReadOnly, Category = "Season")
	int64 NextStartUnix = 0;

	/** Server time when this was built, so a client can count down without trusting its own clock. */
	UPROPERTY(BlueprintReadOnly, Category = "Season")
	int64 ServerUnixAtBuild = 0;

	/** An admin forced this season or rule; the calendar takes over again when it is cleared. */
	UPROPERTY(BlueprintReadOnly, Category = "Season")
	bool bForced = false;

	/** A calendar is set and no season is running right now. */
	UPROPERTY(BlueprintReadOnly, Category = "Season")
	bool bOffSeason = false;

	/** The PvP rule in force. Rule.Infamy.DisplayName and Description are what UI should show for the rule. */
	UPROPERTY(BlueprintReadOnly, Category = "Season")
	FDASeasonRuleSet Rule;

	/** Same season, same rule and same calendar position: nothing a player would notice changed. */
	bool IsSameAs(const FDASeasonSnapshot& Other) const;
};
