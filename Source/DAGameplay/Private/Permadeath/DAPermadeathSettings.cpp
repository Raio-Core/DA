// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Permadeath/DAPermadeathSettings.h"
#include "Combat/DACombatSettings.h"

UDAPermadeathSettings::UDAPermadeathSettings()
{
	// Tops out at 95%.
	AshenBell.Crude = FDAWardQualityRow(0.f, 1);
	AshenBell.Standard = FDAWardQualityRow(0.03f, 1);
	AshenBell.Fine = FDAWardQualityRow(0.08f, 2);
	AshenBell.Masterwork = FDAWardQualityRow(0.15f, 3);
	AshenBell.SkillId = TEXT("Skill_Smithing");
	AshenBell.Houses = { TEXT("Bellhouse Prime"), TEXT("The Muffled Tower"), TEXT("Last Bell") };
	AshenBell.SideEffects.bRustBite = true;

	// Tops out at 80%, with more charges.
	Rootwise.MaxSkillChance = 0.2f;
	Rootwise.MaxCatalystChance = 0.2f;
	Rootwise.Crude = FDAWardQualityRow(0.f, 1);
	Rootwise.Standard = FDAWardQualityRow(0.02f, 2);
	Rootwise.Fine = FDAWardQualityRow(0.05f, 3);
	Rootwise.Masterwork = FDAWardQualityRow(0.1f, 5);
	Rootwise.SkillId = TEXT("Skill_Woodworking");
	Rootwise.Houses = { TEXT("Stiltmere"), TEXT("Reedhollow") };
	Rootwise.DaysBetweenWards = 0.f;
	Rootwise.bOnlyOnSolstice = true;
	Rootwise.SideEffects.bMarkedByOrder = true;
}

const UDAPermadeathSettings* UDAPermadeathSettings::Get()
{
	check(IsInGameThread());
	const UDAPermadeathSettings* Picked = GetDefault<UDACombatSettings>()->Permadeath.LoadSynchronous();
	return Picked ? Picked : GetDefault<UDAPermadeathSettings>();
}
