// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Party chat end to end on plain data: party ids come from FDAPartyRoster the way UDAPartySubsystem's chat resolver
// hands them over (GetPartyOf(Key).Value), and FDAChatRouter decides who hears a /p line. No world or network needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Party", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Party;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Chat/DAChatRouter.h"
#include "Parties/DAPartyRoster.h"

namespace DAPartyChatTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr int64 Unix0 = 1800000000;

	/** Everyone online, standing together, with their party id read from the roster as the chat resolver does. */
	TArray<FDAChatParticipant> Online(const FDAPartyRoster& Roster, const TArray<const TCHAR*>& Names)
	{
		TArray<FDAChatParticipant> Out;
		for (const TCHAR* Name : Names)
		{
			FDAChatParticipant& P = Out.AddDefaulted_GetRef();
			P.Key = FDAPlayerKey(FString(Name));
			P.DisplayName = FString(Name);
			P.bHasLocation = true;
			P.PartyId = Roster.GetPartyOf(P.Key).Value;
		}
		return Out;
	}

	bool Hears(const FDAChatOutcome& Out, const TCHAR* Name)
	{
		return Out.Recipients.Contains(FDAPlayerKey(FString(Name)));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyChatRoutingTest, "DA.Gameplay.Party.Chat.Routing", DAPartyChatTests::TestFlags)
bool FDAPartyChatRoutingTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyChatTests;
	const FDAPartyRules Rules;
	FDAPartyRoster Roster;
	const FDAPlayerKey Ada(FString(TEXT("Ada"))), Bram(FString(TEXT("Bram"))), Cora(FString(TEXT("Cora"))), Dov(FString(TEXT("Dov"))),
		Eli(FString(TEXT("Eli")));
	Roster.Invite(Ada, Bram, 0.0, Rules);
	Roster.AcceptInvite(Bram, Ada, 0.0, Rules);
	Roster.Invite(Ada, Cora, 0.0, Rules);
	Roster.AcceptInvite(Cora, Ada, 0.0, Rules);
	Roster.Invite(Dov, Eli, 0.0, Rules);
	Roster.AcceptInvite(Eli, Dov, 0.0, Rules);

	FDAChatRouter Router;
	TArray<FDAChatParticipant> W = Online(Roster, {TEXT("Ada"), TEXT("Bram"), TEXT("Cora"), TEXT("Dov"), TEXT("Eli"), TEXT("Solo")});

	const FDAChatOutcome FromAda = Router.Route(W[0], EDAChatChannel::Party, TEXT("on me"), FString(), W, 1.0, Unix0);
	TestEqual(TEXT("Ada's line goes out"), FromAda.Result, EDAChatResult::Ok);
	TestTrue(TEXT("Bram hears"), Hears(FromAda, TEXT("Bram")));
	TestTrue(TEXT("Cora hears"), Hears(FromAda, TEXT("Cora")));
	TestFalse(TEXT("the other party doesn't"), Hears(FromAda, TEXT("Dov")) || Hears(FromAda, TEXT("Eli")));
	TestFalse(TEXT("nor someone in no party"), Hears(FromAda, TEXT("Solo")));

	const FDAChatOutcome FromDov = Router.Route(W[3], EDAChatChannel::Party, TEXT("pull"), FString(), W, 2.0, Unix0);
	TestTrue(TEXT("Eli hears Dov"), Hears(FromDov, TEXT("Eli")));
	TestFalse(TEXT("Ada doesn't hear Dov"), Hears(FromDov, TEXT("Ada")));

	TestEqual(TEXT("no party, no party chat"), Router.Route(W[5], EDAChatChannel::Party, TEXT("hello?"), FString(), W, 3.0, Unix0).Result,
		EDAChatResult::NotInParty);

	// Cora leaves: the next line is routed on the roster as it is now.
	Roster.Leave(Cora, 10.0, Rules);
	W = Online(Roster, {TEXT("Ada"), TEXT("Bram"), TEXT("Cora"), TEXT("Dov"), TEXT("Eli"), TEXT("Solo")});
	const FDAChatOutcome After = Router.Route(W[0], EDAChatChannel::Party, TEXT("bye Cora"), FString(), W, 11.0, Unix0);
	TestTrue(TEXT("Bram still hears"), Hears(After, TEXT("Bram")));
	TestFalse(TEXT("Cora no longer hears"), Hears(After, TEXT("Cora")));
	TestEqual(TEXT("Cora can't use party chat now"), Router.Route(W[2], EDAChatChannel::Party, TEXT("hm"), FString(), W, 12.0, Unix0).Result,
		EDAChatResult::NotInParty);

	// The party ending takes party chat away from both.
	Roster.Leave(Bram, 20.0, Rules);
	W = Online(Roster, {TEXT("Ada"), TEXT("Bram")});
	TestEqual(TEXT("Ada alone has no party chat"), Router.Route(W[0], EDAChatChannel::Party, TEXT("?"), FString(), W, 21.0, Unix0).Result,
		EDAChatResult::NotInParty);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
