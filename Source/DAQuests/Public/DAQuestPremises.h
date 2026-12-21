// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAQuestTypes.h"

struct DAQUESTS_API FDAQuestPremiseEntry
{
	int32 Id = 0;
	FString Text;
	FString FitsKind;
	FString FitsReason;
};

struct DAQUESTS_API FDARumourEntry
{
	FString Text;
	TArray<FName> Factions;
};

/**
 * Loads Content/DarkAge/Data/QuestPremises.json and Content/DarkAge/Data/Rumours.json
 * so generated quests and dialogue draw from the world's authored lore pool.
 */
class DAQUESTS_API FDAQuestPremiseCatalog
{
public:
	static const FDAQuestPremiseCatalog& Get();

	static bool ParsePremisesJson(const FString& JsonText, TArray<FDAQuestPremiseEntry>& OutEntries);
	static bool ParseRumoursJson(const FString& JsonText, TArray<FDARumourEntry>& OutRumours);

	FString PickPremise(EDAQuestKind Kind, EDAQuestReason Reason, uint32 Seed) const;
	FString PickRumour(uint32 Seed) const;
	FString PickRumourForFaction(FName FactionId, uint32 Seed) const;

	int32 NumPremises() const { return Premises.Num(); }
	int32 NumRumours() const { return Rumours.Num(); }

private:
	void LoadFromProjectContent();

	TArray<FDAQuestPremiseEntry> Premises;
	TArray<FDARumourEntry> Rumours;
};
