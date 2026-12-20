// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for in-game chat: cleaning, routing per channel, membership, rate limits, repeats, mutes, ignore lists,
// slash commands and how lines show in the chat box. Everything here is plain data (FDAChatRouter, DAChatCommands):
// no world, actor or network is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Chat", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Chat;Quit" -unattended -nullrhi -nosound
//
// Helpers live in DAChatTests and are pulled in only inside each test body, so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Chat/DAChatCommands.h"
#include "Chat/DAChatRouter.h"

namespace DAChatTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr int64 Unix0 = 1800000000;

	/** Default rules, spelled out so a change to the defaults shows up as a test change. */
	FDAChatRules Rules()
	{
		FDAChatRules R;
		R.MaxMessageLength = 200;
		R.MaxRawLength = 1024;
		R.MaxNameLength = 64;
		R.NearbyRadius = 2500.f;
		R.BurstSize = 5.f;
		R.RefillPerSecond = 0.5f;
		R.RepeatWindowSeconds = 10.0;
		R.MaxIgnored = 100;
		return R;
	}

	FDAChatParticipant Player(const TCHAR* Name, const FVector& Location = FVector::ZeroVector, FName Region = NAME_None, int64 Guild = 0, int64 Party = 0)
	{
		FDAChatParticipant P;
		P.Key = FDAPlayerKey(FString(TEXT("Key:")) + Name);
		P.DisplayName = Name;
		P.bHasLocation = true;
		P.Location = Location;
		P.RegionId = Region;
		P.GuildId = Guild;
		P.PartyId = Party;
		return P;
	}

	FDAChatRouter MakeRouter()
	{
		FDAChatRouter Router;
		Router.Rules = Rules();
		return Router;
	}

	bool Has(const FDAChatOutcome& Out, const FDAChatParticipant& P)
	{
		return Out.Recipients.Contains(P.Key);
	}

	/** Five players: Ada and Bram stand together in Ashvale, both in guild 1 and party 7; Cora is across the map
	 *  in Ashvale and guild 1; Dov is next to Ada but in Mirefen and guild 2; Eli has no body, no region, no guild. */
	TArray<FDAChatParticipant> World()
	{
		TArray<FDAChatParticipant> W;
		W.Add(Player(TEXT("Ada"), FVector(0, 0, 0), FName(TEXT("Ashvale")), 1, 7));
		W.Add(Player(TEXT("Bram"), FVector(1000, 0, 0), FName(TEXT("Ashvale")), 1, 7));
		W.Add(Player(TEXT("Cora"), FVector(90000, 0, 0), FName(TEXT("Ashvale")), 1, 0));
		W.Add(Player(TEXT("Dov"), FVector(0, 2000, 0), FName(TEXT("Mirefen")), 2, 0));
		FDAChatParticipant Eli = Player(TEXT("Eli"));
		Eli.bHasLocation = false;
		W.Add(Eli);
		return W;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatCleanTest, "DA.Gameplay.Chat.Clean", DAChatTests::TestFlags)
bool FDAChatCleanTest::RunTest(const FString& Parameters)
{
	using namespace DAChatTests;
	const FDAChatRules R = Rules();
	FString Out;

	TestEqual(TEXT("Plain text passes"), FDAChatRouter::CleanText(TEXT("hello there"), R, Out), EDAChatResult::Ok);
	TestEqual(TEXT("Plain text unchanged"), Out, FString(TEXT("hello there")));

	TestEqual(TEXT("Ends trimmed, runs collapsed"), FDAChatRouter::CleanText(TEXT("   hi     you  "), R, Out), EDAChatResult::Ok);
	TestEqual(TEXT("Ends trimmed, runs collapsed: text"), Out, FString(TEXT("hi you")));

	TestEqual(TEXT("Newlines and tabs become one space"), FDAChatRouter::CleanText(TEXT("a\r\n\tb"), R, Out), EDAChatResult::Ok);
	TestEqual(TEXT("Newlines and tabs become one space: text"), Out, FString(TEXT("a b")));

	FString WithControl = TEXT("x");
	WithControl.AppendChar(static_cast<TCHAR>(7));
	WithControl.AppendChar(static_cast<TCHAR>(27));
	WithControl.AppendChar(static_cast<TCHAR>(127));
	WithControl += TEXT("y");
	TestEqual(TEXT("Bell, escape and DEL removed"), FDAChatRouter::CleanText(WithControl, R, Out), EDAChatResult::Ok);
	TestEqual(TEXT("Bell, escape and DEL removed: text"), Out, FString(TEXT("x y")));

	TestEqual(TEXT("Only spaces is empty"), FDAChatRouter::CleanText(TEXT(" \t \n "), R, Out), EDAChatResult::Empty);
	TestTrue(TEXT("Empty leaves no text"), Out.IsEmpty());
	TestEqual(TEXT("Nothing is empty"), FDAChatRouter::CleanText(FString(), R, Out), EDAChatResult::Empty);

	FString AtLimit;
	for (int32 I = 0; I < R.MaxMessageLength; ++I)
	{
		AtLimit.AppendChar(TEXT('a'));
	}
	TestEqual(TEXT("Exactly the limit passes"), FDAChatRouter::CleanText(AtLimit, R, Out), EDAChatResult::Ok);
	TestEqual(TEXT("One over the limit is refused, not cut"), FDAChatRouter::CleanText(AtLimit + TEXT("a"), R, Out), EDAChatResult::TooLong);
	TestTrue(TEXT("Refused leaves no text"), Out.IsEmpty());
	TestEqual(TEXT("Spaces around a full line don't count"), FDAChatRouter::CleanText(FString(TEXT("   ")) + AtLimit + TEXT("   "), R, Out), EDAChatResult::Ok);

	FString Huge;
	for (int32 I = 0; I < R.MaxRawLength + 1; ++I)
	{
		Huge.AppendChar(TEXT(' '));
	}
	TestEqual(TEXT("Over the raw limit is refused even if it would clean to nothing"), FDAChatRouter::CleanText(Huge, R, Out), EDAChatResult::TooLong);

	FString CleanedName;
	TestTrue(TEXT("Name trimmed"), FDAChatRouter::CleanName(TEXT("  Ada  "), R, CleanedName));
	TestEqual(TEXT("Name trimmed: text"), CleanedName, FString(TEXT("Ada")));
	TestFalse(TEXT("Blank name refused"), FDAChatRouter::CleanName(TEXT("   "), R, CleanedName));
	FString LongName;
	for (int32 I = 0; I <= R.MaxNameLength; ++I)
	{
		LongName.AppendChar(TEXT('n'));
	}
	TestFalse(TEXT("Over-long name refused"), FDAChatRouter::CleanName(LongName, R, CleanedName));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatNearbyTest, "DA.Gameplay.Chat.Routing.Nearby", DAChatTests::TestFlags)
bool FDAChatNearbyTest::RunTest(const FString& Parameters)
{
	using namespace DAChatTests;
	FDAChatRouter Router = MakeRouter();
	const TArray<FDAChatParticipant> W = World();

	const FDAChatOutcome Out = Router.Route(W[0], EDAChatChannel::Nearby, TEXT("hello"), FString(), W, 0.0, Unix0);
	TestEqual(TEXT("Nearby ok"), Out.Result, EDAChatResult::Ok);
	TestTrue(TEXT("Speaker hears themselves"), Has(Out, W[0]));
	TestTrue(TEXT("Bram at 10 m hears"), Has(Out, W[1]));
	TestTrue(TEXT("Dov at 20 m hears (other region and guild don't matter)"), Has(Out, W[3]));
	TestFalse(TEXT("Cora 900 m away doesn't"), Has(Out, W[2]));
	TestFalse(TEXT("Eli with no body doesn't"), Has(Out, W[4]));
	TestEqual(TEXT("Three recipients"), Out.Recipients.Num(), 3);
	TestEqual(TEXT("Sender name from the server's record"), Out.Message.SenderName, FString(TEXT("Ada")));
	TestEqual(TEXT("Stamped with the server clock"), Out.Message.SentAt, Unix0);
	TestFalse(TEXT("No echo outside whispers"), Out.bHasEcho);

	TArray<FDAChatParticipant> Edge = W;
	Edge[1].Location = FVector(2500, 0, 0);
	Edge[3].Location = FVector(2500.5, 0, 0);
	FDAChatRouter EdgeRouter = MakeRouter();
	const FDAChatOutcome EdgeOut = EdgeRouter.Route(Edge[0], EDAChatChannel::Nearby, TEXT("edge"), FString(), Edge, 0.0, Unix0);
	TestTrue(TEXT("Exactly at the radius hears"), Has(EdgeOut, Edge[1]));
	TestFalse(TEXT("Just past the radius doesn't"), Has(EdgeOut, Edge[3]));

	const FDAChatOutcome NoBody = Router.Route(W[4], EDAChatChannel::Nearby, TEXT("anyone?"), FString(), W, 0.0, Unix0);
	TestEqual(TEXT("No body can't use nearby"), NoBody.Result, EDAChatResult::NotInWorld);
	TestEqual(TEXT("Nobody gets a refused line"), NoBody.Recipients.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatGroupTest, "DA.Gameplay.Chat.Routing.Groups", DAChatTests::TestFlags)
bool FDAChatGroupTest::RunTest(const FString& Parameters)
{
	using namespace DAChatTests;
	FDAChatRouter Router = MakeRouter();
	const TArray<FDAChatParticipant> W = World();

	const FDAChatOutcome Region = Router.Route(W[0], EDAChatChannel::Region, TEXT("region"), FString(), W, 0.0, Unix0);
	TestEqual(TEXT("Region ok"), Region.Result, EDAChatResult::Ok);
	TestTrue(TEXT("Region: Bram"), Has(Region, W[1]));
	TestTrue(TEXT("Region: Cora, however far"), Has(Region, W[2]));
	TestFalse(TEXT("Region: not Dov in Mirefen"), Has(Region, W[3]));
	TestFalse(TEXT("Region: not Eli in no region"), Has(Region, W[4]));
	TestEqual(TEXT("No region can't use region chat"), Router.Route(W[4], EDAChatChannel::Region, TEXT("r"), FString(), W, 1.0, Unix0).Result,
		EDAChatResult::NoRegion);

	const FDAChatOutcome Guild = Router.Route(W[1], EDAChatChannel::Guild, TEXT("guild"), FString(), W, 2.0, Unix0);
	TestEqual(TEXT("Guild ok"), Guild.Result, EDAChatResult::Ok);
	TestTrue(TEXT("Guild: Ada"), Has(Guild, W[0]));
	TestTrue(TEXT("Guild: Cora"), Has(Guild, W[2]));
	TestFalse(TEXT("Guild: not Dov in guild 2"), Has(Guild, W[3]));
	TestFalse(TEXT("Guild: not Eli in no guild"), Has(Guild, W[4]));

	const FDAChatOutcome Party = Router.Route(W[0], EDAChatChannel::Party, TEXT("party"), FString(), W, 3.0, Unix0);
	TestEqual(TEXT("Party ok"), Party.Result, EDAChatResult::Ok);
	TestTrue(TEXT("Party: Bram"), Has(Party, W[1]));
	TestFalse(TEXT("Party: not Cora (guildmate, no party)"), Has(Party, W[2]));
	TestEqual(TEXT("Party: two recipients"), Party.Recipients.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatMembershipTest, "DA.Gameplay.Chat.Membership", DAChatTests::TestFlags)
bool FDAChatMembershipTest::RunTest(const FString& Parameters)
{
	using namespace DAChatTests;
	FDAChatRouter Router = MakeRouter();
	TArray<FDAChatParticipant> W = World();

	// Players with no guild or party are not one big group called "0".
	FDAChatParticipant Fen = Player(TEXT("Fen"));
	W.Add(Fen);
	TestEqual(TEXT("No guild: refused"), Router.Route(W[4], EDAChatChannel::Guild, TEXT("g"), FString(), W, 0.0, Unix0).Result, EDAChatResult::NotInGuild);
	TestEqual(TEXT("No party: refused"), Router.Route(W[4], EDAChatChannel::Party, TEXT("p"), FString(), W, 1.0, Unix0).Result, EDAChatResult::NotInParty);
	TestEqual(TEXT("Cora is in a guild but no party"), Router.Route(W[2], EDAChatChannel::Party, TEXT("p"), FString(), W, 2.0, Unix0).Result,
		EDAChatResult::NotInParty);

	// A negative group id (bad data) is treated as none.
	FDAChatParticipant Odd = Player(TEXT("Odd"), FVector::ZeroVector, NAME_None, -3, -3);
	TArray<FDAChatParticipant> WithOdd = W;
	WithOdd.Add(Odd);
	TestEqual(TEXT("Negative guild id is no guild"), Router.Route(Odd, EDAChatChannel::Guild, TEXT("g"), FString(), WithOdd, 3.0, Unix0).Result,
		EDAChatResult::NotInGuild);

	// Membership is read from the server's records at send time: leaving the guild stops guild chat at once.
	TArray<FDAChatParticipant> After = World();
	After[2].GuildId = 0;
	const FDAChatOutcome Out = Router.Route(After[0], EDAChatChannel::Guild, TEXT("still here?"), FString(), After, 4.0, Unix0);
	TestFalse(TEXT("Cora left the guild and no longer hears it"), Has(Out, After[2]));

	// Players can't send system lines, and unknown channel values are refused.
	TestEqual(TEXT("System is server only"), Router.Route(W[0], EDAChatChannel::System, TEXT("fake notice"), FString(), W, 5.0, Unix0).Result,
		EDAChatResult::ChannelNotSendable);
	TestEqual(TEXT("Unknown channel value refused"),
		Router.Route(W[0], static_cast<EDAChatChannel>(200), TEXT("x"), FString(), W, 6.0, Unix0).Result, EDAChatResult::ChannelNotSendable);

	FDAChatParticipant NoKey = W[0];
	NoKey.Key = FDAPlayerKey();
	TestEqual(TEXT("A sender with no key is a server error"), Router.Route(NoKey, EDAChatChannel::Nearby, TEXT("x"), FString(), W, 7.0, Unix0).Result,
		EDAChatResult::ServerError);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatWhisperTest, "DA.Gameplay.Chat.Routing.Whisper", DAChatTests::TestFlags)
bool FDAChatWhisperTest::RunTest(const FString& Parameters)
{
	using namespace DAChatTests;
	FDAChatRouter Router = MakeRouter();
	const TArray<FDAChatParticipant> W = World();

	const FDAChatOutcome Out = Router.Route(W[0], EDAChatChannel::Whisper, TEXT("psst"), TEXT("Cora"), W, 0.0, Unix0);
	TestEqual(TEXT("Whisper ok"), Out.Result, EDAChatResult::Ok);
	TestEqual(TEXT("Only the target receives it"), Out.Recipients.Num(), 1);
	TestTrue(TEXT("Cora receives it"), Has(Out, W[2]));
	TestFalse(TEXT("Received copy is not outgoing"), Out.Message.bOutgoing);
	TestEqual(TEXT("Received copy names the sender"), Out.Message.SenderName, FString(TEXT("Ada")));
	TestTrue(TEXT("Sender gets an echo"), Out.bHasEcho);
	TestTrue(TEXT("Echo is outgoing"), Out.Echo.bOutgoing);
	TestEqual(TEXT("Echo names the target as the server knows them"), Out.Echo.TargetName, FString(TEXT("Cora")));

	const FDAChatOutcome Loose = Router.Route(W[0], EDAChatChannel::Whisper, TEXT("hey"), TEXT("  bRAM "), W, 1.0, Unix0);
	TestEqual(TEXT("Case-insensitive, trimmed name works"), Loose.Result, EDAChatResult::Ok);
	TestEqual(TEXT("Echo uses the real spelling"), Loose.Echo.TargetName, FString(TEXT("Bram")));

	TestEqual(TEXT("Unknown name"), Router.Route(W[0], EDAChatChannel::Whisper, TEXT("x"), TEXT("Nobody"), W, 2.0, Unix0).Result, EDAChatResult::NoTarget);
	TestEqual(TEXT("Blank name"), Router.Route(W[0], EDAChatChannel::Whisper, TEXT("x2"), TEXT("  "), W, 3.0, Unix0).Result, EDAChatResult::NoTarget);
	TestEqual(TEXT("Self"), Router.Route(W[0], EDAChatChannel::Whisper, TEXT("x3"), TEXT("ada"), W, 4.0, Unix0).Result, EDAChatResult::CannotTargetSelf);

	// Two online players whose names differ only by case: an exact match picks one, a loose one is ambiguous.
	TArray<FDAChatParticipant> Twins = W;
	Twins.Add(Player(TEXT("cora")));
	FDAChatRouter TwinRouter = MakeRouter();
	const FDAChatOutcome Exact = TwinRouter.Route(Twins[0], EDAChatChannel::Whisper, TEXT("hi"), TEXT("cora"), Twins, 0.0, Unix0);
	TestEqual(TEXT("Exact case match wins"), Exact.Result, EDAChatResult::Ok);
	TestTrue(TEXT("Exact case match reaches lower-case cora"), Exact.Recipients.Contains(Twins.Last().Key));
	TestEqual(TEXT("Loose match with two candidates is refused"),
		TwinRouter.Route(Twins[0], EDAChatChannel::Whisper, TEXT("hi2"), TEXT("CORA"), Twins, 1.0, Unix0).Result, EDAChatResult::NoTarget);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatRateLimitTest, "DA.Gameplay.Chat.RateLimit", DAChatTests::TestFlags)
bool FDAChatRateLimitTest::RunTest(const FString& Parameters)
{
	using namespace DAChatTests;
	FDAChatRouter Router = MakeRouter();
	const TArray<FDAChatParticipant> W = World();
	auto Send = [&Router, &W](int32 N, double Now)
	{
		return Router.Route(W[0], EDAChatChannel::Nearby, FString::Printf(TEXT("line %d"), N), FString(), W, Now, Unix0).Result;
	};

	for (int32 I = 0; I < 5; ++I)
	{
		TestEqual(FString::Printf(TEXT("Burst line %d passes"), I), Send(I, 0.0), EDAChatResult::Ok);
	}
	TestEqual(TEXT("Sixth line at once is refused"), Send(5, 0.0), EDAChatResult::RateLimited);
	TestEqual(TEXT("Still refused a second later (half a token)"), Send(6, 1.0), EDAChatResult::RateLimited);
	TestEqual(TEXT("Two seconds after the burst one line passes"), Send(7, 2.0), EDAChatResult::Ok);
	TestEqual(TEXT("...and only one"), Send(8, 2.0), EDAChatResult::RateLimited);

	// Refused attempts past the cheap checks also spend tokens, so junk can't be sent for free.
	FDAChatRouter Junk = MakeRouter();
	for (int32 I = 0; I < 5; ++I)
	{
		Junk.Route(W[4], EDAChatChannel::Guild, TEXT("not in a guild"), FString(), W, 0.0, Unix0);
	}
	TestEqual(TEXT("Five refused guild lines use the burst"), Junk.Route(W[4], EDAChatChannel::Whisper, TEXT("hi"), TEXT("Ada"), W, 0.0, Unix0).Result,
		EDAChatResult::RateLimited);

	// Cheap refusals (system channel, oversized raw text) cost nothing.
	FDAChatRouter Cheap = MakeRouter();
	FString Huge;
	for (int32 I = 0; I <= Cheap.Rules.MaxRawLength; ++I)
	{
		Huge.AppendChar(TEXT('x'));
	}
	for (int32 I = 0; I < 10; ++I)
	{
		Cheap.Route(W[0], EDAChatChannel::System, TEXT("x"), FString(), W, 0.0, Unix0);
		Cheap.Route(W[0], EDAChatChannel::Nearby, Huge, FString(), W, 0.0, Unix0);
	}
	TestEqual(TEXT("Cheap refusals left the burst intact"), Cheap.Route(W[0], EDAChatChannel::Nearby, TEXT("real"), FString(), W, 0.0, Unix0).Result,
		EDAChatResult::Ok);

	// Each player has their own bucket.
	TestEqual(TEXT("Bram is not limited by Ada"), Router.Route(W[1], EDAChatChannel::Nearby, TEXT("hi"), FString(), W, 2.0, Unix0).Result, EDAChatResult::Ok);

	// A clock that steps backwards refills nothing.
	FDAChatRouter Back = MakeRouter();
	for (int32 I = 0; I < 5; ++I)
	{
		Back.TryConsumeToken(W[0].Key, 100.0);
	}
	TestFalse(TEXT("Going back in time gives no tokens"), Back.TryConsumeToken(W[0].Key, 50.0));
	TestFalse(TEXT("Returning to the old time gives none either"), Back.TryConsumeToken(W[0].Key, 100.0));
	TestTrue(TEXT("Real time passing refills"), Back.TryConsumeToken(W[0].Key, 102.0));

	// The burst refills to its cap and no further.
	FDAChatRouter Cap = MakeRouter();
	Cap.TryConsumeToken(W[0].Key, 0.0);
	int32 Passed = 0;
	for (int32 I = 0; I < 10; ++I)
	{
		Passed += Cap.TryConsumeToken(W[0].Key, 1000.0) ? 1 : 0;
	}
	TestEqual(TEXT("After a long rest only a full burst passes"), Passed, 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatRepeatMuteTest, "DA.Gameplay.Chat.RepeatAndMute", DAChatTests::TestFlags)
bool FDAChatRepeatMuteTest::RunTest(const FString& Parameters)
{
	using namespace DAChatTests;
	FDAChatRouter Router = MakeRouter();
	const TArray<FDAChatParticipant> W = World();

	TestEqual(TEXT("First line"), Router.Route(W[0], EDAChatChannel::Nearby, TEXT("WTS sword"), FString(), W, 0.0, Unix0).Result, EDAChatResult::Ok);
	TestEqual(TEXT("Same line again"), Router.Route(W[0], EDAChatChannel::Nearby, TEXT("wts  SWORD "), FString(), W, 3.0, Unix0).Result,
		EDAChatResult::Repeated);
	TestEqual(TEXT("Same line on another channel is fine"), Router.Route(W[0], EDAChatChannel::Region, TEXT("WTS sword"), FString(), W, 6.0, Unix0).Result,
		EDAChatResult::Ok);
	TestEqual(TEXT("Same line after the window"), Router.Route(W[0], EDAChatChannel::Region, TEXT("WTS sword"), FString(), W, 16.5, Unix0).Result,
		EDAChatResult::Ok);

	FDAChatRouter NoRepeatCheck = MakeRouter();
	NoRepeatCheck.Rules.RepeatWindowSeconds = 0.0;
	NoRepeatCheck.Route(W[0], EDAChatChannel::Nearby, TEXT("again"), FString(), W, 0.0, Unix0);
	TestEqual(TEXT("Window 0 turns the check off"), NoRepeatCheck.Route(W[0], EDAChatChannel::Nearby, TEXT("again"), FString(), W, 0.0, Unix0).Result,
		EDAChatResult::Ok);

	FDAChatRouter Mod = MakeRouter();
	Mod.Mute(W[0].Key, 60.0);
	TestTrue(TEXT("Muted now"), Mod.IsMuted(W[0].Key, 10.0));
	TestEqual(TEXT("Muted player refused"), Mod.Route(W[0], EDAChatChannel::Nearby, TEXT("hi"), FString(), W, 10.0, Unix0).Result, EDAChatResult::Muted);
	TestEqual(TEXT("Muted whispers refused too"), Mod.Route(W[0], EDAChatChannel::Whisper, TEXT("hi"), TEXT("Bram"), W, 10.0, Unix0).Result,
		EDAChatResult::Muted);
	TestFalse(TEXT("Mute runs out"), Mod.IsMuted(W[0].Key, 60.0));
	TestEqual(TEXT("Talks again after the mute"), Mod.Route(W[0], EDAChatChannel::Nearby, TEXT("back"), FString(), W, 61.0, Unix0).Result, EDAChatResult::Ok);
	Mod.Mute(W[1].Key, 1000.0);
	Mod.Unmute(W[1].Key);
	TestFalse(TEXT("Unmute lifts it early"), Mod.IsMuted(W[1].Key, 1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatIgnoreTest, "DA.Gameplay.Chat.Ignore", DAChatTests::TestFlags)
bool FDAChatIgnoreTest::RunTest(const FString& Parameters)
{
	using namespace DAChatTests;
	FDAChatRouter Router = MakeRouter();
	const TArray<FDAChatParticipant> W = World();

	TestEqual(TEXT("Bram ignores Ada"), Router.AddIgnore(W[1].Key, W[0].Key, TEXT("Ada")), EDAChatResult::Ok);
	TestTrue(TEXT("Recorded"), Router.IsIgnoring(W[1].Key, W[0].Key));
	TestFalse(TEXT("One-way"), Router.IsIgnoring(W[0].Key, W[1].Key));
	TestEqual(TEXT("Twice is already"), Router.AddIgnore(W[1].Key, W[0].Key, TEXT("Ada")), EDAChatResult::AlreadyIgnored);
	TestEqual(TEXT("Self"), Router.AddIgnore(W[1].Key, W[1].Key, TEXT("Bram")), EDAChatResult::CannotTargetSelf);

	const FDAChatOutcome Near = Router.Route(W[0], EDAChatChannel::Nearby, TEXT("hello"), FString(), W, 0.0, Unix0);
	TestEqual(TEXT("Line still ok for the sender"), Near.Result, EDAChatResult::Ok);
	TestFalse(TEXT("Bram doesn't get Ada's line"), Has(Near, W[1]));
	TestTrue(TEXT("Dov still does"), Has(Near, W[3]));
	TestTrue(TEXT("Ada still sees her own line"), Has(Near, W[0]));

	const FDAChatOutcome Whisper = Router.Route(W[0], EDAChatChannel::Whisper, TEXT("you there?"), TEXT("Bram"), W, 1.0, Unix0);
	TestEqual(TEXT("Whisper to someone ignoring you looks ok (silent)"), Whisper.Result, EDAChatResult::Ok);
	TestEqual(TEXT("...but reaches nobody"), Whisper.Recipients.Num(), 0);
	TestTrue(TEXT("...and the sender still sees their echo"), Whisper.bHasEcho);

	const FDAChatOutcome Reverse = Router.Route(W[1], EDAChatChannel::Nearby, TEXT("hi Ada"), FString(), W, 2.0, Unix0);
	TestTrue(TEXT("Ada still hears Bram"), Has(Reverse, W[0]));

	TestEqual(TEXT("Unignore by name, any case"), Router.RemoveIgnoreByName(W[1].Key, TEXT("ADA")), EDAChatResult::Ok);
	TestFalse(TEXT("Gone"), Router.IsIgnoring(W[1].Key, W[0].Key));
	TestEqual(TEXT("Unignore someone not on the list"), Router.RemoveIgnoreByName(W[1].Key, TEXT("Ada")), EDAChatResult::NotIgnored);
	TestEqual(TEXT("List empty"), Router.GetIgnored(W[1].Key).Num(), 0);

	FDAChatRouter Small = MakeRouter();
	Small.Rules.MaxIgnored = 2;
	TestEqual(TEXT("First"), Small.AddIgnore(W[0].Key, W[1].Key, TEXT("Bram")), EDAChatResult::Ok);
	TestEqual(TEXT("Second"), Small.AddIgnore(W[0].Key, W[2].Key, TEXT("Cora")), EDAChatResult::Ok);
	TestEqual(TEXT("Third is over the cap"), Small.AddIgnore(W[0].Key, W[3].Key, TEXT("Dov")), EDAChatResult::IgnoreListFull);
	TestEqual(TEXT("Renaming an existing entry is still fine when full"), Small.AddIgnore(W[0].Key, W[1].Key, TEXT("Bram the Bold")),
		EDAChatResult::AlreadyIgnored);
	const TArray<FDAChatIgnoreEntry> List = Small.GetIgnored(W[0].Key);
	TestEqual(TEXT("Two on the list"), List.Num(), 2);
	TestEqual(TEXT("Newest name kept"), List[0].Name, FString(TEXT("Bram the Bold")));

	FDAChatRouter Loaded = MakeRouter();
	Loaded.Rules.MaxIgnored = 2;
	Loaded.SetIgnored(W[0].Key, {FDAChatIgnoreEntry{W[1].Key, TEXT("Bram")}, FDAChatIgnoreEntry{W[1].Key, TEXT("Bram")},
		FDAChatIgnoreEntry{W[0].Key, TEXT("Ada")}, FDAChatIgnoreEntry{FDAPlayerKey(), TEXT("?")}, FDAChatIgnoreEntry{W[2].Key, TEXT("Cora")},
		FDAChatIgnoreEntry{W[3].Key, TEXT("Dov")}});
	const TArray<FDAChatIgnoreEntry> LoadedList = Loaded.GetIgnored(W[0].Key);
	TestEqual(TEXT("Loading drops duplicates, self and blanks, then caps"), LoadedList.Num(), 2);
	TestTrue(TEXT("Loaded keeps Bram"), Loaded.IsIgnoring(W[0].Key, W[1].Key));
	TestTrue(TEXT("Loaded keeps Cora"), Loaded.IsIgnoring(W[0].Key, W[2].Key));
	TestFalse(TEXT("Loaded cut Dov"), Loaded.IsIgnoring(W[0].Key, W[3].Key));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatPruneTest, "DA.Gameplay.Chat.Prune", DAChatTests::TestFlags)
bool FDAChatPruneTest::RunTest(const FString& Parameters)
{
	using namespace DAChatTests;
	FDAChatRouter Router = MakeRouter();
	const TArray<FDAChatParticipant> W = World();
	for (int32 I = 0; I < 5; ++I)
	{
		Router.Route(W[0], EDAChatChannel::Nearby, FString::Printf(TEXT("l%d"), I), FString(), W, 0.0, Unix0);
	}
	Router.Mute(W[1].Key, 5.0);
	Router.PruneIdle(1.0);
	TestFalse(TEXT("Pruning early keeps an empty bucket empty"), Router.TryConsumeToken(W[0].Key, 1.0));
	TestTrue(TEXT("Pruning early keeps a running mute"), Router.IsMuted(W[1].Key, 1.0));
	Router.PruneIdle(1000.0);
	TestFalse(TEXT("Expired mute dropped"), Router.IsMuted(W[1].Key, 1000.0));
	TestEqual(TEXT("After pruning the repeat memory is gone"), Router.Route(W[0], EDAChatChannel::Nearby, TEXT("l4"), FString(), W, 1000.0, Unix0).Result,
		EDAChatResult::Ok);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatCommandsTest, "DA.Gameplay.Chat.Commands", DAChatTests::TestFlags)
bool FDAChatCommandsTest::RunTest(const FString& Parameters)
{
	using namespace DAChatCommands;
	const FString None;

	FDAChatParsedLine L = ParseLine(TEXT("   "), EDAChatChannel::Nearby, None, None);
	TestTrue(TEXT("Blank does nothing"), L.Kind == EDAChatLineKind::Nothing);

	L = ParseLine(TEXT(" hello there "), EDAChatChannel::Guild, None, None);
	TestTrue(TEXT("Plain line sends"), L.Kind == EDAChatLineKind::Send);
	TestEqual(TEXT("...on the default channel"), L.Channel, EDAChatChannel::Guild);
	TestEqual(TEXT("...trimmed"), L.Text, FString(TEXT("hello there")));

	L = ParseLine(TEXT("/g gathering at the gate"), EDAChatChannel::Nearby, None, None);
	TestEqual(TEXT("/g sends to guild"), L.Channel, EDAChatChannel::Guild);
	TestEqual(TEXT("/g text"), L.Text, FString(TEXT("gathering at the gate")));
	TestEqual(TEXT("/GUILD works"), ParseLine(TEXT("/GUILD hi"), EDAChatChannel::Nearby, None, None).Channel, EDAChatChannel::Guild);
	TestEqual(TEXT("/s is nearby"), ParseLine(TEXT("/s hi"), EDAChatChannel::Guild, None, None).Channel, EDAChatChannel::Nearby);
	TestEqual(TEXT("/rg is region"), ParseLine(TEXT("/rg hi"), EDAChatChannel::Nearby, None, None).Channel, EDAChatChannel::Region);
	TestEqual(TEXT("/zone is region"), ParseLine(TEXT("/zone hi"), EDAChatChannel::Nearby, None, None).Channel, EDAChatChannel::Region);
	TestEqual(TEXT("/p is party"), ParseLine(TEXT("/p hi"), EDAChatChannel::Nearby, None, None).Channel, EDAChatChannel::Party);

	L = ParseLine(TEXT("/g"), EDAChatChannel::Nearby, None, None);
	TestTrue(TEXT("/g alone switches the default"), L.Kind == EDAChatLineKind::SetChannel);
	TestEqual(TEXT("/g alone: guild"), L.Channel, EDAChatChannel::Guild);

	L = ParseLine(TEXT("/w Ada meet me at the well"), EDAChatChannel::Nearby, None, None);
	TestTrue(TEXT("/w sends a whisper"), L.Kind == EDAChatLineKind::Send);
	TestEqual(TEXT("/w channel"), L.Channel, EDAChatChannel::Whisper);
	TestEqual(TEXT("/w target"), L.Target, FString(TEXT("Ada")));
	TestEqual(TEXT("/w text"), L.Text, FString(TEXT("meet me at the well")));

	L = ParseLine(TEXT("/tell \"Ada Wren\" hi there"), EDAChatChannel::Nearby, None, None);
	TestEqual(TEXT("Quoted target"), L.Target, FString(TEXT("Ada Wren")));
	TestEqual(TEXT("Quoted target text"), L.Text, FString(TEXT("hi there")));

	L = ParseLine(TEXT("/w Ada"), EDAChatChannel::Nearby, None, None);
	TestTrue(TEXT("/w name alone makes whispers to them the default"), L.Kind == EDAChatLineKind::SetChannel);
	TestEqual(TEXT("/w name alone: target"), L.Target, FString(TEXT("Ada")));
	TestTrue(TEXT("/w with no name is invalid"), ParseLine(TEXT("/w"), EDAChatChannel::Nearby, None, None).Kind == EDAChatLineKind::Invalid);

	L = ParseLine(TEXT("hi again"), EDAChatChannel::Whisper, TEXT("Ada"), None);
	TestEqual(TEXT("Sticky whisper target"), L.Target, FString(TEXT("Ada")));
	TestTrue(TEXT("Whisper default with no target is invalid"), ParseLine(TEXT("hi"), EDAChatChannel::Whisper, None, None).Kind == EDAChatLineKind::Invalid);
	TestEqual(TEXT("System default falls back to nearby"), ParseLine(TEXT("hi"), EDAChatChannel::System, None, None).Channel, EDAChatChannel::Nearby);

	L = ParseLine(TEXT("/r on my way"), EDAChatChannel::Nearby, None, TEXT("Bram"));
	TestEqual(TEXT("/r whispers the last sender"), L.Target, FString(TEXT("Bram")));
	TestEqual(TEXT("/r text"), L.Text, FString(TEXT("on my way")));
	TestTrue(TEXT("/r with nobody to answer is invalid"), ParseLine(TEXT("/r hi"), EDAChatChannel::Nearby, None, None).Kind == EDAChatLineKind::Invalid);

	L = ParseLine(TEXT("/ignore Spammy McSpam"), EDAChatChannel::Nearby, None, None);
	TestTrue(TEXT("/ignore"), L.Kind == EDAChatLineKind::Ignore);
	TestEqual(TEXT("/ignore takes the whole name"), L.Target, FString(TEXT("Spammy McSpam")));
	TestTrue(TEXT("/ignore alone lists"), ParseLine(TEXT("/ignore"), EDAChatChannel::Nearby, None, None).Kind == EDAChatLineKind::ListIgnored);
	L = ParseLine(TEXT("/unignore \"Ada Wren\""), EDAChatChannel::Nearby, None, None);
	TestTrue(TEXT("/unignore"), L.Kind == EDAChatLineKind::Unignore);
	TestEqual(TEXT("/unignore quoted"), L.Target, FString(TEXT("Ada Wren")));
	TestTrue(TEXT("/unignore alone is invalid"), ParseLine(TEXT("/unignore"), EDAChatChannel::Nearby, None, None).Kind == EDAChatLineKind::Invalid);
	TestTrue(TEXT("/help"), ParseLine(TEXT("/help"), EDAChatChannel::Nearby, None, None).Kind == EDAChatLineKind::Help);

	L = ParseLine(TEXT("/Teleport  Ada 10 20"), EDAChatChannel::Nearby, None, None);
	TestTrue(TEXT("Unknown commands are handed on"), L.Kind == EDAChatLineKind::Unhandled);
	TestEqual(TEXT("...lower-cased"), L.Command, FString(TEXT("teleport")));
	TestEqual(TEXT("...with their arguments"), L.Args, FString(TEXT("Ada 10 20")));

	L = ParseLine(TEXT("//shrug"), EDAChatChannel::Region, None, None);
	TestTrue(TEXT("// sends a literal slash"), L.Kind == EDAChatLineKind::Send);
	TestEqual(TEXT("// text"), L.Text, FString(TEXT("/shrug")));
	TestEqual(TEXT("// channel"), L.Channel, EDAChatChannel::Region);
	TestTrue(TEXT("A lone slash does nothing"), ParseLine(TEXT("/"), EDAChatChannel::Nearby, None, None).Kind == EDAChatLineKind::Nothing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatDisplayTest, "DA.Gameplay.Chat.Display", DAChatTests::TestFlags)
bool FDAChatDisplayTest::RunTest(const FString& Parameters)
{
	using namespace DAChatCommands;

	TestTrue(TEXT("All shows guild"), ShowsInTab(EDAChatChannel::Guild, EDAChatTab::All));
	TestTrue(TEXT("Guild tab shows guild"), ShowsInTab(EDAChatChannel::Guild, EDAChatTab::Guild));
	TestFalse(TEXT("Guild tab hides nearby"), ShowsInTab(EDAChatChannel::Nearby, EDAChatTab::Guild));
	TestTrue(TEXT("System shows in every tab"), ShowsInTab(EDAChatChannel::System, EDAChatTab::Party));
	TestFalse(TEXT("Whispers stay out of the region tab"), ShowsInTab(EDAChatChannel::Whisper, EDAChatTab::Region));
	TestTrue(TEXT("Whispers show in the whisper tab"), ShowsInTab(EDAChatChannel::Whisper, EDAChatTab::Whisper));
	TestEqual(TEXT("All tab sends nearby"), DefaultChannelForTab(EDAChatTab::All), EDAChatChannel::Nearby);
	TestEqual(TEXT("Guild tab sends guild"), DefaultChannelForTab(EDAChatTab::Guild), EDAChatChannel::Guild);

	FDAChatMessage M;
	M.Channel = EDAChatChannel::Guild;
	M.SenderName = TEXT("Ada");
	M.Text = TEXT("ready");
	TestEqual(TEXT("Guild line"), FormatChatLine(M), FString(TEXT("[Guild] Ada: ready")));
	M.Channel = EDAChatChannel::Whisper;
	TestEqual(TEXT("Incoming whisper"), FormatChatLine(M), FString(TEXT("[From Ada] ready")));
	M.bOutgoing = true;
	M.TargetName = TEXT("Bram");
	TestEqual(TEXT("Outgoing whisper"), FormatChatLine(M), FString(TEXT("[To Bram] ready")));
	FDAChatMessage S = FDAChatRouter::MakeSystemMessage(TEXT("Server restarts in 5 minutes."), 1);
	TestEqual(TEXT("System line"), FormatChatLine(S), FString(TEXT("[System] Server restarts in 5 minutes.")));
	TestTrue(TEXT("Help has lines"), HelpLines().Num() > 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
