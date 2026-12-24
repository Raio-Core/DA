// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for character creation rules, saving and the shipped data file. No world or pack art is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Character", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Character;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/DACharacterComponent.h"
#include "Character/DACharacterCreation.h"
#include "Character/DACharacterPersistence.h"
#include "DAPlayerState.h"
#include "Skills/DASkillPresets.h"

namespace DACharacterCreationTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName HillsId(TEXT("Homeland_Hills"));
	const FName CoastId(TEXT("Homeland_Coast"));
	const FName CloakSlotId(TEXT("Cloak"));

	FDALookOptionDef MakeOption(const TCHAR* Id, const TCHAR* Mesh = nullptr, FName OnlyHomeland = FName())
	{
		FDALookOptionDef Option;
		Option.Id = FName(Id);
		if (Mesh)
		{
			Option.Meshes.Add(Mesh);
		}
		if (!OnlyHomeland.IsNone())
		{
			Option.Homelands.Add(OnlyHomeland);
		}
		return Option;
	}

	FDACharacterCreationData MakeData()
	{
		FDACharacterCreationData Data;
		for (const FName Id : { HillsId, CoastId })
		{
			FDAHomelandDef& Homeland = Data.Homelands.AddDefaulted_GetRef();
			Homeland.Id = Id;
			Homeland.Name = Id.ToString();
			Homeland.Skills = { FName(TEXT("Skill_Swords")), FName(TEXT("Skill_Cooking")) };
		}
		for (const TCHAR* Family : { TEXT("Plain"), TEXT("Fancy") })
		{
			for (const EDACharacterSex Sex : { EDACharacterSex::Female, EDACharacterSex::Male })
			{
				FDACharacterBodyDef& Body = Data.Bodies.AddDefaulted_GetRef();
				Body.Family = FName(Family);
				Body.Sex = Sex;
				Body.Mesh = TEXT("/Game/Test/Body.Body");
				Body.ClothesSet = Family;
			}
		}
		Data.Bodies.Last().Parts.Add(TEXT("/Game/Test/Head.Head"));
		Data.Bodies.Last().Rename.Add(TEXT("Boots_A"), TEXT("Boots_B"));
		Data.BaseClothes.Add(TEXT("/Game/Test/{Set}/Boots_A.Boots_A"));
		Data.ReservedNames.Add(TEXT("Game Master"));

		FDALookSlotDef& Face = Data.Slots.AddDefaulted_GetRef();
		Face.Id = FName(TEXT("Face"));
		Face.Options = { MakeOption(TEXT("Face_Plain")), MakeOption(TEXT("Face_Fancy")) };
		Face.Options[0].BodyFamily = FName(TEXT("Plain"));
		Face.Options[1].BodyFamily = FName(TEXT("Fancy"));
		FDALookSlotDef& Cloak = Data.Slots.AddDefaulted_GetRef();
		Cloak.Id = CloakSlotId;
		Cloak.Options = { MakeOption(TEXT("Cloak_None")), MakeOption(TEXT("Cloak_Coast"), TEXT("/Game/Test/{Set}/Cloak.Cloak"), CoastId) };
		return Data;
	}

	FDACharacterLook MakeLook(const TCHAR* Slot, const TCHAR* Option)
	{
		FDACharacterLook Look;
		FDALookChoice& Choice = Look.Choices.AddDefaulted_GetRef();
		Choice.Slot = FName(Slot);
		Choice.Option = FName(Option);
		return Look;
	}

	FDASkillCatalog MakePresetSkills()
	{
		FDASkillCatalog Catalog;
		for (const FDASkillSpec& Spec : DASkillPresets::MakeAll())
		{
			Catalog.Add(Spec);
		}
		return Catalog;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACharacterNameTest, "DA.Gameplay.Character.Names.Allowed", DACharacterCreationTests::TestFlags)
bool FDACharacterNameTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Good : { TEXT("Aldric"), TEXT("Mae"), TEXT("Jory of Stiltmere"), TEXT("Anne-Marie"), TEXT("O'Dell"), TEXT("\u00C6lfrida") })
	{
		TestTrue(FString::Printf(TEXT("'%s' is allowed"), Good), FDACharacterCreation::IsNameAllowed(Good));
	}
	for (const TCHAR* Bad : { TEXT(""), TEXT("Al"), TEXT("Abcdefghijklmnopqrstu"), TEXT(" Aldric"), TEXT("Aldric "), TEXT("Al  dric"),
		TEXT("A-b"), TEXT("A b c d"), TEXT("Aldric7"), TEXT("Al<b>dric"), TEXT("Al\ndric"), TEXT("\u0410ldric") })
	{
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Bad), FDACharacterCreation::IsNameAllowed(Bad));
	}
	const FDACharacterCreationData Data = DACharacterCreationTests::MakeData();
	TestTrue(TEXT("A reserved name is caught without its space"), FDACharacterCreation::IsNameReserved(Data, TEXT("gamemaster")));
	TestFalse(TEXT("Others are free"), FDACharacterCreation::IsNameReserved(Data, TEXT("Aldric")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACharacterNameClaimTest, "DA.Gameplay.Character.Names.Unique", DACharacterCreationTests::TestFlags)
bool FDACharacterNameClaimTest::RunTest(const FString& Parameters)
{
	FDACharacterNames Names;
	TestTrue(TEXT("A free name can be taken"), Names.Claim(TEXT("Anne-Marie"), TEXT("p1"), true));
	TestTrue(TEXT("Its owner can claim it again"), Names.Claim(TEXT("Anne-Marie"), TEXT("p1"), true));
	TestFalse(TEXT("Nobody else can, whatever the case and spacing"), Names.Claim(TEXT("ANNE marie"), TEXT("p2"), true));
	TestTrue(TEXT("Accents have cases too"), Names.Claim(TEXT("\u00C6lfrida"), TEXT("p2"), true));
	TestTrue(TEXT("So this one is held"), Names.IsHeldByOther(TEXT("\u00E6lfrida"), TEXT("p1")));

	Names.Release(TEXT("Anne-Marie"), TEXT("p2"));
	TestTrue(TEXT("Only the owner can release"), Names.IsHeldByOther(TEXT("Anne-Marie"), TEXT("p2")));
	Names.Release(TEXT("Anne-Marie"), TEXT("p1"));
	TestFalse(TEXT("Released"), Names.IsHeldByOther(TEXT("Anne-Marie"), TEXT("p2")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACharacterLookTest, "DA.Gameplay.Character.Look.Checked", DACharacterCreationTests::TestFlags)
bool FDACharacterLookTest::RunTest(const FString& Parameters)
{
	using namespace DACharacterCreationTests;
	const FDACharacterCreationData Data = MakeData();
	for (const FString& Problem : FDACharacterCreation::FindDataProblems(Data))
	{
		AddError(Problem);
	}

	const FDACharacterLook Coast = MakeLook(TEXT("Cloak"), TEXT("Cloak_Coast"));
	TestTrue(TEXT("A homeland's own option is allowed"), FDACharacterCreation::IsLookAllowed(Data, CoastId, Coast));
	TestFalse(TEXT("Another homeland's is not"), FDACharacterCreation::IsLookAllowed(Data, HillsId, Coast));
	TestFalse(TEXT("Unknown option"), FDACharacterCreation::IsLookAllowed(Data, CoastId, MakeLook(TEXT("Cloak"), TEXT("Cloak_Gold"))));
	TestFalse(TEXT("Unknown slot"), FDACharacterCreation::IsLookAllowed(Data, CoastId, MakeLook(TEXT("Crown"), TEXT("Cloak_Coast"))));

	FDACharacterLook Twice = Coast;
	Twice.Choices.Add(FDALookChoice(Coast.Choices[0]));
	TestFalse(TEXT("One slot twice"), FDACharacterCreation::IsLookAllowed(Data, CoastId, Twice));
	FDACharacterLook Giant = Coast;
	Giant.HeightPercent = 200;
	TestFalse(TEXT("Height out of range"), FDACharacterCreation::IsLookAllowed(Data, CoastId, Giant));
	FDACharacterLook BadSex = Coast;
	BadSex.Sex = static_cast<EDACharacterSex>(9);
	TestFalse(TEXT("Sex out of range"), FDACharacterCreation::IsLookAllowed(Data, CoastId, BadSex));

	const FDACharacterLook Complete = FDACharacterCreation::CompleteLook(Data, CoastId, Coast);
	TestEqual(TEXT("Every slot is filled"), Complete.Choices.Num(), Data.Slots.Num());
	TestTrue(TEXT("The choice is kept"), Complete.FindChoice(CloakSlotId) == FName(TEXT("Cloak_Coast")));
	const FDACharacterLook Closed = FDACharacterCreation::CompleteLook(Data, HillsId, Coast);
	TestTrue(TEXT("A closed choice falls back to the default"), Closed.FindChoice(CloakSlotId) == FName(TEXT("Cloak_None")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACharacterStrangerTest, "DA.Gameplay.Character.Look.Stranger", DACharacterCreationTests::TestFlags)
bool FDACharacterStrangerTest::RunTest(const FString& Parameters)
{
	const FDACharacterCreationData& Data = FDACharacterCreation::GetData();
	bool bFemale = false;
	bool bMale = false;
	for (uint32 Seed = 0; Seed < 20; ++Seed)
	{
		const FDACharacterLook Look = FDACharacterCreation::MakeStrangerLook(Data, Seed);
		bFemale |= Look.Sex == EDACharacterSex::Female;
		bMale |= Look.Sex == EDACharacterSex::Male;
		TestTrue(TEXT("There is a body for them"), !FDACharacterCreation::FindBodies(Data, Look).IsEmpty());
		TestTrue(TEXT("Somebody could have chosen it"), Data.Homelands.ContainsByPredicate([&Data, &Look](const FDAHomelandDef& Homeland)
		{
			return FDACharacterCreation::IsLookAllowed(Data, Homeland.Id, Look);
		}));
	}
	TestTrue(TEXT("Women and men"), bFemale && bMale);
	FDACharacterCreation::MakeStrangerLook(FDACharacterCreationData(), 7u);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACharacterBodyTest, "DA.Gameplay.Character.Look.BodiesAndClothes", DACharacterCreationTests::TestFlags)
bool FDACharacterBodyTest::RunTest(const FString& Parameters)
{
	using namespace DACharacterCreationTests;
	const FDACharacterCreationData Data = MakeData();
	FDACharacterLook Look = MakeLook(TEXT("Face"), TEXT("Face_Fancy"));
	Look.Sex = EDACharacterSex::Male;
	Look = FDACharacterCreation::CompleteLook(Data, CoastId, Look);
	Look.Choices.Last().Option = FName(TEXT("Cloak_Coast"));

	const TArray<const FDACharacterBodyDef*> Bodies = FDACharacterCreation::FindBodies(Data, Look);
	if (!TestEqual(TEXT("Both male bodies are candidates"), Bodies.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("The chosen face comes first"), Bodies[0]->Family == FName(TEXT("Fancy")));
	TestTrue(TEXT("Its sex is respected"), Bodies[0]->Sex == EDACharacterSex::Male && Bodies[1]->Sex == EDACharacterSex::Male);

	const TArray<FString> Pieces = FDACharacterCreation::FindPieces(Data, *Bodies[0], Look);
	const TArray<FString> Expected = { TEXT("/Game/Test/Head.Head"), TEXT("/Game/Test/Fancy/Boots_B.Boots_B"), TEXT("/Game/Test/Fancy/Cloak.Cloak") };
	TestTrue(TEXT("Head, renamed boots and the cloak, all cut for this body"), Pieces == Expected);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACharacterSkillTest, "DA.Gameplay.Character.HomelandSkills", DACharacterCreationTests::TestFlags)
bool FDACharacterSkillTest::RunTest(const FString& Parameters)
{
	using namespace DACharacterCreationTests;
	const FDACharacterCreationData Data = MakeData();
	const FDASkillCatalog Catalog = MakePresetSkills();
	const FName Swords(TEXT("Skill_Swords"));
	const FName Cooking(TEXT("Skill_Cooking"));
	FDASkillRules Rules;

	FDASkillSet Fresh;
	FDACharacterCreation::ApplyHomelandSkills(Data, Data.Homelands[0], Catalog, Rules, Fresh);
	TestEqual(TEXT("Swords start five levels up"), Fresh.GetLevel(Swords), 6);
	TestEqual(TEXT("So does cooking"), Fresh.GetLevel(Cooking), 6);
	FDASkillLogic::Sanitize(Fresh, Catalog, Rules);
	TestEqual(TEXT("The experience matches the level"), Fresh.GetLevel(Swords), 6);

	Rules.TotalPointCap = 7;
	FDASkillSet Capped;
	FDACharacterCreation::ApplyHomelandSkills(Data, Data.Homelands[0], Catalog, Rules, Capped);
	TestEqual(TEXT("Never past the total cap"), FDASkillLogic::TotalPoints(Capped, Catalog), 7);

	Rules.TotalPointCap = 0;
	const FDASkillSpec* Spec = Catalog.Find(Swords);
	if (TestNotNull(TEXT("Swords exist"), Spec))
	{
		FDASkillSet Master;
		FDASkillProgress& Progress = Master.Skills.AddDefaulted_GetRef();
		Progress.SkillId = Swords;
		Progress.Level = Spec->MasteryLevel - 1;
		Progress.Xp = FDASkillLogic::XpForLevel(*Spec, Rules, Progress.Level);
		FDACharacterCreation::ApplyHomelandSkills(Data, Data.Homelands[0], Catalog, Rules, Master);
		TestEqual(TEXT("Never past the top level"), Master.GetLevel(Swords), Spec->MasteryLevel);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACharacterSaveTest, "DA.Gameplay.Character.Saving", DACharacterCreationTests::TestFlags)
bool FDACharacterSaveTest::RunTest(const FString& Parameters)
{
	using namespace DACharacterCreationTests;
	FDACharacterProfile Saved;
	Saved.CharacterId = FGuid(1, 2, 3, 4);
	Saved.CreatedAt = 1700000000;
	Saved.CharacterName = TEXT("\u00C6lfrida");
	Saved.Homeland = CoastId;
	Saved.Look = MakeLook(TEXT("Cloak"), TEXT("Cloak_Coast"));
	Saved.Look.Sex = EDACharacterSex::Male;
	Saved.Look.HeightPercent = 97;

	TArray<uint8> Bytes;
	DACharacterPersistence::Write(Saved, Bytes);
	FDACharacterProfile Loaded;
	FString Error;
	TestTrue(TEXT("Loads"), DACharacterPersistence::Read(DACharacterPersistence::SectionVersion, Bytes, Loaded, Error));
	TestTrue(TEXT("Everything survives"), Loaded.CharacterId == Saved.CharacterId && Loaded.CreatedAt == Saved.CreatedAt
		&& Loaded.CharacterName.Equals(Saved.CharacterName, ESearchCase::CaseSensitive) && Loaded.Homeland == Saved.Homeland && Loaded.Look == Saved.Look);

	FDACharacterProfile Untouched;
	TestFalse(TEXT("A newer version is refused"), DACharacterPersistence::Read(DACharacterPersistence::SectionVersion + 1, Bytes, Untouched, Error));
	int32 Accepted = 0;
	for (int32 Length = 0; Length < Bytes.Num(); ++Length)
	{
		Accepted += DACharacterPersistence::Read(DACharacterPersistence::SectionVersion, TArray<uint8>(Bytes.GetData(), Length), Untouched, Error) ? 1 : 0;
	}
	TestEqual(TEXT("Every truncation is refused"), Accepted, 0);
	TestFalse(TEXT("And leaves the profile alone"), Untouched.IsCreated());

	FDACharacterNames Names;
	Names.Claim(TEXT("Aldric"), TEXT("p1"), true);
	Names.Claim(TEXT("Berta"), TEXT("session"), false);
	DACharacterPersistence::WriteNames(Names, Bytes);
	FDACharacterNames LoadedNames;
	TestTrue(TEXT("Names load"), DACharacterPersistence::ReadNames(DACharacterPersistence::SectionVersion, Bytes, LoadedNames, Error));
	TestTrue(TEXT("A saved name stays taken"), LoadedNames.IsHeldByOther(TEXT("aldric"), TEXT("p2")));
	TestEqual(TEXT("A session-only claim is not saved"), LoadedNames.GetClaims().Num(), 1);
	Bytes.Pop();
	TestFalse(TEXT("A damaged list is refused"), DACharacterPersistence::ReadNames(DACharacterPersistence::SectionVersion, Bytes, LoadedNames, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACharacterShippedDataTest, "DA.Gameplay.Character.ShippedData", DACharacterCreationTests::TestFlags)
bool FDACharacterShippedDataTest::RunTest(const FString& Parameters)
{
	const FDACharacterCreationData& Data = FDACharacterCreation::GetData();
	for (const FString& Problem : FDACharacterCreation::FindDataProblems(Data))
	{
		AddError(Problem);
	}
	TestEqual(TEXT("Five homelands"), Data.Homelands.Num(), 5);
	const FDASkillCatalog Catalog = DACharacterCreationTests::MakePresetSkills();
	for (const FDAHomelandDef& Homeland : Data.Homelands)
	{
		TestEqual(FString::Printf(TEXT("%s helps two skills"), *Homeland.Name), Homeland.Skills.Num(), 2);
		for (const FName SkillId : Homeland.Skills)
		{
			TestNotNull(FString::Printf(TEXT("%s: %s exists"), *Homeland.Name, *SkillId.ToString()), Catalog.Find(SkillId));
		}
		for (const EDACharacterSex Sex : { EDACharacterSex::Female, EDACharacterSex::Male })
		{
			const FDACharacterLook Look = FDACharacterCreation::MakeDefaultLook(Data, Homeland.Id, Sex);
			TestTrue(TEXT("The default look passes the server's own check"), FDACharacterCreation::IsLookAllowed(Data, Homeland.Id, Look));
			for (const FDACharacterBodyDef* Body : FDACharacterCreation::FindBodies(Data, Look))
			{
				for (const FString& Piece : FDACharacterCreation::FindPieces(Data, *Body, Look))
				{
					TestTrue(FString::Printf(TEXT("%s is a full object path"), *Piece), Piece.StartsWith(TEXT("/Game/")) && Piece.Contains(TEXT(".")) && !Piece.Contains(TEXT("{")));
				}
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACharacterWiringTest, "DA.Gameplay.Character.PlayerStateHasCharacter", DACharacterCreationTests::TestFlags)
bool FDACharacterWiringTest::RunTest(const FString& Parameters)
{
	const UDACharacterComponent* Character = GetDefault<ADAPlayerState>()->GetCharacterComponent();
	if (TestNotNull(TEXT("Player state has a character component"), Character))
	{
		TestTrue(TEXT("It replicates"), Character->GetIsReplicated());
		TestFalse(TEXT("A new player has no character yet"), Character->HasCharacter());
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
