// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAWorldEnvironmentSettings.h"

UDAWorldEnvironmentSettings::UDAWorldEnvironmentSettings()
{
	SectionName = TEXT("DarkAge World Environment");
}

const FDAClimate& UDAWorldEnvironmentSettings::FindClimate(FName Region) const
{
	for (const FDARegionClimate& Entry : RegionClimates)
	{
		if (Entry.Region == Region)
		{
			return Entry.Climate;
		}
	}
	return DefaultClimate;
}
