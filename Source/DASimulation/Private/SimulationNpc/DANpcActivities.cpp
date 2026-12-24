// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DANpcActivities.h"
#include "Animation/AnimSequenceBase.h"
#include "DASimulation.h"
#include "Engine/StaticMesh.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DANpcActivitiesPrivate
{
	bool bLoaded = false;
	TArray<FDANpcActivity> FileActivities;

	uint64 Mix(uint64 Z)
	{
		Z += 0x9E3779B97F4A7C15ull;
		Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
		Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
		return Z ^ (Z >> 31);
	}

	bool ParseErrand(const FString& Text, EDANpcBodyErrand& Out)
	{
		if (Text.IsEmpty() || Text.Equals(TEXT("Work"), ESearchCase::IgnoreCase)) { Out = EDANpcBodyErrand::Work; return true; }
		if (Text.Equals(TEXT("Gather"), ESearchCase::IgnoreCase)) { Out = EDANpcBodyErrand::Gather; return true; }
		if (Text.Equals(TEXT("Market"), ESearchCase::IgnoreCase)) { Out = EDANpcBodyErrand::Market; return true; }
		if (Text.Equals(TEXT("Home"), ESearchCase::IgnoreCase)) { Out = EDANpcBodyErrand::Home; return true; }
		if (Text.Equals(TEXT("Wander"), ESearchCase::IgnoreCase)) { Out = EDANpcBodyErrand::Wander; return true; }
		if (Text.Equals(TEXT("Tavern"), ESearchCase::IgnoreCase)) { Out = EDANpcBodyErrand::Tavern; return true; }
		if (Text.Equals(TEXT("Pray"), ESearchCase::IgnoreCase)) { Out = EDANpcBodyErrand::Pray; return true; }
		if (Text.Equals(TEXT("Festival"), ESearchCase::IgnoreCase)) { Out = EDANpcBodyErrand::Festival; return true; }
		return false;
	}
}

bool FDANpcActivities::ParseJson(const FString& Json, TArray<FDANpcActivity>& Out, FString& OutError)
{
	using namespace DANpcActivitiesPrivate;
	Out.Reset();
	FDANpcActivityFileJson File;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &File, 0, 0))
	{
		OutError = TEXT("not valid JSON for the Activities section");
		return false;
	}
	for (const FDANpcActivityJson& In : File.Activities)
	{
		FDANpcActivity Activity;
		if (!ParseErrand(In.Errand, Activity.Errand))
		{
OutError = FString::Printf(TEXT("Activity for \"%s\" has Errand \"%s\"; use Work, Gather, Market, Home, Wander, Tavern, Pray or Festival."), *In.Role, *In.Errand);
			Out.Reset();
			return false;
		}
		Activity.Role = In.Role.IsEmpty() ? NAME_None : FName(*In.Role);
		Activity.Weight = FMath::Max(0, In.Weight);
		for (const FString& Clip : In.Clips)
		{
			if (!Clip.IsEmpty())
			{
				Activity.Clips.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(Clip)));
			}
		}
		if (!In.Prop.IsEmpty())
		{
			Activity.Prop = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(In.Prop));
		}
		Activity.Socket = In.Socket.IsEmpty() ? FName(TEXT("hand_r")) : FName(*In.Socket);
		Activity.PropTransform = FTransform(In.PropRotation, In.PropLocation, In.PropScale);
		Out.Add(MoveTemp(Activity));
	}
	return true;
}

void FDANpcActivities::ResetCache()
{
	DANpcActivitiesPrivate::bLoaded = false;
	DANpcActivitiesPrivate::FileActivities.Reset();
}

const TArray<FDANpcActivity>& FDANpcActivities::Get()
{
	using namespace DANpcActivitiesPrivate;
	if (!bLoaded)
	{
		bLoaded = true;
		const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/NpcLooks.json");
		FString Json;
		FString Error;
		if (FFileHelper::LoadFileToString(Json, *Path) && !ParseJson(Json, FileActivities, Error))
		{
			UE_LOG(LogDASimulation, Error, TEXT("NPC activities: %s: %s NPCs stand idle at work."), *Path, *Error);
		}
	}
	return FileActivities;
}

const FDANpcActivity* FDANpcActivities::Resolve(const TArray<FDANpcActivity>& Activities, int64 NpcId, EDANpcBodyErrand Errand, FName Role)
{
	using namespace DANpcActivitiesPrivate;
	// Trade-specific entries first; only if there are none, the errand's catch-all entries.
	for (const bool bTradeOnly : { true, false })
	{
		int64 Total = 0;
		auto Fits = [&](const FDANpcActivity& A)
		{
			return A.Errand == Errand && A.Weight > 0 && (bTradeOnly ? (!A.Role.IsNone() && A.Role == Role) : A.Role.IsNone());
		};
		for (const FDANpcActivity& A : Activities)
		{
			Total += Fits(A) ? A.Weight : 0;
		}
		if (Total <= 0)
		{
			continue;
		}
		int64 Left = static_cast<int64>(Mix(static_cast<uint64>(NpcId) ^ 0x3C6EF372FE94F82Bull ^ static_cast<uint64>(Errand)) % static_cast<uint64>(Total));
		for (const FDANpcActivity& A : Activities)
		{
			if (!Fits(A))
			{
				continue;
			}
			Left -= A.Weight;
			if (Left < 0)
			{
				return &A;
			}
		}
	}
	return nullptr;
}
