// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DASpentArtRules.h"

bool FDASpentArtRules::IsSpent(EDASpentTest Test, const FString& Text, bool bNumeric, double Number, const FString& SpentValue)
{
	switch (Test)
	{
	case EDASpentTest::AtMostZero:
	{
		if (bNumeric)
		{
			return Number <= 0.0;
		}
		const FString Trimmed = Text.TrimStartAndEnd();
		return !Trimmed.IsEmpty() && Trimmed.IsNumeric() && FCString::Atod(*Trimmed) <= 0.0;
	}
	case EDASpentTest::TextMatches:
	{
		FString Name = Text.TrimStartAndEnd();
		int32 Separator = INDEX_NONE;
		if (Name.FindLastChar(TEXT(':'), Separator))
		{
			Name.RightChopInline(Separator + 1);
		}
		TArray<FString> Words;
		SpentValue.ParseIntoArray(Words, TEXT("|"), true);
		for (const FString& Word : Words)
		{
			if (Name.Equals(Word.TrimStartAndEnd(), ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}
	default:
		return false;
	}
}

FDAPlaceholderArt FDASpentArtRules::AsPlacement(const FDASpentArt& Row)
{
	FDAPlaceholderArt Placement;
	Placement.Slot = Row.Slot;
	Placement.ActorClass = Row.ActorClass;
	Placement.MatchProperty = Row.MatchProperty;
	Placement.MatchValue = Row.MatchValue;
	Placement.Mesh = Row.Mesh;
	Placement.Materials = Row.Materials;
	Placement.Fit = Row.Fit;
	Placement.Scale = Row.Scale;
	Placement.Rotation = Row.Rotation;
	Placement.Offset = Row.Offset;
	Placement.bStandOnFloor = Row.bStandOnFloor;
	return Placement;
}
