// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAJusticeTypes.h"

namespace DAJusticePrivate
{
	FDASentenceActivity MakeActivity(const TCHAR* Id, const FText& Name, EDASentenceActivityKind Kind, bool bJail, bool bPrison,
		float ExtraSecondsPerSecond, float UnderworldPerHour, const TCHAR* Skill = nullptr)
	{
		FDASentenceActivity Activity;
		Activity.Id = FName(Id);
		Activity.DisplayName = Name;
		Activity.Kind = Kind;
		Activity.bAllowedInJail = bJail;
		Activity.bAllowedInPrison = bPrison;
		Activity.ExtraSecondsPerSecond = ExtraSecondsPerSecond;
		Activity.UnderworldPerHour = UnderworldPerHour;
		Activity.SkillId = Skill ? FName(Skill) : NAME_None;
		return Activity;
	}

	bool IsBadNumber(float Value)
	{
		return !FMath::IsFinite(Value) || Value < 0.f;
	}
}

FDAJusticeRules::FDAJusticeRules()
{
	// Severity, infamy for one ordinary crime, sentence multiplier.
	Crimes.Add(EDACrimeKind::Unknown, FDACrimeKindRules(3, 10.f, 1.f));
	Crimes.Add(EDACrimeKind::Trespass, FDACrimeKindRules(1, 5.f, 0.75f));
	Crimes.Add(EDACrimeKind::Theft, FDACrimeKindRules(3, 15.f, 1.f));
	Crimes.Add(EDACrimeKind::Assault, FDACrimeKindRules(5, 25.f, 1.25f));
	Crimes.Add(EDACrimeKind::Murder, FDACrimeKindRules(8, 40.f, 1.5f));
	Crimes.Add(EDACrimeKind::Escape, FDACrimeKindRules(5, 30.f, 1.25f));
	Crimes.Add(EDACrimeKind::ResistingArrest, FDACrimeKindRules(3, 15.f, 1.f));
	Crimes.Add(EDACrimeKind::Bribery, FDACrimeKindRules(2, 10.f, 0.75f));

	// Jail: little to do, and only honest work shortens it.
	Activities.Add(DAJusticePrivate::MakeActivity(TEXT("Jail_Chores"), NSLOCTEXT("DAJustice", "JailChores", "Scrub the cells"),
		EDASentenceActivityKind::Labour, true, false, 0.25f, 0.f, TEXT("Skill_Cooking")));
	Activities.Add(DAJusticePrivate::MakeActivity(TEXT("Jail_Dice"), NSLOCTEXT("DAJustice", "JailDice", "Dice with the drunks"),
		EDASentenceActivityKind::Gambling, true, false, 0.f, 0.5f, TEXT("Skill_Gambling")));

	// Prison: a world of its own, and the door into the underworld.
	Activities.Add(DAJusticePrivate::MakeActivity(TEXT("Prison_Quarry"), NSLOCTEXT("DAJustice", "PrisonQuarry", "Break stone in the quarry"),
		EDASentenceActivityKind::Labour, false, true, 0.5f, 0.f, TEXT("Skill_Mining")));
	Activities.Add(DAJusticePrivate::MakeActivity(TEXT("Prison_Workshop"), NSLOCTEXT("DAJustice", "PrisonWorkshop", "Work the prison workshop"),
		EDASentenceActivityKind::Craft, false, true, 0.25f, 0.5f, TEXT("Skill_Woodworking")));
	Activities.Add(DAJusticePrivate::MakeActivity(TEXT("Prison_Cards"), NSLOCTEXT("DAJustice", "PrisonCards", "Play cards for scrip"),
		EDASentenceActivityKind::Gambling, false, true, 0.f, 2.f, TEXT("Skill_Gambling")));
	Activities.Add(DAJusticePrivate::MakeActivity(TEXT("Prison_YardFights"), NSLOCTEXT("DAJustice", "PrisonYardFights", "Fight in the yard"),
		EDASentenceActivityKind::Fighting, false, true, 0.f, 3.f, TEXT("Skill_Brawling")));
	Activities.Add(DAJusticePrivate::MakeActivity(TEXT("Prison_Smuggling"), NSLOCTEXT("DAJustice", "PrisonSmuggling", "Run goods past the guards"),
		EDASentenceActivityKind::Smuggling, false, true, 0.f, 5.f, TEXT("Skill_Pickpocketing")));
	Activities.Add(DAJusticePrivate::MakeActivity(TEXT("Prison_Contacts"), NSLOCTEXT("DAJustice", "PrisonContacts", "Keep company with the right people"),
		EDASentenceActivityKind::Contacts, false, true, 0.f, 4.f, TEXT("Skill_Haggling")));
}

FDACrimeKindRules FDAJusticeRules::GetCrimeRules(EDACrimeKind Kind) const
{
	if (const FDACrimeKindRules* Found = Crimes.Find(Kind))
	{
		return *Found;
	}
	if (const FDACrimeKindRules* Fallback = Crimes.Find(EDACrimeKind::Unknown))
	{
		return *Fallback;
	}
	return FDACrimeKindRules(3, 10.f, 1.f);
}

EDACrimeKind FDAJusticeRules::Worse(EDACrimeKind A, EDACrimeKind B) const
{
	return GetSeverity(A) > GetSeverity(B) ? A : B;
}

const FDASentenceActivity* FDAJusticeRules::FindActivity(FName Id) const
{
	if (Id.IsNone())
	{
		return nullptr;
	}
	return Activities.FindByPredicate([Id](const FDASentenceActivity& Activity) { return Activity.Id == Id; });
}

bool FDAJusticeRules::Validate(FString& OutError) const
{
	for (const TPair<EDACrimeKind, FDACrimeKindRules>& Entry : Crimes)
	{
		const FDACrimeKindRules& CrimeRules = Entry.Value;
		if (CrimeRules.Severity < 0 || CrimeRules.Severity > 10 || DAJusticePrivate::IsBadNumber(CrimeRules.BaseInfamy)
			|| DAJusticePrivate::IsBadNumber(CrimeRules.SentenceMultiplier) || DAJusticePrivate::IsBadNumber(CrimeRules.MaxMagnitude))
		{
			OutError = TEXT("Justice.Crimes: severity must be 0..10 and infamy, multiplier and magnitude 0 or more.");
			return false;
		}
	}
	if (DAJusticePrivate::IsBadNumber(PrisonMinInfamy) || DAJusticePrivate::IsBadNumber(PrisonSecondsPerInfamy)
		|| DAJusticePrivate::IsBadNumber(MinPrisonSeconds) || DAJusticePrivate::IsBadNumber(MaxPrisonSeconds))
	{
		OutError = TEXT("Justice: prison numbers must be 0 or more.");
		return false;
	}
	if (MaxPrisonSeconds > 0.f && MinPrisonSeconds > MaxPrisonSeconds)
	{
		OutError = TEXT("Justice.MinPrisonSeconds is above MaxPrisonSeconds.");
		return false;
	}
	if (Gambling.MaxWager < 1 || DAJusticePrivate::IsBadNumber(Gambling.MaxWin) || Gambling.MaxWin >= 0.5f)
	{
		OutError = TEXT("Justice.Gambling: MaxWager must be 1 or more, and MaxWin below 0.5 so the tables never mint coin.");
		return false;
	}
	if (Escape.Methods.Num() == 0 || DAJusticePrivate::IsBadNumber(Escape.MinExtraShare) || DAJusticePrivate::IsBadNumber(Escape.MaxExtraShare)
		|| DAJusticePrivate::IsBadNumber(Escape.EscapeStanding) || DAJusticePrivate::IsBadNumber(Escape.AlertnessHalfLifeSeconds))
	{
		OutError = TEXT("Justice.Escape needs at least one way out, and its numbers must be 0 or more.");
		return false;
	}
	if (!FMath::IsFinite(MaxActivityReductionShare) || MaxActivityReductionShare < 0.f || MaxActivityReductionShare > 1.f)
	{
		OutError = TEXT("Justice.MaxActivityReductionShare must be between 0 and 1.");
		return false;
	}
	for (int32 Index = 0; Index < Activities.Num(); ++Index)
	{
		const FDASentenceActivity& Activity = Activities[Index];
		if (Activity.Id.IsNone())
		{
			OutError = TEXT("Justice.Activities: every activity needs an ID.");
			return false;
		}
		for (int32 Other = 0; Other < Index; ++Other)
		{
			if (Activities[Other].Id == Activity.Id)
			{
				OutError = FString::Printf(TEXT("Justice.Activities: the ID %s is used twice."), *Activity.Id.ToString());
				return false;
			}
		}
		if (DAJusticePrivate::IsBadNumber(Activity.ExtraSecondsPerSecond) || DAJusticePrivate::IsBadNumber(Activity.UnderworldPerHour))
		{
			OutError = FString::Printf(TEXT("Justice.Activities: %s has a negative number."), *Activity.Id.ToString());
			return false;
		}
		if (!Activity.bAllowedInJail && !Activity.bAllowedInPrison)
		{
			OutError = FString::Printf(TEXT("Justice.Activities: %s is allowed nowhere."), *Activity.Id.ToString());
			return false;
		}
	}
	return true;
}

// ---- FDACriminalHistory ----

int32 FDACriminalHistory::CountKnown(EDACrimeKind Kind) const
{
	const int32* Count = CrimesKnown.Find(Kind);
	return Count ? *Count : 0;
}

int32 FDACriminalHistory::CountServed(EDACrimeKind Kind) const
{
	const int32* Count = SentencesServed.Find(Kind);
	return Count ? *Count : 0;
}

TArray<EDAJusticeArcHook> FDACriminalHistory::GetArcHooks(const FDAJusticeRules& Rules) const
{
	TArray<EDAJusticeArcHook> Hooks;
	const int32 Thefts = CountKnown(EDACrimeKind::Theft);
	const int32 Murders = CountKnown(EDACrimeKind::Murder);
	if (Thefts >= FMath::Max(1, Rules.FenceOfferThefts) || (UnderworldStanding > 0.f && UnderworldStanding >= Rules.FenceOfferStanding))
	{
		Hooks.Add(EDAJusticeArcHook::FenceOffers);
	}
	if (CountServed(EDACrimeKind::Theft) + CountServed(EDACrimeKind::Trespass) > 0)
	{
		Hooks.Add(EDAJusticeArcHook::Restitution);
	}
	if (UnderworldStanding > 0.f && UnderworldStanding >= Rules.UnderworldWorkStanding)
	{
		Hooks.Add(EDAJusticeArcHook::UnderworldWork);
	}
	if (Murders > 0)
	{
		Hooks.Add(EDAJusticeArcHook::VictimsFamilies);
	}
	if (Murders >= FMath::Max(1, Rules.BountyHunterMurders))
	{
		Hooks.Add(EDAJusticeArcHook::BountyHunterInterest);
	}
	if (PrisonTerms > 0)
	{
		Hooks.Add(EDAJusticeArcHook::ExPrisoner);
	}
	if (Escapes > 0)
	{
		Hooks.Add(EDAJusticeArcHook::EscapedPrisoner);
	}
	return Hooks;
}

EDACrimeKind FDACriminalHistory::GetKnownFor(const FDAJusticeRules& Rules) const
{
	EDACrimeKind Best = EDACrimeKind::Unknown;
	int64 BestWeight = 0;
	for (uint8 Raw = static_cast<uint8>(EDACrimeKind::Trespass); Raw <= static_cast<uint8>(DALastCrimeKind); ++Raw)
	{
		const EDACrimeKind Kind = static_cast<EDACrimeKind>(Raw);
		const int64 Severity = FMath::Max(1, Rules.GetSeverity(Kind));
		const int64 Weight = Severity * (static_cast<int64>(CountKnown(Kind)) + 2 * static_cast<int64>(CountServed(Kind)));
		if (Weight > BestWeight || (Weight == BestWeight && Weight > 0 && Rules.GetSeverity(Kind) >= Rules.GetSeverity(Best)))
		{
			Best = Kind;
			BestWeight = Weight;
		}
	}
	return Best;
}
