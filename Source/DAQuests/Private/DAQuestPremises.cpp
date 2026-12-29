// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAQuestPremises.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace DAQuestPremiseHelpers
{
	FString KindToToken(EDAQuestKind Kind)
	{
		switch (Kind)
		{
		case EDAQuestKind::Deliver: return TEXT("Deliver");
		case EDAQuestKind::Escort: return TEXT("Escort");
		default: return TEXT("Hunt");
		}
	}

	FString ReasonToToken(EDAQuestReason Reason)
	{
		switch (Reason)
		{
		case EDAQuestReason::Hunger: return TEXT("Hunger");
		case EDAQuestReason::Safety: return TEXT("Safety");
		case EDAQuestReason::Grievance: return TEXT("Grievance");
		case EDAQuestReason::Work: return TEXT("Work");
		case EDAQuestReason::Kin: return TEXT("Kin");
		case EDAQuestReason::Refuge: return TEXT("Refuge");
		case EDAQuestReason::Plight: return TEXT("Plight");
		default: return TEXT("None");
		}
	}
}

const FDAQuestPremiseCatalog& FDAQuestPremiseCatalog::Get()
{
	static FDAQuestPremiseCatalog Instance;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		Instance.LoadFromProjectContent();
	}
	return Instance;
}

void FDAQuestPremiseCatalog::LoadFromProjectContent()
{
	FString PremisesText;
	const FString PremisesPath = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/QuestPremises.json");
	if (FFileHelper::LoadFileToString(PremisesText, *PremisesPath))
	{
		ParsePremisesJson(PremisesText, Premises);
	}

	FString RumoursText;
	const FString RumoursPath = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/Rumours.json");
	if (FFileHelper::LoadFileToString(RumoursText, *RumoursPath))
	{
		ParseRumoursJson(RumoursText, Rumours);
	}
}

bool FDAQuestPremiseCatalog::ParsePremisesJson(const FString& JsonText, TArray<FDAQuestPremiseEntry>& OutEntries)
{
	OutEntries.Reset();
	TArray<TSharedPtr<FJsonValue>> Array;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Array))
	{
		return false;
	}

	for (const TSharedPtr<FJsonValue>& Val : Array)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj)
		{
			continue;
		}
		FDAQuestPremiseEntry Entry;
		(*Obj)->TryGetNumberField(TEXT("Id"), Entry.Id);
		(*Obj)->TryGetStringField(TEXT("Text"), Entry.Text);
		(*Obj)->TryGetStringField(TEXT("FitsKind"), Entry.FitsKind);
		(*Obj)->TryGetStringField(TEXT("FitsReason"), Entry.FitsReason);
		if (!Entry.Text.IsEmpty())
		{
			OutEntries.Add(MoveTemp(Entry));
		}
	}
	return !OutEntries.IsEmpty();
}

bool FDAQuestPremiseCatalog::ParseRumoursJson(const FString& JsonText, TArray<FDARumourEntry>& OutRumours)
{
	OutRumours.Reset();
	TArray<TSharedPtr<FJsonValue>> Array;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Array))
	{
		return false;
	}

	for (const TSharedPtr<FJsonValue>& Val : Array)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj)
		{
			continue;
		}
		FDARumourEntry Entry;
		if ((*Obj)->TryGetStringField(TEXT("Text"), Entry.Text) && !Entry.Text.IsEmpty())
		{
			const TArray<TSharedPtr<FJsonValue>>* FactionArray = nullptr;
			if ((*Obj)->TryGetArrayField(TEXT("Factions"), FactionArray) && FactionArray)
			{
				for (const TSharedPtr<FJsonValue>& FVal : *FactionArray)
				{
					FString FStr;
					if (FVal.IsValid() && FVal->TryGetString(FStr) && !FStr.IsEmpty())
					{
						Entry.Factions.Add(FName(*FStr));
					}
				}
			}
			OutRumours.Add(MoveTemp(Entry));
		}
	}
	return !OutRumours.IsEmpty();
}

FString FDAQuestPremiseCatalog::PickPremise(EDAQuestKind Kind, EDAQuestReason Reason, uint32 Seed) const
{
	if (Premises.IsEmpty())
	{
		return FString();
	}

	const FString KindStr = DAQuestPremiseHelpers::KindToToken(Kind);
	const FString ReasonStr = DAQuestPremiseHelpers::ReasonToToken(Reason);

	TArray<const FDAQuestPremiseEntry*> ExactMatches;
	TArray<const FDAQuestPremiseEntry*> KindMatches;
	for (const FDAQuestPremiseEntry& Entry : Premises)
	{
		const bool bKindOk = Entry.FitsKind == KindStr || Entry.FitsKind == TEXT("None");
		const bool bReasonOk = Entry.FitsReason == ReasonStr || Entry.FitsReason == TEXT("None");
		if (Entry.FitsKind == KindStr && Entry.FitsReason == ReasonStr)
		{
			ExactMatches.Add(&Entry);
		}
		else if (bKindOk && bReasonOk)
		{
			KindMatches.Add(&Entry);
		}
	}

	if (!ExactMatches.IsEmpty())
	{
		return ExactMatches[Seed % static_cast<uint32>(ExactMatches.Num())]->Text;
	}
	if (!KindMatches.IsEmpty())
	{
		return KindMatches[Seed % static_cast<uint32>(KindMatches.Num())]->Text;
	}
	return Premises[Seed % static_cast<uint32>(Premises.Num())].Text;
}

FString FDAQuestPremiseCatalog::PickRumour(uint32 Seed) const
{
	if (Rumours.IsEmpty())
	{
		return FString();
	}
	return Rumours[Seed % static_cast<uint32>(Rumours.Num())].Text;
}

FString FDAQuestPremiseCatalog::PickRumourForFaction(FName FactionId, uint32 Seed) const
{
	if (Rumours.IsEmpty())
	{
		return FString();
	}
	if (!FactionId.IsNone())
	{
		TArray<const FDARumourEntry*> Matches;
		for (const FDARumourEntry& Entry : Rumours)
		{
			if (Entry.Factions.Contains(FactionId))
			{
				Matches.Add(&Entry);
			}
		}
		if (!Matches.IsEmpty())
		{
			return Matches[Seed % static_cast<uint32>(Matches.Num())]->Text;
		}
	}
	return PickRumour(Seed);
}
