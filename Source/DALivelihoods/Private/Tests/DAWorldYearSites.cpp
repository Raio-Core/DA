// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Tests/DAWorldYearHarness.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

FString DAWorldYear::GetSitesFilePath()
{
	return FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/World/sundered_reach_sites.json"));
}

bool DAWorldYear::LoadSites(const FString& Path, TArray<FSite>& OutSites, FString& OutError)
{
	OutSites.Reset();
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Path))
	{
		OutError = FString::Printf(TEXT("%s not found"), *Path);
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	const TArray<TSharedPtr<FJsonValue>>* SiteArray = nullptr;
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid() || !Root->TryGetArrayField(TEXT("sites"), SiteArray))
	{
		OutError = FString::Printf(TEXT("%s is not valid JSON with a \"sites\" array"), *Path);
		return false;
	}
	for (const TSharedPtr<FJsonValue>& Value : *SiteArray)
	{
		const TSharedPtr<FJsonObject> Entry = Value.IsValid() ? Value->AsObject() : nullptr;
		FString Id;
		FString Kind;
		double X = 0.0;
		double Y = 0.0;
		if (!Entry || !Entry->TryGetStringField(TEXT("id"), Id) || !Entry->TryGetStringField(TEXT("kind"), Kind)
			|| !Entry->TryGetNumberField(TEXT("x"), X) || !Entry->TryGetNumberField(TEXT("y"), Y))
		{
			OutError = FString::Printf(TEXT("%s: a site is missing id, kind, x or y"), *Path);
			return false;
		}
		double Z = 0.0;
		Entry->TryGetNumberField(TEXT("z"), Z);
		FString Faction;
		// Same fallback as the placing script: a site with no faction is Hearthcrown.
		if (!Entry->TryGetStringField(TEXT("faction"), Faction) || Faction.IsEmpty())
		{
			Faction = TEXT("Faction_EmberCrown");
		}
		FSite& Site = OutSites.AddDefaulted_GetRef();
		Site.Id = FName(*Id);
		Site.Kind = FName(*Kind);
		Site.FactionId = FName(*Faction);
		Site.Location = FVector(X, Y, Z);
	}
	if (OutSites.IsEmpty())
	{
		OutError = FString::Printf(TEXT("%s lists no sites"), *Path);
		return false;
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
