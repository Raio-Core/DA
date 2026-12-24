// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for guilds: founding, invites, ranks, leaving, removal, leadership, the siege lock and the treasury.
// Everything here is plain data (FDAGuildRoster): no world, actor or network is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Guild", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Guild;Quit" -unattended -nullrhi -nosound
//
// Helpers live in DAGuildTests and are pulled in only inside each test body, so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Guilds/DAGuildRoster.h"

namespace DAGuildTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr int64 T0 = 1800000000; // A Friday in 2027; any fixed UTC time works.

	FDAPlayerKey Key(const TCHAR* Name)
	{
		return FDAPlayerKey(FString(Name));
	}

	/** Default rules, spelled out so a change to the defaults shows up as a test change. */
	FDAGuildRules Rules()
	{
		FDAGuildRules R;
		R.MinNameLength = 3;
		R.MaxNameLength = 24;
		R.MinTagLength = 2;
		R.MaxTagLength = 4;
		R.MaxMembers = 200;
		R.InviteLifetimeSeconds = 600;
		R.MaxOpenInvitesPerGuild = 20;
		R.JoinCooldownSeconds = 86400;
		R.InviteRank = EDAGuildRank::Officer;
		R.KickRank = EDAGuildRank::Officer;
		R.SetRankRank = EDAGuildRank::Officer;
		R.WithdrawRank = EDAGuildRank::Leader;
		return R;
	}

	/** Leader founds "Ashen Wolves" [ASH], then each extra player joins as a Recruit. */
	FDAGuildId MakeGuild(FDAGuildRoster& Roster, const FDAPlayerKey& Leader, const TArray<FDAPlayerKey>& Others, const FDAGuildRules& R,
		const TCHAR* Name = TEXT("Ashen Wolves"), const TCHAR* Tag = TEXT("ASH"), int64 Now = T0)
	{
		FDAGuildId Id;
		Roster.CreateGuild(Leader, FString(Name), FString(Tag), Now, R, &Id);
		for (const FDAPlayerKey& Other : Others)
		{
			Roster.Invite(Leader, Other, Now, R);
			Roster.AcceptInvite(Other, Id, Now, R);
		}
		return Id;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildCreateTest, "DA.Gameplay.Guild.Create", DAGuildTests::TestFlags)
bool FDAGuildCreateTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTests;
	const FDAGuildRules R = Rules();
	FDAGuildRoster Roster;

	FDAGuildId Id;
	TestEqual(TEXT("Found"), Roster.CreateGuild(Key(TEXT("alice")), TEXT("Ashen Wolves"), TEXT("ash"), T0, R, &Id), EDAGuildResult::Ok);
	TestTrue(TEXT("Has an id"), Id.IsValid());
	const FDAGuild* Guild = Roster.FindGuild(Id);
	if (!TestNotNull(TEXT("Guild exists"), Guild))
	{
		return false;
	}
	TestEqual(TEXT("Tag stored upper case"), Guild->Tag, FString(TEXT("ASH")));
	TestEqual(TEXT("One member"), Guild->NumMembers(), 1);
	TestEqual(TEXT("Founder leads"), Guild->Members[0].Rank, EDAGuildRank::Leader);
	TestEqual(TEXT("Treasury starts empty"), Guild->Treasury, int64(0));
	TestEqual(TEXT("Roster knows"), Roster.GetGuildOf(Key(TEXT("alice"))), Id);

	TestEqual(TEXT("Already in a guild"), Roster.CreateGuild(Key(TEXT("alice")), TEXT("Second Home"), TEXT("SEC"), T0, R), EDAGuildResult::AlreadyInGuild);
	TestEqual(TEXT("Name taken, any case"), Roster.CreateGuild(Key(TEXT("bob")), TEXT("ASHEN wolves"), TEXT("BOB"), T0, R), EDAGuildResult::NameTaken);
	TestEqual(TEXT("Tag taken, any case"), Roster.CreateGuild(Key(TEXT("bob")), TEXT("Bob's Band"), TEXT("Ash"), T0, R), EDAGuildResult::TagTaken);
	TestEqual(TEXT("Name too short"), Roster.CreateGuild(Key(TEXT("bob")), TEXT("Bo"), TEXT("BOB"), T0, R), EDAGuildResult::NameInvalid);
	TestEqual(TEXT("Name with odd characters"), Roster.CreateGuild(Key(TEXT("bob")), TEXT("Bob<script>"), TEXT("BOB"), T0, R), EDAGuildResult::NameInvalid);
	TestEqual(TEXT("Leading space"), Roster.CreateGuild(Key(TEXT("bob")), TEXT(" Bobs"), TEXT("BOB"), T0, R), EDAGuildResult::NameInvalid);
	TestEqual(TEXT("Double space"), Roster.CreateGuild(Key(TEXT("bob")), TEXT("Bob  Band"), TEXT("BOB"), T0, R), EDAGuildResult::NameInvalid);
	TestEqual(TEXT("Digits only"), Roster.CreateGuild(Key(TEXT("bob")), TEXT("1234"), TEXT("BOB"), T0, R), EDAGuildResult::NameInvalid);
	TestEqual(TEXT("Tag with a space"), Roster.CreateGuild(Key(TEXT("bob")), TEXT("Bob's Band"), TEXT("B B"), T0, R), EDAGuildResult::TagInvalid);
	TestEqual(TEXT("Tag too long"), Roster.CreateGuild(Key(TEXT("bob")), TEXT("Bob's Band"), TEXT("BOBBY"), T0, R), EDAGuildResult::TagInvalid);
	TestEqual(TEXT("No player"), Roster.CreateGuild(FDAPlayerKey(), TEXT("Nobody Home"), TEXT("NOB"), T0, R), EDAGuildResult::InvalidPlayer);
	TestEqual(TEXT("Apostrophe and hyphen are fine"), Roster.CreateGuild(Key(TEXT("bob")), TEXT("Bob's Iron-Band"), TEXT("BIB"), T0, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Two guilds"), Roster.Guilds.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildInviteTest, "DA.Gameplay.Guild.Invites", DAGuildTests::TestFlags)
bool FDAGuildInviteTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTests;
	FDAGuildRules R = Rules();
	FDAGuildRoster Roster;
	const FDAGuildId Id = MakeGuild(Roster, Key(TEXT("lead")), { Key(TEXT("rec")) }, R);

	TestEqual(TEXT("Recruits can't invite"), Roster.Invite(Key(TEXT("rec")), Key(TEXT("new")), T0, R), EDAGuildResult::RankTooLow);
	TestEqual(TEXT("Outsiders can't invite"), Roster.Invite(Key(TEXT("stranger")), Key(TEXT("new")), T0, R), EDAGuildResult::NotInGuild);
	TestEqual(TEXT("Can't invite yourself"), Roster.Invite(Key(TEXT("lead")), Key(TEXT("lead")), T0, R), EDAGuildResult::InvalidPlayer);
	TestEqual(TEXT("Can't invite a member"), Roster.Invite(Key(TEXT("lead")), Key(TEXT("rec")), T0, R), EDAGuildResult::AlreadyInGuild);

	TestEqual(TEXT("No invite, no join"), Roster.AcceptInvite(Key(TEXT("new")), Id, T0, R), EDAGuildResult::NoInvite);
	TestEqual(TEXT("Invite"), Roster.Invite(Key(TEXT("lead")), Key(TEXT("new")), T0, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Expired"), Roster.AcceptInvite(Key(TEXT("new")), Id, T0 + 600, R), EDAGuildResult::InviteExpired);
	TestNull(TEXT("Expired invite dropped"), Roster.FindInvite(Id, Key(TEXT("new"))));

	TestEqual(TEXT("Invite again"), Roster.Invite(Key(TEXT("lead")), Key(TEXT("new")), T0 + 700, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Re-invite refreshes, no duplicate"), Roster.Invite(Key(TEXT("lead")), Key(TEXT("new")), T0 + 800, R), EDAGuildResult::Ok);
	TestEqual(TEXT("One invite kept"), Roster.Invites.Num(), 1);

	// A second guild invites the same player; joining the first drops the other invite.
	FDAGuildId Other;
	Roster.CreateGuild(Key(TEXT("rival")), TEXT("Red Hand"), TEXT("RED"), T0, R, &Other);
	Roster.Invite(Key(TEXT("rival")), Key(TEXT("new")), T0 + 800, R);
	TestEqual(TEXT("Join"), Roster.AcceptInvite(Key(TEXT("new")), Id, T0 + 900, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Joins as a recruit"), Roster.FindGuild(Id)->FindMember(Key(TEXT("new")))->Rank, EDAGuildRank::Recruit);
	TestEqual(TEXT("Joined time kept"), Roster.FindGuild(Id)->FindMember(Key(TEXT("new")))->JoinedAt, T0 + 900);
	TestNull(TEXT("Other invite dropped"), Roster.FindInvite(Other, Key(TEXT("new"))));
	TestEqual(TEXT("Other guild's invite can't be used now"), Roster.AcceptInvite(Key(TEXT("new")), Other, T0 + 900, R), EDAGuildResult::NoInvite);

	// Full guild.
	R.MaxMembers = 3;
	TestEqual(TEXT("Full"), Roster.Invite(Key(TEXT("lead")), Key(TEXT("fourth")), T0, R), EDAGuildResult::GuildFull);

	// Open invite cap.
	R.MaxMembers = 200;
	R.MaxOpenInvitesPerGuild = 2;
	Roster.Invite(Key(TEXT("lead")), Key(TEXT("i1")), T0, R);
	Roster.Invite(Key(TEXT("lead")), Key(TEXT("i2")), T0, R);
	TestEqual(TEXT("Too many open invites"), Roster.Invite(Key(TEXT("lead")), Key(TEXT("i3")), T0, R), EDAGuildResult::TooManyInvites);
	TestEqual(TEXT("Decline"), Roster.DeclineInvite(Key(TEXT("i1")), Id), EDAGuildResult::Ok);
	TestEqual(TEXT("Room again"), Roster.Invite(Key(TEXT("lead")), Key(TEXT("i3")), T0, R), EDAGuildResult::Ok);

	// Two invites out with one place left: the second to accept finds the guild full.
	R.MaxMembers = 4;
	TestEqual(TEXT("i2 joins the last place"), Roster.AcceptInvite(Key(TEXT("i2")), Id, T0 + 1, R), EDAGuildResult::Ok);
	TestEqual(TEXT("i3 finds it full"), Roster.AcceptInvite(Key(TEXT("i3")), Id, T0 + 1, R), EDAGuildResult::GuildFull);
	TestEqual(TEXT("Still four"), Roster.FindGuild(Id)->NumMembers(), 4);
	Roster.Expire(T0 + 600);
	TestEqual(TEXT("Expire drops old invites"), Roster.Invites.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildMemberCapTest, "DA.Gameplay.Guild.MemberCap", DAGuildTests::TestFlags)
bool FDAGuildMemberCapTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTests;
	const FDAGuildRules Defaults; // The shipped cap, not the spelled-out copy above.
	TestEqual(TEXT("Shipped member cap"), Defaults.MaxMembers, 200);

	FDAGuildRoster Roster;
	FDAGuildId Id;
	Roster.CreateGuild(Key(TEXT("lead")), TEXT("Iron Oath"), TEXT("IRN"), T0, Defaults, &Id);
	for (int32 Index = 2; Index <= 200; ++Index)
	{
		const FDAPlayerKey Joiner(FString::Printf(TEXT("p%d"), Index));
		Roster.Invite(Key(TEXT("lead")), Joiner, T0, Defaults);
		if (Roster.AcceptInvite(Joiner, Id, T0 + 1, Defaults) != EDAGuildResult::Ok)
		{
			AddError(FString::Printf(TEXT("Member %d could not join"), Index));
			return false;
		}
	}
	TestEqual(TEXT("200 members"), Roster.FindGuild(Id)->NumMembers(), 200);
	TestEqual(TEXT("The 201st is refused"), Roster.Invite(Key(TEXT("lead")), Key(TEXT("p201")), T0 + 2, Defaults), EDAGuildResult::GuildFull);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildRanksTest, "DA.Gameplay.Guild.Ranks", DAGuildTests::TestFlags)
bool FDAGuildRanksTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTests;
	const FDAGuildRules R = Rules();
	FDAGuildRoster Roster;
	const FDAGuildId Id = MakeGuild(Roster, Key(TEXT("lead")), { Key(TEXT("off")), Key(TEXT("off2")), Key(TEXT("mem")), Key(TEXT("rec")) }, R);

	TestEqual(TEXT("Leader makes an officer"), Roster.SetRank(Key(TEXT("lead")), Key(TEXT("off")), EDAGuildRank::Officer, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Leader makes another officer"), Roster.SetRank(Key(TEXT("lead")), Key(TEXT("off2")), EDAGuildRank::Officer, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Officer makes a member"), Roster.SetRank(Key(TEXT("off")), Key(TEXT("mem")), EDAGuildRank::Member, R), EDAGuildResult::Ok);

	TestEqual(TEXT("Officer can't make a peer"), Roster.SetRank(Key(TEXT("off")), Key(TEXT("mem")), EDAGuildRank::Officer, R), EDAGuildResult::InvalidRank);
	TestEqual(TEXT("Officer can't touch an officer"), Roster.SetRank(Key(TEXT("off")), Key(TEXT("off2")), EDAGuildRank::Member, R), EDAGuildResult::TargetOutranks);
	TestEqual(TEXT("Nobody is made leader this way"), Roster.SetRank(Key(TEXT("lead")), Key(TEXT("off")), EDAGuildRank::Leader, R), EDAGuildResult::InvalidRank);
	TestEqual(TEXT("Members can't set ranks"), Roster.SetRank(Key(TEXT("mem")), Key(TEXT("rec")), EDAGuildRank::Member, R), EDAGuildResult::RankTooLow);
	TestEqual(TEXT("Can't set your own rank"), Roster.SetRank(Key(TEXT("off")), Key(TEXT("off")), EDAGuildRank::Member, R), EDAGuildResult::InvalidPlayer);
	TestEqual(TEXT("Out-of-range rank"), Roster.SetRank(Key(TEXT("lead")), Key(TEXT("rec")), EDAGuildRank(9), R), EDAGuildResult::InvalidRank);

	TestEqual(TEXT("Member can't kick"), Roster.Kick(Key(TEXT("mem")), Key(TEXT("rec")), T0, R), EDAGuildResult::RankTooLow);
	TestEqual(TEXT("Officer can't kick an officer"), Roster.Kick(Key(TEXT("off")), Key(TEXT("off2")), T0, R), EDAGuildResult::TargetOutranks);
	TestEqual(TEXT("Officer can't kick the leader"), Roster.Kick(Key(TEXT("off")), Key(TEXT("lead")), T0, R), EDAGuildResult::TargetOutranks);
	TestEqual(TEXT("Officer kicks a recruit"), Roster.Kick(Key(TEXT("off")), Key(TEXT("rec")), T0, R), EDAGuildResult::Ok);
	TestFalse(TEXT("Kicked player is out"), Roster.GetGuildOf(Key(TEXT("rec"))).IsValid());
	TestEqual(TEXT("Kick a non-member"), Roster.Kick(Key(TEXT("off")), Key(TEXT("rec")), T0, R), EDAGuildResult::TargetNotInGuild);

	// The kicked player waits out the cooldown before founding or joining anything.
	TestEqual(TEXT("Cooldown blocks founding"), Roster.CreateGuild(Key(TEXT("rec")), TEXT("Rebels"), TEXT("REB"), T0 + 100, R), EDAGuildResult::JoinCooldown);
	Roster.Invite(Key(TEXT("lead")), Key(TEXT("rec")), T0 + 100, R);
	TestEqual(TEXT("Cooldown blocks rejoining"), Roster.AcceptInvite(Key(TEXT("rec")), Id, T0 + 100, R), EDAGuildResult::JoinCooldown);
	TestEqual(TEXT("Cooldown over"), Roster.CreateGuild(Key(TEXT("rec")), TEXT("Rebels"), TEXT("REB"), T0 + 86400, R), EDAGuildResult::Ok);

	TestTrue(TEXT("Guildmates"), Roster.AreGuildmates(Key(TEXT("lead")), Key(TEXT("mem"))));
	TestFalse(TEXT("Not with yourself"), Roster.AreGuildmates(Key(TEXT("lead")), Key(TEXT("lead"))));
	TestFalse(TEXT("Not across guilds"), Roster.AreGuildmates(Key(TEXT("lead")), Key(TEXT("rec"))));
	TestFalse(TEXT("Not with nobody"), Roster.AreGuildmates(Key(TEXT("lead")), FDAPlayerKey()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildLeaveTest, "DA.Gameplay.Guild.LeaveAndLeadership", DAGuildTests::TestFlags)
bool FDAGuildLeaveTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTests;
	const FDAGuildRules R = Rules();
	FDAGuildRoster Roster;
	const FDAGuildId Id = MakeGuild(Roster, Key(TEXT("lead")), { Key(TEXT("mem")) }, R);

	TestEqual(TEXT("Leader must hand over first"), Roster.Leave(Key(TEXT("lead")), T0, R), EDAGuildResult::LeaderMustTransfer);
	TestEqual(TEXT("Non-leader can't hand over"), Roster.TransferLeadership(Key(TEXT("mem")), Key(TEXT("lead"))), EDAGuildResult::RankTooLow);
	TestEqual(TEXT("Hand over"), Roster.TransferLeadership(Key(TEXT("lead")), Key(TEXT("mem"))), EDAGuildResult::Ok);
	EDAGuildRank Rank;
	Roster.GetRank(Key(TEXT("mem")), Rank);
	TestEqual(TEXT("New leader"), Rank, EDAGuildRank::Leader);
	Roster.GetRank(Key(TEXT("lead")), Rank);
	TestEqual(TEXT("Old leader steps down to officer"), Rank, EDAGuildRank::Officer);
	int32 Leaders = 0;
	for (const FDAGuildMember& M : Roster.FindGuild(Id)->Members)
	{
		Leaders += M.Rank == EDAGuildRank::Leader ? 1 : 0;
	}
	TestEqual(TEXT("Exactly one leader"), Leaders, 1);

	TestEqual(TEXT("Old leader leaves"), Roster.Leave(Key(TEXT("lead")), T0, R), EDAGuildResult::Ok);
	TestTrue(TEXT("Guild still there"), Roster.FindGuild(Id) != nullptr);

	// The siege lock keeps the last member from walking out and taking the guild with them.
	bool bLocked = true;
	Roster.IsSiegeLocked = [&bLocked](const FDAGuildId&) { return bLocked; };
	TestEqual(TEXT("Last member can't leave mid-siege"), Roster.Leave(Key(TEXT("mem")), T0, R), EDAGuildResult::SiegeLocked);
	TestEqual(TEXT("Can't disband mid-siege"), Roster.Disband(Key(TEXT("mem")), T0, R), EDAGuildResult::SiegeLocked);
	bLocked = false;
	FDAGuildId Disbanded;
	TestEqual(TEXT("Last member leaves"), Roster.Leave(Key(TEXT("mem")), T0, R, &Disbanded), EDAGuildResult::Ok);
	TestEqual(TEXT("Guild disbanded"), Disbanded, Id);
	TestNull(TEXT("Guild gone"), Roster.FindGuild(Id));
	TestEqual(TEXT("No members tracked"), Roster.MemberOf.Num(), 0);

	// Disband by the leader takes everyone out.
	const FDAGuildId Second = MakeGuild(Roster, Key(TEXT("boss")), { Key(TEXT("a")), Key(TEXT("b")) }, R, TEXT("Second Band"), TEXT("SEC"), T0 + 90000);
	TestEqual(TEXT("Only the leader disbands"), Roster.Disband(Key(TEXT("a")), T0 + 90000, R), EDAGuildResult::RankTooLow);
	TestEqual(TEXT("Disband"), Roster.Disband(Key(TEXT("boss")), T0 + 90000, R), EDAGuildResult::Ok);
	TestNull(TEXT("Second guild gone"), Roster.FindGuild(Second));
	TestFalse(TEXT("Members freed"), Roster.GetGuildOf(Key(TEXT("a"))).IsValid());
	TestEqual(TEXT("Not in a guild to leave"), Roster.Leave(Key(TEXT("a")), T0 + 90000, R), EDAGuildResult::NotInGuild);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildTreasuryTest, "DA.Gameplay.Guild.Treasury", DAGuildTests::TestFlags)
bool FDAGuildTreasuryTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTests;
	const FDAGuildRules R = Rules();
	FDAGuildRoster Roster;
	const FDAGuildId Id = MakeGuild(Roster, Key(TEXT("lead")), { Key(TEXT("mem")) }, R);

	TestEqual(TEXT("Deposit"), Roster.AddToTreasury(Id, 500), EDAGuildResult::Ok);
	TestEqual(TEXT("Zero deposit refused"), Roster.AddToTreasury(Id, 0), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Negative deposit refused"), Roster.AddToTreasury(Id, -5), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Unknown guild"), Roster.AddToTreasury(FDAGuildId(999), 5), EDAGuildResult::NoSuchGuild);
	TestEqual(TEXT("Overflow refused"), Roster.AddToTreasury(Id, MAX_int64), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Balance after refusals"), Roster.FindGuild(Id)->Treasury, int64(500));

	TestEqual(TEXT("Too much"), Roster.TakeFromTreasury(Id, 501), EDAGuildResult::NotEnoughTreasury);
	TestEqual(TEXT("Nothing taken"), Roster.FindGuild(Id)->Treasury, int64(500));
	TestEqual(TEXT("Take"), Roster.TakeFromTreasury(Id, 200), EDAGuildResult::Ok);
	TestEqual(TEXT("Negative take refused"), Roster.TakeFromTreasury(Id, -1), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Balance"), Roster.FindGuild(Id)->Treasury, int64(300));

	FDAGuildId Out;
	TestEqual(TEXT("Members can't withdraw"), Roster.CanWithdraw(Key(TEXT("mem")), 10, R, Out), EDAGuildResult::RankTooLow);
	TestEqual(TEXT("Leader can"), Roster.CanWithdraw(Key(TEXT("lead")), 300, R, Out), EDAGuildResult::Ok);
	TestEqual(TEXT("Not more than there is"), Roster.CanWithdraw(Key(TEXT("lead")), 301, R, Out), EDAGuildResult::NotEnoughTreasury);
	TestEqual(TEXT("Not zero"), Roster.CanWithdraw(Key(TEXT("lead")), 0, R, Out), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Not an outsider"), Roster.CanWithdraw(Key(TEXT("nobody")), 1, R, Out), EDAGuildResult::NotInGuild);

	FString Error;
	TestTrue(TEXT("Default rules valid"), R.Validate(Error));
	FDAGuildRules Bad = R;
	Bad.WithdrawRank = EDAGuildRank::Recruit;
	TestFalse(TEXT("Recruits moving coin is rejected"), Bad.Validate(Error));
	Bad = R;
	Bad.MaxTagLength = 1;
	TestFalse(TEXT("Tag lengths out of order rejected"), Bad.Validate(Error));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
