// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for admin command parsing and the permission check. Pure C++, no world needed.
// Run: Window > Test Automation, filter "DA.Admin", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Admin;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAdminCommands.h"

namespace DAAdminTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** A private registry with one command so tests never touch the real one. */
	FDAAdminRegistry MakeRegistry(EDAAdminRole MinRole, int32* RunCount)
	{
		FDAAdminRegistry Registry;
		Registry.Register({TEXT("probe"), {TEXT("pr")}, TEXT("<word>"), TEXT("Test command."), TEXT("Test"), MinRole, false,
			[RunCount](FDAAdminContext& Ctx)
			{
				++*RunCount;
				return FDAAdminResult::Ok(Ctx.Args.Get(0));
			}});
		return Registry;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminParseTest, "DA.Admin.Parse.Words", DAAdminTests::Flags)
bool FDAAdminParseTest::RunTest(const FString& Parameters)
{
	const FDAAdminArgs A = FDAAdminArgs::Parse(TEXT("  give   iron_ingot 5 \"Old Tom\"  "));
	TestEqual(TEXT("word count"), A.Num(), 4);
	TestEqual(TEXT("quoted name kept whole"), A.Get(3), FString(TEXT("Old Tom")));
	TestEqual(TEXT("missing word is empty"), A.Get(9), FString());
	TestEqual(TEXT("rest joins"), A.Rest(1), FString(TEXT("iron_ingot 5 Old Tom")));
	TestEqual(TEXT("without first"), A.WithoutFirst().Get(0), FString(TEXT("iron_ingot")));

	int64 I = 0;
	TestTrue(TEXT("int"), A.GetInt(2, I) && I == 5);
	TestFalse(TEXT("not int"), A.GetInt(1, I));

	const FDAAdminArgs B = FDAAdminArgs::Parse(TEXT("tp -120.5 30 1e3 ON"));
	double F = 0;
	TestTrue(TEXT("negative float"), B.GetFloat(1, F) && FMath::IsNearlyEqual(F, -120.5));
	bool bOn = false;
	TestTrue(TEXT("bool any case"), B.GetBool(4, bOn) && bOn);

	TestEqual(TEXT("empty line"), FDAAdminArgs::Parse(TEXT("   ")).Num(), 0);
	TestEqual(TEXT("empty quotes are a word"), FDAAdminArgs::Parse(TEXT("kick \"\"")).Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminCoinsTest, "DA.Admin.Parse.Coins", DAAdminTests::Flags)
bool FDAAdminCoinsTest::RunTest(const FString& Parameters)
{
	int64 P = 0;
	TestTrue(TEXT("plain pence"), DAAdmin::ParseCoins(TEXT("250"), P) && P == 250);
	TestTrue(TEXT("shillings"), DAAdmin::ParseCoins(TEXT("5s"), P) && P == 60);
	TestTrue(TEXT("mixed with spaces"), DAAdmin::ParseCoins(TEXT("3l 4s 2d"), P) && P == 3 * 240 + 4 * 12 + 2);
	TestTrue(TEXT("mixed without spaces"), DAAdmin::ParseCoins(TEXT("1L2p"), P) && P == 242);
	TestFalse(TEXT("junk"), DAAdmin::ParseCoins(TEXT("lots"), P));
	TestFalse(TEXT("unit without number"), DAAdmin::ParseCoins(TEXT("s"), P));
	TestFalse(TEXT("number without unit after parts"), DAAdmin::ParseCoins(TEXT("3l 4"), P));
	TestFalse(TEXT("negative"), DAAdmin::ParseCoins(TEXT("-5"), P));
	TestFalse(TEXT("over cap"), DAAdmin::ParseCoins(TEXT("9999999999999999l"), P));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminRolesTest, "DA.Admin.Roles.Parse", DAAdminTests::Flags)
bool FDAAdminRolesTest::RunTest(const FString& Parameters)
{
	EDAAdminRole R = EDAAdminRole::None;
	TestTrue(TEXT("gm"), DAAdmin::ParseRole(TEXT("GM"), R) && R == EDAAdminRole::GameMaster);
	TestTrue(TEXT("dev"), DAAdmin::ParseRole(TEXT("dev"), R) && R == EDAAdminRole::Developer);
	TestTrue(TEXT("number"), DAAdmin::ParseRole(TEXT("4"), R) && R == EDAAdminRole::Owner);
	TestFalse(TEXT("junk"), DAAdmin::ParseRole(TEXT("king"), R));
	TestTrue(TEXT("roles are ordered"), EDAAdminRole::Owner > EDAAdminRole::Developer && EDAAdminRole::Moderator > EDAAdminRole::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminPermissionTest, "DA.Admin.Roles.Permission", DAAdminTests::Flags)
bool FDAAdminPermissionTest::RunTest(const FString& Parameters)
{
	int32 Runs = 0;
	const FDAAdminRegistry Registry = DAAdminTests::MakeRegistry(EDAAdminRole::GameMaster, &Runs);
	TArray<FDAAdminCommandRule> Rules;

	FDAAdminContext Gm;
	Gm.Role = EDAAdminRole::GameMaster;
	FDAAdminResult Result = Registry.Execute(TEXT("probe hello"), Gm, Rules);
	TestTrue(TEXT("GM may run a GM command"), Result.bOk && Runs == 1);
	TestEqual(TEXT("args passed without the name"), Result.Message, FString(TEXT("hello")));

	FDAAdminContext Alias;
	Alias.Role = EDAAdminRole::Owner;
	TestTrue(TEXT("alias, any case"), Registry.Execute(TEXT("PR x"), Alias, Rules).bOk && Runs == 2);

	FDAAdminContext Mod;
	Mod.Role = EDAAdminRole::Moderator;
	Result = Registry.Execute(TEXT("probe"), Mod, Rules);
	TestFalse(TEXT("moderator refused"), Result.bOk);
	TestTrue(TEXT("staff are told the needed role"), Result.Message.Contains(TEXT("Game Master")));
	TestEqual(TEXT("handler not run"), Runs, 2);

	FDAAdminContext Player;
	Player.Role = EDAAdminRole::None;
	const FDAAdminResult Refused = Registry.Execute(TEXT("probe"), Player, Rules);
	const FDAAdminResult Unknown = Registry.Execute(TEXT("nosuch"), Player, Rules);
	TestFalse(TEXT("player refused"), Refused.bOk);
	TestEqual(TEXT("players cannot tell refused from unknown"),
		Refused.Message.Replace(TEXT("probe"), TEXT("X")), Unknown.Message.Replace(TEXT("nosuch"), TEXT("X")));

	// Designer rule lowers it to Moderator.
	FDAAdminCommandRule Lower;
	Lower.Command = TEXT("probe");
	Lower.MinRole = EDAAdminRole::Moderator;
	Rules.Add(Lower);
	TestTrue(TEXT("rule lowers the role"), Registry.Execute(TEXT("probe"), Mod, Rules).bOk && Runs == 3);

	// And a rule can switch it off even for the owner.
	Rules[0].bDisabled = true;
	TestFalse(TEXT("disabled for owner too"), Registry.Execute(TEXT("probe"), Alias, Rules).bOk);
	TestEqual(TEXT("handler not run when disabled"), Runs, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminNeedsCallerTest, "DA.Admin.Roles.NeedsCaller", DAAdminTests::Flags)
bool FDAAdminNeedsCallerTest::RunTest(const FString& Parameters)
{
	int32 Runs = 0;
	FDAAdminRegistry Registry;
	Registry.Register({TEXT("here"), {}, TEXT(""), TEXT("Needs a body."), TEXT("Test"), EDAAdminRole::Moderator, true,
		[&Runs](FDAAdminContext&) { ++Runs; return FDAAdminResult::Ok(TEXT("")); }});

	FDAAdminContext Console; // no Caller: the dedicated server's console
	Console.Role = EDAAdminRole::Owner;
	TestFalse(TEXT("console cannot run a body command"), Registry.Execute(TEXT("here"), Console, TArray<FDAAdminCommandRule>()).bOk);
	TestEqual(TEXT("not run"), Runs, 0);
	return true;
}

#endif
