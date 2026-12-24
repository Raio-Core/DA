// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Crafting/DASoulRules.h"

#define LOCTEXT_NAMESPACE "DASoulRules"

FDASoulRules::FDASoulRules()
{
	Habits = {
		FDAHabitAxisRule(EDAHabitAxis::SwingTempo, 16),
		FDAHabitAxisRule(EDAHabitAxis::BlowWeight, 16),
		FDAHabitAxisRule(EDAHabitAxis::Defence, 16),
		FDAHabitAxisRule(EDAHabitAxis::Angle, 8),
		FDAHabitAxisRule(EDAHabitAxis::DamageType, 8),
		FDAHabitAxisRule(EDAHabitAxis::GatherPatience, 16),
		FDAHabitAxisRule(EDAHabitAxis::MaterialStreak, 16),
	};
	Heats = {
		FDASoulOption(TEXT("Heat_Cold"), LOCTEXT("HeatCold", "Cold forge")),
		FDASoulOption(TEXT("Heat_Hot"), LOCTEXT("HeatHot", "Hot forge")),
	};
	Quenches = {
		FDASoulOption(TEXT("Quench_Water"), LOCTEXT("QuenchWater", "Well water")),
		FDASoulOption(TEXT("Quench_Brine"), LOCTEXT("QuenchBrine", "Brine")),
		FDASoulOption(TEXT("Quench_Oil"), LOCTEXT("QuenchOil", "Oil")),
		FDASoulOption(TEXT("Quench_Snow"), LOCTEXT("QuenchSnow", "Snow")),
		FDASoulOption(TEXT("Quench_Ash"), LOCTEXT("QuenchAsh", "Hot ash")),
		FDASoulOption(TEXT("Quench_Blood"), LOCTEXT("QuenchBlood", "Beast's blood")),
	};
	// The four traits FDACatalystAndSalvageLogic hands out today.
	CatalystTraits = {
		FDASoulOption(TEXT("Trait_KeenEdge"), LOCTEXT("TraitKeenEdge", "Keen Edge")),
		FDASoulOption(TEXT("Trait_Blightbane"), LOCTEXT("TraitBlightbane", "Blightbane")),
		FDASoulOption(TEXT("Trait_StoutRivets"), LOCTEXT("TraitStoutRivets", "Stout Rivets")),
		FDASoulOption(TEXT("Trait_AncientWard"), LOCTEXT("TraitAncientWard", "Ancient Ward")),
	};
	UsesToWake = { 250, 1000, 3000 };
}

#undef LOCTEXT_NAMESPACE
