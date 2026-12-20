// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAWorldNames.h"
#include "DASimulation.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const FDAWorldNames& FDAWorldNames::Get()
{
	static const FDAWorldNames Names = []()
	{
		FDAWorldNames Loaded;
		const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/World.json");
		FString Json;
		if (!FFileHelper::LoadFileToString(Json, *Path))
		{
			UE_LOG(LogDASimulation, Warning, TEXT("World names: %s not found; IDs are shown in a readable form."), *Path);
			return Loaded;
		}
		FString Error;
		if (!ParseJson(Json, Loaded, Error))
		{
			UE_LOG(LogDASimulation, Error, TEXT("World names: %s: %s"), *Path, *Error);
		}
		return Loaded;
	}();
	return Names;
}

bool FDAWorldNames::ParseJson(const FString& Json, FDAWorldNames& Out, FString& OutError)
{
	Out = FDAWorldNames();
	FDAWorldFile File;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &File, 0, 0))
	{
		OutError = TEXT("World data is not a JSON object with Factions and Regions.");
		return false;
	}
	for (const FDAWorldFactionRow& Row : File.Factions)
	{
		if (Row.Id.IsNone())
		{
			continue;
		}
		if (!Row.Name.IsEmpty())
		{
			Out.Factions.Add(Row.Id, Row.Name);
		}
		if (!Row.Adjective.IsEmpty())
		{
			Out.Adjectives.Add(Row.Id, Row.Adjective);
		}
	}
	for (const FDAWorldRegionRow& Row : File.Regions)
	{
		if (!Row.Id.IsNone() && !Row.Name.IsEmpty())
		{
			Out.Regions.Add(Row.Id, Row.Name);
		}
	}
	return true;
}

FString FDAWorldNames::RegionName(FName RegionId) const
{
	if (RegionId.IsNone())
	{
		return FString();
	}
	const FString* Found = Regions.Find(RegionId);
	return Found ? *Found : ReadableId(RegionId);
}

FString FDAWorldNames::FactionName(FName FactionId) const
{
	if (FactionId.IsNone())
	{
		return FString();
	}
	const FString* Found = Factions.Find(FactionId);
	return Found ? *Found : ReadableId(FactionId);
}

FString FDAWorldNames::FactionAdjective(FName FactionId) const
{
	if (FactionId.IsNone())
	{
		return FString();
	}
	const FString* Found = Adjectives.Find(FactionId);
	return Found ? *Found : ReadableId(FactionId);
}

FString FDAWorldNames::FactionNameAtStart(FName FactionId) const
{
	return Capitalise(FactionName(FactionId));
}

FString FDAWorldNames::Capitalise(const FString& Text)
{
	if (Text.IsEmpty())
	{
		return Text;
	}
	FString Out = Text;
	Out[0] = FChar::ToUpper(Out[0]);
	return Out;
}

FString FDAWorldNames::ReadableId(FName Id)
{
	if (Id.IsNone())
	{
		return FString();
	}
	FString Raw = Id.ToString();
	for (const TCHAR* Prefix : { TEXT("MarketRegion_"), TEXT("Region_"), TEXT("Faction_"), TEXT("Settlement_") })
	{
		if (Raw.RemoveFromStart(Prefix))
		{
			break;
		}
	}
	FString Out;
	for (int32 i = 0; i < Raw.Len(); ++i)
	{
		const TCHAR C = Raw[i];
		if (C == TEXT('_'))
		{
			if (!Out.IsEmpty() && Out[Out.Len() - 1] != TEXT(' '))
			{
				Out.AppendChar(TEXT(' '));
			}
			continue;
		}
		// A capital after a lower-case letter starts a new word: "GreatMarsh" -> "Great Marsh".
		if (i > 0 && FChar::IsUpper(C) && FChar::IsLower(Raw[i - 1]) && !Out.IsEmpty() && Out[Out.Len() - 1] != TEXT(' '))
		{
			Out.AppendChar(TEXT(' '));
		}
		Out.AppendChar(C);
	}
	return Out.TrimStartAndEnd();
}
