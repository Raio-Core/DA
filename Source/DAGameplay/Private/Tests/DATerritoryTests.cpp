// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for territory claims, upkeep, siege windows, declarations, objective capture and siege outcomes.
// Everything here is plain data (FDATerritoryMap and FDAGuildRoster): no world, actor or network is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Territory", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Territory;Quit" -unattended -nullrhi -nosound
//
// Helpers live in DATerritoryTests and are pulled in only inside each test body, so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Territory/DATerritoryMap.h"

namespace DATerritoryTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr int64 Hour = 3600;
	constexpr int64 Day = 24 * Hour;
	/** Friday 08:00 UTC (hour of week 104). */
	constexpr int64 T0 = 1800000000;
	const FName Keep(TEXT("Ashford_Keep"));
	const FName Town(TEXT("Ashford_Town"));

	FDAPlayerKey Key(const TCHAR* Name)
	{
		return FDAPlayerKey(FString(Name));
	}

	FDAGuildRules GuildRules()
	{
		FDAGuildRules R;
		R.JoinCooldownSeconds = Day;
		R.InviteRank = EDAGuildRank::Officer;
		R.ClaimTerritoryRank = EDAGuildRank::Officer;
		R.ReleaseTerritoryRank = EDAGuildRank::Leader;
		R.DeclareSiegeRank = EDAGuildRank::Officer;
		R.SetSiegeWindowRank = EDAGuildRank::Leader;
		return R;
	}

	/** Default rules, spelled out so a change to the defaults shows up as a test change. */
	FDATerritoryRules Rules()
	{
		FDATerritoryRules R;
		R.bAllowSafeZoneClaims = false;
		R.MinMembersToClaim = 3;
		R.MaxTerritoriesPerGuild = 3;
		R.ClaimProtectionSeconds = Day;
		R.UpkeepIntervalSeconds = Day;
		R.MaxMissedUpkeep = 3;
		R.MinMembersToDeclare = 5;
		R.MaxSiegesPerAttacker = 1;
		R.MinNoticeSeconds = Day;
		R.RedeclareCooldownSeconds = 7 * Day;
		R.WindowCycle = EDASiegeWindowCycle::Weekly;
		R.WindowDurationSeconds = 2 * Hour;
		R.WindowChangeCooldownSeconds = 7 * Day;
		R.CaptureSeconds = 120.f;
		R.DefenderRecaptureMultiplier = 1.f;
		R.HoldAllSecondsToWin = 60.f;
		R.MaxObjectiveStepSeconds = 5.f;
		R.CaptureProtectionSeconds = 72 * Hour;
		R.DefenceProtectionSeconds = 48 * Hour;
		return R;
	}

	FDATerritoryDefinitionData Definition(FName Id, EDAZoneRiskTier Tier = EDAZoneRiskTier::Partial, int32 Objectives = 2)
	{
		FDATerritoryDefinitionData D;
		D.TerritoryId = Id;
		D.ZoneTier = Tier;
		D.ClaimCost = 1000;
		D.UpkeepCost = 100;
		D.DeclarationCost = 500;
		D.NumObjectives = Objectives;
		D.DefaultWindowHourOfWeek = 122; // Saturday 02:00 UTC
		return D;
	}

	/** A guild whose leader is Prefix0, Prefix1 an officer, the rest recruits. Joined at Now. */
	FDAGuildId MakeGuild(FDAGuildRoster& Roster, const TCHAR* Prefix, const TCHAR* Tag, int32 Members, int64 Treasury, int64 Now = T0 - 30 * Day)
	{
		const FDAGuildRules R = GuildRules();
		auto Name = [Prefix](int32 I) { return FDAPlayerKey(FString::Printf(TEXT("%s%d"), Prefix, I)); };
		FDAGuildId Id;
		Roster.CreateGuild(Name(0), FString::Printf(TEXT("%s Company"), Tag), FString(Tag), Now, R, &Id);
		for (int32 I = 1; I < Members; ++I)
		{
			Roster.Invite(Name(0), Name(I), Now, R);
			Roster.AcceptInvite(Name(I), Id, Now, R);
		}
		if (Members > 1)
		{
			Roster.SetRank(Name(0), Name(1), EDAGuildRank::Officer, R);
		}
		if (Treasury > 0)
		{
			Roster.AddToTreasury(Id, Treasury);
		}
		return Id;
	}

	/** Defenders "def" hold Keep (claimed at T0 - 10 days, protection long gone); attackers "att" are ready to declare. */
	struct FWorld
	{
		FDAGuildRoster Roster;
		FDATerritoryMap Map;
		FDAGuildId Defenders;
		FDAGuildId Attackers;
	};

	void SetUp(FWorld& W)
	{
		W.Map.RegisterTerritory(Definition(Keep));
		W.Map.RegisterTerritory(Definition(Town));
		W.Defenders = MakeGuild(W.Roster, TEXT("def"), TEXT("DEF"), 5, 5000);
		W.Attackers = MakeGuild(W.Roster, TEXT("att"), TEXT("ATT"), 5, 5000);
		W.Map.Claim(Key(TEXT("def0")), Keep, T0 - 10 * Day, W.Roster, GuildRules(), Rules());
		// Keep upkeep current up to now so it doesn't get in the way.
		W.Map.Advance(T0, W.Roster, Rules());
	}

	TArray<FDASiegePresence> Presence(std::initializer_list<FDASiegePresence> Entries)
	{
		TArray<FDASiegePresence> Out;
		for (const FDASiegePresence& E : Entries)
		{
			Out.Add(E);
		}
		return Out;
	}

	FDASiegePresence P(int32 Attackers, int32 Defenders)
	{
		FDASiegePresence Out;
		Out.Attackers = Attackers;
		Out.Defenders = Defenders;
		return Out;
	}

	int32 CountEvents(const TArray<FDATerritoryEvent>& Events, EDATerritoryEventType Type)
	{
		int32 N = 0;
		for (const FDATerritoryEvent& E : Events)
		{
			N += E.Type == Type ? 1 : 0;
		}
		return N;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryTimeTest, "DA.Gameplay.Territory.WindowTime", DATerritoryTests::TestFlags)
bool FDATerritoryTimeTest::RunTest(const FString& Parameters)
{
	using namespace DATerritoryTests;
	TestEqual(TEXT("Unix 0 is Thursday 00:00"), FDATerritoryMap::HourOfWeek(0), 72);
	TestEqual(TEXT("1970-01-05 is Monday 00:00"), FDATerritoryMap::HourOfWeek(4 * Day), 0);
	TestEqual(TEXT("T0 is Friday 08:00"), FDATerritoryMap::HourOfWeek(T0), 104);
	TestEqual(TEXT("Sunday 23:xx"), FDATerritoryMap::HourOfWeek(4 * Day - 1), 167);

	TestEqual(TEXT("Later this week"), FDATerritoryMap::NextWindowStart(T0, 122), T0 + 18 * Hour);
	TestEqual(TEXT("Already passed this week"), FDATerritoryMap::NextWindowStart(T0, 100), T0 - 4 * Hour + 7 * Day);
	TestEqual(TEXT("Exactly now counts"), FDATerritoryMap::NextWindowStart(T0, 104), T0);
	TestEqual(TEXT("One second past waits a week"), FDATerritoryMap::NextWindowStart(T0 + 1, 104), T0 + 7 * Day);
	TestEqual(TEXT("Out of range clamps"), FDATerritoryMap::NextWindowStart(T0, 500), FDATerritoryMap::NextWindowStart(T0, 167));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryClaimTest, "DA.Gameplay.Territory.Claims", DATerritoryTests::TestFlags)
bool FDATerritoryClaimTest::RunTest(const FString& Parameters)
{
	using namespace DATerritoryTests;
	const FDAGuildRules GR = GuildRules();
	FDATerritoryRules R = Rules();
	FDAGuildRoster Roster;
	FDATerritoryMap Map;
	Map.RegisterTerritory(Definition(Keep));
	Map.RegisterTerritory(Definition(TEXT("Heartland_Farm"), EDAZoneRiskTier::Safe));
	TestFalse(TEXT("No ID, no territory"), Map.RegisterTerritory(FDATerritoryDefinitionData()));

	const FDAGuildId Small = MakeGuild(Roster, TEXT("s"), TEXT("SML"), 2, 5000);
	const FDAGuildId Poor = MakeGuild(Roster, TEXT("p"), TEXT("POR"), 3, 999);
	const FDAGuildId Rich = MakeGuild(Roster, TEXT("r"), TEXT("RCH"), 3, 5000);

	TestEqual(TEXT("Unknown"), Map.Claim(Key(TEXT("r0")), TEXT("Nowhere"), T0, Roster, GR, R), EDATerritoryResult::UnknownTerritory);
	TestEqual(TEXT("Heartland is crown land"), Map.Claim(Key(TEXT("r0")), TEXT("Heartland_Farm"), T0, Roster, GR, R), EDATerritoryResult::SafeZone);
	TestEqual(TEXT("Outsider"), Map.Claim(Key(TEXT("nobody")), Keep, T0, Roster, GR, R), EDATerritoryResult::NotInGuild);
	TestEqual(TEXT("Recruit can't claim"), Map.Claim(Key(TEXT("r2")), Keep, T0, Roster, GR, R), EDATerritoryResult::RankTooLow);
	TestEqual(TEXT("Too few members"), Map.Claim(Key(TEXT("s0")), Keep, T0, Roster, GR, R), EDATerritoryResult::NotEnoughMembers);
	TestEqual(TEXT("Too poor"), Map.Claim(Key(TEXT("p0")), Keep, T0, Roster, GR, R), EDATerritoryResult::NotEnoughTreasury);
	TestEqual(TEXT("Poor guild kept its coin"), Roster.FindGuild(Poor)->Treasury, int64(999));

	TArray<FDATerritoryEvent> Events;
	TestEqual(TEXT("Officer claims"), Map.Claim(Key(TEXT("r1")), Keep, T0, Roster, GR, R, &Events), EDATerritoryResult::Ok);
	const FDATerritoryState* State = Map.FindTerritory(Keep);
	TestEqual(TEXT("Owner"), State->Owner, Rich);
	TestEqual(TEXT("Cost paid"), Roster.FindGuild(Rich)->Treasury, int64(4000));
	TestEqual(TEXT("Fresh claim protected"), State->ProtectedUntil, T0 + Day);
	TestEqual(TEXT("First upkeep in a day"), State->NextUpkeepAt, T0 + Day);
	TestEqual(TEXT("Default window"), State->WindowHourOfWeek, 122);
	TestEqual(TEXT("Claimed event"), CountEvents(Events, EDATerritoryEventType::Claimed), 1);
	TestEqual(TEXT("Taken"), Map.Claim(Key(TEXT("p0")), Keep, T0, Roster, GR, R), EDATerritoryResult::AlreadyOwned);

	// Territory cap.
	R.MaxTerritoriesPerGuild = 1;
	Map.RegisterTerritory(Definition(Town));
	TestEqual(TEXT("Cap"), Map.Claim(Key(TEXT("r0")), Town, T0, Roster, GR, R), EDATerritoryResult::TooManyTerritories);

	// Re-registering a definition keeps the owner.
	FDATerritoryDefinitionData Changed = Definition(Keep);
	Changed.UpkeepCost = 250;
	Map.RegisterTerritory(Changed);
	TestEqual(TEXT("Owner kept on refresh"), Map.GetOwner(Keep), Rich);
	TestEqual(TEXT("Definition refreshed"), Map.FindTerritory(Keep)->Definition.UpkeepCost, int64(250));

	// Release: leader only.
	TestEqual(TEXT("Officer can't release"), Map.Release(Key(TEXT("r1")), Keep, T0, Roster, GR), EDATerritoryResult::RankTooLow);
	TestEqual(TEXT("Other guild can't release"), Map.Release(Key(TEXT("p0")), Keep, T0, Roster, GR), EDATerritoryResult::NotOwner);
	TestEqual(TEXT("Leader releases"), Map.Release(Key(TEXT("r0")), Keep, T0, Roster, GR), EDATerritoryResult::Ok);
	TestFalse(TEXT("Unowned"), Map.FindTerritory(Keep)->IsOwned());
	TestEqual(TEXT("No refund on release"), Roster.FindGuild(Rich)->Treasury, int64(4000));

	R.bAllowSafeZoneClaims = true;
	TestEqual(TEXT("Safe zone allowed when on"), Map.Claim(Key(TEXT("r0")), TEXT("Heartland_Farm"), T0, Roster, GR, R), EDATerritoryResult::Ok);
	(void)Small;
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryUpkeepTest, "DA.Gameplay.Territory.Upkeep", DATerritoryTests::TestFlags)
bool FDATerritoryUpkeepTest::RunTest(const FString& Parameters)
{
	using namespace DATerritoryTests;
	const FDATerritoryRules R = Rules();
	FDAGuildRoster Roster;
	FDATerritoryMap Map;
	Map.RegisterTerritory(Definition(Keep));
	const FDAGuildId G = MakeGuild(Roster, TEXT("g"), TEXT("GLD"), 3, 1200);
	Map.Claim(Key(TEXT("g0")), Keep, T0, Roster, GuildRules(), R);
	TestEqual(TEXT("Paid the claim"), Roster.FindGuild(G)->Treasury, int64(200));

	TArray<FDATerritoryEvent> Events;
	Map.Advance(T0 + Day - 1, Roster, R, &Events);
	TestEqual(TEXT("Nothing due yet"), Events.Num(), 0);
	Map.Advance(T0 + Day, Roster, R, &Events);
	TestEqual(TEXT("Day 1 paid"), Roster.FindGuild(G)->Treasury, int64(100));
	Map.Advance(T0 + 2 * Day, Roster, R, &Events);
	TestEqual(TEXT("Day 2 paid"), Roster.FindGuild(G)->Treasury, int64(0));
	TestEqual(TEXT("Two payments"), CountEvents(Events, EDATerritoryEventType::UpkeepPaid), 2);

	Map.Advance(T0 + 3 * Day, Roster, R, &Events);
	Map.Advance(T0 + 4 * Day, Roster, R, &Events);
	TestEqual(TEXT("Two misses"), Map.FindTerritory(Keep)->MissedUpkeep, 2);
	TestTrue(TEXT("Still held"), Map.FindTerritory(Keep)->IsOwned());

	// Paying again clears the count.
	Roster.AddToTreasury(G, 100);
	Map.Advance(T0 + 5 * Day, Roster, R, &Events);
	TestEqual(TEXT("Paid, misses cleared"), Map.FindTerritory(Keep)->MissedUpkeep, 0);

	// Three misses in one catch-up (server was down) release it.
	Events.Reset();
	Map.Advance(T0 + 8 * Day, Roster, R, &Events);
	TestEqual(TEXT("Three misses"), CountEvents(Events, EDATerritoryEventType::UpkeepMissed), 3);
	TestEqual(TEXT("Lost"), CountEvents(Events, EDATerritoryEventType::LostToUpkeep), 1);
	TestFalse(TEXT("Released"), Map.FindTerritory(Keep)->IsOwned());

	// A very long outage is capped, not charged in full.
	Roster.AddToTreasury(G, 100000);
	Map.Claim(Key(TEXT("g0")), Keep, T0 + 9 * Day, Roster, GuildRules(), R);
	const int64 Before = Roster.FindGuild(G)->Treasury;
	Map.Advance(T0 + 9 * Day + 400 * Day, Roster, R);
	TestEqual(TEXT("At most 64 intervals charged"), Before - Roster.FindGuild(G)->Treasury, int64(64 * 100));
	TestTrue(TEXT("Next upkeep moved past now"), Map.FindTerritory(Keep)->NextUpkeepAt > T0 + 409 * Day);

	// The owner guild disappearing frees the land.
	Roster.Guilds.Remove(G);
	Events.Reset();
	Map.Advance(T0 + 410 * Day, Roster, R, &Events);
	TestFalse(TEXT("Ownerless land freed"), Map.FindTerritory(Keep)->IsOwned());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryDeclareTest, "DA.Gameplay.Territory.Declare", DATerritoryTests::TestFlags)
bool FDATerritoryDeclareTest::RunTest(const FString& Parameters)
{
	using namespace DATerritoryTests;
	const FDAGuildRules GR = GuildRules();
	FDATerritoryRules R = Rules();
	FWorld W;
	SetUp(W);

	TestEqual(TEXT("Unowned land can't be sieged"), W.Map.CanDeclareSiege(Key(TEXT("att0")), Town, T0, W.Roster, GR, R), EDATerritoryResult::Unowned);
	TestEqual(TEXT("Not your own"), W.Map.CanDeclareSiege(Key(TEXT("def0")), Keep, T0, W.Roster, GR, R), EDATerritoryResult::OwnGuild);
	TestEqual(TEXT("Recruit can't declare"), W.Map.CanDeclareSiege(Key(TEXT("att3")), Keep, T0, W.Roster, GR, R), EDATerritoryResult::RankTooLow);
	TestEqual(TEXT("Outsider"), W.Map.CanDeclareSiege(Key(TEXT("nobody")), Keep, T0, W.Roster, GR, R), EDATerritoryResult::NotInGuild);

	// Small guilds can't declare.
	MakeGuild(W.Roster, TEXT("tiny"), TEXT("TNY"), 4, 5000);
	TestEqual(TEXT("Too few"), W.Map.CanDeclareSiege(Key(TEXT("tiny0")), Keep, T0, W.Roster, GR, R), EDATerritoryResult::NotEnoughMembers);

	// Fresh claims are protected.
	W.Map.Claim(Key(TEXT("def0")), Town, T0, W.Roster, GR, R);
	TestEqual(TEXT("Protected"), W.Map.CanDeclareSiege(Key(TEXT("att0")), Town, T0 + Day - 1, W.Roster, GR, R), EDATerritoryResult::Protected);

	int64 SiegeId = 0;
	TArray<FDATerritoryEvent> Events;
	TestEqual(TEXT("Officer declares"), W.Map.DeclareSiege(Key(TEXT("att1")), Keep, T0, W.Roster, GR, R, &SiegeId, &Events), EDATerritoryResult::Ok);
	const FDASiege* Siege = W.Map.FindSiege(SiegeId);
	if (!TestNotNull(TEXT("Siege"), Siege))
	{
		return false;
	}
	// Notice runs to Saturday 08:00, past this week's Saturday 02:00 window, so it is next Saturday 02:00.
	TestEqual(TEXT("Starts at the first window after the notice"), Siege->StartsAt, T0 + 18 * Hour + 7 * Day);
	TestEqual(TEXT("Window length"), Siege->EndsAt - Siege->StartsAt, 2 * Hour);
	TestEqual(TEXT("Scheduled"), Siege->Phase, EDASiegePhase::Scheduled);
	TestEqual(TEXT("Objectives from the definition"), Siege->Objectives.Num(), 2);
	TestEqual(TEXT("Cost taken"), W.Roster.FindGuild(W.Attackers)->Treasury, int64(4500));
	TestEqual(TEXT("Escrowed"), Siege->EscrowedCost, int64(500));
	TestEqual(TEXT("Declared event"), CountEvents(Events, EDATerritoryEventType::SiegeDeclared), 1);
	TestEqual(TEXT("Territory points at it"), W.Map.FindTerritory(Keep)->SiegeId, SiegeId);

	TestEqual(TEXT("One siege per territory"), W.Map.CanDeclareSiege(Key(TEXT("tiny0")), Keep, T0, W.Roster, GR, R), EDATerritoryResult::SiegePending);
	TestEqual(TEXT("One siege per attacker"), W.Map.CanDeclareSiege(Key(TEXT("att0")), Town, T0 + 2 * Day, W.Roster, GR, R), EDATerritoryResult::TooManySieges);
	TestEqual(TEXT("Defenders can't release mid-siege"), W.Map.Release(Key(TEXT("def0")), Keep, T0, W.Roster, GR), EDATerritoryResult::SiegePending);
	TestTrue(TEXT("Both guilds locked"), W.Map.IsSiegeLocked(W.Attackers) && W.Map.IsSiegeLocked(W.Defenders));

	// Moving the window now doesn't move the scheduled siege.
	TestEqual(TEXT("Leader moves window"), W.Map.SetSiegeWindow(Key(TEXT("def0")), Keep, 30, T0, W.Roster, GR, R), EDATerritoryResult::Ok);
	TestEqual(TEXT("Siege keeps its time"), W.Map.FindSiege(SiegeId)->StartsAt, T0 + 18 * Hour + 7 * Day);
	TestEqual(TEXT("Window change cooldown"), W.Map.SetSiegeWindow(Key(TEXT("def0")), Keep, 40, T0 + Day, W.Roster, GR, R), EDATerritoryResult::WindowCooldown);
	TestEqual(TEXT("Bad window"), W.Map.SetSiegeWindow(Key(TEXT("def0")), Town, 168, T0, W.Roster, GR, R), EDATerritoryResult::InvalidWindow);
	TestEqual(TEXT("Officer can't move window"), W.Map.SetSiegeWindow(Key(TEXT("def1")), Town, 30, T0, W.Roster, GR, R), EDATerritoryResult::RankTooLow);

	// Treasury and territory cap.
	FWorld Poor;
	SetUp(Poor);
	Poor.Roster.TakeFromTreasury(Poor.Attackers, 4600);
	TestEqual(TEXT("Can't afford"), Poor.Map.CanDeclareSiege(Key(TEXT("att0")), Keep, T0, Poor.Roster, GR, R), EDATerritoryResult::NotEnoughTreasury);
	R.MaxTerritoriesPerGuild = 1;
	Poor.Roster.AddToTreasury(Poor.Attackers, 5000);
	Poor.Map.Claim(Key(TEXT("att0")), Town, T0, Poor.Roster, GR, R);
	TestEqual(TEXT("Must be able to hold it"), Poor.Map.CanDeclareSiege(Key(TEXT("att0")), Keep, T0, Poor.Roster, GR, R), EDATerritoryResult::TooManyTerritories);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryCaptureTest, "DA.Gameplay.Territory.Capture", DATerritoryTests::TestFlags)
bool FDATerritoryCaptureTest::RunTest(const FString& Parameters)
{
	using namespace DATerritoryTests;
	const FDAGuildRules GR = GuildRules();
	const FDATerritoryRules R = Rules();
	FWorld W;
	SetUp(W);
	int64 Id = 0;
	W.Map.DeclareSiege(Key(TEXT("att1")), Keep, T0, W.Roster, GR, R, &Id);
	const int64 Start = W.Map.FindSiege(Id)->StartsAt;

	TestEqual(TEXT("Not active before the window"), W.Map.StepSiege(Id, Presence({ P(1, 0), P(1, 0) }), 1.f, Start - 1, W.Roster, R), EDATerritoryResult::SiegeNotActive);
	TArray<FDATerritoryEvent> Events;
	W.Map.Advance(Start - 1, W.Roster, R, &Events);
	TestEqual(TEXT("Still scheduled"), W.Map.FindSiege(Id)->Phase, EDASiegePhase::Scheduled);
	W.Map.Advance(Start, W.Roster, R, &Events);
	TestEqual(TEXT("Active at the window"), W.Map.FindSiege(Id)->Phase, EDASiegePhase::Active);
	TestEqual(TEXT("Started event"), CountEvents(Events, EDATerritoryEventType::SiegeStarted), 1);
	TestTrue(TEXT("Found as active"), W.Map.FindActiveSiegeAt(Keep) != nullptr);

	TestEqual(TEXT("Wrong objective count"), W.Map.StepSiege(Id, Presence({ P(1, 0) }), 1.f, Start, W.Roster, R), EDATerritoryResult::BadObjectiveData);
	TestEqual(TEXT("Negative counts"), W.Map.StepSiege(Id, Presence({ P(-1, 0), P(0, 0) }), 1.f, Start, W.Roster, R), EDATerritoryResult::BadObjectiveData);
	TestEqual(TEXT("Unknown siege"), W.Map.StepSiege(999, Presence({ P(1, 0), P(1, 0) }), 1.f, Start, W.Roster, R), EDATerritoryResult::NoSuchSiege);

	// Objective 0: attackers alone for 60 s = half way. Objective 1: contested, holds at 0.
	int64 Now = Start;
	for (int32 I = 0; I < 60; ++I)
	{
		W.Map.StepSiege(Id, Presence({ P(3, 0), P(3, 2) }), 1.f, ++Now, W.Roster, R);
	}
	TestEqual(TEXT("Half captured"), W.Map.FindSiege(Id)->Objectives[0].Progress, 0.5f, 0.001f);
	TestEqual(TEXT("Contested holds"), W.Map.FindSiege(Id)->Objectives[1].Progress, 0.f);

	// Defenders alone push it back at the same speed.
	for (int32 I = 0; I < 30; ++I)
	{
		W.Map.StepSiege(Id, Presence({ P(0, 1), P(0, 0) }), 1.f, ++Now, W.Roster, R);
	}
	TestEqual(TEXT("Pushed back"), W.Map.FindSiege(Id)->Objectives[0].Progress, 0.25f, 0.001f);

	// A huge step (server hitch) is capped at 5 s.
	W.Map.StepSiege(Id, Presence({ P(1, 0), P(0, 0) }), 1000.f, ++Now, W.Roster, R);
	TestEqual(TEXT("Hitch capped"), W.Map.FindSiege(Id)->Objectives[0].Progress, 0.25f + 5.f / 120.f, 0.001f);
	W.Map.StepSiege(Id, Presence({ P(1, 0), P(0, 0) }), -50.f, ++Now, W.Roster, R);
	TestEqual(TEXT("Negative step ignored"), W.Map.FindSiege(Id)->Objectives[0].Progress, 0.25f + 5.f / 120.f, 0.001f);

	// Take objective 0 fully; it flips exactly once.
	Events.Reset();
	for (int32 I = 0; I < 120; ++I)
	{
		W.Map.StepSiege(Id, Presence({ P(1, 0), P(0, 0) }), 1.f, ++Now, W.Roster, R, &Events);
	}
	TestEqual(TEXT("Taken"), W.Map.FindSiege(Id)->Objectives[0].Holder, EDASiegeSide::Attacker);
	TestEqual(TEXT("One take event"), CountEvents(Events, EDATerritoryEventType::ObjectiveTaken), 1);

	// Defenders push it part way: attackers still hold it until it reaches zero.
	for (int32 I = 0; I < 60; ++I)
	{
		W.Map.StepSiege(Id, Presence({ P(0, 1), P(0, 0) }), 1.f, ++Now, W.Roster, R, &Events);
	}
	TestEqual(TEXT("Half way back, still attackers'"), W.Map.FindSiege(Id)->Objectives[0].Holder, EDASiegeSide::Attacker);
	for (int32 I = 0; I < 60; ++I)
	{
		W.Map.StepSiege(Id, Presence({ P(0, 1), P(0, 0) }), 1.f, ++Now, W.Roster, R, &Events);
	}
	TestEqual(TEXT("Retaken at zero"), W.Map.FindSiege(Id)->Objectives[0].Holder, EDASiegeSide::Defender);
	TestEqual(TEXT("One retake event"), CountEvents(Events, EDATerritoryEventType::ObjectiveRetaken), 1);
	TestEqual(TEXT("Defenders still own it"), W.Map.GetOwner(Keep), W.Defenders);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryOutcomeTest, "DA.Gameplay.Territory.Outcomes", DATerritoryTests::TestFlags)
bool FDATerritoryOutcomeTest::RunTest(const FString& Parameters)
{
	using namespace DATerritoryTests;
	const FDAGuildRules GR = GuildRules();
	const FDATerritoryRules R = Rules();

	// Attackers take both objectives and hold them for 60 s.
	{
		FWorld W;
		SetUp(W);
		int64 Id = 0;
		W.Map.DeclareSiege(Key(TEXT("att1")), Keep, T0, W.Roster, GR, R, &Id);
		const int64 Start = W.Map.FindSiege(Id)->StartsAt;
		W.Map.Advance(Start, W.Roster, R);
		int64 Now = Start;
		TArray<FDATerritoryEvent> Events;
		for (int32 I = 0; I < 120; ++I)
		{
			W.Map.StepSiege(Id, Presence({ P(2, 0), P(2, 0) }), 1.f, ++Now, W.Roster, R, &Events);
		}
		TestEqual(TEXT("Both held, clock started"), W.Map.FindSiege(Id)->AllHeldSeconds, 1.f);
		// A defender touching one objective for a moment breaks the hold-all streak without retaking it.
		for (int32 I = 0; I < 58; ++I)
		{
			W.Map.StepSiege(Id, Presence({ P(2, 0), P(2, 0) }), 1.f, ++Now, W.Roster, R, &Events);
		}
		W.Map.StepSiege(Id, Presence({ P(2, 0), P(0, 1) }), 1.f, ++Now, W.Roster, R, &Events);
		TestEqual(TEXT("Streak broken"), W.Map.FindSiege(Id)->AllHeldSeconds, 0.f);
		TestEqual(TEXT("Not won yet"), W.Map.GetOwner(Keep), W.Defenders);
		TestEqual(TEXT("Touched objective still the attackers'"), W.Map.FindSiege(Id)->Objectives[1].Holder, EDASiegeSide::Attacker);
		// With the defender gone the clock starts again from zero and needs a full 60 s.
		for (int32 I = 0; I < 59; ++I)
		{
			W.Map.StepSiege(Id, Presence({ P(2, 0), P(2, 0) }), 1.f, ++Now, W.Roster, R, &Events);
		}
		TestEqual(TEXT("59 s is not enough"), W.Map.GetOwner(Keep), W.Defenders);
		for (int32 I = 0; I < 1; ++I)
		{
			W.Map.StepSiege(Id, Presence({ P(2, 0), P(2, 0) }), 1.f, ++Now, W.Roster, R, &Events);
		}
		TestEqual(TEXT("Attackers won"), W.Map.FindSiege(Id)->Phase, EDASiegePhase::AttackersWon);
		TestEqual(TEXT("New owner"), W.Map.GetOwner(Keep), W.Attackers);
		TestEqual(TEXT("Capture protection"), W.Map.FindTerritory(Keep)->ProtectedUntil, Now + 72 * Hour);
		TestEqual(TEXT("Win event"), CountEvents(Events, EDATerritoryEventType::SiegeWonByAttackers), 1);
		TestEqual(TEXT("Territory free of sieges"), W.Map.FindTerritory(Keep)->SiegeId, int64(0));
		TestFalse(TEXT("Locks lifted"), W.Map.IsSiegeLocked(W.Attackers) || W.Map.IsSiegeLocked(W.Defenders));
		TestEqual(TEXT("Declaration cost spent"), W.Roster.FindGuild(W.Attackers)->Treasury, int64(4500));
		TestEqual(TEXT("Nothing left in escrow"), W.Map.FindSiege(Id)->EscrowedCost, int64(0));
		TestEqual(TEXT("Steps after the win do nothing"), W.Map.StepSiege(Id, Presence({ P(2, 0), P(2, 0) }), 1.f, ++Now, W.Roster, R), EDATerritoryResult::SiegeNotActive);
		W.Map.Advance(Now + 1, W.Roster, R);
		TestNull(TEXT("Closed siege dropped on the next pass"), W.Map.FindSiege(Id));
		TestEqual(TEXT("New owners may move the window at once"), W.Map.SetSiegeWindow(Key(TEXT("att0")), Keep, 10, Now + 2, W.Roster, GR, R), EDATerritoryResult::Ok);
	}

	// Window closes with the attackers short: defenders win, protection and redeclare cooldown apply.
	{
		FWorld W;
		SetUp(W);
		int64 Id = 0;
		W.Map.DeclareSiege(Key(TEXT("att1")), Keep, T0, W.Roster, GR, R, &Id);
		const FDASiege Siege = *W.Map.FindSiege(Id);
		W.Map.Advance(Siege.StartsAt, W.Roster, R);
		for (int64 Now = Siege.StartsAt + 1; Now < Siege.StartsAt + 200; ++Now)
		{
			W.Map.StepSiege(Id, Presence({ P(2, 0), P(0, 0) }), 1.f, Now, W.Roster, R);
		}
		TArray<FDATerritoryEvent> Events;
		W.Map.Advance(Siege.EndsAt, W.Roster, R, &Events);
		TestEqual(TEXT("Defenders won"), W.Map.FindSiege(Id)->Phase, EDASiegePhase::DefendersWon);
		TestEqual(TEXT("Still theirs"), W.Map.GetOwner(Keep), W.Defenders);
		TestEqual(TEXT("Defence protection"), W.Map.FindTerritory(Keep)->ProtectedUntil, Siege.EndsAt + 48 * Hour);
		TestEqual(TEXT("Defence event"), CountEvents(Events, EDATerritoryEventType::SiegeWonByDefenders), 1);
		TestEqual(TEXT("Escrow spent on a fought siege"), W.Map.FindSiege(Id)->EscrowedCost, int64(0));
		TestEqual(TEXT("No refund for losing"), W.Roster.FindGuild(W.Attackers)->Treasury, int64(4500));
		TestEqual(TEXT("Same attacker must wait"), W.Map.CanDeclareSiege(Key(TEXT("att0")), Keep, Siege.EndsAt + 3 * Day, W.Roster, GR, R),
			EDATerritoryResult::RedeclareCooldown);
		W.Map.Advance(Siege.EndsAt + 7 * Day, W.Roster, R);
		TestEqual(TEXT("Cooldown over"), W.Map.CanDeclareSiege(Key(TEXT("att0")), Keep, Siege.EndsAt + 7 * Day, W.Roster, GR, R), EDATerritoryResult::Ok);
	}

	// A step that arrives after the window closed ends the siege for the defenders rather than counting.
	{
		FWorld W;
		SetUp(W);
		int64 Id = 0;
		W.Map.DeclareSiege(Key(TEXT("att1")), Keep, T0, W.Roster, GR, R, &Id);
		const FDASiege Siege = *W.Map.FindSiege(Id);
		W.Map.Advance(Siege.StartsAt, W.Roster, R);
		TestEqual(TEXT("Late step"), W.Map.StepSiege(Id, Presence({ P(9, 0), P(9, 0) }), 1.f, Siege.EndsAt, W.Roster, R), EDATerritoryResult::SiegeNotActive);
		TestEqual(TEXT("Defenders held"), W.Map.FindSiege(Id)->Phase, EDASiegePhase::DefendersWon);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryEligibilityTest, "DA.Gameplay.Territory.Eligibility", DATerritoryTests::TestFlags)
bool FDATerritoryEligibilityTest::RunTest(const FString& Parameters)
{
	using namespace DATerritoryTests;
	const FDAGuildRules GR = GuildRules();
	const FDATerritoryRules R = Rules();
	FWorld W;
	SetUp(W);
	int64 Id = 0;
	W.Map.DeclareSiege(Key(TEXT("att1")), Keep, T0, W.Roster, GR, R, &Id);

	// A mercenary joins the attackers after the declaration.
	W.Roster.Invite(Key(TEXT("att0")), Key(TEXT("merc")), T0 + Hour, GR);
	W.Roster.AcceptInvite(Key(TEXT("merc")), W.Attackers, T0 + Hour, GR);

	const FDASiege& Siege = *W.Map.FindSiege(Id);
	TestEqual(TEXT("Attacker"), W.Map.GetSiegeSide(Siege, Key(TEXT("att3")), W.Roster), EDASiegeSide::Attacker);
	TestEqual(TEXT("Defender"), W.Map.GetSiegeSide(Siege, Key(TEXT("def3")), W.Roster), EDASiegeSide::Defender);
	TestEqual(TEXT("Late joiner counts for nothing"), W.Map.GetSiegeSide(Siege, Key(TEXT("merc")), W.Roster), EDASiegeSide::None);
	TestEqual(TEXT("Bystander"), W.Map.GetSiegeSide(Siege, Key(TEXT("nobody")), W.Roster), EDASiegeSide::None);

	TestFalse(TEXT("Not sanctioned before the window"), W.Map.IsSanctionedKill(Key(TEXT("att3")), Key(TEXT("def3")), Keep, W.Roster));
	W.Map.Advance(Siege.StartsAt, W.Roster, R);
	TestTrue(TEXT("Sanctioned: opposite sides"), W.Map.IsSanctionedKill(Key(TEXT("att3")), Key(TEXT("def3")), Keep, W.Roster));
	TestTrue(TEXT("Sanctioned both ways"), W.Map.IsSanctionedKill(Key(TEXT("def2")), Key(TEXT("att2")), Keep, W.Roster));
	TestFalse(TEXT("Not on your own side"), W.Map.IsSanctionedKill(Key(TEXT("att3")), Key(TEXT("att2")), Keep, W.Roster));
	TestFalse(TEXT("Not for the mercenary"), W.Map.IsSanctionedKill(Key(TEXT("merc")), Key(TEXT("def3")), Keep, W.Roster));
	TestFalse(TEXT("Not on bystanders"), W.Map.IsSanctionedKill(Key(TEXT("att3")), Key(TEXT("nobody")), Keep, W.Roster));
	TestFalse(TEXT("Not elsewhere"), W.Map.IsSanctionedKill(Key(TEXT("att3")), Key(TEXT("def3")), Town, W.Roster));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryCancelTest, "DA.Gameplay.Territory.Cancel", DATerritoryTests::TestFlags)
bool FDATerritoryCancelTest::RunTest(const FString& Parameters)
{
	using namespace DATerritoryTests;
	const FDAGuildRules GR = GuildRules();
	const FDATerritoryRules R = Rules();

	// The defenders vanish (an admin removed them): the attackers get their declaration cost back.
	{
		FWorld W;
		SetUp(W);
		int64 Id = 0;
		W.Map.DeclareSiege(Key(TEXT("att1")), Keep, T0, W.Roster, GR, R, &Id);
		W.Roster.Guilds.Remove(W.Defenders);
		TArray<FDATerritoryEvent> Events;
		W.Map.Advance(T0 + Hour, W.Roster, R, &Events);
		TestEqual(TEXT("Cancelled"), W.Map.FindSiege(Id)->Phase, EDASiegePhase::Cancelled);
		TestEqual(TEXT("Refunded"), W.Roster.FindGuild(W.Attackers)->Treasury, int64(5000));
		TestFalse(TEXT("Land freed"), W.Map.FindTerritory(Keep)->IsOwned());
		TestEqual(TEXT("Cancel event"), CountEvents(Events, EDATerritoryEventType::SiegeCancelled), 1);
	}

	// The attackers vanish: cancelled, nothing to refund to.
	{
		FWorld W;
		SetUp(W);
		int64 Id = 0;
		W.Map.DeclareSiege(Key(TEXT("att1")), Keep, T0, W.Roster, GR, R, &Id);
		W.Roster.Guilds.Remove(W.Attackers);
		W.Map.Advance(T0 + Hour, W.Roster, R);
		TestEqual(TEXT("Cancelled"), W.Map.FindSiege(Id)->Phase, EDASiegePhase::Cancelled);
		TestEqual(TEXT("Defenders keep it"), W.Map.GetOwner(Keep), W.Defenders);
		TestEqual(TEXT("No siege on the land"), W.Map.FindTerritory(Keep)->SiegeId, int64(0));
	}

	// Unpaid upkeep can't take land out from under a siege; it goes once the siege is over.
	{
		FWorld W;
		SetUp(W);
		int64 Id = 0;
		W.Map.DeclareSiege(Key(TEXT("att1")), Keep, T0, W.Roster, GR, R, &Id);
		const FDASiege Siege = *W.Map.FindSiege(Id);
		W.Roster.TakeFromTreasury(W.Defenders, W.Roster.FindGuild(W.Defenders)->Treasury);
		W.Map.Advance(Siege.StartsAt, W.Roster, R);
		TestTrue(TEXT("Many misses"), W.Map.FindTerritory(Keep)->MissedUpkeep >= 3);
		TestEqual(TEXT("Still held during the siege"), W.Map.GetOwner(Keep), W.Defenders);
		W.Map.Advance(Siege.EndsAt, W.Roster, R);
		TestFalse(TEXT("Released after the siege"), W.Map.FindTerritory(Keep)->IsOwned());
	}

	FString Error;
	TestTrue(TEXT("Default rules valid"), R.Validate(Error));
	FDATerritoryRules Bad = R;
	Bad.HoldAllSecondsToWin = float(Bad.WindowDurationSeconds);
	TestFalse(TEXT("Unwinnable window rejected"), Bad.Validate(Error));
	Bad = R;
	Bad.CaptureSeconds = 0.f;
	TestFalse(TEXT("Zero capture time rejected"), Bad.Validate(Error));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
