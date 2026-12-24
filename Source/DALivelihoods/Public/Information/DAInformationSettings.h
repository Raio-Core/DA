// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Information/DASurveyMaps.h"
#include "Information/DATradeHearsay.h"
#include "DAInformationSettings.generated.h"

/** Project Settings > Game > DarkAge Information: trade hearsay and survey maps. Tuning only; the rules are C++. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Information"))
class DALIVELIHOODS_API UDAInformationSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Real seconds between information passes (snapshots, news on the road, map bookkeeping). */
	UPROPERTY(Config, EditAnywhere, Category = "Information", meta = (ClampMin = "1.0", Units = "s"))
	float PassIntervalSeconds = 10.f;

	// ---- Trade hearsay ----

	UPROPERTY(Config, EditAnywhere, Category = "Hearsay")
	bool bHearsayEnabled = true;

	UPROPERTY(Config, EditAnywhere, Category = "Hearsay")
	FDATradeHearsayRules Hearsay;

	/** Roads that news travels. When empty and bAutoRoutes is on, roads are made between nearby market regions. */
	UPROPERTY(Config, EditAnywhere, Category = "Hearsay")
	TArray<FDATradeRoute> Routes;

	/** With no Routes set, link each market region to its nearest neighbours (by region volume position). */
	UPROPERTY(Config, EditAnywhere, Category = "Hearsay")
	bool bAutoRoutes = true;

	UPROPERTY(Config, EditAnywhere, Category = "Hearsay", meta = (ClampMin = "1", ClampMax = "6", EditCondition = "bAutoRoutes"))
	int32 AutoRouteNeighbours = 2;

	/** How fast news moves along automatic roads, in km per world hour (a laden cart walks about 4). */
	UPROPERTY(Config, EditAnywhere, Category = "Hearsay", meta = (ClampMin = "0.1", EditCondition = "bAutoRoutes"))
	float WordSpeedKmPerWorldHour = 4.f;

	/** A player brings word of the last market they stood in when they reach another one. */
	UPROPERTY(Config, EditAnywhere, Category = "Hearsay")
	bool bPlayersCarryWord = true;

	// ---- Survey maps ----

	UPROPERTY(Config, EditAnywhere, Category = "Survey")
	bool bSurveyMapsEnabled = true;

	UPROPERTY(Config, EditAnywhere, Category = "Survey")
	FDASurveyMapRules Survey;

	/** The blank sheet a survey uses up. */
	UPROPERTY(Config, EditAnywhere, Category = "Survey")
	FName SurveySheetItem = TEXT("Item_SurveySheet");

	/** The inked map a survey makes. Its count in a player's bags is matched to the maps they carry. */
	UPROPERTY(Config, EditAnywhere, Category = "Survey")
	FName SurveyMapItem = TEXT("Item_SurveyMap");

	/** The skill that sets how much a survey marks and how exactly. */
	UPROPERTY(Config, EditAnywhere, Category = "Survey")
	FName CartographySkill = TEXT("Skill_Cartography");
};
