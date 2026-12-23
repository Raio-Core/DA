// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Reading Content/DarkAge/Data/Discoveries.json. Apart from the rules (DADiscoveryLogic.cpp) so those need no JSON.

#include "DAExploration.h"
#include "Discovery/DADiscoveryLogic.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const FDADiscoveryCatalog& FDADiscoveryCatalog::Get()
{
	static const FDADiscoveryCatalog Catalog = []()
	{
		FDADiscoveryCatalog Loaded;
		const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/Discoveries.json");
		FString Json;
		FString Error;
		if (!FFileHelper::LoadFileToString(Json, *Path))
		{
			UE_LOG(LogDAExploration, Warning, TEXT("No places to discover: %s not found."), *Path);
		}
		else if (!ParseJson(Json, Loaded, Error))
		{
			UE_LOG(LogDAExploration, Error, TEXT("No places to discover: %s: %s"), *Path, *Error);
		}
		return Loaded;
	}();
	return Catalog;
}

bool FDADiscoveryCatalog::ParseJson(const FString& Json, FDADiscoveryCatalog& Out, FString& OutError)
{
	Out = FDADiscoveryCatalog();
	FDADiscoveryFile File;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &File, 0, 0))
	{
		OutError = TEXT("not a JSON object with Map, Sets and Places");
		return false;
	}
	return Build(MoveTemp(File), Out, OutError);
}
