// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the party frame's pure helpers. No world or widget is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Party", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Party;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIPartyLogic.h"

namespace DAUIPartyTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAPartyMemberView Member(const TCHAR* Key, const TCHAR* Name, bool bLeader = false, bool bOnline = true)
	{
		FDAPartyMemberView View;
		View.PlayerKey = FString(Key);
		View.DisplayName = FString(Name);
		View.bLeader = bLeader;
		View.bOnline = bOnline;
		return View;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIPartyRowsTest, "DA.Gameplay.Party.Frame.Rows", DAUIPartyTests::TestFlags)
bool FDAUIPartyRowsTest::RunTest(const FString& Parameters)
{
	using namespace DAUIPartyTests;
	const TArray<FDAPartyMemberView> Members = {
		Member(TEXT("me"), TEXT("Me")),
		Member(TEXT("b"), TEXT("Bram")),
		Member(TEXT("c"), TEXT(""), false, false),
		Member(TEXT("lead"), TEXT("Lys"), true),
		Member(TEXT("d"), TEXT("")),
	};
	const TArray<DAUIPartyLogic::FRow> Rows = DAUIPartyLogic::BuildRows(Members, TEXT("me"));
	TestEqual(TEXT("everyone but me"), Rows.Num(), 4);
	TestEqual(TEXT("leader on top"), Rows[0].Label, "Lys");
	TestTrue(TEXT("leader flagged"), Rows[0].bLeader);
	TestEqual(TEXT("then join order"), Rows[1].Label, "Bram");
	TestEqual(TEXT("offline with no name"), Rows[2].Label, "Away");
	TestFalse(TEXT("offline flagged"), Rows[2].bOnline);
	TestEqual(TEXT("online with no name"), Rows[3].Label, "Adventurer");

	TestEqual(TEXT("not in a party"), DAUIPartyLogic::BuildRows({}, TEXT("me")).Num(), 0);
	TestEqual(TEXT("only me"), DAUIPartyLogic::BuildRows({Member(TEXT("me"), TEXT("Me"), true)}, TEXT("me")).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIPartyInviteTest, "DA.Gameplay.Party.Frame.Invite", DAUIPartyTests::TestFlags)
bool FDAUIPartyInviteTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("rounds up"), DAUIPartyLogic::SecondsLeft(100.2, 50.0), 51);
	TestEqual(TEXT("exact"), DAUIPartyLogic::SecondsLeft(100.0, 40.0), 60);
	TestEqual(TEXT("expired"), DAUIPartyLogic::SecondsLeft(10.0, 50.0), 0);
	TestEqual(TEXT("NaN"), DAUIPartyLogic::SecondsLeft(NAN, 50.0), 0);

	FDAPartyInviteView Invite;
	TestEqual(TEXT("no name"), DAUIPartyLogic::InviterLabel(Invite), "Someone");
	Invite.InviterName = TEXT("Lys");
	TestEqual(TEXT("name"), DAUIPartyLogic::InviterLabel(Invite), "Lys");
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
