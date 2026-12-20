// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Parties against the real infamy ledger and loot rules: partymates (and players grouped within the association
// grace) earn no infamy on each other and can't claim bounties on each other, strangers still do, and a killer's
// partymates share the exclusive loot window. Plain data only: no world, actor or network.
// Run: Window > Test Automation, filter "DA.Gameplay.Party", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Party;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DAInfamyLedger.h"
#include "Loot/DALootRules.h"
#include "Parties/DAPartyRoster.h"

namespace DAPartyInfamyTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAPlayerKey Key(const TCHAR* Name)
	{
		return FDAPlayerKey(FString(Name));
	}

	/** A strong player kills a much weaker one in the heartland: the textbook infamy case. */
	FDAKillReport Gank(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Time)
	{
		FDAKillReport Report;
		Report.Killer = Killer;
		Report.Victim = Victim;
		Report.ZoneTier = EDAZoneRiskTier::Safe;
		Report.bHasPowerGap = true;
		Report.KillerPower = 40.f;
		Report.VictimPower = 10.f;
		Report.Time = Time;
		return Report;
	}

	/** What UDAPartySubsystem hands infamy: the roster's association at the kill's time. */
	FDAPlayerAssociationQuery PartyQuery(const FDAPartyRoster& Roster, const double& Now)
	{
		return [&Roster, &Now](const FDAPlayerKey& A, const FDAPlayerKey& B) { return Roster.AreAssociated(A, B, Now); };
	}

	void MakeParty(FDAPartyRoster& Roster, const FDAPlayerKey& Leader, const FDAPlayerKey& Member, const FDAPartyRules& R, double Now)
	{
		Roster.Invite(Leader, Member, Now, R);
		Roster.AcceptInvite(Member, Leader, Now, R);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyInfamyNoInfamyTest, "DA.Gameplay.Party.Infamy.NoInfamyBetweenMembers", DAPartyInfamyTests::TestFlags)
bool FDAPartyInfamyNoInfamyTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyInfamyTests;
	const FDAInfamyRules Rules;
	const FDAPvPSeasonModifiers Season;
	const FDAPartyRules PartyRules;
	FDAPartyRoster Roster;
	double Now = 100.0;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), Z = Key(TEXT("Z"));
	MakeParty(Roster, A, B, PartyRules, Now);

	FDAInfamyLedger Ledger;
	const FDAKillResolution Stranger = Ledger.ResolveKill(Gank(A, Z, Now), Rules, Season, PartyQuery(Roster, Now));
	TestTrue(TEXT("killing a weaker stranger still costs infamy"), Stranger.InfamyGained > 0.f);

	FDAInfamyLedger Fresh;
	const FDAKillResolution Mate = Fresh.ResolveKill(Gank(A, B, Now), Rules, Season, PartyQuery(Roster, Now));
	TestEqual(TEXT("no infamy for a partymate (friendly fire was allowed somewhere)"), Mate.InfamyGained, 0.f);

	// Left the party a minute ago: still inside the grace.
	Roster.Leave(B, Now, PartyRules);
	Now += 60.0;
	FDAInfamyLedger AfterLeaving;
	const FDAKillResolution Recent = AfterLeaving.ResolveKill(Gank(A, B, Now), Rules, Season, PartyQuery(Roster, Now));
	TestEqual(TEXT("no infamy inside the grace"), Recent.InfamyGained, 0.f);

	Now += static_cast<double>(PartyRules.AssociationGraceSeconds);
	FDAInfamyLedger Later;
	const FDAKillResolution Old = Later.ResolveKill(Gank(A, B, Now), Rules, Season, PartyQuery(Roster, Now));
	TestTrue(TEXT("infamy again once the grace is over"), Old.InfamyGained > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyInfamyBountyTest, "DA.Gameplay.Party.Infamy.NoBountyClaimsOnMembers", DAPartyInfamyTests::TestFlags)
bool FDAPartyInfamyBountyTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyInfamyTests;
	const FDAInfamyRules Rules;
	const FDAPvPSeasonModifiers Season;
	const FDAPartyRules PartyRules;
	FDAPartyRoster Roster;
	double Now = 100.0;
	const FDAPlayerKey Target = Key(TEXT("Target")), Mate = Key(TEXT("Mate")), Hunter = Key(TEXT("Hunter")), Funder = Key(TEXT("Funder"));

	FDAInfamyLedger Ledger;
	const int64 Id = Ledger.AddPlayerBounty(Funder, Target, 100, Now, Rules);
	TestTrue(TEXT("bounty up"), Id != 0);

	// The target groups with a friend so the friend can cash in: refused.
	MakeParty(Roster, Target, Mate, PartyRules, Now);
	const FDABounty* Bounty = Ledger.Board.Find(Id);
	TestTrue(TEXT("bounty found"), Bounty != nullptr);
	if (Bounty)
	{
		TestEqual(TEXT("partymate can't claim"), Ledger.CheckClaim(*Bounty, Mate, Now, Rules, PartyQuery(Roster, Now)), EDABountyClaimBlock::Associated);
	}
	// Leaving first doesn't help: the grace still links them.
	Roster.Leave(Mate, Now, PartyRules);
	Now += 30.0;
	const FDAKillResolution Exploit = Ledger.ResolveKill(Gank(Mate, Target, Now), Rules, Season, PartyQuery(Roster, Now));
	TestEqual(TEXT("leave-and-kill claims nothing"), Exploit.Claims.Num(), 0);
	TestTrue(TEXT("blocked as associated"), Exploit.Blocked.Num() == 1 && Exploit.Blocked[0].Reason == EDABountyClaimBlock::Associated);
	TestTrue(TEXT("bounty still up"), Ledger.Board.Find(Id) != nullptr);

	// A stranger collects it.
	Now += 30.0;
	const FDAKillResolution Fair = Ledger.ResolveKill(Gank(Hunter, Target, Now), Rules, Season, PartyQuery(Roster, Now));
	TestEqual(TEXT("stranger claims"), Fair.Claims.Num(), 1);

	// The funder's party can't claim the funder's own bounty either.
	FDAInfamyLedger Second;
	const int64 Id2 = Second.AddPlayerBounty(Funder, Target, 100, Now, Rules);
	FDAPartyRoster Funders;
	MakeParty(Funders, Funder, Hunter, PartyRules, Now);
	const FDABounty* Bounty2 = Second.Board.Find(Id2);
	if (Bounty2)
	{
		TestEqual(TEXT("funder's partymate can't claim"), Second.CheckClaim(*Bounty2, Hunter, Now, Rules, PartyQuery(Funders, Now)),
			EDABountyClaimBlock::Associated);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyLootAccessTest, "DA.Gameplay.Party.LootAccess", DAPartyInfamyTests::TestFlags)
bool FDAPartyLootAccessTest::RunTest(const FString& Parameters)
{
	FDALootAccessContext Context;
	Context.bContainerExists = true;
	Context.bLooterHasBody = true;
	Context.bLooterAlive = true;
	Context.DistanceSquared = 100.0;
	Context.MaxRange = 300.0;
	Context.Now = 10.0;
	Context.ExclusiveUntil = 60.0;

	TestEqual(TEXT("stranger waits"), FDALootRules::CheckAccess(Context), EDALootResult::NotAllowedYet);
	Context.bLooterSharesKillerWindow = true;
	TestEqual(TEXT("killer's partymate loots during the window"), FDALootRules::CheckAccess(Context), EDALootResult::Success);
	Context.DistanceSquared = 1.0e9;
	TestEqual(TEXT("still has to be in range"), FDALootRules::CheckAccess(Context), EDALootResult::OutOfRange);
	Context.DistanceSquared = 100.0;
	Context.bLooterAlive = false;
	TestEqual(TEXT("and alive"), FDALootRules::CheckAccess(Context), EDALootResult::LooterDead);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
