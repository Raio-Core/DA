// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Character/DACharacterCreation.h"
#include "DAGameplay.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DACharacterCreationPrivate
{
	constexpr int32 MaxSeparators = 2;

	/** A-Z, a-z and the accented letters of Latin-1 (without the multiply and divide signs that sit among them). */
	bool IsNameLetter(TCHAR C)
	{
		const uint32 Code = static_cast<uint32>(C);
		return (Code >= 'A' && Code <= 'Z') || (Code >= 'a' && Code <= 'z')
			|| (Code >= 0xC0 && Code <= 0xFF && Code != 0xD7 && Code != 0xF7);
	}

	bool IsNameSeparator(TCHAR C)
	{
		return C == TEXT(' ') || C == TEXT('-') || C == TEXT('\'');
	}

	const FDALookOptionDef* FindOption(const FDALookSlotDef& SlotDef, FName OptionId)
	{
		return SlotDef.Options.FindByPredicate([OptionId](const FDALookOptionDef& O) { return O.Id == OptionId; });
	}

	const FDALookOptionDef* FindDefaultOption(const FDALookSlotDef& SlotDef, FName Homeland)
	{
		return SlotDef.Options.FindByPredicate([Homeland](const FDALookOptionDef& O) { return FDACharacterCreation::IsOptionOpen(O, Homeland); });
	}
}

const FDACharacterCreationData& FDACharacterCreation::GetData()
{
	static const FDACharacterCreationData Data = []()
	{
		FDACharacterCreationData Loaded;
		const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/CharacterCreation.json");
		FString Json;
		FString Error;
		if (!FFileHelper::LoadFileToString(Json, *Path))
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Characters: can't read %s; nobody can create a character."), *Path);
		}
		else if (!ParseJson(Json, Loaded, Error))
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Characters: %s: %s"), *Path, *Error);
		}
		for (const FString& Problem : FindDataProblems(Loaded))
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Characters: CharacterCreation.json: %s"), *Problem);
		}
		return Loaded;
	}();
	return Data;
}

bool FDACharacterCreation::ParseJson(const FString& Json, FDACharacterCreationData& Out, FString& OutError)
{
	FDACharacterCreationData Parsed;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Parsed, 0, 0))
	{
		OutError = TEXT("not a JSON object of character creation data");
		return false;
	}
	Out = MoveTemp(Parsed);
	return true;
}

TArray<FString> FDACharacterCreation::FindDataProblems(const FDACharacterCreationData& Data)
{
	TArray<FString> Problems;
	if (Data.Homelands.IsEmpty())
	{
		Problems.Add(TEXT("no homelands"));
	}
	if (Data.MinHeightPercent < 50 || Data.MaxHeightPercent > 150 || Data.MinHeightPercent > 100 || Data.MaxHeightPercent < 100)
	{
		Problems.Add(TEXT("the height range must contain 100 and stay within 50 to 150"));
	}

	TSet<FName> HomelandIds;
	for (const FDAHomelandDef& Homeland : Data.Homelands)
	{
		bool bRepeated = false;
		HomelandIds.Add(Homeland.Id, &bRepeated);
		if (Homeland.Id.IsNone() || Homeland.Name.IsEmpty() || bRepeated)
		{
			Problems.Add(FString::Printf(TEXT("homeland '%s' has no ID or name, or is listed twice"), *Homeland.Id.ToString()));
		}
	}

	TSet<FName> Families;
	for (const EDACharacterSex Sex : { EDACharacterSex::Female, EDACharacterSex::Male })
	{
		bool bFound = false;
		for (const FDACharacterBodyDef& Body : Data.Bodies)
		{
			bFound |= Body.Sex == Sex && !Body.Mesh.IsEmpty();
			Families.Add(Body.Family);
		}
		if (!bFound)
		{
			Problems.Add(FString::Printf(TEXT("no %s body"), Sex == EDACharacterSex::Female ? TEXT("female") : TEXT("male")));
		}
	}

	if (Data.Slots.Num() > MaxChoices)
	{
		Problems.Add(FString::Printf(TEXT("more than %d look slots"), MaxChoices));
	}
	TSet<FName> SlotIds;
	for (const FDALookSlotDef& SlotDef : Data.Slots)
	{
		bool bSlotRepeated = false;
		SlotIds.Add(SlotDef.Id, &bSlotRepeated);
		if (SlotDef.Id.IsNone() || bSlotRepeated)
		{
			Problems.Add(FString::Printf(TEXT("look slot '%s' has no ID or is listed twice"), *SlotDef.Id.ToString()));
		}
		TSet<FName> OptionIds;
		for (const FDALookOptionDef& Option : SlotDef.Options)
		{
			bool bOptionRepeated = false;
			OptionIds.Add(Option.Id, &bOptionRepeated);
			if (Option.Id.IsNone() || bOptionRepeated)
			{
				Problems.Add(FString::Printf(TEXT("%s: option '%s' has no ID or is listed twice"), *SlotDef.Id.ToString(), *Option.Id.ToString()));
			}
			if (!Option.BodyFamily.IsNone() && !Families.Contains(Option.BodyFamily))
			{
				Problems.Add(FString::Printf(TEXT("%s: %s uses unknown body family %s"), *SlotDef.Id.ToString(), *Option.Id.ToString(), *Option.BodyFamily.ToString()));
			}
			for (const FName HomelandId : Option.Homelands)
			{
				if (!HomelandIds.Contains(HomelandId))
				{
					Problems.Add(FString::Printf(TEXT("%s: %s names unknown homeland %s"), *SlotDef.Id.ToString(), *Option.Id.ToString(), *HomelandId.ToString()));
				}
			}
		}
		for (const FName HomelandId : HomelandIds)
		{
			if (!DACharacterCreationPrivate::FindDefaultOption(SlotDef, HomelandId))
			{
				Problems.Add(FString::Printf(TEXT("%s has no option open to %s"), *SlotDef.Id.ToString(), *HomelandId.ToString()));
			}
		}
	}
	return Problems;
}

bool FDACharacterCreation::IsNameAllowed(const FString& CharacterName)
{
	const int32 Length = CharacterName.Len();
	if (Length < MinNameLength || Length > MaxNameLength)
	{
		return false;
	}
	int32 Separators = 0;
	for (int32 Index = 0; Index < Length; ++Index)
	{
		const TCHAR C = CharacterName[Index];
		if (DACharacterCreationPrivate::IsNameLetter(C))
		{
			continue;
		}
		const bool bBetweenLetters = Index > 0 && Index + 1 < Length
			&& DACharacterCreationPrivate::IsNameLetter(CharacterName[Index - 1])
			&& DACharacterCreationPrivate::IsNameLetter(CharacterName[Index + 1]);
		if (!DACharacterCreationPrivate::IsNameSeparator(C) || !bBetweenLetters || ++Separators > DACharacterCreationPrivate::MaxSeparators)
		{
			return false;
		}
	}
	return Length - Separators >= MinNameLength;
}

FString FDACharacterCreation::MakeNameKey(const FString& CharacterName)
{
	FString Key;
	Key.Reserve(CharacterName.Len());
	for (const TCHAR C : CharacterName)
	{
		if (DACharacterCreationPrivate::IsNameSeparator(C))
		{
			continue;
		}
		// By hand rather than FChar::ToLower, whose result for accented letters depends on the machine's locale.
		const uint32 Code = static_cast<uint32>(C);
		const bool bUpper = (Code >= 'A' && Code <= 'Z') || (Code >= 0xC0 && Code <= 0xDE && Code != 0xD7);
		Key.AppendChar(bUpper ? static_cast<TCHAR>(Code + 0x20) : C);
	}
	return Key;
}

bool FDACharacterCreation::IsNameReserved(const FDACharacterCreationData& Data, const FString& CharacterName)
{
	const FString Key = MakeNameKey(CharacterName);
	return Data.ReservedNames.ContainsByPredicate([&Key](const FString& Reserved) { return MakeNameKey(Reserved).Equals(Key, ESearchCase::CaseSensitive); });
}

bool FDACharacterCreation::IsOptionOpen(const FDALookOptionDef& Option, FName Homeland)
{
	return Option.Homelands.IsEmpty() || Option.Homelands.Contains(Homeland);
}

FDACharacterLook FDACharacterCreation::MakeDefaultLook(const FDACharacterCreationData& Data, FName Homeland, EDACharacterSex Sex)
{
	FDACharacterLook Look;
	Look.Sex = Sex;
	return CompleteLook(Data, Homeland, Look);
}

FDACharacterLook FDACharacterCreation::MakeStrangerLook(const FDACharacterCreationData& Data, uint32 Seed)
{
	const FName Homeland = Data.Homelands.IsEmpty() ? NAME_None : Data.Homelands[(Seed / 2) % Data.Homelands.Num()].Id;
	return MakeDefaultLook(Data, Homeland, Seed % 2 == 0 ? EDACharacterSex::Female : EDACharacterSex::Male);
}

bool FDACharacterCreation::IsLookAllowed(const FDACharacterCreationData& Data, FName Homeland, const FDACharacterLook& Look)
{
	if (Look.Sex != EDACharacterSex::Female && Look.Sex != EDACharacterSex::Male)
	{
		return false;
	}
	if (Look.HeightPercent < Data.MinHeightPercent || Look.HeightPercent > Data.MaxHeightPercent || Look.Choices.Num() > MaxChoices)
	{
		return false;
	}
	TSet<FName> Seen;
	for (const FDALookChoice& Choice : Look.Choices)
	{
		bool bRepeated = false;
		Seen.Add(Choice.Slot, &bRepeated);
		const FDALookSlotDef* SlotDef = Data.FindSlot(Choice.Slot);
		const FDALookOptionDef* Option = SlotDef ? DACharacterCreationPrivate::FindOption(*SlotDef, Choice.Option) : nullptr;
		if (bRepeated || !Option || !IsOptionOpen(*Option, Homeland))
		{
			return false;
		}
	}
	return true;
}

FDACharacterLook FDACharacterCreation::CompleteLook(const FDACharacterCreationData& Data, FName Homeland, const FDACharacterLook& Look)
{
	FDACharacterLook Complete;
	Complete.Sex = Look.Sex == EDACharacterSex::Male ? EDACharacterSex::Male : EDACharacterSex::Female;
	Complete.HeightPercent = static_cast<uint8>(FMath::Clamp<int32>(Look.HeightPercent, Data.MinHeightPercent, Data.MaxHeightPercent));
	for (const FDALookSlotDef& SlotDef : Data.Slots)
	{
		const FDALookOptionDef* Option = DACharacterCreationPrivate::FindOption(SlotDef, Look.FindChoice(SlotDef.Id));
		if (!Option || !IsOptionOpen(*Option, Homeland))
		{
			Option = DACharacterCreationPrivate::FindDefaultOption(SlotDef, Homeland);
		}
		if (Option)
		{
			FDALookChoice& Choice = Complete.Choices.AddDefaulted_GetRef();
			Choice.Slot = SlotDef.Id;
			Choice.Option = Option->Id;
		}
	}
	return Complete;
}

TArray<const FDACharacterBodyDef*> FDACharacterCreation::FindBodies(const FDACharacterCreationData& Data, const FDACharacterLook& Look)
{
	FName Family;
	for (const FDALookSlotDef& SlotDef : Data.Slots)
	{
		const FDALookOptionDef* Option = DACharacterCreationPrivate::FindOption(SlotDef, Look.FindChoice(SlotDef.Id));
		if (Option && !Option->BodyFamily.IsNone())
		{
			Family = Option->BodyFamily;
		}
	}
	TArray<const FDACharacterBodyDef*> Preferred;
	TArray<const FDACharacterBodyDef*> Others;
	for (const FDACharacterBodyDef& Body : Data.Bodies)
	{
		if (Body.Sex == Look.Sex)
		{
			(Body.Family == Family ? Preferred : Others).Add(&Body);
		}
	}
	Preferred.Append(Others);
	return Preferred;
}

TArray<FString> FDACharacterCreation::FindPieces(const FDACharacterCreationData& Data, const FDACharacterBodyDef& Body, const FDACharacterLook& Look)
{
	TArray<FString> Clothes = Data.BaseClothes;
	for (const FDALookSlotDef& SlotDef : Data.Slots)
	{
		if (const FDALookOptionDef* Option = DACharacterCreationPrivate::FindOption(SlotDef, Look.FindChoice(SlotDef.Id)))
		{
			Clothes.Append(Option->Meshes);
		}
	}
	TArray<FString> Pieces = Body.Parts;
	for (FString& Path : Clothes)
	{
		Path.ReplaceInline(TEXT("{Set}"), *Body.ClothesSet, ESearchCase::CaseSensitive);
		for (const TPair<FString, FString>& Pair : Body.Rename)
		{
			Path.ReplaceInline(*Pair.Key, *Pair.Value, ESearchCase::CaseSensitive);
		}
		Pieces.AddUnique(MoveTemp(Path));
	}
	return Pieces;
}

FDACharacterLook FDACharacterCreation::ParseLookArgs(TConstArrayView<FString> Args)
{
	FDACharacterLook Look;
	for (const FString& Arg : Args)
	{
		FString Key;
		FString Value;
		if (!Arg.Split(TEXT("="), &Key, &Value))
		{
			Look.Sex = Arg.Equals(TEXT("Male"), ESearchCase::IgnoreCase) ? EDACharacterSex::Male : EDACharacterSex::Female;
		}
		else if (Key.Equals(TEXT("Height"), ESearchCase::IgnoreCase))
		{
			Look.HeightPercent = static_cast<uint8>(FMath::Clamp(FCString::Atoi(*Value), 0, 255));
		}
		else
		{
			FDALookChoice& Choice = Look.Choices.AddDefaulted_GetRef();
			Choice.Slot = FName(*Key);
			Choice.Option = FName(*Value);
		}
	}
	return Look;
}

void FDACharacterCreation::ApplyHomelandSkills(const FDACharacterCreationData& Data, const FDAHomelandDef& Homeland,
	const FDASkillCatalog& Catalog, const FDASkillRules& Rules, FDASkillSet& InOutSkills)
{
	for (const FName SkillId : Homeland.Skills)
	{
		const FDASkillSpec* Spec = Catalog.Find(SkillId);
		if (!Spec)
		{
			continue;
		}
		const int32 OldLevel = InOutSkills.GetLevel(SkillId);
		int32 Levels = FMath::Min(Data.HomelandSkillLevels, Spec->MasteryLevel - OldLevel);
		if (Rules.TotalPointCap > 0)
		{
			Levels = FMath::Min(Levels, Rules.TotalPointCap - FDASkillLogic::TotalPoints(InOutSkills, Catalog));
		}
		if (Levels <= 0)
		{
			continue;
		}
		FDASkillProgress* Progress = InOutSkills.Find(SkillId);
		if (!Progress)
		{
			Progress = &InOutSkills.Skills.AddDefaulted_GetRef();
			Progress->SkillId = SkillId;
		}
		Progress->Level = OldLevel + Levels;
		Progress->Xp = FMath::Max(Progress->Xp, FDASkillLogic::XpForLevel(*Spec, Rules, Progress->Level));
	}
}

bool FDACharacterNames::Claim(const FString& CharacterName, const FString& PlayerKey, bool bSaved)
{
	const FString Key = FDACharacterCreation::MakeNameKey(CharacterName);
	if (Key.IsEmpty() || PlayerKey.IsEmpty() || IsHeldByOther(CharacterName, PlayerKey))
	{
		return false;
	}
	FClaim& Held = Claims.FindOrAdd(Key);
	Held.PlayerKey = PlayerKey;
	Held.bSaved = bSaved;
	return true;
}

void FDACharacterNames::Release(const FString& CharacterName, const FString& PlayerKey)
{
	const FString Key = FDACharacterCreation::MakeNameKey(CharacterName);
	const FClaim* Held = Claims.Find(Key);
	if (Held && Held->PlayerKey.Equals(PlayerKey, ESearchCase::CaseSensitive))
	{
		Claims.Remove(Key);
	}
}

bool FDACharacterNames::IsHeldByOther(const FString& CharacterName, const FString& PlayerKey) const
{
	const FClaim* Held = Claims.Find(FDACharacterCreation::MakeNameKey(CharacterName));
	return Held && !Held->PlayerKey.Equals(PlayerKey, ESearchCase::CaseSensitive);
}
