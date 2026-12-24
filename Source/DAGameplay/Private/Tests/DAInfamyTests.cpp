// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for infamy and bounties. Everything here is plain data (FDAInfamyLedger): no world, actor, coin or
// network is needed, so these run in a second.
// Run: Window > Test Automation, filter "DA.Gameplay.Infamy", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Infamy;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DAInfamyTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DABountyBoard.h"
#include "Infamy/DAInfamyLedger.h"
#include "Infamy/DAInfamyTypes.h"
#include <limits>

namespace DAInfamyTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr float Tolerance = 0.01f;

	FDAPlayerKey Key(const TCHAR* Name)
	{
		return FDAPlayerKey(FString(Name));
	}

	FDAKillReport Kill(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, EDAZoneRiskTier Zone, float KillerPower, float VictimPower, double Time = 0.0)
	{
		FDAKillReport Report;
		Report.Killer = Killer;
		Report.Victim = Victim;
		Report.ZoneTier = Zone;
		Report.bHasPowerGap = true;
		Report.KillerPower = KillerPower;
		Report.VictimPower = VictimPower;
		Report.Time = Time;
		return Report;
	}

	/** Default rules. Spelled out here so a change to the defaults shows up as a test change, not a silent drift. */
	FDAInfamyRules Rules()
	{
		FDAInfamyRules R;
		R.BaseInfamyPerKill = 40.f;
		R.MinRelativeGap = 0.25f;
		R.MinAbsoluteGap = 1.f;
		R.FullRelativeGap = 1.f;
		R.MaxGapMultiplier = 3.f;
		R.MinVictimPowerForRatio = 1.f;
		R.SafeZone = FDAInfamyZoneRules(2.f, 60.f);
		R.PartialZone = FDAInfamyZoneRules(1.f, 0.f);
		R.FullZone = FDAInfamyZoneRules(0.f, 0.f);
		R.MaxInfamy = 1000.f;
		R.WantedThreshold = 100.f;
		R.NotoriousThreshold = 300.f;
		R.InfamousThreshold = 600.f;
		R.DecayPerHour = 20.f;
		R.DecayDelaySeconds = 1800.f;
		R.WantedBountyReward = 50;
		R.NotoriousBountyReward = 150;
		R.InfamousBountyReward = 400;
		R.DistinctVictimsForFullReward = 3;
		R.TargetForfeitBasisPoints = 1000;
		R.BountyClearInfamy = 50.f;
		R.ClaimInfamyReductionShare = 0.5f;
		R.MinPlayerBounty = 10;
		R.PlayerBountyDurationSeconds = 604800.f;
		R.MaxActiveBountiesPerFunder = 5;
		R.RepeatKillWindowSeconds = 600.f;
		R.RepeatKillLimit = 1;
		R.ClaimCooldownSeconds = 1800.f;
		R.AggressionExpirySeconds = 300.f;
		return R;
	}

	const FDAPvPSeasonModifiers NeutralSeason;
	const FDAPlayerAssociationQuery NoAssociation;

	float Gain(const FDAKillReport& Report, const FDAPvPSeasonModifiers& Season = NeutralSeason, EDAInfamyTier VictimTier = EDAInfamyTier::Clean, bool bAssociated = false)
	{
		return FDAInfamyLedger::ComputeKillInfamy(Rules(), Season, Report, VictimTier, bAssociated);
	}

	void ExpectTier(FAutomationTestBase& Test, const TCHAR* What, EDAInfamyTier Actual, EDAInfamyTier Expected)
	{
		Test.TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	void ExpectBlock(FAutomationTestBase& Test, const TCHAR* What, EDABountyClaimBlock Actual, EDABountyClaimBlock Expected)
	{
		Test.TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	void ExpectCoins(FAutomationTestBase& Test, const TCHAR* What, int64 Actual, int64 Expected)
	{
		Test.TestEqual(What, Actual, Expected);
	}

	/** Killer kills distinct fresh victims in the borderland at double their power: +120 infamy each. */
	FDAKillResolution PreyOn(FDAInfamyLedger& Ledger, const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Time,
		const FDAPvPSeasonModifiers& Season = NeutralSeason)
	{
		return Ledger.ResolveKill(Kill(Killer, Victim, EDAZoneRiskTier::Partial, 20.f, 10.f, Time), Rules(), Season, NoAssociation);
	}

	/** Strong (power 20) kills Weak (power 10) in the heartland at Time: 300 infamy unless it was self-defence. */
	FDAKillResolution StrongKillsWeak(FDAInfamyLedger& Ledger, const FDAPlayerKey& Strong, const FDAPlayerKey& Weak, double Time,
		const FDAInfamyRules& R = Rules())
	{
		return Ledger.ResolveKill(Kill(Strong, Weak, EDAZoneRiskTier::Safe, 20.f, 10.f, Time), R, NeutralSeason, NoAssociation);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Gain
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyGainByGapTest, "DA.Gameplay.Infamy.Gain.ScalesWithPowerGapPastTheLine", DAInfamyTests::TestFlags)
bool FDAInfamyGainByGapTest::RunTest(const FString& Parameters)
{
	using DAInfamyTests::Gain;
	using DAInfamyTests::Kill;
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));
	constexpr EDAZoneRiskTier Border = EDAZoneRiskTier::Partial;

	TestEqual(TEXT("Even fight: nothing"), Gain(Kill(K, V, Border, 10.f, 10.f)), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Stronger victim: nothing"), Gain(Kill(K, V, Border, 10.f, 20.f)), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("20% stronger is under the 25% line: nothing"), Gain(Kill(K, V, Border, 12.f, 10.f)), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Exactly at the line: base infamy"), Gain(Kill(K, V, Border, 12.5f, 10.f)), 40.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Half way to the full gap: 1.67x"), Gain(Kill(K, V, Border, 15.f, 10.f)), 40.f * (1.f + 2.f / 3.f), DAInfamyTests::Tolerance);
	TestEqual(TEXT("Full gap: 3x"), Gain(Kill(K, V, Border, 20.f, 10.f)), 120.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Beyond the full gap: still 3x"), Gain(Kill(K, V, Border, 100.f, 10.f)), 120.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Tiny ratings: relative gap counts but absolute gap is under 1"), Gain(Kill(K, V, Border, 0.5f, 0.2f)), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Zero-power victim: ratio uses the floor, no divide by zero"), Gain(Kill(K, V, Border, 3.f, 0.f)), 120.f, DAInfamyTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyGainByZoneTest, "DA.Gameplay.Infamy.Gain.ScalesByZoneTier", DAInfamyTests::TestFlags)
bool FDAInfamyGainByZoneTest::RunTest(const FString& Parameters)
{
	using DAInfamyTests::Gain;
	using DAInfamyTests::Kill;
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));

	TestEqual(TEXT("Wilds: preying is expected, nothing"), Gain(Kill(K, V, EDAZoneRiskTier::Full, 20.f, 10.f)), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Borderland: normal rate"), Gain(Kill(K, V, EDAZoneRiskTier::Partial, 20.f, 10.f)), 120.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Heartland: double rate plus the flat crime"), Gain(Kill(K, V, EDAZoneRiskTier::Safe, 20.f, 10.f)), 300.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Heartland even fight: still the flat crime"), Gain(Kill(K, V, EDAZoneRiskTier::Safe, 10.f, 10.f)), 60.f, DAInfamyTests::Tolerance);

	FDAKillReport NoRating = Kill(K, V, EDAZoneRiskTier::Partial, 20.f, 10.f);
	NoRating.bHasPowerGap = false;
	TestEqual(TEXT("No power rating: no weaker-victim infamy"), Gain(NoRating), 0.f, DAInfamyTests::Tolerance);
	NoRating.ZoneTier = EDAZoneRiskTier::Safe;
	TestEqual(TEXT("No power rating in the heartland: flat crime only"), Gain(NoRating), 60.f, DAInfamyTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyGainExemptTest, "DA.Gameplay.Infamy.Gain.NoneForOutlawsAltsOrSuicide", DAInfamyTests::TestFlags)
bool FDAInfamyGainExemptTest::RunTest(const FString& Parameters)
{
	using DAInfamyTests::Gain;
	using DAInfamyTests::Kill;
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));
	const FDAKillReport Heartland = Kill(K, V, EDAZoneRiskTier::Safe, 20.f, 10.f);

	TestEqual(TEXT("Wanted victim: hunting outlaws is no crime"), Gain(Heartland, DAInfamyTests::NeutralSeason, EDAInfamyTier::Wanted), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Infamous victim: none"), Gain(Heartland, DAInfamyTests::NeutralSeason, EDAInfamyTier::Infamous), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Associated (alt or guildmate): none"), Gain(Heartland, DAInfamyTests::NeutralSeason, EDAInfamyTier::Clean, true), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Suicide: none"), Gain(Kill(K, K, EDAZoneRiskTier::Safe, 20.f, 10.f)), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("No killer: none"), Gain(Kill(FDAPlayerKey(), V, EDAZoneRiskTier::Safe, 20.f, 10.f)), 0.f, DAInfamyTests::Tolerance);

	const float NaN = std::numeric_limits<float>::quiet_NaN();
	const float Inf = std::numeric_limits<float>::infinity();
	TestEqual(TEXT("NaN power in the heartland: flat crime only"), Gain(Kill(K, V, EDAZoneRiskTier::Safe, NaN, 10.f)), 60.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Infinite power in the borderland: nothing"), Gain(Kill(K, V, EDAZoneRiskTier::Partial, Inf, 10.f)), 0.f, DAInfamyTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamySeasonTest, "DA.Gameplay.Infamy.Gain.SeasonRuleModifiesGain", DAInfamyTests::TestFlags)
bool FDAInfamySeasonTest::RunTest(const FString& Parameters)
{
	using DAInfamyTests::Gain;
	using DAInfamyTests::Kill;
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));

	FDAPvPSeasonModifiers BloodMoon;
	BloodMoon.SeasonId = FName(TEXT("S1_BloodMoon"));
	BloodMoon.PartialZoneGapMultiplier = 1.5f;
	BloodMoon.InfamyGainMultiplier = 2.f;
	TestEqual(TEXT("Borderland x1.5, all x2"), Gain(Kill(K, V, EDAZoneRiskTier::Partial, 12.5f, 10.f), BloodMoon), 120.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Heartland only gets the global x2"), Gain(Kill(K, V, EDAZoneRiskTier::Safe, 10.f, 10.f), BloodMoon), 120.f, DAInfamyTests::Tolerance);

	FDAPvPSeasonModifiers OutlawWilds;
	OutlawWilds.FullZoneGapMultiplier = 5.f;
	OutlawWilds.FullZoneFlatBonus = 20.f;
	TestEqual(TEXT("Wilds gap multiplier can't lift a zero base, flat bonus applies"),
		Gain(Kill(K, V, EDAZoneRiskTier::Full, 20.f, 10.f), OutlawWilds), 20.f, DAInfamyTests::Tolerance);

	FDAPvPSeasonModifiers Truce;
	Truce.InfamyGainMultiplier = 0.f;
	TestEqual(TEXT("Gain multiplier 0: nothing anywhere"), Gain(Kill(K, V, EDAZoneRiskTier::Safe, 20.f, 10.f), Truce), 0.f, DAInfamyTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyCapTest, "DA.Gameplay.Infamy.Gain.ClampedToMaxInfamy", DAInfamyTests::TestFlags)
bool FDAInfamyCapTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	FDAInfamyLedger Ledger;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FDAPlayerKey V = DAInfamyTests::Key(*FString::Printf(TEXT("Victim%d"), Index));
		Ledger.ResolveKill(DAInfamyTests::Kill(K, V, EDAZoneRiskTier::Safe, 20.f, 10.f, Index), DAInfamyTests::Rules(), DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	}
	TestEqual(TEXT("4 x 300 caps at 1000"), Ledger.GetInfamy(K), 1000.f, DAInfamyTests::Tolerance);
	DAInfamyTests::ExpectTier(*this, TEXT("Infamous at the cap"), Ledger.GetTier(K, DAInfamyTests::Rules()), EDAInfamyTier::Infamous);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Tiers and rules
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyTierTest, "DA.Gameplay.Infamy.Rules.TiersAndValidation", DAInfamyTests::TestFlags)
bool FDAInfamyTierTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	DAInfamyTests::ExpectTier(*this, TEXT("99.9 is Clean"), R.GetTierFor(99.9f), EDAInfamyTier::Clean);
	DAInfamyTests::ExpectTier(*this, TEXT("100 is Wanted"), R.GetTierFor(100.f), EDAInfamyTier::Wanted);
	DAInfamyTests::ExpectTier(*this, TEXT("300 is Notorious"), R.GetTierFor(300.f), EDAInfamyTier::Notorious);
	DAInfamyTests::ExpectTier(*this, TEXT("600 is Infamous"), R.GetTierFor(600.f), EDAInfamyTier::Infamous);
	DAInfamyTests::ExpectTier(*this, TEXT("NaN is Clean"), R.GetTierFor(std::numeric_limits<float>::quiet_NaN()), EDAInfamyTier::Clean);

	FString Error;
	TestTrue(TEXT("Default rules are valid"), FDAInfamyRules().Validate(Error));
	TestTrue(TEXT("Test rules are valid"), R.Validate(Error));

	FDAInfamyRules Swapped = R;
	Swapped.NotoriousThreshold = 50.f;
	TestFalse(TEXT("Thresholds out of order are invalid"), Swapped.Validate(Error));

	FDAInfamyRules ClearTooHigh = R;
	ClearTooHigh.BountyClearInfamy = 150.f;
	TestFalse(TEXT("Clear level at or above Wanted is invalid"), ClearTooHigh.Validate(Error));

	FDAInfamyRules Unreachable = R;
	Unreachable.MaxInfamy = 500.f;
	TestFalse(TEXT("Infamous above the cap is invalid"), Unreachable.Validate(Error));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Decay
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyDecayTest, "DA.Gameplay.Infamy.Decay.WaitsThenDrainsAndForgets", DAInfamyTests::TestFlags)
bool FDAInfamyDecayTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	FDAInfamyLedger Ledger;
	DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V1")), 0.0);
	TestEqual(TEXT("Starts at 120"), Ledger.GetInfamy(K), 120.f, DAInfamyTests::Tolerance);
	TestTrue(TEXT("Wanted posted a bounty"), Ledger.Board.HasBountyOn(K));

	TestFalse(TEXT("Delay: no change reported"), Ledger.AdvanceTime(K, 1800.f, R, DAInfamyTests::NeutralSeason));
	TestEqual(TEXT("Delay: nothing lost"), Ledger.GetInfamy(K), 120.f, DAInfamyTests::Tolerance);

	FDAPvPSeasonModifiers Truce;
	Truce.DecayMultiplier = 0.f;
	Ledger.AdvanceTime(K, 36000.f, R, Truce);
	TestEqual(TEXT("Season with no decay: nothing lost"), Ledger.GetInfamy(K), 120.f, DAInfamyTests::Tolerance);

	TestFalse(TEXT("One hour: still Wanted, no change reported"), Ledger.AdvanceTime(K, 3600.f, R, DAInfamyTests::NeutralSeason));
	TestEqual(TEXT("One hour: 20 lost"), Ledger.GetInfamy(K), 100.f, DAInfamyTests::Tolerance);

	TestTrue(TEXT("Three more hours: tier and bounty change reported"), Ledger.AdvanceTime(K, 3.f * 3600.f, R, DAInfamyTests::NeutralSeason));
	TestEqual(TEXT("Three more hours: 40 left"), Ledger.GetInfamy(K), 40.f, DAInfamyTests::Tolerance);
	TestFalse(TEXT("Under the clear level: bounty withdrawn"), Ledger.Board.HasBountyOn(K));

	Ledger.AdvanceTime(K, 10.f * 3600.f, R, DAInfamyTests::NeutralSeason);
	TestEqual(TEXT("Drained to zero"), Ledger.GetInfamy(K), 0.f, DAInfamyTests::Tolerance);
	TestTrue(TEXT("Record forgotten at zero"), Ledger.FindRecord(K) == nullptr);

	TestFalse(TEXT("Unknown player: nothing to do"), Ledger.AdvanceTime(DAInfamyTests::Key(TEXT("Nobody")), 60.f, R, DAInfamyTests::NeutralSeason));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyDecayDelayTest, "DA.Gameplay.Infamy.Decay.NewGainRestartsDelay", DAInfamyTests::TestFlags)
bool FDAInfamyDecayDelayTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	FDAInfamyLedger Ledger;
	DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V1")), 0.0);

	Ledger.AdvanceTime(K, 1800.f + 1800.f, R, DAInfamyTests::NeutralSeason);
	TestEqual(TEXT("One step across the delay: only the part past it decays"), Ledger.GetInfamy(K), 110.f, DAInfamyTests::Tolerance);

	DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V2")), 4000.0);
	TestEqual(TEXT("New kill: 230"), Ledger.GetInfamy(K), 230.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("New kill restarts the delay"), Ledger.FindRecord(K)->SecondsUntilDecay, 1800.f, DAInfamyTests::Tolerance);
	Ledger.AdvanceTime(K, 1799.f, R, DAInfamyTests::NeutralSeason);
	TestEqual(TEXT("Inside the new delay: nothing lost"), Ledger.GetInfamy(K), 230.f, DAInfamyTests::Tolerance);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Automatic bounties
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyThresholdBountyTest, "DA.Gameplay.Infamy.Bounty.PostedAtThresholdsAndRaised", DAInfamyTests::TestFlags)
bool FDAInfamyThresholdBountyTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	FDAInfamyLedger Ledger;

	const FDAKillResolution First = DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V1")), 0.0);
	DAInfamyTests::ExpectTier(*this, TEXT("First kill: Wanted"), First.KillerTierAfter, EDAInfamyTier::Wanted);
	TestTrue(TEXT("First kill posted a bounty"), First.PostedOrRaisedBountyId != 0);
	const FDABounty* Bounty = Ledger.Board.FindSystemBounty(K);
	TestTrue(TEXT("System bounty exists"), Bounty != nullptr);
	if (!Bounty)
	{
		return false;
	}
	const int64 BountyId = Bounty->BountyId;
	DAInfamyTests::ExpectCoins(*this, TEXT("One distinct victim: a third of 50"), Bounty->MintedReward, 17);

	const FDAKillResolution Second = DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V2")), 1.0);
	TestEqual(TEXT("Still Wanted: nothing posted"), Second.PostedOrRaisedBountyId, static_cast<int64>(0));

	const FDAKillResolution Third = DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V3")), 2.0);
	DAInfamyTests::ExpectTier(*this, TEXT("Third kill: Notorious"), Third.KillerTierAfter, EDAInfamyTier::Notorious);
	TestEqual(TEXT("Raised the same bounty"), Third.PostedOrRaisedBountyId, BountyId);
	Bounty = Ledger.Board.FindSystemBounty(K);
	DAInfamyTests::ExpectCoins(*this, TEXT("Three distinct victims: full Notorious reward"), Bounty ? Bounty->MintedReward : -1, 150);

	DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V4")), 3.0);
	DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V5")), 4.0);
	Bounty = Ledger.Board.FindSystemBounty(K);
	DAInfamyTests::ExpectCoins(*this, TEXT("Infamous: full Infamous reward"), Bounty ? Bounty->MintedReward : -1, 400);
	TestEqual(TEXT("Only one bounty on the killer"), Ledger.Board.GetBountiesOn(K).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyDistinctVictimTest, "DA.Gameplay.Infamy.Bounty.OneVictimFarmMintsLess", DAInfamyTests::TestFlags)
bool FDAInfamyDistinctVictimTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey Alt = DAInfamyTests::Key(TEXT("Alt"));
	FDAInfamyLedger Ledger;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		DAInfamyTests::PreyOn(Ledger, K, Alt, Index);
	}
	DAInfamyTests::ExpectTier(*this, TEXT("Three kills of one alt: Notorious"), Ledger.GetTier(K, R), EDAInfamyTier::Notorious);
	const FDABounty* Bounty = Ledger.Board.FindSystemBounty(K);
	DAInfamyTests::ExpectCoins(*this, TEXT("One distinct victim: a third of 150"), Bounty ? Bounty->MintedReward : -1, 50);

	FDAPvPSeasonModifiers Rich;
	Rich.BountyRewardMultiplier = 2.f;
	DAInfamyTests::ExpectCoins(*this, TEXT("Season x2 with all victims distinct"), FDAInfamyLedger::ComputeSystemBountyReward(R, Rich, EDAInfamyTier::Wanted, 5), 100);
	DAInfamyTests::ExpectCoins(*this, TEXT("Clean tier mints nothing"), FDAInfamyLedger::ComputeSystemBountyReward(R, Rich, EDAInfamyTier::Clean, 5), 0);
	FDAInfamyRules NoScaling = R;
	NoScaling.DistinctVictimsForFullReward = 0;
	DAInfamyTests::ExpectCoins(*this, TEXT("Scaling off: full reward from one victim"),
		FDAInfamyLedger::ComputeSystemBountyReward(NoScaling, DAInfamyTests::NeutralSeason, EDAInfamyTier::Wanted, 1), 50);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyBoardRaiseTest, "DA.Gameplay.Infamy.Bounty.BoardNeverLowersSystemBounty", DAInfamyTests::TestFlags)
bool FDAInfamyBoardRaiseTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	FDABountyBoard Board;
	const int64 Id = Board.PostOrRaiseSystemBounty(K, EDAInfamyTier::Notorious, 150, 0.0);
	TestEqual(TEXT("Lower post returns the same bounty"), Board.PostOrRaiseSystemBounty(K, EDAInfamyTier::Wanted, 50, 1.0), Id);
	const FDABounty* Bounty = Board.Find(Id);
	DAInfamyTests::ExpectCoins(*this, TEXT("Reward kept"), Bounty ? Bounty->MintedReward : -1, 150);
	DAInfamyTests::ExpectTier(*this, TEXT("Tier kept"), Bounty ? Bounty->Tier : EDAInfamyTier::Clean, EDAInfamyTier::Notorious);
	TestTrue(TEXT("Withdraw removes it"), Board.WithdrawSystemBounty(K));
	TestFalse(TEXT("Nothing left"), Board.HasBountyOn(K));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Claims
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyClaimTest, "DA.Gameplay.Infamy.Claim.EligibleHunterClaimsAndCutsInfamy", DAInfamyTests::TestFlags)
bool FDAInfamyClaimTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Outlaw"));
	const FDAPlayerKey H = DAInfamyTests::Key(TEXT("Hunter"));
	FDAInfamyLedger Ledger;
	DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V1")), 0.0);

	// The hunter is much stronger: killing a Wanted player still gives no infamy.
	const FDAKillResolution Result = Ledger.ResolveKill(DAInfamyTests::Kill(H, K, EDAZoneRiskTier::Safe, 50.f, 10.f, 10.0), R,
		DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("One claim"), Result.Claims.Num(), 1);
	if (Result.Claims.Num() != 1)
	{
		return false;
	}
	TestTrue(TEXT("Claimed by the hunter"), Result.Claims[0].Hunter == H);
	DAInfamyTests::ExpectCoins(*this, TEXT("Minted reward carried"), Result.Claims[0].Bounty.MintedReward, 17);
	TestEqual(TEXT("Forfeit share set for a system bounty"), Result.TargetForfeitBasisPoints, 1000);
	TestFalse(TEXT("Bounty gone from the board"), Ledger.Board.HasBountyOn(K));
	TestEqual(TEXT("Hunter gained nothing"), Result.InfamyGained, 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Outlaw's infamy halved"), Ledger.GetInfamy(K), 60.f, DAInfamyTests::Tolerance);
	DAInfamyTests::ExpectTier(*this, TEXT("Outlaw was Wanted"), Result.VictimTierBefore, EDAInfamyTier::Wanted);
	DAInfamyTests::ExpectTier(*this, TEXT("Outlaw is now Clean"), Result.VictimTierAfter, EDAInfamyTier::Clean);

	// Climbing back past Wanted posts a fresh bounty.
	const FDAKillResolution Again = DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V2")), 20.0);
	TestTrue(TEXT("New climb posts a new bounty"), Again.PostedOrRaisedBountyId != 0 && Again.PostedOrRaisedBountyId != Result.Claims[0].Bounty.BountyId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyFunderTest, "DA.Gameplay.Infamy.Claim.FunderAndTargetCannotClaim", DAInfamyTests::TestFlags)
bool FDAInfamyFunderTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey F = DAInfamyTests::Key(TEXT("Funder"));
	const FDAPlayerKey T = DAInfamyTests::Key(TEXT("Target"));
	const FDAPlayerKey H = DAInfamyTests::Key(TEXT("Hunter"));
	FDAInfamyLedger Ledger;
	const int64 Id = Ledger.AddPlayerBounty(F, T, 100, 0.0, R);
	TestTrue(TEXT("Bounty posted"), Id != 0);

	const FDAKillResolution ByFunder = Ledger.ResolveKill(DAInfamyTests::Kill(F, T, EDAZoneRiskTier::Full, 10.f, 10.f, 1.0), R,
		DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("Funder claims nothing"), ByFunder.Claims.Num(), 0);
	TestEqual(TEXT("One blocked"), ByFunder.Blocked.Num(), 1);
	if (ByFunder.Blocked.Num() == 1)
	{
		DAInfamyTests::ExpectBlock(*this, TEXT("Blocked as funder"), ByFunder.Blocked[0].Reason, EDABountyClaimBlock::HunterIsFunder);
	}

	const FDAKillResolution Suicide = Ledger.ResolveKill(DAInfamyTests::Kill(T, T, EDAZoneRiskTier::Full, 10.f, 10.f, 2.0), R,
		DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("Suicide claims nothing"), Suicide.Claims.Num(), 0);
	const FDABounty* Bounty = Ledger.Board.Find(Id);
	DAInfamyTests::ExpectBlock(*this, TEXT("Target can't claim their own bounty"),
		Bounty ? Ledger.CheckClaim(*Bounty, T, 3.0, R, DAInfamyTests::NoAssociation) : EDABountyClaimBlock::None, EDABountyClaimBlock::HunterIsTarget);

	FDAKillReport Creature = DAInfamyTests::Kill(FDAPlayerKey(), T, EDAZoneRiskTier::Full, 0.f, 10.f, 4.0);
	const FDAKillResolution ByCreature = Ledger.ResolveKill(Creature, R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("Creature kill claims nothing"), ByCreature.Claims.Num(), 0);
	TestTrue(TEXT("Bounty still up"), Ledger.Board.Find(Id) != nullptr);

	const FDAKillResolution ByHunter = Ledger.ResolveKill(DAInfamyTests::Kill(H, T, EDAZoneRiskTier::Full, 10.f, 10.f, 5.0), R,
		DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("Hunter claims it"), ByHunter.Claims.Num(), 1);
	if (ByHunter.Claims.Num() == 1)
	{
		DAInfamyTests::ExpectCoins(*this, TEXT("Escrow goes to the hunter"), ByHunter.Claims[0].Bounty.EscrowedCoins, 100);
	}
	TestEqual(TEXT("No forfeit for a player bounty"), ByHunter.TargetForfeitBasisPoints, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyAssociatedTest, "DA.Gameplay.Infamy.Claim.AltsAndGuildmatesCannotClaim", DAInfamyTests::TestFlags)
bool FDAInfamyAssociatedTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Outlaw"));
	const FDAPlayerKey Friend = DAInfamyTests::Key(TEXT("Guildmate"));
	const FDAPlayerKey Stranger = DAInfamyTests::Key(TEXT("Stranger"));
	const FDAPlayerAssociationQuery SameGuild = [K, Friend](const FDAPlayerKey& A, const FDAPlayerKey& B)
	{
		return (A == K && B == Friend) || (A == Friend && B == K);
	};

	FDAInfamyLedger Ledger;
	DAInfamyTests::PreyOn(Ledger, K, DAInfamyTests::Key(TEXT("V1")), 0.0);
	const FDAKillResolution ByFriend = Ledger.ResolveKill(DAInfamyTests::Kill(Friend, K, EDAZoneRiskTier::Partial, 10.f, 10.f, 10.0), R,
		DAInfamyTests::NeutralSeason, SameGuild);
	TestEqual(TEXT("Guildmate claims nothing"), ByFriend.Claims.Num(), 0);
	if (ByFriend.Blocked.Num() == 1)
	{
		DAInfamyTests::ExpectBlock(*this, TEXT("Blocked as associated"), ByFriend.Blocked[0].Reason, EDABountyClaimBlock::Associated);
	}
	TestTrue(TEXT("Bounty still up"), Ledger.Board.HasBountyOn(K));

	const FDAKillResolution ByStranger = Ledger.ResolveKill(DAInfamyTests::Kill(Stranger, K, EDAZoneRiskTier::Partial, 10.f, 10.f, 11.0), R,
		DAInfamyTests::NeutralSeason, SameGuild);
	TestEqual(TEXT("Stranger claims it"), ByStranger.Claims.Num(), 1);

	// Associated players also earn no infamy from each other, so an alt can't be used to pump infamy.
	FDAInfamyLedger Fresh;
	const FDAKillResolution Pump = Fresh.ResolveKill(DAInfamyTests::Kill(K, Friend, EDAZoneRiskTier::Safe, 20.f, 10.f, 0.0), R,
		DAInfamyTests::NeutralSeason, SameGuild);
	TestEqual(TEXT("No infamy from killing an associate"), Pump.InfamyGained, 0.f, DAInfamyTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyRepeatKillTest, "DA.Gameplay.Infamy.Claim.RepeatKillsInWindowCannotClaim", DAInfamyTests::TestFlags)
bool FDAInfamyRepeatKillTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey F = DAInfamyTests::Key(TEXT("Funder"));
	const FDAPlayerKey T = DAInfamyTests::Key(TEXT("Target"));
	const FDAPlayerKey H = DAInfamyTests::Key(TEXT("Hunter"));
	FDAInfamyLedger Ledger;

	// The hunter kills the target once with nothing on them, then a bounty goes up and they kill again quickly.
	Ledger.ResolveKill(DAInfamyTests::Kill(H, T, EDAZoneRiskTier::Full, 10.f, 10.f, 0.0), R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	const int64 Id = Ledger.AddPlayerBounty(F, T, 100, 10.0, R);
	const FDAKillResolution Quick = Ledger.ResolveKill(DAInfamyTests::Kill(H, T, EDAZoneRiskTier::Full, 10.f, 10.f, 20.0), R,
		DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("Second kill in the window claims nothing"), Quick.Claims.Num(), 0);
	if (Quick.Blocked.Num() == 1)
	{
		DAInfamyTests::ExpectBlock(*this, TEXT("Blocked as repeat kill"), Quick.Blocked[0].Reason, EDABountyClaimBlock::RepeatKills);
	}
	TestEqual(TEXT("Two kills counted at t=20"), Ledger.CountRecentKills(H, T, 20.0, R), 2);

	// Both earlier kills are out of the 600 s window by t=700.
	const FDAKillResolution Later = Ledger.ResolveKill(DAInfamyTests::Kill(H, T, EDAZoneRiskTier::Full, 10.f, 10.f, 700.0), R,
		DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("After the window the kill claims"), Later.Claims.Num(), 1);
	TestTrue(TEXT("It was the funded bounty"), Later.Claims.Num() == 1 && Later.Claims[0].Bounty.BountyId == Id);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyClaimCooldownTest, "DA.Gameplay.Infamy.Claim.CooldownStopsBountyTrading", DAInfamyTests::TestFlags)
bool FDAInfamyClaimCooldownTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey F1 = DAInfamyTests::Key(TEXT("Funder1"));
	const FDAPlayerKey F2 = DAInfamyTests::Key(TEXT("Funder2"));
	const FDAPlayerKey T = DAInfamyTests::Key(TEXT("Target"));
	const FDAPlayerKey H = DAInfamyTests::Key(TEXT("Hunter"));
	const FDAPlayerKey H2 = DAInfamyTests::Key(TEXT("Hunter2"));
	FDAInfamyLedger Ledger;

	Ledger.AddPlayerBounty(F1, T, 50, 0.0, R);
	const FDAKillResolution First = Ledger.ResolveKill(DAInfamyTests::Kill(H, T, EDAZoneRiskTier::Full, 10.f, 10.f, 0.0), R,
		DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("First claim works"), First.Claims.Num(), 1);

	// Past the repeat-kill window, inside the claim cooldown.
	Ledger.AddPlayerBounty(F2, T, 50, 1000.0, R);
	const FDAKillResolution Second = Ledger.ResolveKill(DAInfamyTests::Kill(H, T, EDAZoneRiskTier::Full, 10.f, 10.f, 1000.0), R,
		DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("Same hunter inside the cooldown claims nothing"), Second.Claims.Num(), 0);
	if (Second.Blocked.Num() == 1)
	{
		DAInfamyTests::ExpectBlock(*this, TEXT("Blocked by cooldown"), Second.Blocked[0].Reason, EDABountyClaimBlock::ClaimCooldown);
	}

	const FDAKillResolution Other = Ledger.ResolveKill(DAInfamyTests::Kill(H2, T, EDAZoneRiskTier::Full, 10.f, 10.f, 1001.0), R,
		DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("Another hunter claims it"), Other.Claims.Num(), 1);

	TArray<FDABounty> Expired;
	Ledger.Expire(5000.0, R, Expired);
	TestEqual(TEXT("Old claims and kills forgotten"), Ledger.RecentClaims.Num() + Ledger.RecentKills.Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Self-defence
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamySelfDefenceTest, "DA.Gameplay.Infamy.SelfDefence.WeakerAttackerWhoLosesGivesNoInfamy", DAInfamyTests::TestFlags)
bool FDAInfamySelfDefenceTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey Strong = DAInfamyTests::Key(TEXT("Strong"));
	const FDAPlayerKey Weak = DAInfamyTests::Key(TEXT("Weak"));

	{
		FDAInfamyLedger Ledger;
		TestTrue(TEXT("Weak's first hit starts a fight"), Ledger.NoteHostileHit(Weak, Strong, 0.0, R));
		TestFalse(TEXT("Strong hitting back doesn't start a new one"), Ledger.NoteHostileHit(Strong, Weak, 1.0, R));
		TestTrue(TEXT("Weak is the aggressor"), Ledger.WasAggressor(Weak, Strong, 2.0, R));
		TestFalse(TEXT("Strong is not, even after hitting back"), Ledger.WasAggressor(Strong, Weak, 2.0, R));

		const FDAKillResolution Result = DAInfamyTests::StrongKillsWeak(Ledger, Strong, Weak, 5.0);
		TestTrue(TEXT("Marked as self-defence"), Result.bSelfDefence);
		TestEqual(TEXT("No infamy, not even the heartland's flat crime"), Result.InfamyGained, 0.f, DAInfamyTests::Tolerance);
		TestEqual(TEXT("No record for the defender"), Ledger.GetInfamy(Strong), 0.f, DAInfamyTests::Tolerance);
		TestEqual(TEXT("No bounty on the defender"), Ledger.Board.Bounties.Num(), 0);
	}
	{
		FDAInfamyLedger Ledger;
		TestTrue(TEXT("Strong's first hit starts a fight"), Ledger.NoteHostileHit(Strong, Weak, 0.0, R));
		Ledger.NoteHostileHit(Weak, Strong, 1.0, R);
		const FDAKillResolution Result = DAInfamyTests::StrongKillsWeak(Ledger, Strong, Weak, 5.0);
		TestFalse(TEXT("Weak fighting back doesn't make it self-defence for Strong"), Result.bSelfDefence);
		TestEqual(TEXT("Full heartland infamy"), Result.InfamyGained, 300.f, DAInfamyTests::Tolerance);
	}
	{
		FDAInfamyLedger Ledger;
		const FDAPlayerKey Other = DAInfamyTests::Key(TEXT("Other"));
		Ledger.NoteHostileHit(Weak, Other, 0.0, R);
		const FDAKillResolution Result = DAInfamyTests::StrongKillsWeak(Ledger, Strong, Weak, 5.0);
		TestFalse(TEXT("Attacking someone else doesn't cover Strong"), Result.bSelfDefence);
		TestEqual(TEXT("Full infamy"), Result.InfamyGained, 300.f, DAInfamyTests::Tolerance);
	}

	FDAInfamyLedger Ledger;
	TestFalse(TEXT("No hit on yourself"), Ledger.NoteHostileHit(Weak, Weak, 0.0, R));
	TestFalse(TEXT("No hit without an attacker"), Ledger.NoteHostileHit(FDAPlayerKey(), Weak, 0.0, R));
	TestEqual(TEXT("Neither kept"), Ledger.Aggressions.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyAggressionExpiryTest, "DA.Gameplay.Infamy.SelfDefence.FightExpiresWhenQuiet", DAInfamyTests::TestFlags)
bool FDAInfamyAggressionExpiryTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey Strong = DAInfamyTests::Key(TEXT("Strong"));
	const FDAPlayerKey Weak = DAInfamyTests::Key(TEXT("Weak"));

	{
		FDAInfamyLedger Ledger;
		Ledger.NoteHostileHit(Weak, Strong, 0.0, R);
		Ledger.NoteHostileHit(Strong, Weak, 200.0, R);
		Ledger.NoteHostileHit(Strong, Weak, 400.0, R);
		TestTrue(TEXT("A running fight keeps who started it"), Ledger.WasAggressor(Weak, Strong, 450.0, R));
		TestTrue(TEXT("Killing the aggressor late in a long fight is still self-defence"), DAInfamyTests::StrongKillsWeak(Ledger, Strong, Weak, 450.0).bSelfDefence);
	}
	{
		FDAInfamyLedger Ledger;
		Ledger.NoteHostileHit(Weak, Strong, 0.0, R);
		TestTrue(TEXT("A second early: still live"), Ledger.WasAggressor(Weak, Strong, 299.0, R));
		TestFalse(TEXT("Quiet for the whole window: forgotten"), Ledger.WasAggressor(Weak, Strong, 300.0, R));
		TestTrue(TEXT("Strong attacking later starts a new fight"), Ledger.NoteHostileHit(Strong, Weak, 300.0, R));
		TestTrue(TEXT("with Strong as the aggressor"), Ledger.WasAggressor(Strong, Weak, 301.0, R));
		const FDAKillResolution Result = DAInfamyTests::StrongKillsWeak(Ledger, Strong, Weak, 301.0);
		TestFalse(TEXT("An old first hit is no excuse"), Result.bSelfDefence);
		TestEqual(TEXT("Full infamy"), Result.InfamyGained, 300.f, DAInfamyTests::Tolerance);
	}
	{
		FDAInfamyLedger Ledger;
		Ledger.NoteHostileHit(Weak, Strong, 0.0, R);
		Ledger.NoteHostileHit(Strong, Weak, 10.0, R);
		TArray<FDABounty> Expired;
		Ledger.Expire(309.0, R, Expired);
		TestEqual(TEXT("Expire keeps a fight still in its window"), Ledger.Aggressions.Num(), 1);
		Ledger.Expire(310.0, R, Expired);
		TestEqual(TEXT("and forgets it once quiet"), Ledger.Aggressions.Num(), 0);
	}
	{
		FDAInfamyRules Off = R;
		Off.AggressionExpirySeconds = 0.f;
		FDAInfamyLedger Ledger;
		TestFalse(TEXT("Self-defence off: no fights kept"), Ledger.NoteHostileHit(Weak, Strong, 0.0, Off));
		TestFalse(TEXT("and nobody is the aggressor"), DAInfamyTests::StrongKillsWeak(Ledger, Strong, Weak, 1.0, Off).bSelfDefence);

		FString Error;
		TestTrue(TEXT("0 is valid"), Off.Validate(Error));
		Off.AggressionExpirySeconds = -1.f;
		TestFalse(TEXT("Negative expiry is rejected"), Off.Validate(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyKillEndsFightTest, "DA.Gameplay.Infamy.SelfDefence.KillEndsTheFight", DAInfamyTests::TestFlags)
bool FDAInfamyKillEndsFightTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey Strong = DAInfamyTests::Key(TEXT("Strong"));
	const FDAPlayerKey Weak = DAInfamyTests::Key(TEXT("Weak"));
	FDAInfamyLedger Ledger;

	Ledger.NoteHostileHit(Weak, Strong, 0.0, R);
	TestTrue(TEXT("First kill is self-defence"), DAInfamyTests::StrongKillsWeak(Ledger, Strong, Weak, 10.0).bSelfDefence);
	TestEqual(TEXT("The death ends the fight"), Ledger.Aggressions.Num(), 0);

	// Weak respawns and Strong hunts them down inside the old window.
	TestTrue(TEXT("Strong's next hit starts a new fight"), Ledger.NoteHostileHit(Strong, Weak, 20.0, R));
	const FDAKillResolution Second = DAInfamyTests::StrongKillsWeak(Ledger, Strong, Weak, 30.0);
	TestFalse(TEXT("Hunting the old aggressor is not self-defence"), Second.bSelfDefence);
	TestEqual(TEXT("Full infamy"), Second.InfamyGained, 300.f, DAInfamyTests::Tolerance);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Sanctioned war (guild sieges)
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamySanctionedWarTest, "DA.Gameplay.Infamy.SanctionedWar.SiegeKillsGiveNoInfamyButClaimBounties", DAInfamyTests::TestFlags)
bool FDAInfamySanctionedWarTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey Strong = DAInfamyTests::Key(TEXT("Strong"));
	const FDAPlayerKey Weak = DAInfamyTests::Key(TEXT("Weak"));
	{
		FDAInfamyLedger Ledger;
		FDAKillReport Report = DAInfamyTests::Kill(Strong, Weak, EDAZoneRiskTier::Safe, 20.f, 10.f, 5.0);
		Report.bSanctionedWar = true;
		const FDAKillResolution Result = Ledger.ResolveKill(Report, R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
		TestTrue(TEXT("Marked as sanctioned"), Result.bSanctionedWar);
		TestFalse(TEXT("Not self-defence"), Result.bSelfDefence);
		TestEqual(TEXT("No infamy even for a big gap in the heartland"), Result.InfamyGained, 0.f, DAInfamyTests::Tolerance);
		TestEqual(TEXT("No bounty posted"), Ledger.Board.Bounties.Num(), 0);

		// The same kill outside the war is a crime.
		const FDAKillResolution Outside = DAInfamyTests::StrongKillsWeak(Ledger, Strong, Weak, 2000.0);
		TestFalse(TEXT("Not sanctioned"), Outside.bSanctionedWar);
		TestEqual(TEXT("Full infamy outside the war"), Outside.InfamyGained, 300.f, DAInfamyTests::Tolerance);
	}
	{
		// An outlaw who joins a siege can still be collected by the other side.
		FDAInfamyLedger Ledger;
		const FDAPlayerKey Outlaw = DAInfamyTests::Key(TEXT("Outlaw"));
		const FDAPlayerKey Hunter = DAInfamyTests::Key(TEXT("Hunter"));
		DAInfamyTests::PreyOn(Ledger, Outlaw, DAInfamyTests::Key(TEXT("V1")), 0.0);
		FDAKillReport Report = DAInfamyTests::Kill(Hunter, Outlaw, EDAZoneRiskTier::Partial, 10.f, 10.f, 10.0);
		Report.bSanctionedWar = true;
		const FDAKillResolution Result = Ledger.ResolveKill(Report, R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
		TestEqual(TEXT("Bounty claimed in the siege"), Result.Claims.Num(), 1);
		TestEqual(TEXT("Hunter gained nothing"), Result.InfamyGained, 0.f, DAInfamyTests::Tolerance);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Player-funded bounties
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPlayerBountyTest, "DA.Gameplay.Infamy.PlayerBounty.ValidationAndExpiry", DAInfamyTests::TestFlags)
bool FDAInfamyPlayerBountyTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FDAPlayerKey F = DAInfamyTests::Key(TEXT("Funder"));
	const FDAPlayerKey T = DAInfamyTests::Key(TEXT("Target"));
	FDAInfamyLedger Ledger;

	auto ExpectPost = [this, &Ledger, &R](const TCHAR* What, const FDAPlayerKey& Funder, const FDAPlayerKey& Target, int64 Coins, EDAPostBountyResult Expected)
	{
		TestEqual(What, static_cast<int32>(Ledger.CanPostPlayerBounty(Funder, Target, Coins, R)), static_cast<int32>(Expected));
	};
	ExpectPost(TEXT("No funder"), FDAPlayerKey(), T, 100, EDAPostBountyResult::InvalidPlayer);
	ExpectPost(TEXT("On yourself"), F, F, 100, EDAPostBountyResult::FunderIsTarget);
	ExpectPost(TEXT("Below minimum"), F, T, 9, EDAPostBountyResult::BelowMinimum);
	ExpectPost(TEXT("At minimum"), F, T, 10, EDAPostBountyResult::Success);
	TestEqual(TEXT("Invalid add returns 0"), Ledger.AddPlayerBounty(F, T, 5, 0.0, R), static_cast<int64>(0));

	for (int32 Index = 0; Index < 5; ++Index)
	{
		Ledger.AddPlayerBounty(F, DAInfamyTests::Key(*FString::Printf(TEXT("T%d"), Index)), 10, 0.0, R);
	}
	ExpectPost(TEXT("Sixth active bounty"), F, T, 10, EDAPostBountyResult::TooManyActiveBounties);

	TArray<FDABounty> Expired;
	Ledger.Expire(604799.0, R, Expired);
	TestEqual(TEXT("A second early: nothing expired"), Expired.Num(), 0);
	Ledger.Expire(604800.0, R, Expired);
	TestEqual(TEXT("After 7 days: all five expired for refund"), Expired.Num(), 5);
	if (Expired.Num() == 5)
	{
		TestTrue(TEXT("Refund goes to the funder"), Expired[0].Funder == F);
		DAInfamyTests::ExpectCoins(*this, TEXT("Refund is the escrow"), Expired[0].EscrowedCoins, 10);
	}
	TestEqual(TEXT("Board empty"), Ledger.Board.Bounties.Num(), 0);
	ExpectPost(TEXT("Room again after expiry"), F, T, 10, EDAPostBountyResult::Success);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Law: witnesses, towns and reports
// ---------------------------------------------------------------------------------------------------------------------

namespace DAInfamyTests
{
	const FName LawRegion(TEXT("Region_Law"));
	const FName OtherLawRegion(TEXT("Region_Elsewhere"));

	/** Killer (power 20) kills Victim (power 10) in the borderland with nobody watching: 120 infamy, held back. */
	FDAKillReport UnseenKill(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Time = 0.0)
	{
		FDAKillReport Report = Kill(Killer, Victim, EDAZoneRiskTier::Partial, 20.f, 10.f, Time);
		Report.Law.Region = LawRegion;
		Report.Witnessing = EDAKillWitnessing::Unwitnessed;
		return Report;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyTownGainTest, "DA.Gameplay.Infamy.Law.TownsAndMarketDayCostMore", DAInfamyTests::TestFlags)
bool FDAInfamyTownGainTest::RunTest(const FString& Parameters)
{
	using DAInfamyTests::Gain;
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));

	FDAKillReport Weak = DAInfamyTests::Kill(K, V, EDAZoneRiskTier::Partial, 20.f, 10.f);
	FDAKillReport Even = DAInfamyTests::Kill(K, V, EDAZoneRiskTier::Partial, 10.f, 10.f);
	// Market day without a town is not a thing: it must change nothing.
	Weak.Law.bMarketDay = true;
	TestEqual(TEXT("Outside a town: the plain gain"), Gain(Weak), 120.f, DAInfamyTests::Tolerance);

	Weak.Law.bMarketDay = false;
	Weak.Law.bInTown = true;
	Even.Law.bInTown = true;
	TestEqual(TEXT("In town: +15, then x1.5"), Gain(Weak), (120.f + 15.f) * 1.5f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("An even fight in town is still a crime"), Gain(Even), 15.f * 1.5f, DAInfamyTests::Tolerance);
	Weak.Law.bMarketDay = true;
	TestEqual(TEXT("On market day: x2 instead"), Gain(Weak), (120.f + 15.f) * 2.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Killing an outlaw in town is no crime"), Gain(Weak, DAInfamyTests::NeutralSeason, EDAInfamyTier::Wanted), 0.f, DAInfamyTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyUnseenKillTest, "DA.Gameplay.Infamy.Law.UnseenKillWaitsForAReport", DAInfamyTests::TestFlags)
bool FDAInfamyUnseenKillTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));
	const FDAInfamyRules R = DAInfamyTests::Rules();

	FDAInfamyLedger Ledger;
	const FDAKillResolution Unseen = Ledger.ResolveKill(DAInfamyTests::UnseenKill(K, V, 10.0), R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("No infamy yet"), Unseen.InfamyGained, 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("It is held back in full"), Unseen.PendingInfamy, 120.f, DAInfamyTests::Tolerance);
	TestTrue(TEXT("As a pending crime"), Unseen.PendingCrimeId != 0 && Ledger.FindPendingCrime(Unseen.PendingCrimeId) != nullptr);
	TestEqual(TEXT("The killer is clean"), Ledger.GetInfamy(K), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("No bounty"), Ledger.Board.Bounties.Num(), 0);

	FDACrimeReportResult Report;
	TestTrue(TEXT("Word gets out"), Ledger.ReportCrime(Unseen.PendingCrimeId, EDACrimeReportSource::Rumour, 60.0, R, DAInfamyTests::NeutralSeason, Report));
	TestEqual(TEXT("Rumour gives all of it"), Report.InfamyGained, 120.f, DAInfamyTests::Tolerance);
	DAInfamyTests::ExpectTier(*this, TEXT("Which makes them Wanted"), Report.KillerTierAfter, EDAInfamyTier::Wanted);
	TestTrue(TEXT("And posts their bounty"), Report.PostedOrRaisedBountyId != 0);
	TestEqual(TEXT("The crime is dealt with"), Ledger.PendingCrimes.Num(), 0);
	TestFalse(TEXT("It can't be reported twice"), Ledger.ReportCrime(Unseen.PendingCrimeId, EDACrimeReportSource::Victim, 61.0, R, DAInfamyTests::NeutralSeason, Report));

	// Seen, unchecked, in a town, or with the rule off: known at once.
	FDAKillReport Seen = DAInfamyTests::UnseenKill(K, V);
	Seen.Witnessing = EDAKillWitnessing::Witnessed;
	FDAKillReport Unchecked = DAInfamyTests::UnseenKill(K, V);
	Unchecked.Witnessing = EDAKillWitnessing::NotChecked;
	FDAKillReport InTown = DAInfamyTests::UnseenKill(K, V);
	InTown.Law.bInTown = true;
	for (const FDAKillReport& Known : {Seen, Unchecked, InTown})
	{
		FDAInfamyLedger Fresh;
		const FDAKillResolution Result = Fresh.ResolveKill(Known, R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
		TestTrue(TEXT("Known at once"), Result.InfamyGained > 0.f && Result.PendingCrimeId == 0 && Fresh.PendingCrimes.IsEmpty());
	}
	FDAInfamyRules NoWitnessRule = R;
	NoWitnessRule.bRequireWitnesses = false;
	FDAInfamyLedger Fresh;
	const FDAKillResolution Off = Fresh.ResolveKill(DAInfamyTests::UnseenKill(K, V), NoWitnessRule, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestTrue(TEXT("Rule off: known at once"), Off.InfamyGained > 0.f && Fresh.PendingCrimes.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyReportShareTest, "DA.Gameplay.Infamy.Law.ReportSourceSetsTheShare", DAInfamyTests::TestFlags)
bool FDAInfamyReportShareTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));
	const FDAInfamyRules R = DAInfamyTests::Rules();
	auto GainFrom = [&K, &V, &R](EDACrimeReportSource Source)
	{
		FDAInfamyLedger Ledger;
		const FDAKillResolution Kill = Ledger.ResolveKill(DAInfamyTests::UnseenKill(K, V), R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
		FDACrimeReportResult Report;
		Ledger.ReportCrime(Kill.PendingCrimeId, Source, 1.0, R, DAInfamyTests::NeutralSeason, Report);
		return Report.InfamyGained;
	};
	TestEqual(TEXT("Witnesses: all"), GainFrom(EDACrimeReportSource::Witnessed), 120.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("The victim's word: half"), GainFrom(EDACrimeReportSource::Victim), 60.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("The remains found: three quarters"), GainFrom(EDACrimeReportSource::Discovered), 90.f, DAInfamyTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPardonTest, "DA.Gameplay.Infamy.Law.PardonForgivesButKeepsPlayerBounties", DAInfamyTests::TestFlags)
bool FDAInfamyPardonTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));
	const FDAPlayerKey Funder = DAInfamyTests::Key(TEXT("Funder"));
	const FDAInfamyRules R = DAInfamyTests::Rules();
	FDAInfamyLedger Ledger;
	TestEqual(TEXT("Nothing to forgive"), Ledger.Pardon(K, 1.f, R), 0.f, DAInfamyTests::Tolerance);

	DAInfamyTests::StrongKillsWeak(Ledger, K, V, 0.0, R);
	const float Before = Ledger.GetInfamy(K);
	TestNotNull(TEXT("The law wants them"), Ledger.Board.FindSystemBounty(K));
	Ledger.AddPlayerBounty(Funder, K, 100, 0.0, R);

	TestEqual(TEXT("Half forgiven"), Ledger.Pardon(K, 0.5f, R), Before * 0.5f, DAInfamyTests::Tolerance);
	TestNotNull(TEXT("Still over the clear level: the bounty stays"), Ledger.Board.FindSystemBounty(K));

	TestEqual(TEXT("The rest forgiven"), Ledger.Pardon(K, 5.f, R), Before * 0.5f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Clean"), Ledger.GetInfamy(K), 0.f, DAInfamyTests::Tolerance);
	TestNull(TEXT("The law's bounty is gone"), Ledger.Board.FindSystemBounty(K));
	TestEqual(TEXT("A player's own bounty is not the law's to drop"), Ledger.Board.GetBountiesOn(K).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyWhoCanReportTest, "DA.Gameplay.Infamy.Law.OnlyTheVictimsSideReports", DAInfamyTests::TestFlags)
bool FDAInfamyWhoCanReportTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey KFriend = DAInfamyTests::Key(TEXT("KillersFriend"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));
	const FDAPlayerKey VFriend = DAInfamyTests::Key(TEXT("VictimsFriend"));
	const FDAPlayerKey Stranger = DAInfamyTests::Key(TEXT("Stranger"));
	const FDAPlayerAssociationQuery Sides = [K, KFriend, V, VFriend](const FDAPlayerKey& A, const FDAPlayerKey& B)
	{
		return (A == K && B == KFriend) || (A == KFriend && B == K) || (A == V && B == VFriend) || (A == VFriend && B == V);
	};

	FDAInfamyLedger Ledger;
	Ledger.ResolveKill(DAInfamyTests::UnseenKill(K, V), DAInfamyTests::Rules(), DAInfamyTests::NeutralSeason, Sides);
	auto Reportable = [&Ledger, &Sides](const FDAPlayerKey& Who, FName Where, bool bAnyRegion = false)
	{
		return Ledger.FindCrimesReportableBy(Who, Where, bAnyRegion, Sides).Num();
	};
	TestEqual(TEXT("The victim, in that region"), Reportable(V, DAInfamyTests::LawRegion), 1);
	TestEqual(TEXT("Their friend too"), Reportable(VFriend, DAInfamyTests::LawRegion), 1);
	TestEqual(TEXT("Not in another region"), Reportable(V, DAInfamyTests::OtherLawRegion), 0);
	TestEqual(TEXT("Unless regions don't matter"), Reportable(V, NAME_None, true), 1);
	TestEqual(TEXT("Not a stranger"), Reportable(Stranger, DAInfamyTests::LawRegion), 0);
	TestEqual(TEXT("Not the killer"), Reportable(K, DAInfamyTests::LawRegion), 0);
	TestEqual(TEXT("Not the killer's friend"), Reportable(KFriend, DAInfamyTests::LawRegion), 0);

	auto Discoverable = [&Ledger, &Sides, &V](const FDAPlayerKey& Who) { return Ledger.FindCrimesDiscoverableBy(Who, V, Sides).Num(); };
	TestEqual(TEXT("A stranger can find the remains"), Discoverable(Stranger), 1);
	TestEqual(TEXT("The victim can't find themselves"), Discoverable(V), 0);
	TestEqual(TEXT("The killer keeps quiet"), Discoverable(K), 0);
	TestEqual(TEXT("So does their friend"), Discoverable(KFriend), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyColdCrimeTest, "DA.Gameplay.Infamy.Law.TrailGoesColdAndTheListIsCapped", DAInfamyTests::TestFlags)
bool FDAInfamyColdCrimeTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));
	FDAInfamyRules R = DAInfamyTests::Rules();
	R.UnreportedCrimeExpirySeconds = 100.f;

	FDAInfamyLedger Ledger;
	Ledger.ResolveKill(DAInfamyTests::UnseenKill(K, V, 50.0), R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TArray<FDABounty> Expired;
	TArray<FDAPendingCrime> Cold;
	Ledger.Expire(149.0, R, Expired, &Cold);
	TestEqual(TEXT("Still warm"), Ledger.PendingCrimes.Num(), 1);
	Ledger.Expire(150.0, R, Expired, &Cold);
	TestEqual(TEXT("Cold after its time"), Ledger.PendingCrimes.Num(), 0);
	TestEqual(TEXT("And handed back for the log"), Cold.Num(), 1);
	TestEqual(TEXT("It never counted"), Ledger.GetInfamy(K), 0.f, DAInfamyTests::Tolerance);

	R.UnreportedCrimeExpirySeconds = 0.f;
	R.MaxPendingCrimes = 2;
	FDAInfamyLedger Capped;
	int64 LastId = 0;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FDAPlayerKey Each(FString::Printf(TEXT("Victim%d"), Index));
		LastId = Capped.ResolveKill(DAInfamyTests::UnseenKill(K, Each, Index), R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation).PendingCrimeId;
	}
	TestEqual(TEXT("At most two are kept"), Capped.PendingCrimes.Num(), 2);
	TestTrue(TEXT("The newest stays"), Capped.FindPendingCrime(LastId) != nullptr);
	TestTrue(TEXT("The oldest went"), Capped.FindPendingCrime(LastId - 2) == nullptr);
	Capped.Expire(1.0e9, R, Expired);
	TestEqual(TEXT("Expiry 0 never goes cold"), Capped.PendingCrimes.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyNoCrimeNoPendingTest, "DA.Gameplay.Infamy.Law.SelfDefenceAndSiegesLeaveNoPendingCrime", DAInfamyTests::TestFlags)
bool FDAInfamyNoCrimeNoPendingTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Killer"));
	const FDAPlayerKey V = DAInfamyTests::Key(TEXT("Victim"));
	const FDAInfamyRules R = DAInfamyTests::Rules();

	FDAInfamyLedger Defended;
	Defended.NoteHostileHit(V, K, 1.0, R);
	const FDAKillResolution SelfDefence = Defended.ResolveKill(DAInfamyTests::UnseenKill(K, V, 2.0), R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestTrue(TEXT("Self-defence"), SelfDefence.bSelfDefence);
	TestEqual(TEXT("Self-defence leaves nothing to report"), Defended.PendingCrimes.Num(), 0);

	FDAInfamyLedger War;
	FDAKillReport Siege = DAInfamyTests::UnseenKill(K, V);
	Siege.bSanctionedWar = true;
	War.ResolveKill(Siege, R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	TestEqual(TEXT("A siege leaves nothing to report"), War.PendingCrimes.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyRedemptionTest, "DA.Gameplay.Infamy.Redemption.FactionsSettleTheirOwnWay", DAInfamyTests::TestFlags)
bool FDAInfamyRedemptionTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyTests::Rules();
	const FName Crown(TEXT("Faction_EmberCrown"));
	const FName Clans(TEXT("Faction_Wyrdkin"));
	const FName Bell(TEXT("Faction_GreyCloister"));
	const FName Other(TEXT("Faction_SteppeHosts"));

	TestTrue(TEXT("The Hearthcrown fines"), FDAInfamyLedger::GetRedemptionPath(R, Crown) == EDARedemptionPath::Fine);
	TestTrue(TEXT("The Barrow Clans take blood-price"), FDAInfamyLedger::GetRedemptionPath(R, Clans) == EDARedemptionPath::BloodPrice);
	TestTrue(TEXT("The Ashen Bell sets penance"), FDAInfamyLedger::GetRedemptionPath(R, Bell) == EDARedemptionPath::Penance);
	TestTrue(TEXT("Others use the default (a fine)"), FDAInfamyLedger::GetRedemptionPath(R, Other) == EDARedemptionPath::Fine);
	TestTrue(TEXT("No one's land: no path"), FDAInfamyLedger::GetRedemptionPath(R, NAME_None) == EDARedemptionPath::None);

	TestEqual(TEXT("Fine: 2 coins a point, rounded up"), FDAInfamyLedger::QuoteRedemptionCoins(R, EDARedemptionPath::Fine, 120.5f), int64(241));
	TestEqual(TEXT("Blood-price: 3 coins a point"), FDAInfamyLedger::QuoteRedemptionCoins(R, EDARedemptionPath::BloodPrice, 100.f), int64(300));
	TestEqual(TEXT("Penance costs no coins"), FDAInfamyLedger::QuoteRedemptionCoins(R, EDARedemptionPath::Penance, 100.f), int64(0));
	TestEqual(TEXT("Nothing to clear, nothing to pay"), FDAInfamyLedger::QuoteRedemptionCoins(R, EDARedemptionPath::Fine, 0.f), int64(0));
	TestEqual(TEXT("50 coins of fine clear 25 points"), FDAInfamyLedger::InfamyCoveredBy(R, EDARedemptionPath::Fine, 50), 25.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Coins buy nothing on penance"), FDAInfamyLedger::InfamyCoveredBy(R, EDARedemptionPath::Penance, 50), 0.f, DAInfamyTests::Tolerance);

	// An outlaw at 360 (Notorious) with an automatic bounty: two kills in Hearthcrown land, one in Barrow land.
	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Outlaw"));
	FDAInfamyLedger Ledger;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FDAPlayerKey Victim = DAInfamyTests::Key(Index == 0 ? TEXT("V0") : Index == 1 ? TEXT("V1") : TEXT("V2"));
		FDAKillReport Report = DAInfamyTests::Kill(K, Victim, EDAZoneRiskTier::Partial, 20.f, 10.f, Index * 10.0);
		Report.Law.Jurisdiction = Index < 2 ? Crown : Clans;
		Ledger.ResolveKill(Report, R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	}
	DAInfamyTests::ExpectTier(*this, TEXT("Notorious after three"), Ledger.GetTier(K, R), EDAInfamyTier::Notorious);
	TestEqual(TEXT("240 earned in Hearthcrown land"), Ledger.GetInfamyInLand(K, Crown), 240.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("120 earned in Barrow land"), Ledger.GetInfamyInLand(K, Clans), 120.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("None in Ashen Bell land"), Ledger.GetInfamyInLand(K, Bell), 0.f, DAInfamyTests::Tolerance);
	TestTrue(TEXT("Hearthcrown gates are shut"), Ledger.IsLockedOut(K, Crown, R));
	TestFalse(TEXT("Clan gates are not"), Ledger.IsLockedOut(K, Clans, R));
	TestTrue(TEXT("A bounty stands"), Ledger.Board.FindSystemBounty(K) != nullptr);

	// Own land only: the clans clear the clan share and nothing more.
	TestEqual(TEXT("The clans clear only their 120"), Ledger.ReduceInfamyInLand(K, Clans, 1000.f, R), 120.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Hearthcrown share untouched"), Ledger.GetInfamyInLand(K, Crown), 240.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Nothing left in Barrow land"), Ledger.ReduceInfamyInLand(K, Clans, 10.f, R), 0.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Ashen Bell can't clear crimes it didn't see"), Ledger.ReduceInfamyInLand(K, Bell, 10.f, R), 0.f, DAInfamyTests::Tolerance);
	DAInfamyTests::ExpectTier(*this, TEXT("Down to Wanted"), Ledger.GetTier(K, R), EDAInfamyTier::Wanted);
	TestFalse(TEXT("Gates open again"), Ledger.IsLockedOut(K, Crown, R));
	TestTrue(TEXT("The bounty stays above the clear level"), Ledger.Board.FindSystemBounty(K) != nullptr);

	// Decay shrinks every share in proportion.
	Ledger.AdvanceTime(K, R.DecayDelaySeconds + 3600.f * 6.f, R, DAInfamyTests::NeutralSeason);
	TestEqual(TEXT("Six hours of decay: 240 - 120"), Ledger.GetInfamy(K), 120.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("The land share follows"), Ledger.GetInfamyInLand(K, Crown), 120.f, DAInfamyTests::Tolerance);

	TestEqual(TEXT("The crown clears the rest"), Ledger.ReduceInfamyInLand(K, Crown, 1000.f, R), 120.f, DAInfamyTests::Tolerance);
	TestNull(TEXT("Paid in full: the bounty is withdrawn"), Ledger.Board.FindSystemBounty(K));
	TestNull(TEXT("And the record forgotten"), Ledger.FindRecord(K));
	TestEqual(TEXT("Bad amounts clear nothing"), Ledger.ReduceInfamyInLand(K, Crown, -5.f, R), 0.f, DAInfamyTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamySentenceTest, "DA.Gameplay.Infamy.Redemption.SentencesClearTheirOwnLandWhenServed", DAInfamyTests::TestFlags)
bool FDAInfamySentenceTest::RunTest(const FString& Parameters)
{
	// Jail only, every crime at the plain rate: the sentence rules on their own. Prisons and crime kinds have their own
	// tests (DA.Gameplay.Justice).
	FDAInfamyRules R = DAInfamyTests::Rules();
	R.Justice.bEnablePrison = false;
	R.Justice.Crimes.Add(EDACrimeKind::Murder, FDACrimeKindRules(8, 40.f, 1.f));
	const FName Crown(TEXT("Faction_EmberCrown"));
	const FName Clans(TEXT("Faction_Wyrdkin"));

	TestEqual(TEXT("Jail: 6 s a point"), FDAInfamyLedger::GetSentenceSeconds(R, EDASentenceKind::Jail, 100.f), 600.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Hindered: 30 s a point"), FDAInfamyLedger::GetSentenceSeconds(R, EDASentenceKind::Hindered, 100.f), 3000.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("Capped at four hours"), FDAInfamyLedger::GetSentenceSeconds(R, EDASentenceKind::Hindered, 1000.f), 14400.f, DAInfamyTests::Tolerance);
	TestEqual(TEXT("No infamy, no time"), FDAInfamyLedger::GetSentenceSeconds(R, EDASentenceKind::Jail, 0.f), 0.f, DAInfamyTests::Tolerance);

	const FDAPlayerKey K = DAInfamyTests::Key(TEXT("Outlaw"));
	FDAInfamyLedger Ledger;
	FDAKillReport InCrown = DAInfamyTests::Kill(K, DAInfamyTests::Key(TEXT("V0")), EDAZoneRiskTier::Partial, 20.f, 10.f);
	InCrown.Law.Jurisdiction = Crown;
	FDAKillReport InClans = DAInfamyTests::Kill(K, DAInfamyTests::Key(TEXT("V1")), EDAZoneRiskTier::Partial, 20.f, 10.f, 5.0);
	InClans.Law.Jurisdiction = Clans;
	Ledger.ResolveKill(InCrown, R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);
	Ledger.ResolveKill(InClans, R, DAInfamyTests::NeutralSeason, DAInfamyTests::NoAssociation);

	float Seconds = 0.f;
	TestTrue(TEXT("Nothing from Ashen Bell land to serve for"), Ledger.StartSentence(K, TEXT("Faction_GreyCloister"), EDASentenceKind::Jail, R, Seconds)
		== EDARedemptionResult::NothingToSettle);
	TestTrue(TEXT("Jail for the crown's 120"), Ledger.StartSentence(K, Crown, EDASentenceKind::Jail, R, Seconds) == EDARedemptionResult::Success);
	TestEqual(TEXT("720 seconds"), Seconds, 720.f, DAInfamyTests::Tolerance);
	TestTrue(TEXT("One sentence at a time"), Ledger.StartSentence(K, Clans, EDASentenceKind::Hindered, R, Seconds) == EDARedemptionResult::AlreadySentenced);

	bool bEnded = false;
	TestEqual(TEXT("Time out of town doesn't count"), Ledger.ServeSentence(K, 10000.f, false, R, &bEnded), 0.f, DAInfamyTests::Tolerance);
	TestFalse(TEXT("Still serving"), bEnded);
	TestEqual(TEXT("Half served in town"), Ledger.ServeSentence(K, 360.f, true, R, &bEnded), 0.f, DAInfamyTests::Tolerance);
	const FDASentence* Running = Ledger.FindSentence(K);
	TestTrue(TEXT("360 seconds left"), Running && FMath::IsNearlyEqual(Running->SecondsLeft, 360.f, 0.01f));
	TestEqual(TEXT("Served: the crown's share is cleared"), Ledger.ServeSentence(K, 400.f, true, R, &bEnded), 120.f, DAInfamyTests::Tolerance);
	TestTrue(TEXT("It ended"), bEnded && Ledger.FindSentence(K) == nullptr);
	TestEqual(TEXT("Barrow share still owed"), Ledger.GetInfamyInLand(K, Clans), 120.f, DAInfamyTests::Tolerance);

	TestTrue(TEXT("Hindered for the clans' share"), Ledger.StartSentence(K, Clans, EDASentenceKind::Hindered, R, Seconds) == EDARedemptionResult::Success);
	TestEqual(TEXT("Hindered counts anywhere"), Ledger.ServeSentence(K, Seconds, false, R, &bEnded), 120.f, DAInfamyTests::Tolerance);
	TestNull(TEXT("All settled: forgotten"), Ledger.FindRecord(K));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
