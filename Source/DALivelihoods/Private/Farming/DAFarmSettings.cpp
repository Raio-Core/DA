// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Farming/DAFarmSettings.h"

UDAFarmSettings::UDAFarmSettings()
{
	Rules = FDAFarmRules::MakeDefaults();
}

FDAFarmRules UDAFarmSettings::GetEffectiveRules() const
{
	FDAFarmRules Out = Rules;
	const FDAFarmRules Defaults = FDAFarmRules::MakeDefaults();
	if (Out.Crops.IsEmpty())
	{
		Out.Crops = Defaults.Crops;
	}
	if (Out.Animals.IsEmpty())
	{
		Out.Animals = Defaults.Animals;
	}
	if (Out.FeedItems.IsEmpty())
	{
		Out.FeedItems = Defaults.FeedItems;
	}
	if (Out.FieldWorkerRoles.IsEmpty())
	{
		Out.FieldWorkerRoles = Defaults.FieldWorkerRoles;
	}
	return Out;
}
