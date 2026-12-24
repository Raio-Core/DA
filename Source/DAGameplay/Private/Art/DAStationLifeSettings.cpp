// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DAStationLifeSettings.h"

#include "GameFramework/Actor.h"

UDAStationLifeSettings::UDAStationLifeSettings()
{
	// Config replaces these as soon as DefaultGame.ini lists any stations (dress_stations.py apply).
	Stations = MakeDefaultStations();
}

TArray<FDAStationLife> UDAStationLifeSettings::MakeDefaultStations()
{
	const TSoftClassPtr<AActor> StationClass(FSoftObjectPath(TEXT("/Script/DAGameplay.DACraftingStation")));
	TArray<FDAStationLife> Out;

	FDAStationLife& Forge = Out.AddDefaulted_GetRef();
	Forge.Slot = TEXT("Forge");
	Forge.ActorClass = StationClass;
	Forge.MatchProperty = TEXT("StationTag");
	Forge.MatchValue = TEXT("Station.Forge");
	Forge.Light.bEnabled = true;
	Forge.Light.Color = FLinearColor(1.f, 0.42f, 0.12f);
	Forge.Light.Intensity = 60.f;
	Forge.Light.AttenuationRadius = 1000.f;
	Forge.Light.SourceRadius = 25.f;
	Forge.Light.Flicker = 0.3f;
	Forge.Light.FlickerSpeed = 7.f;
	Forge.Light.Anchor = EDAStationAnchor::Middle;

	FDAStationLife& Hearth = Out.AddDefaulted_GetRef();
	Hearth.Slot = TEXT("Hearth");
	Hearth.ActorClass = StationClass;
	Hearth.MatchProperty = TEXT("StationTag");
	Hearth.MatchValue = TEXT("Station.Hearth");
	Hearth.Light.bEnabled = true;
	Hearth.Light.Color = FLinearColor(1.f, 0.5f, 0.18f);
	Hearth.Light.Intensity = 45.f;
	Hearth.Light.AttenuationRadius = 850.f;
	Hearth.Light.SourceRadius = 30.f;
	Hearth.Light.Flicker = 0.4f;
	Hearth.Light.FlickerSpeed = 8.f;
	Hearth.Light.Anchor = EDAStationAnchor::Middle;
	Hearth.Light.Offset = FVector(0.f, 0.f, 20.f);
	return Out;
}
