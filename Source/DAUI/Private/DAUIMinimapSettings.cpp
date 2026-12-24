// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMinimapSettings.h"

namespace
{
	FDAMinimapMarkerRule MakeRule(const TCHAR* Name, const TCHAR* ClassPath, const FLinearColor& Color, float Size)
	{
		FDAMinimapMarkerRule Rule;
		Rule.DisplayName = FText::FromString(Name);
		Rule.ActorClass = TSoftClassPtr<AActor>(FSoftObjectPath(ClassPath));
		Rule.Color = Color;
		Rule.Size = Size;
		return Rule;
	}
}

UDAUIMinimapSettings::UDAUIMinimapSettings()
{
	ZoomLevelsMetres = { 40.f, 80.f, 150.f, 300.f, 600.f, 1200.f, 2500.f };
	LabelPrefixesToStrip = { TEXT("Region_"), TEXT("MarketRegion_"), TEXT("DAMarketRegion:") };

	// Drawn in this order, so later rows sit on top: areas first, people last.
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("Hunting grounds and danger"), TEXT("/Script/DAEncounters.DAEnemySpawnRegion"), FLinearColor(0.85f, 0.35f, 0.2f, 1.f), 7.f);
		Rule.bDrawRadius = true;
		Rule.RadiusColor = FLinearColor(0.85f, 0.3f, 0.2f, 0.45f);
		Rule.LabelProperty = TEXT("RegionName");
		Rule.LabelMaxZoomMetres = 300.f;
		Markers.Add(Rule);
	}
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("Settlements"), TEXT("/Script/DALivelihoods.DASettlement"), FLinearColor(0.95f, 0.78f, 0.35f, 1.f), 10.f);
		Rule.bDrawRadius = true;
		Rule.RadiusColor = FLinearColor(0.95f, 0.78f, 0.35f, 0.30f);
		Rule.LabelProperty = TEXT("Region");
		Rule.LabelMaxZoomMetres = 1200.f;
		Markers.Add(Rule);
	}
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("Markets"), TEXT("/Script/DAGameplay.DAMarketRegionVolume"), FLinearColor(0.95f, 0.85f, 0.45f, 1.f), 8.f);
		Rule.LabelProperty = TEXT("Region");
		Markers.Add(Rule);
	}
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("Gates"), TEXT("/Script/DACharacters.DALevelGate"), FLinearColor(0.6f, 0.5f, 0.95f, 1.f), 10.f);
		Rule.bPinToEdge = true;
		Markers.Add(Rule);
	}
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("Job boards"), TEXT("/Script/DALivelihoods.DAJobBoard"), FLinearColor(0.9f, 0.9f, 0.9f, 1.f), 6.f);
		Rule.HideWhenZoomedOutPastMetres = 300.f;
		Markers.Add(Rule);
	}
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("War banners"), TEXT("/Script/DALivelihoods.DAWarBanner"), FLinearColor(0.85f, 0.15f, 0.15f, 1.f), 9.f);
		Rule.bPinToEdge = true;
		Markers.Add(Rule);
	}
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("Gathering spots"), TEXT("/Script/DALivelihoods.DAGatherNode"), FLinearColor(0.45f, 0.8f, 0.35f, 1.f), 5.f);
		Rule.MaxDistanceMetres = 150.f;
		Rule.HideWhenZoomedOutPastMetres = 300.f;
		Markers.Add(Rule);
	}
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("Fishing spots"), TEXT("/Script/DALivelihoods.DAFishingSpot"), FLinearColor(0.3f, 0.65f, 0.85f, 1.f), 5.f);
		Rule.MaxDistanceMetres = 200.f;
		Rule.HideWhenZoomedOutPastMetres = 300.f;
		Markers.Add(Rule);
	}
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("People"), TEXT("/Script/DASimulation.DASimulationNpc"), FLinearColor(0.55f, 0.8f, 1.f, 1.f), 5.f);
		Rule.bMoves = true;
		Rule.DeadFlag = TEXT("bDead");
		Rule.HideWhenZoomedOutPastMetres = 600.f;
		Rule.MaxCount = 150;
		Markers.Add(Rule);
	}
	{
		FDAMinimapMarkerRule Rule = MakeRule(TEXT("Creatures and enemies"), TEXT("/Script/DAEncounters.DAEnemyCharacter"), FLinearColor(0.95f, 0.25f, 0.2f, 1.f), 5.f);
		Rule.bMoves = true;
		Rule.DeadFlag = TEXT("IsDead");
		Rule.bColourCalmAnimals = true;
		Rule.HideWhenZoomedOutPastMetres = 600.f;
		Rule.MaxCount = 100;
		Markers.Add(Rule);
	}

	FDAMinimapRoadFile SunderedReach;
	SunderedReach.LevelName = TEXT("Lvl_SunderedReach");
	SunderedReach.JsonFile = TEXT("Data/World/sundered_reach_sites.json");
	RoadFiles.Add(SunderedReach);
}

void UDAUIMinimapPrefs::ApplyDefaultsIfUnsaved(const UDAUIMinimapSettings& Settings)
{
	if (bSaved)
	{
		return;
	}
	bVisible = true;
	Corner = Settings.DefaultCorner;
	Offset = Settings.DefaultOffset;
	Size = Settings.DefaultSize;
	ZoomMetres = Settings.DefaultZoomMetres;
	bRotateWithPlayer = Settings.bDefaultRotateWithPlayer;
}

void UDAUIMinimapPrefs::Save()
{
	bSaved = true;
	SaveConfig();
}

void UDAUIMinimapPrefs::Reset(const UDAUIMinimapSettings& Settings)
{
	bSaved = false;
	ApplyDefaultsIfUnsaved(Settings);
	Save();
}
