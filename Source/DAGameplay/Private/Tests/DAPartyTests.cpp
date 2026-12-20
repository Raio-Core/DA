// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for parties: invites, joining, leaving, kicks, leadership, offline clean-up, friendly fire, infamy
// association, shared kill credit and the loot window. Everything here is plain data (FDAPartyRoster): no world,
// actor or network is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Party", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Party;Quit" -unattended -nullrhi -nosound
//
// Helpers live in DAPartyTests and are pulled in only inside each test body, so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Parties/DAPartyRoster.h"

namespace DAPartyTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr double T0 = 1000.0;

	FDAPlayerKey Key(const TCHAR* Name)
	{
		return FDAPlayerKey(FString(Name));
	}

	/** Default rules, spelled out so a change to the defaults shows up as a test change. */
	FDAPartyRules Rules()
	{
		FDAPartyRules R;
		R.MaxMembers = 5;
		R.InviteLifetimeSeconds = 60.f;
		R.MaxOpenInvitesPerPlayer = 5;
		R.bMembersCanInvite = false;
		R.bAllowFriendlyFire = false;
		R.FriendlyFireZoneTiers.Reset();
		R.KillCreditRange = 6000.f;
		R.bShareKillerLootWindow = true;
		R.AssociationGraceSeconds = 600.f;
		R.OfflineRemovalSeconds = 300.f;
		R.LeaderHandoverSeconds = 60.f;
		return R;
	}

	/** Leader invites each of Others, who accept in order. Returns the party. */
	FDAPartyId MakeParty(FDAPartyRoster& Roster, const FDAPlayerKey& Leader, const TArray<FDAPlayerKey>& Others, const FDAPartyRules& R, double Now = T0)
	{
		FDAPartyId Id;
		for (const FDAPlayerKey& Other : Others)
		{
			Roster.Invite(Leader, Other, Now, R);
			Roster.AcceptInvite(Other, Leader, Now, R, &Id);
		}
		return Id;
	}

	int32 CountEvents(const TArray<FDAPartyEvent>& Events, EDAPartyEventType Type)
	{
		int32 Count = 0;
		for (const FDAPartyEvent& Event : Events)
		{
			Count += Event.Type == Type ? 1 : 0;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyRulesValidateTest, "DA.Gameplay.Party.RulesValidate", DAPartyTests::TestFlags)
bool FDAPartyRulesValidateTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	FString Error;
	TestTrue(TEXT("defaults are valid"), FDAPartyRules().Validate(Error));
	TestTrue(TEXT("spelled-out defaults are valid"), Rules().Validate(Error));

	FDAPartyRules R = Rules();
	R.MaxMembers = 1;
	TestFalse(TEXT("a party of one is refused"), R.Validate(Error));
	R = Rules();
	R.InviteLifetimeSeconds = 1.f;
	TestFalse(TEXT("too-short invites are refused"), R.Validate(Error));
	R = Rules();
	R.KillCreditRange = -1.f;
	TestFalse(TEXT("negative range is refused"), R.Validate(Error));
	R = Rules();
	R.AssociationGraceSeconds = std::numeric_limits<float>::quiet_NaN();
	TestFalse(TEXT("NaN grace is refused"), R.Validate(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyFormTest, "DA.Gameplay.Party.Form", DAPartyTests::TestFlags)
bool FDAPartyFormTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	const FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B"));

	TestEqual(TEXT("solo player can invite"), Roster.Invite(A, B, T0, R), EDAPartyResult::Ok);
	TestFalse(TEXT("no party exists until the invite is accepted"), Roster.GetPartyOf(A).IsValid());
	TestEqual(TEXT("one open invite"), Roster.GetInvitesFor(B, T0).Num(), 1);

	FDAPartyId Id;
	TestEqual(TEXT("accept"), Roster.AcceptInvite(B, A, T0 + 1.0, R, &Id), EDAPartyResult::Ok);
	TestTrue(TEXT("party formed"), Id.IsValid());
	TestEqual(TEXT("inviter is in it"), Roster.GetPartyOf(A), Id);
	TestEqual(TEXT("invitee is in it"), Roster.GetPartyOf(B), Id);
	TestTrue(TEXT("inviter leads"), Roster.IsLeader(A));
	TestFalse(TEXT("invitee does not lead"), Roster.IsLeader(B));
	TestTrue(TEXT("same party"), Roster.AreInSameParty(A, B));
	TestFalse(TEXT("nobody is in a party with themselves"), Roster.AreInSameParty(A, A));
	TestEqual(TEXT("invite used up"), Roster.GetInvitesFor(B, T0).Num(), 0);

	const TArray<FDAPartyEvent> Events = Roster.TakeEvents();
	TestEqual(TEXT("invite, formed, joined"), Events.Num(), 3);
	TestEqual(TEXT("formed once"), CountEvents(Events, EDAPartyEventType::Formed), 1);
	TestEqual(TEXT("joined once"), CountEvents(Events, EDAPartyEventType::Joined), 1);
	TestEqual(TEXT("events are taken"), Roster.TakeEvents().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyInviteRulesTest, "DA.Gameplay.Party.InviteRules", DAPartyTests::TestFlags)
bool FDAPartyInviteRulesTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), C = Key(TEXT("C")), D = Key(TEXT("D"));

	TestEqual(TEXT("self"), Roster.Invite(A, A, T0, R), EDAPartyResult::CannotTargetSelf);
	TestEqual(TEXT("empty key"), Roster.Invite(A, FDAPlayerKey(), T0, R), EDAPartyResult::InvalidPlayer);

	MakeParty(Roster, A, {B}, R);
	TestEqual(TEXT("member can't invite by default"), Roster.Invite(B, C, T0, R), EDAPartyResult::NotLeader);
	TestEqual(TEXT("can't invite someone already grouped"), Roster.Invite(C, B, T0, R), EDAPartyResult::TargetInParty);
	R.bMembersCanInvite = true;
	TestEqual(TEXT("member can invite when the rules allow"), Roster.Invite(B, C, T0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("accepting a member's invite joins their party"), Roster.AcceptInvite(C, B, T0, R), EDAPartyResult::Ok);
	TestTrue(TEXT("C with A"), Roster.AreInSameParty(A, C));
	R.bMembersCanInvite = false;

	TestEqual(TEXT("no invite to answer"), Roster.AcceptInvite(D, A, T0, R), EDAPartyResult::NoInvite);
	TestEqual(TEXT("decline with nothing open"), Roster.DeclineInvite(D, A), EDAPartyResult::NoInvite);

	// Expiry and refresh.
	TestEqual(TEXT("invite D"), Roster.Invite(A, D, T0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("re-invite refreshes"), Roster.Invite(A, D, T0 + 50.0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("still one invite"), Roster.Invites.Num(), 1);
	TestEqual(TEXT("still open past the first expiry"), Roster.GetInvitesFor(D, T0 + 70.0).Num(), 1);
	TestEqual(TEXT("expired invite can't be accepted"), Roster.AcceptInvite(D, A, T0 + 111.0, R), EDAPartyResult::NoInvite);
	Roster.TakeEvents();
	Roster.Expire(T0 + 111.0);
	TestEqual(TEXT("expiry drops it"), Roster.Invites.Num(), 0);
	TestEqual(TEXT("expiry is reported"), CountEvents(Roster.TakeEvents(), EDAPartyEventType::InviteExpired), 1);

	// Declining.
	Roster.Invite(A, D, T0 + 200.0, R);
	TestEqual(TEXT("decline"), Roster.DeclineInvite(D, A), EDAPartyResult::Ok);
	TestEqual(TEXT("declined invite is gone"), Roster.AcceptInvite(D, A, T0 + 200.0, R), EDAPartyResult::NoInvite);

	// Flood cap on one invitee.
	FDAPartyRoster Fresh;
	R.MaxOpenInvitesPerPlayer = 2;
	TestEqual(TEXT("first"), Fresh.Invite(Key(TEXT("X1")), D, T0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("second"), Fresh.Invite(Key(TEXT("X2")), D, T0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("third is refused"), Fresh.Invite(Key(TEXT("X3")), D, T0, R), EDAPartyResult::TooManyInvites);
	TestEqual(TEXT("refreshing an existing one is fine"), Fresh.Invite(Key(TEXT("X1")), D, T0, R), EDAPartyResult::Ok);
	FDAPartyId Joined;
	TestEqual(TEXT("accept one"), Fresh.AcceptInvite(D, Key(TEXT("X2")), T0, R, &Joined), EDAPartyResult::Ok);
	TestEqual(TEXT("joining drops the other invites"), Fresh.Invites.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartySizeCapTest, "DA.Gameplay.Party.SizeCap", DAPartyTests::TestFlags)
bool FDAPartySizeCapTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	FDAPartyRules R = Rules();
	R.MaxMembers = 3;
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), C = Key(TEXT("C")), D = Key(TEXT("D")), E = Key(TEXT("E"));

	MakeParty(Roster, A, {B}, R);
	// Two invites out while there is room for one.
	TestEqual(TEXT("invite C"), Roster.Invite(A, C, T0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("invite D"), Roster.Invite(A, D, T0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("C fills the party"), Roster.AcceptInvite(C, A, T0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("D finds it full"), Roster.AcceptInvite(D, A, T0, R), EDAPartyResult::PartyFull);
	TestFalse(TEXT("D stays out"), Roster.GetPartyOf(D).IsValid());
	TestEqual(TEXT("a full party can't invite"), Roster.Invite(A, E, T0, R), EDAPartyResult::PartyFull);
	TestEqual(TEXT("three members"), Roster.FindPartyOf(A)->Members.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyStaleInviteTest, "DA.Gameplay.Party.StaleInvite", DAPartyTests::TestFlags)
bool FDAPartyStaleInviteTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	const FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), C = Key(TEXT("C")), D = Key(TEXT("D"));

	// B asks D while solo, then joins A's party as a member: B's old invite must not let D in.
	Roster.Invite(B, D, T0, R);
	MakeParty(Roster, A, {B}, R);
	TestEqual(TEXT("stale invite is refused"), Roster.AcceptInvite(D, B, T0, R), EDAPartyResult::NoInvite);
	TestFalse(TEXT("D not in"), Roster.GetPartyOf(D).IsValid());

	// A asks C, then hands the lead to B: A's invite no longer stands.
	Roster.Invite(A, C, T0, R);
	TestEqual(TEXT("hand over"), Roster.TransferLeadership(A, B), EDAPartyResult::Ok);
	TestEqual(TEXT("old leader's invite is void"), Roster.AcceptInvite(C, A, T0, R), EDAPartyResult::NoInvite);

	// Joining one party drops every other invite, so a second accept finds nothing to answer.
	FDAPartyRoster Other;
	const FDAPlayerKey X = Key(TEXT("X")), Y = Key(TEXT("Y"));
	Other.Invite(X, D, T0, R);
	MakeParty(Other, Y, {D}, R);
	TestEqual(TEXT("other invites gone once grouped"), Other.AcceptInvite(D, X, T0, R), EDAPartyResult::NoInvite);
	TestEqual(TEXT("D stays with Y"), Other.GetPartyOf(D), Other.GetPartyOf(Y));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyLeaveTest, "DA.Gameplay.Party.Leave", DAPartyTests::TestFlags)
bool FDAPartyLeaveTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	const FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), C = Key(TEXT("C"));

	TestEqual(TEXT("not in a party"), Roster.Leave(A, T0, R), EDAPartyResult::NotInParty);

	const FDAPartyId Id = MakeParty(Roster, A, {B, C}, R);
	Roster.TakeEvents();

	// The leader leaves: the longest-serving member (B joined before C) takes over.
	TestEqual(TEXT("leader leaves"), Roster.Leave(A, T0 + 10.0, R), EDAPartyResult::Ok);
	TestFalse(TEXT("A is out"), Roster.GetPartyOf(A).IsValid());
	TestTrue(TEXT("B leads now"), Roster.IsLeader(B));
	TestEqual(TEXT("party lives on"), Roster.GetPartyOf(C), Id);
	TArray<FDAPartyEvent> Events = Roster.TakeEvents();
	if (TestEqual(TEXT("left and leader changed"), Events.Num(), 2))
	{
		TestEqual(TEXT("left first"), Events[0].Type, EDAPartyEventType::Left);
		TestEqual(TEXT("then leader changed"), Events[1].Type, EDAPartyEventType::LeaderChanged);
		TestTrue(TEXT("new leader named"), Events[1].Player == B);
	}

	// Two become one: the party ends.
	TestEqual(TEXT("C leaves"), Roster.Leave(C, T0 + 20.0, R), EDAPartyResult::Ok);
	TestFalse(TEXT("party gone"), Roster.FindParty(Id) != nullptr);
	TestFalse(TEXT("B is out too"), Roster.GetPartyOf(B).IsValid());
	TestEqual(TEXT("no memberships left"), Roster.MemberOf.Num(), 0);
	Events = Roster.TakeEvents();
	if (TestEqual(TEXT("left then disbanded"), Events.Num(), 2))
	{
		TestEqual(TEXT("disbanded last"), Events.Last().Type, EDAPartyEventType::Disbanded);
		TestTrue(TEXT("the one left behind is named"), Events.Last().Player == B);
	}

	// A leaving leader passes over an offline member to the next one who is online.
	FDAPartyRoster Away;
	const FDAPlayerKey D = Key(TEXT("D"));
	MakeParty(Away, A, {B, C, D}, R);
	TSet<FDAPlayerKey> Online;
	Online.Add(A);
	Online.Add(C);
	Online.Add(D);
	Away.UpdatePresence(Online, T0 + 1.0, R);
	TestEqual(TEXT("leader leaves"), Away.Leave(A, T0 + 2.0, R), EDAPartyResult::Ok);
	TestTrue(TEXT("C, the longest-serving online member, leads"), Away.IsLeader(C));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyKickTest, "DA.Gameplay.Party.Kick", DAPartyTests::TestFlags)
bool FDAPartyKickTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	const FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), C = Key(TEXT("C")), Z = Key(TEXT("Z"));

	MakeParty(Roster, A, {B, C}, R);
	TestEqual(TEXT("member can't kick"), Roster.Kick(B, C, T0, R), EDAPartyResult::NotLeader);
	TestEqual(TEXT("leader can't kick themselves"), Roster.Kick(A, A, T0, R), EDAPartyResult::CannotTargetSelf);
	TestEqual(TEXT("outsider can't be kicked"), Roster.Kick(A, Z, T0, R), EDAPartyResult::NotAMember);
	TestEqual(TEXT("outsider can't kick"), Roster.Kick(Z, A, T0, R), EDAPartyResult::NotInParty);
	TestEqual(TEXT("empty key"), Roster.Kick(A, FDAPlayerKey(), T0, R), EDAPartyResult::InvalidPlayer);
	Roster.TakeEvents();

	TestEqual(TEXT("leader kicks C"), Roster.Kick(A, C, T0, R), EDAPartyResult::Ok);
	TestFalse(TEXT("C is out"), Roster.GetPartyOf(C).IsValid());
	const TArray<FDAPartyEvent> Events = Roster.TakeEvents();
	if (TestEqual(TEXT("one event"), Events.Num(), 1))
	{
		TestEqual(TEXT("kicked"), Events[0].Type, EDAPartyEventType::Kicked);
		TestTrue(TEXT("by the leader"), Events[0].Other == A);
	}

	TestEqual(TEXT("kicking the last member ends it"), Roster.Kick(A, B, T0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("no parties"), Roster.Parties.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyLeadershipTest, "DA.Gameplay.Party.Leadership", DAPartyTests::TestFlags)
bool FDAPartyLeadershipTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	const FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), C = Key(TEXT("C")), Z = Key(TEXT("Z"));

	MakeParty(Roster, A, {B, C}, R);
	TestEqual(TEXT("member can't hand over"), Roster.TransferLeadership(B, C), EDAPartyResult::NotLeader);
	TestEqual(TEXT("to self"), Roster.TransferLeadership(A, A), EDAPartyResult::CannotTargetSelf);
	TestEqual(TEXT("to outsider"), Roster.TransferLeadership(A, Z), EDAPartyResult::NotAMember);
	TestEqual(TEXT("from outsider"), Roster.TransferLeadership(Z, A), EDAPartyResult::NotInParty);
	TestEqual(TEXT("hand to C"), Roster.TransferLeadership(A, C), EDAPartyResult::Ok);
	TestTrue(TEXT("C leads"), Roster.IsLeader(C));
	TestFalse(TEXT("A doesn't"), Roster.IsLeader(A));
	TestEqual(TEXT("A can no longer kick"), Roster.Kick(A, B, T0, R), EDAPartyResult::NotLeader);

	TestEqual(TEXT("member can't disband"), Roster.Disband(A, T0, R), EDAPartyResult::NotLeader);
	Roster.TakeEvents();
	TestEqual(TEXT("leader disbands"), Roster.Disband(C, T0, R), EDAPartyResult::Ok);
	TestEqual(TEXT("nobody grouped"), Roster.MemberOf.Num(), 0);
	TestEqual(TEXT("one disband event"), CountEvents(Roster.TakeEvents(), EDAPartyEventType::Disbanded), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyPresenceTest, "DA.Gameplay.Party.Presence", DAPartyTests::TestFlags)
bool FDAPartyPresenceTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	const FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), C = Key(TEXT("C"));
	MakeParty(Roster, A, {B, C}, R);
	Roster.TakeEvents();

	TSet<FDAPlayerKey> Online;
	Online.Add(B);
	Online.Add(C);

	// The leader drops. Not long enough yet.
	Roster.UpdatePresence(Online, T0, R);
	Roster.UpdatePresence(Online, T0 + 30.0, R);
	TestTrue(TEXT("A still leads at 30s"), Roster.IsLeader(A));
	Roster.UpdatePresence(Online, T0 + 61.0, R);
	TestTrue(TEXT("B takes over after the handover time"), Roster.IsLeader(B));
	TestTrue(TEXT("A is still a member"), Roster.AreInSameParty(A, B));

	// A comes back for a moment, then drops again: the offline clock restarts.
	TSet<FDAPlayerKey> All = Online;
	All.Add(A);
	Roster.UpdatePresence(All, T0 + 100.0, R);
	Roster.UpdatePresence(Online, T0 + 200.0, R);
	Roster.UpdatePresence(Online, T0 + 450.0, R);
	TestTrue(TEXT("A kept at 250s offline"), Roster.AreInSameParty(A, B));
	Roster.UpdatePresence(Online, T0 + 501.0, R);
	TestFalse(TEXT("A removed after 300s offline"), Roster.GetPartyOf(A).IsValid());
	TestEqual(TEXT("removal reported"), CountEvents(Roster.TakeEvents(), EDAPartyEventType::RemovedOffline), 1);

	// Everyone away: no handover to an offline member, and the party ends once removals leave one.
	FDAPartyRules Keep = R;
	Keep.OfflineRemovalSeconds = 0.f;
	FDAPartyRoster Away;
	MakeParty(Away, A, {B}, Keep);
	TSet<FDAPlayerKey> Nobody;
	Away.UpdatePresence(Nobody, T0, Keep);
	Away.UpdatePresence(Nobody, T0 + 10000.0, Keep);
	TestTrue(TEXT("offline members kept when removal is off"), Away.AreInSameParty(A, B));
	TestTrue(TEXT("no handover to someone offline"), Away.IsLeader(A));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyFriendlyFireTest, "DA.Gameplay.Party.FriendlyFire", DAPartyTests::TestFlags)
bool FDAPartyFriendlyFireTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), Z = Key(TEXT("Z"));
	MakeParty(Roster, A, {B}, R);

	TestTrue(TEXT("partymates blocked in the heartland"), Roster.ShouldBlockDamage(A, B, EDAZoneRiskTier::Safe, R));
	TestTrue(TEXT("and in the wilds by default"), Roster.ShouldBlockDamage(B, A, EDAZoneRiskTier::Full, R));
	TestFalse(TEXT("strangers are never blocked by parties"), Roster.ShouldBlockDamage(A, Z, EDAZoneRiskTier::Safe, R));
	TestFalse(TEXT("hurting yourself is not a party matter"), Roster.ShouldBlockDamage(A, A, EDAZoneRiskTier::Safe, R));

	R.FriendlyFireZoneTiers.Add(EDAZoneRiskTier::Full);
	TestFalse(TEXT("a zone tier can allow it"), Roster.ShouldBlockDamage(A, B, EDAZoneRiskTier::Full, R));
	TestTrue(TEXT("only that tier"), Roster.ShouldBlockDamage(A, B, EDAZoneRiskTier::Partial, R));

	R.FriendlyFireZoneTiers.Reset();
	R.bAllowFriendlyFire = true;
	TestFalse(TEXT("the global rule allows it everywhere"), Roster.ShouldBlockDamage(A, B, EDAZoneRiskTier::Safe, R));

	R.bAllowFriendlyFire = false;
	Roster.Leave(B, T0, R);
	TestFalse(TEXT("ex-members can fight (infamy still applies)"), Roster.ShouldBlockDamage(A, B, EDAZoneRiskTier::Safe, R));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyAssociationTest, "DA.Gameplay.Party.Association", DAPartyTests::TestFlags)
bool FDAPartyAssociationTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	const FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), C = Key(TEXT("C")), Z = Key(TEXT("Z"));
	MakeParty(Roster, A, {B, C}, R);

	TestTrue(TEXT("members are associated"), Roster.AreAssociated(A, B, T0));
	TestFalse(TEXT("strangers are not"), Roster.AreAssociated(A, Z, T0));
	TestFalse(TEXT("nobody with themselves"), Roster.AreAssociated(A, A, T0));
	TestEqual(TEXT("pair key is order-free"), FDAPartyRoster::PairKey(A, B), FDAPartyRoster::PairKey(B, A));

	// Leave, kill, regroup is the exploit: the grace keeps them associated.
	Roster.Leave(C, T0 + 10.0, R);
	TestFalse(TEXT("C left"), Roster.AreInSameParty(A, C));
	TestTrue(TEXT("still associated inside the grace"), Roster.AreAssociated(A, C, T0 + 300.0));
	TestTrue(TEXT("with B too"), Roster.AreAssociated(B, C, T0 + 300.0));
	TestFalse(TEXT("free after the grace"), Roster.AreAssociated(A, C, T0 + 611.0));
	Roster.Expire(T0 + 611.0);
	TestFalse(TEXT("memory of A and C cleaned up"), Roster.RecentlyGroupedUntil.Contains(FDAPartyRoster::PairKey(A, C)));

	// Ending the party remembers everyone with everyone.
	Roster.Disband(A, T0 + 700.0, R);
	TestTrue(TEXT("disbanded pair still associated"), Roster.AreAssociated(A, B, T0 + 800.0));

	FDAPartyRules NoGrace = R;
	NoGrace.AssociationGraceSeconds = 0.f;
	FDAPartyRoster Quick;
	MakeParty(Quick, A, {B}, NoGrace);
	Quick.Leave(B, T0, NoGrace);
	TestFalse(TEXT("no grace means no memory"), Quick.AreAssociated(A, B, T0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartySharedCreditTest, "DA.Gameplay.Party.SharedCredit", DAPartyTests::TestFlags)
bool FDAPartySharedCreditTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), C = Key(TEXT("C")), D = Key(TEXT("D"));
	const FDAPlayerKey X = Key(TEXT("X")), Y = Key(TEXT("Y")), Solo = Key(TEXT("Solo"));
	MakeParty(Roster, A, {B, C, D}, R);
	MakeParty(Roster, X, {Y}, R);

	// D is far away (or dead): the subsystem's check says no.
	auto Eligible = [&D](const FDAPlayerKey& Player) { return Player != D; };

	TArray<FDAPlayerKey> Extra = Roster.GetSharedCredit({A, Solo}, Eligible, R);
	TestEqual(TEXT("B and C share A's kill"), Extra.Num(), 2);
	TestTrue(TEXT("B"), Extra.Contains(B));
	TestTrue(TEXT("C"), Extra.Contains(C));
	TestFalse(TEXT("not the far member"), Extra.Contains(D));
	TestFalse(TEXT("not another party"), Extra.Contains(Y));

	Extra = Roster.GetSharedCredit({A, B, X}, Eligible, R);
	TestEqual(TEXT("C from one party, Y from the other, no repeats"), Extra.Num(), 2);
	TestTrue(TEXT("C"), Extra.Contains(C));
	TestTrue(TEXT("Y"), Extra.Contains(Y));
	TestFalse(TEXT("participants aren't added twice"), Extra.Contains(B));

	TestEqual(TEXT("a solo kill shares with nobody"), Roster.GetSharedCredit({Solo}, Eligible, R).Num(), 0);

	R.KillCreditRange = 0.f;
	TestEqual(TEXT("range 0 turns sharing off"), Roster.GetSharedCredit({A}, Eligible, R).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartyLootWindowTest, "DA.Gameplay.Party.LootWindow", DAPartyTests::TestFlags)
bool FDAPartyLootWindowTest::RunTest(const FString& Parameters)
{
	using namespace DAPartyTests;
	FDAPartyRules R = Rules();
	FDAPartyRoster Roster;
	const FDAPlayerKey A = Key(TEXT("A")), B = Key(TEXT("B")), Z = Key(TEXT("Z"));
	MakeParty(Roster, A, {B}, R);

	TestTrue(TEXT("killer's partymate shares the window"), Roster.SharesLootWindow(A, B, R));
	TestFalse(TEXT("strangers don't"), Roster.SharesLootWindow(A, Z, R));
	TestFalse(TEXT("no killer, no sharing"), Roster.SharesLootWindow(FDAPlayerKey(), B, R));
	R.bShareKillerLootWindow = false;
	TestFalse(TEXT("the rule can turn it off"), Roster.SharesLootWindow(A, B, R));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
