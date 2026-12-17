// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the bounty board summary a client is allowed to see: sums per online target, no funder names,
// the viewer's own total hidden, stable order and a row cap. Plain data only; no world or network.
// Run: Window > Test Automation, filter "DA.Gameplay.BountyListing", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.BountyListing;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DABountyListingTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DABountyBoard.h"
#include "Infamy/DABountyListing.h"

namespace DABountyListingTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAPlayerKey Key(const TCHAR* Name) { return FDAPlayerKey(FString(Name)); }

	bool AllOnline(const FDAPlayerKey&) { return true; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABountyListingSumTest, "DA.Gameplay.BountyListing.SumsPerTargetAndHidesViewerTotal", DABountyListingTests::TestFlags)
bool FDABountyListingSumTest::RunTest(const FString& Parameters)
{
	FDABountyBoard Board;
	const FDAPlayerKey Me = DABountyListingTests::Key(TEXT("Me"));
	const FDAPlayerKey Bob = DABountyListingTests::Key(TEXT("Bob"));
	const FDAPlayerKey Cat = DABountyListingTests::Key(TEXT("Cat"));
	Board.AddPlayerBounty(Me, Bob, 100, 0.0, 0.0);
	Board.AddPlayerBounty(Cat, Bob, 50, 0.0, 0.0);
	Board.PostOrRaiseSystemBounty(Bob, EDAInfamyTier::Wanted, 25, 0.0);
	Board.AddPlayerBounty(Bob, Me, 999, 0.0, 0.0);
	Board.AddPlayerBounty(Bob, Cat, 10, 0.0, 0.0);

	const TArray<FDABountyTargetSummary> Rows = DABountyListing::Summarize(Board, Me, DABountyListingTests::AllOnline);
	if (!TestEqual(TEXT("three targets"), Rows.Num(), 3))
	{
		return false;
	}
	TestEqual(TEXT("highest reward first"), Rows[0].Target.ToString(), FString(TEXT("Bob")));
	TestEqual(TEXT("sums escrow and minted"), Rows[0].TotalReward, static_cast<int64>(175));
	TestEqual(TEXT("counts separate bounties"), Rows[0].BountyCount, 3);
	TestTrue(TEXT("viewer funded one of Bob's"), Rows[0].bFundedByViewer);
	TestEqual(TEXT("Cat second"), Rows[1].Target.ToString(), FString(TEXT("Cat")));
	TestFalse(TEXT("viewer did not fund Cat's"), Rows[1].bFundedByViewer);
	TestTrue(TEXT("viewer row sorts last"), Rows[2].bIsViewer);
	TestEqual(TEXT("viewer's own total is hidden"), Rows[2].TotalReward, static_cast<int64>(0));
	TestEqual(TEXT("but the viewer still sees something is there"), Rows[2].BountyCount, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABountyListingOnlineTest, "DA.Gameplay.BountyListing.OnlyOnlineTargetsAndRowCap", DABountyListingTests::TestFlags)
bool FDABountyListingOnlineTest::RunTest(const FString& Parameters)
{
	FDABountyBoard Board;
	const FDAPlayerKey Me = DABountyListingTests::Key(TEXT("Me"));
	const FDAPlayerKey Offline = DABountyListingTests::Key(TEXT("Offline"));
	Board.AddPlayerBounty(Me, Offline, 100, 0.0, 0.0);

	TArray<FDABountyTargetSummary> Rows = DABountyListing::Summarize(Board, Me, [&](const FDAPlayerKey& K) { return K != Offline; });
	TestEqual(TEXT("offline targets are left out"), Rows.Num(), 0);

	for (int32 i = 0; i < DABountyListing::MaxRows + 10; ++i)
	{
		Board.AddPlayerBounty(Me, DABountyListingTests::Key(*FString::Printf(TEXT("T%03d"), i)), 10 + i, 0.0, 0.0);
	}
	Rows = DABountyListing::Summarize(Board, Me, DABountyListingTests::AllOnline);
	TestEqual(TEXT("rows are capped"), Rows.Num(), DABountyListing::MaxRows);
	TestTrue(TEXT("order is by reward, highest first"), Rows[0].TotalReward >= Rows[1].TotalReward);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
