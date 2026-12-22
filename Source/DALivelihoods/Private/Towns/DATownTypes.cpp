// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownTypes.h"

const TCHAR* LexToString(EDATownMood Mood)
{
	switch (Mood)
	{
	case EDATownMood::Thriving: return TEXT("thriving");
	case EDATownMood::Steady:   return TEXT("steady");
	case EDATownMood::Strained: return TEXT("strained");
	case EDATownMood::Failing:  return TEXT("failing");
	case EDATownMood::Empty:    return TEXT("empty");
	}
	return TEXT("?");
}

void FDATownCensus::AddResident(const FDATownResident& Resident)
{
	++People;
	++PeopleByRole.FindOrAdd(Resident.Role);
	Idle += Resident.bIdle ? 1 : 0;
	Starving += Resident.bStarving ? 1 : 0;
	FoodHeld += FMath::Max(0.0, Resident.FoodHeld);
	FoodPerDay += FMath::Max(0.0, Resident.FoodPerDay);
	Coins += FMath::Max<int64>(0, Resident.Coins);
}

FDATownRules::FDATownRules()
{
	MaterialItems = {TEXT("Item_Log"), TEXT("Item_Plank"), TEXT("Item_Stone"), TEXT("Item_IronOre"), TEXT("Item_IronIngot"), TEXT("Item_Salt")};
}
