// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcRoutineSettings.h"

UDANpcRoutineSettings::UDANpcRoutineSettings()
{
	SectionName = TEXT("DarkAge NPCs");
	Routines = FDANpcRoutineRules::MakeDefaults();
}
