// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemProvenance.h"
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

bool FDAItemProvenanceRules::CanCarryProvenance(const UDAItemDefinition& Definition)
{
	return Definition.MaxStack <= 1;
}

EDACraftQuality FDAItemProvenanceRules::QualityFromSkillFraction(float Fraction)
{
	// NaN would clamp to the top, so it is caught first and lands on Crude, the safe end.
	if (FMath::IsNaN(Fraction))
	{
		return EDACraftQuality::Crude;
	}
	const float F = FMath::Clamp(Fraction, 0.f, 1.f);
	if (F < 0.15f)
	{
		return EDACraftQuality::Crude;
	}
	if (F < 0.40f)
	{
		return EDACraftQuality::Standard;
	}
	if (F < 0.70f)
	{
		return EDACraftQuality::Fine;
	}
	if (F < 0.90f)
	{
		return EDACraftQuality::Superior;
	}
	return EDACraftQuality::Masterwork;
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
	if (static_cast<uint8>(Provenance.Quality) > static_cast<uint8>(EDACraftQuality::Masterwork))
	{
		Provenance.Quality = EDACraftQuality::None;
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

FDAItemProvenance FDAItemProvenanceRules::MakeCraftStamp(const FString& MakerName, const FString& MakerKey, FName Origin, EDACraftQuality Quality, int64 NowUnixSeconds)
{
	FDAItemProvenance Stamp;
	Stamp.MakerName = MakerName;
	Stamp.MakerKey = MakerKey;
	Stamp.Origin = Origin;
	Stamp.Quality = Quality == EDACraftQuality::None ? EDACraftQuality::Standard : Quality;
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
	if (Provenance.History.Num() > MaxHistory)
	{
		Provenance.History.RemoveAt(0, Provenance.History.Num() - MaxHistory);
	}
}

// ---- Text ----

FText FDAItemProvenanceText::QualityName(EDACraftQuality Quality)
{
	switch (Quality)
	{
	case EDACraftQuality::Crude:      return LOCTEXT("QualityCrude", "Crude");
	case EDACraftQuality::Standard:   return LOCTEXT("QualityStandard", "Sound");
	case EDACraftQuality::Fine:       return LOCTEXT("QualityFine", "Fine");
	case EDACraftQuality::Superior:   return LOCTEXT("QualitySuperior", "Superior");
	case EDACraftQuality::Masterwork: return LOCTEXT("QualityMasterwork", "Masterwork");
	default:                          return FText::GetEmpty();
	}
}

FText FDAItemProvenanceText::MakerLine(const FDAItemProvenance& Provenance)
{
	if (!Provenance.IsSet())
	{
		return FText::GetEmpty();
	}
	const FText Quality = QualityName(Provenance.Quality);
	const FText Maker = Provenance.MakerName.IsEmpty() ? LOCTEXT("UnknownMaker", "an unknown smith") : FText::FromString(Provenance.MakerName);
	if (Provenance.Origin.IsNone())
	{
		return FText::Format(LOCTEXT("MakerLine", "{0} work, marked by {1}"), Quality, Maker);
	}
	return FText::Format(LOCTEXT("MakerLineOrigin", "{0} work, marked by {1} of {2}"), Quality, Maker,
		FText::FromString(DAItemProvenancePrivate::ReadablePlace(Provenance.Origin)));
}

FText FDAItemProvenanceText::EventLine(const FDAProvenanceEvent& Event)
{
	const FText Actor = Event.ActorName.IsEmpty() ? LOCTEXT("Someone", "someone") : FText::FromString(Event.ActorName);
	const FText Subject = Event.SubjectName.IsEmpty() ? LOCTEXT("SomeoneElse", "the fallen") : FText::FromString(Event.SubjectName);
	const bool bHasPlace = !Event.Where.IsNone();
	const FText Place = bHasPlace ? FText::FromString(DAItemProvenancePrivate::ReadablePlace(Event.Where)) : FText::GetEmpty();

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
	if (!Provenance.IsSet())
	{
		return FText::GetEmpty();
	}
	FString Out = MakerLine(Provenance).ToString();
	for (const FDAProvenanceEvent& Event : Provenance.History)
	{
		const FText Line = EventLine(Event);
		if (!Line.IsEmpty())
		{
			Out += TEXT("\n");
			Out += Line.ToString();
		}
	}
	return FText::FromString(Out);
}

#undef LOCTEXT_NAMESPACE
