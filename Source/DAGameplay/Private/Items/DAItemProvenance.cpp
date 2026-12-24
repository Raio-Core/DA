// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemProvenance.h"
#include "Crafting/DACraftingSettings.h"
#include "Items/DAItemDefinition.h"

#define LOCTEXT_NAMESPACE "DAItemProvenance"

namespace DAItemProvenancePrivate
{
	/** "Region_OldMill" -> "Old Mill", "Coldford" -> "Coldford". IDs are stable asset names; this is only for display. */
	FString ReadablePlace(FName Place)
	{
		FString Raw = Place.ToString();
		static const TCHAR* const Prefixes[] = { TEXT("Region_"), TEXT("Settlement_"), TEXT("Territory_"), TEXT("Market_") };
		for (const TCHAR* Prefix : Prefixes)
		{
			if (Raw.StartsWith(Prefix, ESearchCase::CaseSensitive))
			{
				Raw.RightChopInline(FCString::Strlen(Prefix));
				break;
			}
		}
		FString Out;
		Out.Reserve(Raw.Len() + 4);
		for (int32 Index = 0; Index < Raw.Len(); ++Index)
		{
			const TCHAR Char = Raw[Index];
			if (Char == TEXT('_'))
			{
				Out.AppendChar(TEXT(' '));
				continue;
			}
			if (Index > 0 && FChar::IsUpper(Char) && FChar::IsLower(Raw[Index - 1]))
			{
				Out.AppendChar(TEXT(' '));
			}
			Out.AppendChar(Char);
		}
		return Out.TrimStartAndEnd();
	}
}

// ---- Rules ----

const FDAMakersMarkRules& FDAMakersMarkRules::Get()
{
	return UDACraftingSettings::Get().MakersMarks;
}

bool FDAItemProvenanceRules::CanCarryProvenance(const UDAItemDefinition& Definition)
{
	return Definition.MaxStack <= 1;
}

FString FDAItemProvenanceRules::CleanName(const FString& Name)
{
	FString Out;
	Out.Reserve(FMath::Min(Name.Len(), MaxNameChars));
	for (const TCHAR Char : Name)
	{
		// Control characters (new lines, tabs, bidi controls below 0x20) would break tooltips.
		if (Char >= 0x20 && Char != 0x7F)
		{
			Out.AppendChar(Char);
		}
	}
	Out.TrimStartAndEndInline();
	if (Out.Len() > MaxNameChars)
	{
		Out.LeftInline(MaxNameChars);
		Out.TrimEndInline();
	}
	return Out;
}

void FDAItemProvenanceRules::Sanitize(FDAItemProvenance& Provenance)
{
	Provenance.MakerName = CleanName(Provenance.MakerName);
	if (Provenance.MakerKey.Len() > MaxKeyChars)
	{
		Provenance.MakerKey.Reset();
	}
	if (static_cast<uint8>(Provenance.Quality) > static_cast<uint8>(EDACraftQualityTier::Masterwork))
	{
		Provenance.Quality = EDACraftQualityTier::Standard;
	}
	Provenance.History.RemoveAll([](const FDAProvenanceEvent& Event)
	{
		return !Event.IsSet() || static_cast<uint8>(Event.Kind) > static_cast<uint8>(EDAProvenanceEventKind::CarriedAtSiege);
	});
	if (Provenance.History.Num() > MaxHistory)
	{
		Provenance.History.RemoveAt(0, Provenance.History.Num() - MaxHistory);
	}
	for (FDAProvenanceEvent& Event : Provenance.History)
	{
		Event.ActorName = CleanName(Event.ActorName);
		Event.SubjectName = CleanName(Event.SubjectName);
	}
}

FDAItemProvenance FDAItemProvenanceRules::MakeCraftStamp(const FString& MakerName, const FString& MakerKey, FName Origin, const TOptional<EDACraftQualityTier>& Quality, int64 NowUnixSeconds)
{
	FDAItemProvenance Stamp;
	Stamp.MakerName = MakerName;
	Stamp.MakerKey = MakerKey;
	Stamp.Origin = Origin;
	Stamp.bRated = Quality.IsSet();
	Stamp.Quality = Quality.Get(EDACraftQualityTier::Standard);
	Stamp.CraftedAtUnixSeconds = FMath::Max<int64>(0, NowUnixSeconds);
	Stamp.InstanceId = FGuid::NewGuid();
	Sanitize(Stamp);
	return Stamp;
}

FDAItemProvenance FDAItemProvenanceRules::ForCopy(const FDAItemProvenance& Stamp, int32 Index)
{
	FDAItemProvenance Copy = Stamp;
	if (Index > 0 && Copy.IsSet())
	{
		// Distinct and still valid: D carries the copy number, and A..C stay the original's random bits.
		Copy.InstanceId.D ^= static_cast<uint32>(Index);
		if (!Copy.InstanceId.IsValid())
		{
			Copy.InstanceId.D = static_cast<uint32>(Index);
		}
	}
	return Copy;
}

FDAItemProvenance FDAItemProvenanceRules::SoldOnByTrader(const FDAItemProvenance& Mark, const FDAMakersMarkRules& Rules)
{
	if (!Rules.bTradersStripMarks || !Mark.IsSet())
	{
		return Mark;
	}
	FDAItemProvenance Stripped;
	Stripped.InstanceId = Mark.InstanceId;
	Stripped.Quality = Mark.Quality;
	Stripped.bRated = Mark.bRated;
	return Stripped;
}

void FDAItemProvenanceRules::RecordEvent(FDAItemProvenance& Provenance, const FDAProvenanceEvent& Event)
{
	if (!Provenance.IsSet() || !Event.IsSet())
	{
		return;
	}
	FDAProvenanceEvent Clean = Event;
	Clean.ActorName = CleanName(Clean.ActorName);
	Clean.SubjectName = CleanName(Clean.SubjectName);
	Provenance.History.Add(MoveTemp(Clean));
	const int32 Kept = FMath::Clamp(FDAMakersMarkRules::Get().HistoryLines, 0, MaxHistory);
	if (Provenance.History.Num() > Kept)
	{
		Provenance.History.RemoveAt(0, Provenance.History.Num() - Kept);
	}
}

// ---- Text ----

FText FDAItemProvenanceText::QualityName(EDACraftQualityTier Quality)
{
	switch (Quality)
	{
	case EDACraftQualityTier::Crude:      return LOCTEXT("QualityCrude", "Crude");
	case EDACraftQualityTier::Standard:   return LOCTEXT("QualityStandard", "Sound");
	case EDACraftQualityTier::Fine:       return LOCTEXT("QualityFine", "Fine");
	case EDACraftQualityTier::Masterwork: return LOCTEXT("QualityMasterwork", "Masterwork");
	default:                              return FText::GetEmpty();
	}
}

FText FDAItemProvenanceText::MakerLine(const FDAItemProvenance& Provenance, FPlaceNamer PlaceName)
{
	if (!Provenance.IsSet())
	{
		return FText::GetEmpty();
	}
	const FText Maker = Provenance.MakerName.IsEmpty() ? LOCTEXT("UnknownMaker", "an unknown hand") : FText::FromString(Provenance.MakerName);
	const FText Work = Provenance.bRated
		? FText::Format(LOCTEXT("MakerLine", "{0} work by {1}"), QualityName(Provenance.Quality), Maker)
		: FText::Format(LOCTEXT("MakerLineUnrated", "The work of {0}"), Maker);
	return Provenance.Origin.IsNone() ? Work
		: FText::Format(LOCTEXT("MakerLineOrigin", "{0}, made in {1}"), Work, FText::FromString(PlaceName(Provenance.Origin)));
}

FText FDAItemProvenanceText::EventLine(const FDAProvenanceEvent& Event, FPlaceNamer PlaceName)
{
	const FText Actor = Event.ActorName.IsEmpty() ? LOCTEXT("Someone", "someone") : FText::FromString(Event.ActorName);
	const FText Subject = Event.SubjectName.IsEmpty() ? LOCTEXT("SomeoneElse", "the fallen") : FText::FromString(Event.SubjectName);
	const bool bHasPlace = !Event.Where.IsNone();
	const FText Place = bHasPlace ? FText::FromString(PlaceName(Event.Where)) : FText::GetEmpty();

	switch (Event.Kind)
	{
	case EDAProvenanceEventKind::TakenFromFallen:
		return bHasPlace
			? FText::Format(LOCTEXT("TakenAt", "Taken from the remains of {0} by {1}, in {2}."), Subject, Actor, Place)
			: FText::Format(LOCTEXT("Taken", "Taken from the remains of {0} by {1}."), Subject, Actor);
	case EDAProvenanceEventKind::CarriedAtSiege:
		return bHasPlace
			? FText::Format(LOCTEXT("SiegeAt", "Carried by {0} at the siege of {1}."), Actor, Place)
			: FText::Format(LOCTEXT("Siege", "Carried by {0} in a siege."), Actor);
	default:
		return FText::GetEmpty();
	}
}

FText FDAItemProvenanceText::Describe(const FDAItemProvenance& Provenance)
{
	return Describe(Provenance, [](FName Place) { return DAItemProvenancePrivate::ReadablePlace(Place); });
}

FText FDAItemProvenanceText::Describe(const FDAItemProvenance& Provenance, FPlaceNamer PlaceName)
{
	if (!Provenance.IsSet())
	{
		return FText::GetEmpty();
	}
	FString Out = MakerLine(Provenance, PlaceName).ToString();
	for (const FDAProvenanceEvent& Event : Provenance.History)
	{
		const FText Line = EventLine(Event, PlaceName);
		if (!Line.IsEmpty())
		{
			Out += TEXT("\n");
			Out += Line.ToString();
		}
	}
	return FText::FromString(Out);
}

#undef LOCTEXT_NAMESPACE
