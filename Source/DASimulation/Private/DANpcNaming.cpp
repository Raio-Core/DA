// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcNaming.h"
#include "DANpcArchetype.h"
#include "DANpcSimulation.h"
#include "DASimRandom.h"
#include "DASimulation.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DANpcNamingPrivate
{
	constexpr uint64 NameSalt = 0x4E414D45ull; // 'NAME'

	TArray<FDANamingProfile> MakeBuiltInProfiles()
	{
		TArray<FDANamingProfile> Profiles;
	{
		FDANamingProfile Profile;
		Profile.Faction = TEXT("Faction_EmberCrown");
		Profile.FactionAdjective = TEXT("Hearthcrown");
		Profile.SurnameRule = EDASurnameRule::FromFather;
		Profile.FemaleNames = { TEXT("Isolde"), TEXT("Mathilde"), TEXT("Aveline"), TEXT("Cecily"), TEXT("Elinor"), TEXT("Odette"), TEXT("Rosamund"), TEXT("Sibyl"), TEXT("Beatrix"), TEXT("Clemence"), TEXT("Margery"), TEXT("Alys") };
		Profile.MaleNames = { TEXT("Aldous"), TEXT("Bertrand"), TEXT("Godfrey"), TEXT("Hugh"), TEXT("Reynard"), TEXT("Theobald"), TEXT("Lucan"), TEXT("Edmund"), TEXT("Gervase"), TEXT("Raoul"), TEXT("Piers"), TEXT("Aymer") };
		Profile.FamilyNames = { TEXT("Ashcombe"), TEXT("Marchmont"), TEXT("Valcourt"), TEXT("Fairholt"), TEXT("Harcourt"), TEXT("Dunmere"), TEXT("Brightmoor"), TEXT("Wexley"), TEXT("Carrick"), TEXT("Thornbury"), TEXT("Lansdale"), TEXT("Everard") };
		Profiles.Add(MoveTemp(Profile));
	}
	{
		FDANamingProfile Profile;
		Profile.Faction = TEXT("Faction_Wyrdkin");
		Profile.FactionAdjective = TEXT("Barrow");
		Profile.SurnameRule = EDASurnameRule::FromFather;
		Profile.FemaleNames = { TEXT("Edda"), TEXT("Hild"), TEXT("Sunniva"), TEXT("Ragna"), TEXT("Thyra"), TEXT("Eira"), TEXT("Brenna"), TEXT("Aldith"), TEXT("Wynn"), TEXT("Yrsa"), TEXT("Gytha"), TEXT("Osla") };
		Profile.MaleNames = { TEXT("Bram"), TEXT("Osric"), TEXT("Torvald"), TEXT("Eadric"), TEXT("Hrolf"), TEXT("Wulfric"), TEXT("Leif"), TEXT("Gorm"), TEXT("Aldwin"), TEXT("Ketil"), TEXT("Ivar"), TEXT("Hakon") };
		Profile.FamilyNames = { TEXT("Wainwright"), TEXT("Fenwick"), TEXT("Ashgrove"), TEXT("Thorne"), TEXT("Greywater"), TEXT("Oakhart"), TEXT("Stonehand"), TEXT("Mossgrove"), TEXT("Hartwell"), TEXT("Brackenridge"), TEXT("Ravensdale"), TEXT("Wolfmere") };
		Profiles.Add(MoveTemp(Profile));
	}
	{
		FDANamingProfile Profile;
		Profile.Faction = TEXT("Faction_GreyCloister");
		Profile.FactionAdjective = TEXT("Ashen Bell");
		Profile.SurnameRule = EDASurnameRule::Either;
		Profile.FemaleNames = { TEXT("Agatha"), TEXT("Benedicta"), TEXT("Clara"), TEXT("Hilaria"), TEXT("Lucia"), TEXT("Perpetua"), TEXT("Scholastica"), TEXT("Verena"), TEXT("Honora"), TEXT("Thecla"), TEXT("Cordula"), TEXT("Edith") };
		Profile.MaleNames = { TEXT("Ambrose"), TEXT("Anselm"), TEXT("Cyprian"), TEXT("Dunstan"), TEXT("Ignatius"), TEXT("Jerome"), TEXT("Lucian"), TEXT("Osmund"), TEXT("Basil"), TEXT("Cuthbert"), TEXT("Fabian"), TEXT("Silas") };
		Profile.FamilyNames = { TEXT("Greymantle"), TEXT("Lumen"), TEXT("Candlewick"), TEXT("Vesper"), TEXT("Hallowmere"), TEXT("Inkwell"), TEXT("Quillon"), TEXT("Thornfield"), TEXT("Ashlar"), TEXT("Cloisterwick"), TEXT("Marrowdene"), TEXT("Sextant") };
		Profiles.Add(MoveTemp(Profile));
	}
	{
		FDANamingProfile Profile;
		Profile.Faction = TEXT("Faction_SteppeHosts");
		Profile.FactionAdjective = TEXT("Saltgrass");
		Profile.SurnameRule = EDASurnameRule::FromFather;
		Profile.FemaleNames = { TEXT("Altani"), TEXT("Burte"), TEXT("Khulan"), TEXT("Sorkhan"), TEXT("Yesui"), TEXT("Naran"), TEXT("Oyun"), TEXT("Tsetseg"), TEXT("Saran"), TEXT("Hulan"), TEXT("Odval"), TEXT("Narantsetseg") };
		Profile.MaleNames = { TEXT("Temur"), TEXT("Batu"), TEXT("Arghun"), TEXT("Chagan"), TEXT("Nergui"), TEXT("Berke"), TEXT("Khasar"), TEXT("Dorgon"), TEXT("Boroo"), TEXT("Tegus"), TEXT("Ulzii"), TEXT("Zorigt") };
		Profile.FamilyNames = { TEXT("Kherlen"), TEXT("Tolgoi"), TEXT("Ulaan"), TEXT("Zavkhan"), TEXT("Bayan"), TEXT("Dalai"), TEXT("Altai"), TEXT("Orkhon"), TEXT("Gobi"), TEXT("Selenge"), TEXT("Tuul"), TEXT("Khangai") };
		Profiles.Add(MoveTemp(Profile));
	}
	{
		FDANamingProfile Profile;
		Profile.Faction = TEXT("Faction_FreeCompanies");
		Profile.FactionAdjective = TEXT("Coinsworn");
		Profile.SurnameRule = EDASurnameRule::Either;
		Profile.FemaleNames = { TEXT("Tamsin"), TEXT("Maren"), TEXT("Jessa"), TEXT("Bryn"), TEXT("Corinna"), TEXT("Dagny"), TEXT("Lark"), TEXT("Petra"), TEXT("Sable"), TEXT("Rhosyn"), TEXT("Wren"), TEXT("Ottoline") };
		Profile.MaleNames = { TEXT("Corwin"), TEXT("Dane"), TEXT("Garrick"), TEXT("Harl"), TEXT("Jory"), TEXT("Rook"), TEXT("Tobias"), TEXT("Varek"), TEXT("Finn"), TEXT("Alder"), TEXT("Pike"), TEXT("Lorcan") };
		Profile.FamilyNames = { TEXT("Blackwood"), TEXT("Hollis"), TEXT("Marlowe"), TEXT("Quill"), TEXT("Redfern"), TEXT("Strand"), TEXT("Voss"), TEXT("Crowe"), TEXT("Bannock"), TEXT("Fletcher"), TEXT("Tarn"), TEXT("Sellick") };
		Profiles.Add(MoveTemp(Profile));
	}
		return Profiles;
	}

	const TArray<FDANamingProfile>& BuiltInProfiles()
	{
		static const TArray<FDANamingProfile> Profiles = MakeBuiltInProfiles();
		return Profiles;
	}

	/** Picks an entry by a 0..1 roll, from List, else from Fallback, else a placeholder. */
	FString Pick(const TArray<FString>& List, const TArray<FString>& Fallback, double Roll)
	{
		const TArray<FString>& Source = List.IsEmpty() ? Fallback : List;
		if (Source.IsEmpty())
		{
			return TEXT("Nameless");
		}
		return Source[FMath::Clamp(static_cast<int32>(Roll * Source.Num()), 0, Source.Num() - 1)];
	}
}

const FDANamingProfile& FDANpcNaming::GetGenericProfile()
{
	static const FDANamingProfile Generic = []
	{
		// Same lists as the Coinsworn Companies (Faction_FreeCompanies) (a mix of everywhere), with no faction word in the title.
		FDANamingProfile Profile = *FindBuiltInProfile(TEXT("Faction_FreeCompanies"));
		Profile.Faction = NAME_None;
		Profile.FactionAdjective.Empty();
		return Profile;
	}();
	return Generic;
}

const FDANamingProfile* FDANpcNaming::FindBuiltInProfile(FName Faction)
{
	return DANpcNamingPrivate::BuiltInProfiles().FindByPredicate([Faction](const FDANamingProfile& Profile) { return Profile.Faction == Faction; });
}

const FDANamingProfile& FDANpcNaming::FindProfile(const TArray<FDANamingProfile>* Overrides, FName Faction)
{
	if (!Faction.IsNone())
	{
		if (Overrides)
		{
			if (const FDANamingProfile* Override = Overrides->FindByPredicate([Faction](const FDANamingProfile& Profile) { return Profile.Faction == Faction; }))
			{
				return *Override;
			}
		}
		if (const FDANamingProfile* BuiltIn = FindBuiltInProfile(Faction))
		{
			return *BuiltIn;
		}
	}
	return GetGenericProfile();
}

bool FDANpcNaming::ParseProfilesJson(const FString& Json, TArray<FDANamingProfile>& OutProfiles, FString& OutError)
{
	OutProfiles.Reset();
	TArray<FDANamingProfile> Parsed;
	if (!FJsonObjectConverter::JsonArrayStringToUStruct(Json, &Parsed, 0, 0))
	{
		OutError = TEXT("Naming data is not a JSON array of naming profiles.");
		return false;
	}
	for (FDANamingProfile& Profile : Parsed)
	{
		if (!Profile.Faction.IsNone())
		{
			OutProfiles.Add(MoveTemp(Profile));
		}
	}
	return true;
}

TArray<FDANamingProfile> FDANpcNaming::LoadDataProfiles()
{
	TArray<FDANamingProfile> Profiles;
	const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/Naming.json");
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Path))
	{
		UE_LOG(LogDASimulation, Warning, TEXT("Naming: %s not found; using the built-in names."), *Path);
		return Profiles;
	}
	FString Error;
	if (!ParseProfilesJson(Json, Profiles, Error))
	{
		UE_LOG(LogDASimulation, Error, TEXT("Naming: %s: %s Using the built-in names."), *Path, *Error);
	}
	return Profiles;
}

TArray<FDANamingProfile> FDANpcNaming::MergeProfiles(const TArray<FDANamingProfile>& DataProfiles, const TArray<FDANamingProfile>& SettingsProfiles)
{
	TArray<FDANamingProfile> Merged = SettingsProfiles;
	for (const FDANamingProfile& Profile : DataProfiles)
	{
		if (!Merged.ContainsByPredicate([&Profile](const FDANamingProfile& Existing) { return Existing.Faction == Profile.Faction; }))
		{
			Merged.Add(Profile);
		}
	}
	return Merged;
}

FString FDANpcNaming::MakeFullName(const FString& Given, const FString& Family)
{
	if (Given.IsEmpty() || Family.IsEmpty())
	{
		return Given.IsEmpty() ? Family : Given;
	}
	return Given + TEXT(" ") + Family;
}

void FDANpcNaming::AssignIdentity(FDANpcRecord& Npc, const FDANpcSpawnParams& Params, const UDANpcArchetype& Archetype,
	const FDANpcSimContext& Context, TFunctionRef<const FDANpcRecord*(FDANpcId)> FindNpc)
{
	using namespace DANpcNamingPrivate;

	Npc.FactionId = Archetype.FactionId;
	Npc.Standing = Params.Standing;
	const FDANamingProfile& Profile = FindProfile(Context.NamingOverrides, Npc.FactionId);

	// Every roll is drawn up front in a fixed order, so which ones get used never shifts the others.
	FDASimRandom Random(FDASimRandom::Seed(Context.WorldSeed, static_cast<uint64>(Npc.Id.Value), NameSalt));
	const bool bRolledFemale = Random.Chance(0.5);
	const double GivenRoll = Random.Unit();
	const double FamilyRoll = Random.Unit();
	const double ParentRoll = Random.Unit();

	Npc.Sex = Params.bRandomSex ? (bRolledFemale ? EDANpcSex::Female : EDANpcSex::Male) : Params.Sex;

	const FString Written = Params.DisplayName.TrimStartAndEnd();
	if (!Written.IsEmpty())
	{
		int32 SplitAt = INDEX_NONE;
		Written.FindLastChar(TEXT(' '), SplitAt);
		Npc.GivenName = SplitAt > 0 ? Written.Left(SplitAt) : Written;
		Npc.FamilyName = SplitAt > 0 ? Written.Mid(SplitAt + 1) : FString();
		Npc.DisplayName = Written;
		return;
	}

	const TArray<FString>& GivenList = Npc.Sex == EDANpcSex::Female ? Profile.FemaleNames : Profile.MaleNames;
	const FDANamingProfile& Generic = GetGenericProfile();
	Npc.GivenName = Pick(GivenList, Npc.Sex == EDANpcSex::Female ? Generic.FemaleNames : Generic.MaleNames, GivenRoll);

	// Family name: from a named parent by the profile's rule, else a named sibling, else a fresh one.
	TArray<const FDANpcRecord*, TInlineAllocator<2>> Parents;
	for (const FDANpcId ParentId : Params.Family.Parents)
	{
		const FDANpcRecord* Parent = ParentId.IsValid() ? FindNpc(ParentId) : nullptr;
		if (Parent && !Parent->FamilyName.IsEmpty() && Parents.Num() < FDANpcFamily::MaxParents)
		{
			Parents.AddUnique(Parent);
		}
	}

	FString Family;
	if (!Parents.IsEmpty())
	{
		const FDANpcRecord* Source = Parents[0];
		switch (Profile.SurnameRule)
		{
		case EDASurnameRule::FromFather:
		case EDASurnameRule::FromMother:
		{
			const EDANpcSex Wanted = Profile.SurnameRule == EDASurnameRule::FromFather ? EDANpcSex::Male : EDANpcSex::Female;
			for (const FDANpcRecord* Parent : Parents)
			{
				if (Parent->Sex == Wanted)
				{
					Source = Parent;
					break;
				}
			}
			break;
		}
		case EDASurnameRule::Either:
			Source = Parents[FMath::Clamp(static_cast<int32>(ParentRoll * Parents.Num()), 0, Parents.Num() - 1)];
			break;
		}
		Family = Source->FamilyName;
	}
	else
	{
		for (const FDANpcId SiblingId : Params.Family.Siblings)
		{
			const FDANpcRecord* Sibling = SiblingId.IsValid() ? FindNpc(SiblingId) : nullptr;
			if (Sibling && !Sibling->FamilyName.IsEmpty())
			{
				Family = Sibling->FamilyName;
				break;
			}
		}
	}
	if (Family.IsEmpty())
	{
		Family = Pick(Profile.FamilyNames, Generic.FamilyNames, FamilyRoll);
	}

	Npc.FamilyName = Family;
	Npc.DisplayName = MakeFullName(Npc.GivenName, Npc.FamilyName);
}

FString FDANpcNaming::MakeTitle(const FDANpcRecord& Npc, const UDANpcArchetype* Archetype, const FDANamingProfile& Profile)
{
	FString StandingWord;
	switch (Npc.Standing)
	{
	case EDANpcStanding::Journeyman: StandingWord = Profile.JourneymanWord; break;
	case EDANpcStanding::Master:     StandingWord = Profile.MasterWord; break;
	case EDANpcStanding::Common:     break;
	}
	const FString Role = Archetype ? Archetype->RoleTitle.ToString() : FString();

	TArray<FString, TInlineAllocator<3>> Parts;
	const FString* const Candidates[] = { &Profile.FactionAdjective, &StandingWord, &Role };
	for (const FString* Part : Candidates)
	{
		if (!Part->IsEmpty())
		{
			Parts.Add(*Part);
		}
	}
	if (Parts.IsEmpty())
	{
		return Npc.DisplayName;
	}
	return Npc.DisplayName + TEXT(", ") + FString::Join(Parts, TEXT(" "));
}
