// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for combat skill in the power rating, and for what reads it: infamy's power gap (with zone tiers, season
// modifiers and self-defence) and the challenge of hitting a player for weapon skill gains. Plain data only.
// Run: Window > Test Automation, filter "DA.Gameplay.Infamy.Power" and "DA.Gameplay.Skills.PvP", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Infamy.Power;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DAPowerSkillTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DAInfamyLedger.h"
#include "Infamy/DAInfamyTypes.h"
#include "Infamy/DAPowerRating.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPresets.h"
#include "Skills/DASkillTypes.h"
#include <limits>

namespace DAPowerSkillTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr float PowerTolerance = 0.01f;
	const float NotANumber = std::numeric_limits<float>::quiet_NaN();

	const FName SwordsSkill(TEXT("Skill_Swords"));
	const FName AxesSkill(TEXT("Skill_Axes"));
	const FName MiningSkill(TEXT("Skill_Mining"));

	/** A full kit of level 1 gear in the default layout's ten regular slots. */
	constexpr float CheapKitGear = 10.f;

	/** The shipped presets: seven weapon skills (combat, mastery level 100) and seven others. */
	FDASkillCatalog MakePresetCatalog()
	{
		FDASkillCatalog Catalog;
		for (const FDASkillSpec& Spec : DASkillPresets::MakeAll())
		{
			Catalog.Add(Spec);
		}
		return Catalog;
	}

	void SetLevel(FDASkillSet& Set, FName SkillId, int32 Level)
	{
		FDASkillProgress* Found = Set.Find(SkillId);
		if (!Found)
		{
			Found = &Set.Skills.AddDefaulted_GetRef();
			Found->SkillId = SkillId;
		}
		Found->Level = Level;
	}

	FDASkillSet SwordsAt(int32 Level)
	{
		FDASkillSet Set;
		SetLevel(Set, SwordsSkill, Level);
		return Set;
	}

	/** The default power rules, spelled out so a change to the defaults shows up here. */
	FDAPowerRatingRules PowerRules()
	{
		FDAPowerRatingRules R;
		R.bIncludeCombatSkill = true;
		R.GearWeight = 1.f;
		R.SkillPowerAtMax = 15.f;
		R.SkillCurveExponent = 0.5f;
		R.SecondarySkillShare = 0.1f;
		return R;
	}

	/** The infamy defaults the gap tests lean on (borderland x1 and no flat, heartland x2 plus 60, wilds nothing). */
	FDAInfamyRules InfamyRules()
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
		R.AggressionExpirySeconds = 300.f;
		R.PowerRating = PowerRules();
		return R;
	}

	float Rate(float Gear, const FDASkillSet& Skills, const FDASkillCatalog& Catalog, const FDAPowerRatingRules& Rules)
	{
		return FDAPowerRating::Rate(Gear, &Skills, &Catalog, FDASkillRules(), Rules);
	}

	FDAKillReport MakeKill(const TCHAR* KillerName, const TCHAR* VictimName, EDAZoneRiskTier Zone, float KillerPower, float VictimPower, double Time = 0.0)
	{
		FDAKillReport Report;
		Report.Killer = FDAPlayerKey(FString(KillerName));
		Report.Victim = FDAPlayerKey(FString(VictimName));
		Report.ZoneTier = Zone;
		Report.bHasPowerGap = true;
		Report.KillerPower = KillerPower;
		Report.VictimPower = VictimPower;
		Report.Time = Time;
		return Report;
	}

	float KillInfamy(const FDAKillReport& Report, const FDAPvPSeasonModifiers& Season = FDAPvPSeasonModifiers())
	{
		return FDAInfamyLedger::ComputeKillInfamy(InfamyRules(), Season, Report, EDAInfamyTier::Clean, false);
	}

	/** Skill rules close to the shipped ones, with the anti-farming memory out of the way. */
	FDASkillRules PvPSkillRules()
	{
		FDASkillRules R;
		R.TotalPointCap = 0;
		R.TrivialGap = 25.f;
		R.BonusPerLevelAbove = 0.02f;
		R.MaxChallengeBonus = 0.5f;
		R.ChallengePerTargetHealth = 0.25f;
		R.bRatePlayerTargetsBySkill = true;
		R.PlayerChallengePerGearPoint = 0.5f;
		R.MinSecondsBetweenGains = 0.f;
		R.RepeatFreeUses = 1000;
		R.FatigueSoftXp = 1000000000;
		return R;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The rating itself
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillFractionTest, "DA.Gameplay.Infamy.Power.Skill.CountsCombatSkillsOnly", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillFractionTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DAPowerSkillTests::MakePresetCatalog();

	FDASkillSet Set;
	TestEqual(TEXT("Nothing trained: 0"), FDAPowerRating::CombatSkillFraction(Set, Catalog, FDASkillRules(), 0.1f), 0.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Nothing trained: best level 1"), FDAPowerRating::BestCombatLevel(Set, Catalog), 1);

	DAPowerSkillTests::SetLevel(Set, DAPowerSkillTests::MiningSkill, 100);
	DAPowerSkillTests::SetLevel(Set, FName(TEXT("Skill_NotInCatalog")), 100);
	TestEqual(TEXT("A master miner is no fighter"), FDAPowerRating::CombatSkillFraction(Set, Catalog, FDASkillRules(), 0.1f), 0.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Unknown and non-combat skills give no best level"), FDAPowerRating::BestCombatLevel(Set, Catalog), 1);

	DAPowerSkillTests::SetLevel(Set, DAPowerSkillTests::SwordsSkill, 80);
	TestEqual(TEXT("Swords 80 is 79/99 of the way"), FDAPowerRating::CombatSkillFraction(Set, Catalog, FDASkillRules(), 0.1f), 79.f / 99.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Best level is the sword's"), FDAPowerRating::BestCombatLevel(Set, Catalog), 80);

	DAPowerSkillTests::SetLevel(Set, DAPowerSkillTests::AxesSkill, 30);
	TestEqual(TEXT("A second weapon adds a tenth of its own progress"), FDAPowerRating::CombatSkillFraction(Set, Catalog, FDASkillRules(), 0.1f),
		79.f / 99.f + 0.1f * 29.f / 99.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Share 0: only the best counts"), FDAPowerRating::CombatSkillFraction(Set, Catalog, FDASkillRules(), 0.f), 79.f / 99.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Best level stays the sword's"), FDAPowerRating::BestCombatLevel(Set, Catalog), 80);

	FDASkillSet Everything;
	for (const FDASkillSpec& Spec : Catalog.GetAll())
	{
		DAPowerSkillTests::SetLevel(Everything, Spec.SkillId, Spec.MasteryLevel);
	}
	TestEqual(TEXT("Breadth alone never passes a master"), FDAPowerRating::CombatSkillFraction(Everything, Catalog, FDASkillRules(), 1.f), 1.f, DAPowerSkillTests::PowerTolerance);

	// Uncapped levels: the rating follows the damage bonus, which stops short of 1.2 times a master's at any level.
	const FDASkillSet Grandmaster = DAPowerSkillTests::SwordsAt(150);
	TestEqual(TEXT("Level 150 rates a tenth past a master"), FDAPowerRating::CombatSkillFraction(Grandmaster, Catalog, FDASkillRules(), 0.1f), 1.1f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("The best level is uncapped"), FDAPowerRating::BestCombatLevel(Grandmaster, Catalog), 150);
	TestTrue(TEXT("No level passes 1.2"), FDAPowerRating::CombatSkillFraction(DAPowerSkillTests::SwordsAt(10000), Catalog, FDASkillRules(), 0.1f) < 1.2f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillDiminishingTest, "DA.Gameplay.Infamy.Power.Skill.DiminishingReturns", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillDiminishingTest::RunTest(const FString& Parameters)
{
	const FDAPowerRatingRules R = DAPowerSkillTests::PowerRules();

	TestEqual(TEXT("Untrained adds nothing"), FDAPowerRating::SkillScore(0.f, R), 0.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("A master adds SkillPowerAtMax"), FDAPowerRating::SkillScore(1.f, R), 15.f, DAPowerSkillTests::PowerTolerance);

	float Previous = 0.f;
	float PreviousStep = TNumericLimits<float>::Max();
	bool bRising = true;
	bool bFlattening = true;
	for (int32 Step = 1; Step <= 10; ++Step)
	{
		const float Score = FDAPowerRating::SkillScore(static_cast<float>(Step) / 10.f, R);
		const float Increase = Score - Previous;
		bRising &= Increase > 0.f;
		bFlattening &= Increase < PreviousStep;
		Previous = Score;
		PreviousStep = Increase;
	}
	TestTrue(TEXT("More skill is always more power"), bRising);
	TestTrue(TEXT("Each tenth of progress adds less than the one before"), bFlattening);

	FDAPowerRatingRules Linear = R;
	Linear.SkillCurveExponent = 1.f;
	TestEqual(TEXT("Exponent 1 is a straight line"), FDAPowerRating::SkillScore(0.5f, Linear), 7.5f, DAPowerSkillTests::PowerTolerance);

	TestEqual(TEXT("Not-a-number skill counts as none"), FDAPowerRating::SkillScore(DAPowerSkillTests::NotANumber, R), 0.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Not-a-number gear counts as none"), FDAPowerRating::Combine(DAPowerSkillTests::NotANumber, 5.f, R), 5.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Negative gear counts as none"), FDAPowerRating::Combine(-3.f, 0.f, R), 0.f, DAPowerSkillTests::PowerTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillGearOnlyTest, "DA.Gameplay.Infamy.Power.Skill.OffMeansGearOnly", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillGearOnlyTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DAPowerSkillTests::MakePresetCatalog();
	const FDASkillSet Veteran = DAPowerSkillTests::SwordsAt(80);

	FDAPowerRatingRules Off = DAPowerSkillTests::PowerRules();
	Off.bIncludeCombatSkill = false;
	TestEqual(TEXT("Skill off: the old gear score"), DAPowerSkillTests::Rate(7.f, Veteran, Catalog, Off), 7.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("No skills to read: gear only"), FDAPowerRating::Rate(7.f, nullptr, nullptr, FDASkillRules(), DAPowerSkillTests::PowerRules()), 7.f,
		DAPowerSkillTests::PowerTolerance);

	FDAPowerRatingRules Heavy = DAPowerSkillTests::PowerRules();
	Heavy.GearWeight = 2.f;
	TestEqual(TEXT("GearWeight scales gear only"), DAPowerSkillTests::Rate(7.f, FDASkillSet(), Catalog, Heavy), 14.f, DAPowerSkillTests::PowerTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillValidateTest, "DA.Gameplay.Infamy.Power.Skill.RulesValidate", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillValidateTest::RunTest(const FString& Parameters)
{
	FString Error;
	TestTrue(TEXT("Defaults are valid"), FDAPowerRatingRules().Validate(Error));
	TestTrue(TEXT("Default infamy rules (with the power rating) are valid"), FDAInfamyRules().Validate(Error));

	FDAPowerRatingRules Bad = DAPowerSkillTests::PowerRules();
	Bad.SkillCurveExponent = 2.f;
	TestFalse(TEXT("Exponent above 1 would reward veterans more than newcomers"), Bad.Validate(Error));

	Bad = DAPowerSkillTests::PowerRules();
	Bad.SkillPowerAtMax = -1.f;
	TestFalse(TEXT("Negative skill power"), Bad.Validate(Error));

	Bad = DAPowerSkillTests::PowerRules();
	Bad.SecondarySkillShare = 1.5f;
	TestFalse(TEXT("Secondary share above 1"), Bad.Validate(Error));

	Bad = DAPowerSkillTests::PowerRules();
	Bad.GearWeight = 0.f;
	Bad.bIncludeCombatSkill = false;
	TestFalse(TEXT("Rating everyone 0"), Bad.Validate(Error));

	FDAInfamyRules Infamy = DAPowerSkillTests::InfamyRules();
	Infamy.PowerRating.GearWeight = DAPowerSkillTests::NotANumber;
	TestFalse(TEXT("The infamy rules catch a broken power rating"), Infamy.Validate(Error));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Infamy: the veteran in cheap gear, and the systems around the gap
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillVeteranInfamyTest, "DA.Gameplay.Infamy.Power.Skill.VeteranInCheapGearIsNotWeak", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillVeteranInfamyTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DAPowerSkillTests::MakePresetCatalog();
	const FDAPowerRatingRules R = DAPowerSkillTests::PowerRules();
	const float Gear = DAPowerSkillTests::CheapKitGear;

	const float Veteran = DAPowerSkillTests::Rate(Gear, DAPowerSkillTests::SwordsAt(80), Catalog, R);
	const float Newcomer = DAPowerSkillTests::Rate(Gear, FDASkillSet(), Catalog, R);
	TestEqual(TEXT("Newcomer in a cheap kit: just the gear"), Newcomer, 10.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Veteran in the same kit: gear plus 15 x sqrt(79/99)"), Veteran, 10.f + 15.f * FMath::Sqrt(79.f / 99.f), DAPowerSkillTests::PowerTolerance);

	// Before: both rated 10, so the heartland charged only its flat 60 and the borderland nothing at all.
	TestEqual(TEXT("Gear only, heartland: flat crime only"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Safe, Gear, Gear)), 60.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Gear only, borderland: nothing"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Partial, Gear, Gear)), 0.f, DAPowerSkillTests::PowerTolerance);

	// Now the veteran is more than twice as strong (relative gap past FullRelativeGap), so the full 3x applies.
	TestEqual(TEXT("With skill, heartland: 40 x 3 x 2 + 60"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Safe, Veteran, Newcomer)), 300.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("With skill, borderland: 40 x 3"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Partial, Veteran, Newcomer)), 120.f, DAPowerSkillTests::PowerTolerance);

	// Stripping gear doesn't hide a veteran: naked, they still rate well above a newcomer in a cheap kit.
	const float NakedVeteran = DAPowerSkillTests::Rate(0.f, DAPowerSkillTests::SwordsAt(80), Catalog, R);
	TestTrue(TEXT("Naked veteran still preys on a geared newcomer"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Partial, NakedVeteran, Newcomer)) > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillPeersTest, "DA.Gameplay.Infamy.Power.Skill.VeteransStayPeers", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillPeersTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DAPowerSkillTests::MakePresetCatalog();
	const FDAPowerRatingRules R = DAPowerSkillTests::PowerRules();
	const float Gear = DAPowerSkillTests::CheapKitGear;

	const float Ninety = DAPowerSkillTests::Rate(Gear, DAPowerSkillTests::SwordsAt(90), Catalog, R);
	const float Sixty = DAPowerSkillTests::Rate(Gear, DAPowerSkillTests::SwordsAt(60), Catalog, R);
	TestTrue(TEXT("Level 90 is stronger than level 60"), Ninety > Sixty);
	TestTrue(TEXT("...but under the meaningfully-weaker line"), FDAInfamyLedger::GetRelativeGap(DAPowerSkillTests::InfamyRules(),
		DAPowerSkillTests::MakeKill(TEXT("A"), TEXT("B"), EDAZoneRiskTier::Partial, Ninety, Sixty)) < 0.25f);
	TestEqual(TEXT("So a veteran killing a veteran in the borderland is no crime"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("A"), TEXT("B"), EDAZoneRiskTier::Partial, Ninety, Sixty)), 0.f, DAPowerSkillTests::PowerTolerance);

	// Uncapped skill never makes a master prey: any grandmaster against a level 100 in the same kit is still a fair fight.
	const float Master = DAPowerSkillTests::Rate(Gear, DAPowerSkillTests::SwordsAt(100), Catalog, R);
	const float Grandmaster = DAPowerSkillTests::Rate(Gear, DAPowerSkillTests::SwordsAt(10000), Catalog, R);
	TestTrue(TEXT("A grandmaster is stronger than a master"), Grandmaster > Master);
	TestEqual(TEXT("...but killing one in the borderland is no crime"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("A"), TEXT("B"), EDAZoneRiskTier::Partial, Grandmaster, Master)), 0.f, DAPowerSkillTests::PowerTolerance);

	// Better gear can still outweigh skill: a level 60 fighter in a good kit is a fair fight for a level 90 in a cheap one.
	const float SixtyWellGeared = DAPowerSkillTests::Rate(2.f * Gear, DAPowerSkillTests::SwordsAt(60), Catalog, R);
	TestEqual(TEXT("Veteran in cheap gear vs a well-geared level 60: no gap"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("A"), TEXT("B"), EDAZoneRiskTier::Partial, Ninety, SixtyWellGeared)), 0.f, DAPowerSkillTests::PowerTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillZoneSeasonTest, "DA.Gameplay.Infamy.Power.Skill.ZoneAndSeasonStillApply", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillZoneSeasonTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DAPowerSkillTests::MakePresetCatalog();
	const FDAPowerRatingRules R = DAPowerSkillTests::PowerRules();
	const float Veteran = DAPowerSkillTests::Rate(DAPowerSkillTests::CheapKitGear, DAPowerSkillTests::SwordsAt(80), Catalog, R);
	const float Newcomer = DAPowerSkillTests::Rate(DAPowerSkillTests::CheapKitGear, FDASkillSet(), Catalog, R);

	TestEqual(TEXT("The wilds stay lawless, however big the gap"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Full, Veteran, Newcomer)), 0.f, DAPowerSkillTests::PowerTolerance);

	FDAPvPSeasonModifiers BloodMoon;
	BloodMoon.PartialZoneGapMultiplier = 2.f;
	TestEqual(TEXT("A season doubling the borderland gap doubles the skill-driven gap too"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Partial, Veteran, Newcomer), BloodMoon), 240.f,
		DAPowerSkillTests::PowerTolerance);

	FDAPvPSeasonModifiers Truce;
	Truce.InfamyGainMultiplier = 0.f;
	TestEqual(TEXT("A truce season still zeroes it"),
		DAPowerSkillTests::KillInfamy(DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Safe, Veteran, Newcomer), Truce), 0.f,
		DAPowerSkillTests::PowerTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillSelfDefenceTest, "DA.Gameplay.Infamy.Power.Skill.VeteranMayStillDefendThemselves", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillSelfDefenceTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DAPowerSkillTests::MakePresetCatalog();
	const FDAInfamyRules Infamy = DAPowerSkillTests::InfamyRules();
	const float Veteran = DAPowerSkillTests::Rate(DAPowerSkillTests::CheapKitGear, DAPowerSkillTests::SwordsAt(80), Catalog, Infamy.PowerRating);
	const float Newcomer = DAPowerSkillTests::Rate(DAPowerSkillTests::CheapKitGear, FDASkillSet(), Catalog, Infamy.PowerRating);
	const FDAPlayerAssociationQuery NoFriends;

	{
		FDAInfamyLedger Ledger;
		Ledger.NoteHostileHit(FDAPlayerKey(FString(TEXT("New"))), FDAPlayerKey(FString(TEXT("Vet"))), 0.0, Infamy);
		const FDAKillResolution Result = Ledger.ResolveKill(
			DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Safe, Veteran, Newcomer, 5.0), Infamy, FDAPvPSeasonModifiers(), NoFriends);
		TestTrue(TEXT("The newcomer started it: self-defence"), Result.bSelfDefence);
		TestEqual(TEXT("No infamy for the veteran"), Result.InfamyGained, 0.f, DAPowerSkillTests::PowerTolerance);
	}
	{
		FDAInfamyLedger Ledger;
		Ledger.NoteHostileHit(FDAPlayerKey(FString(TEXT("Vet"))), FDAPlayerKey(FString(TEXT("New"))), 0.0, Infamy);
		const FDAKillResolution Result = Ledger.ResolveKill(
			DAPowerSkillTests::MakeKill(TEXT("Vet"), TEXT("New"), EDAZoneRiskTier::Safe, Veteran, Newcomer, 5.0), Infamy, FDAPvPSeasonModifiers(), NoFriends);
		TestFalse(TEXT("The veteran started it: no cover"), Result.bSelfDefence);
		TestEqual(TEXT("Full heartland infamy"), Result.InfamyGained, 300.f, DAPowerSkillTests::PowerTolerance);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Skills: PvP keeps teaching past level 50
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillPvPChallengeTest, "DA.Gameplay.Skills.PvP.ChallengeFollowsTargetSkill", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillPvPChallengeTest::RunTest(const FString& Parameters)
{
	const FDASkillRules Rules = DAPowerSkillTests::PvPSkillRules();
	const float HealthChallenge = 100.f * Rules.ChallengePerTargetHealth;
	const float Gear = DAPowerSkillTests::CheapKitGear;

	// The problem: rated by 100 health, every player is challenge 25, trivial for a level 50 fighter.
	TestEqual(TEXT("Old rule: a level 60 learns nothing from any player"), FDASkillLogic::ChallengeMultiplier(Rules, 60, HealthChallenge), 0.f,
		DAPowerSkillTests::PowerTolerance);

	const float PeerAt60 = FDAPowerRating::PlayerChallenge(60, Gear, Rules.PlayerChallengePerGearPoint);
	TestEqual(TEXT("A level 60 in a cheap kit is challenge 65"), PeerAt60, 65.f, DAPowerSkillTests::PowerTolerance);
	TestTrue(TEXT("Two level 60s teach each other at least the fair rate"), FDASkillLogic::ChallengeMultiplier(Rules, 60, PeerAt60) >= 1.f);

	const float PeerAt95 = FDAPowerRating::PlayerChallenge(95, Gear, Rules.PlayerChallengePerGearPoint);
	TestTrue(TEXT("...and so do two level 95s"), FDASkillLogic::ChallengeMultiplier(Rules, 95, PeerAt95) >= 1.f);

	const float Newcomer = FDAPowerRating::PlayerChallenge(1, Gear, Rules.PlayerChallengePerGearPoint);
	TestEqual(TEXT("A newcomer in a cheap kit is challenge 6"), Newcomer, 6.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("A level 60 farming newcomers learns nothing"), FDASkillLogic::ChallengeMultiplier(Rules, 60, Newcomer), 0.f,
		DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Two newcomers learn at the fair rate"), FDASkillLogic::ChallengeMultiplier(Rules, 1, FDAPowerRating::PlayerChallenge(1, 0.f, 0.5f)), 1.f,
		DAPowerSkillTests::PowerTolerance);

	TestEqual(TEXT("Gear weight 0: skill alone"), FDAPowerRating::PlayerChallenge(40, Gear, 0.f), 40.f, DAPowerSkillTests::PowerTolerance);
	TestEqual(TEXT("Broken numbers read as level 1 with no gear"), FDAPowerRating::PlayerChallenge(-5, DAPowerSkillTests::NotANumber, -1.f), 1.f, DAPowerSkillTests::PowerTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPowerSkillPvPGainTest, "DA.Gameplay.Skills.PvP.VeteransStillGainFromEachOther", DAPowerSkillTests::TestFlags)
bool FDAPowerSkillPvPGainTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DAPowerSkillTests::MakePresetCatalog();
	const FDASkillRules Rules = DAPowerSkillTests::PvPSkillRules();
	const FDASkillSpec* Swords = Catalog.Find(DAPowerSkillTests::SwordsSkill);
	if (!TestNotNull(TEXT("Swords preset"), Swords))
	{
		return false;
	}

	auto HitOnce = [&Catalog, &Rules, Swords](float Challenge) -> FDASkillGain
	{
		FDASkillSet Attacker;
		FDASkillProgress& Progress = Attacker.Skills.AddDefaulted_GetRef();
		Progress.SkillId = DAPowerSkillTests::SwordsSkill;
		Progress.Level = 60;
		Progress.Xp = FDASkillLogic::XpForLevel(*Swords, Rules, 60);

		FDASkillUse Use;
		Use.Activities.Add(FDASkillLogic::MakeActivity(DASkillPresets::WeaponPrefix, TEXT("Sword")));
		Use.Challenge = Challenge;
		Use.Weight = 1.f;
		Use.NowSeconds = 10.0;
		const TArray<FDASkillGain> Gains = FDASkillLogic::RecordUse(Attacker, nullptr, Catalog, Rules, Use);
		return Gains.Num() == 1 ? Gains[0] : FDASkillGain();
	};

	const FDASkillGain OldRule = HitOnce(100.f * Rules.ChallengePerTargetHealth);
	TestEqual(TEXT("Old rule: hitting a player at level 60 earns nothing"), static_cast<int32>(OldRule.Outcome), static_cast<int32>(EDASkillGainOutcome::NothingEarned));

	const FDASkillGain VsPeer = HitOnce(FDAPowerRating::PlayerChallenge(60, DAPowerSkillTests::CheapKitGear, Rules.PlayerChallengePerGearPoint));
	TestEqual(TEXT("New rule: hitting a level 60 earns experience"), static_cast<int32>(VsPeer.Outcome), static_cast<int32>(EDASkillGainOutcome::Gained));
	TestTrue(TEXT("...a real amount"), VsPeer.XpGained > 0);

	const FDASkillGain VsNewcomer = HitOnce(FDAPowerRating::PlayerChallenge(1, DAPowerSkillTests::CheapKitGear, Rules.PlayerChallengePerGearPoint));
	TestEqual(TEXT("New rule: hitting a newcomer still earns nothing"), static_cast<int32>(VsNewcomer.Outcome), static_cast<int32>(EDASkillGainOutcome::NothingEarned));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
