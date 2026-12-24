// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for classless, use-based skills. Everything here is plain data: no world, actor or asset is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Skills", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Skills;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Persistence/DASaveCodec.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPersistence.h"
#include "Skills/DASkillPresets.h"

namespace DASkillTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName SwordsId(TEXT("Skill_Swords"));
	const FName AxesId(TEXT("Skill_Axes"));
	const FName MiningId(TEXT("Skill_Mining"));
	const FName SmithingId(TEXT("Skill_Smithing"));

	/** Small rules so levels come quickly: level L needs 100 x (L - 1)^2. No anti-farming unless a test turns it on. */
	FDASkillRules MakeSkillRules()
	{
		FDASkillRules Rules;
		Rules.TotalPointCap = 0;
		Rules.CurveBaseXp = 100;
		Rules.CurveExponent = 2.f;
		Rules.MinSecondsBetweenGains = 0.f;
		Rules.RepeatFreeUses = 1000;
		Rules.FatigueSoftXp = 1000000000;
		return Rules;
	}

	FDASkillSpec MakeSkillSpec(FName Id, const TCHAR* Activity, float XpPerUse = 100.f, float Challenge = -1.f, int32 MasteryLevel = 10)
	{
		FDASkillSpec Spec;
		Spec.SkillId = Id;
		Spec.MasteryLevel = MasteryLevel;
		FDASkillActivity& A = Spec.Activities.AddDefaulted_GetRef();
		A.ActivityKey = FName(Activity);
		A.XpPerUse = XpPerUse;
		A.Challenge = Challenge;
		return Spec;
	}

	FDASkillCatalog MakeSkillCatalog()
	{
		FDASkillCatalog Catalog;
		FDASkillSpec SwordSkill = MakeSkillSpec(SwordsId, TEXT("Weapon.Sword"));
		FDASkillEffectSpec Damage;
		Damage.Effect = EDASkillEffect::Damage;
		Damage.AtMastery = 0.9f;
		SwordSkill.Effects.Add(Damage);
		Catalog.Add(SwordSkill);
		Catalog.Add(MakeSkillSpec(AxesId, TEXT("Weapon.Axe")));
		Catalog.Add(MakeSkillSpec(SmithingId, TEXT("Recipe.Recipe_Sword")));
		FDASkillSpec Mine = MakeSkillSpec(MiningId, TEXT("Gather.Rock"), 100.f, 5.f);
		FDASkillActivity& Iron = Mine.Activities.AddDefaulted_GetRef();
		Iron.ActivityKey = FName(TEXT("Gather.Rock.Iron"));
		Iron.XpPerUse = 300.f;
		Iron.Challenge = 8.f;
		Catalog.Add(Mine);
		return Catalog;
	}

	FDASkillUse MakeSkillUse(const TCHAR* Activity, double Now = 0.0, float Challenge = -1.f, FName Source = NAME_None)
	{
		FDASkillUse Use;
		Use.Activities.Add(FName(Activity));
		Use.NowSeconds = Now;
		Use.Challenge = Challenge;
		Use.SourceKey = Source;
		return Use;
	}

	/** Sets a skill straight to the start of Level. */
	void SetSkillLevel(FDASkillSet& Set, const FDASkillCatalog& Catalog, const FDASkillRules& Rules, FName Id, int32 Level, EDASkillLock Lock = EDASkillLock::Raise)
	{
		FDASkillProgress* P = Set.Find(Id);
		if (!P)
		{
			P = &Set.Skills.AddDefaulted_GetRef();
			P->SkillId = Id;
		}
		P->Xp = FDASkillLogic::XpForLevel(*Catalog.Find(Id), Rules, Level);
		P->Level = Level;
		P->Lock = Lock;
	}
}

using namespace DASkillTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillCurveTest, "DA.Gameplay.Skills.Curve", DASkillTests::TestFlags)
bool FDASkillCurveTest::RunTest(const FString& Parameters)
{
	const FDASkillRules Rules = MakeSkillRules();
	FDASkillSpec Spec = MakeSkillSpec(SwordsId, TEXT("Weapon.Sword"));
	TestEqual(TEXT("Level 1 needs nothing"), FDASkillLogic::XpForLevel(Spec, Rules, 1), int64(0));
	TestEqual(TEXT("Level 2 needs the base"), FDASkillLogic::XpForLevel(Spec, Rules, 2), int64(100));
	TestEqual(TEXT("Level 4 needs base x 3^2"), FDASkillLogic::XpForLevel(Spec, Rules, 4), int64(900));
	TestEqual(TEXT("The curve runs on past mastery"), FDASkillLogic::XpForLevel(Spec, Rules, 50), int64(100 * 49 * 49));
	TestEqual(TEXT("Beyond the technical limit clamps to it"), FDASkillLogic::XpForLevel(Spec, Rules, MAX_int32),
		FDASkillLogic::XpForLevel(Spec, Rules, FDASkillLogic::LevelLimit));
	TestEqual(TEXT("Just short of level 2"), FDASkillLogic::LevelForXp(Spec, Rules, 99), 1);
	TestEqual(TEXT("Exactly level 2"), FDASkillLogic::LevelForXp(Spec, Rules, 100), 2);
	TestEqual(TEXT("Exactly level 4"), FDASkillLogic::LevelForXp(Spec, Rules, 900), 4);
	TestEqual(TEXT("Past mastery keeps counting"), FDASkillLogic::LevelForXp(Spec, Rules, 100 * 49 * 49), 50);
	TestEqual(TEXT("Absurd experience stops at the technical limit"), FDASkillLogic::LevelForXp(Spec, Rules, int64(1) << 62), FDASkillLogic::LevelLimit);
	TestEqual(TEXT("Half way through level 2"), FDASkillLogic::ProgressInLevel(Spec, Rules, 250), 0.5f);
	TestEqual(TEXT("Half way through level 11, past mastery"), FDASkillLogic::ProgressInLevel(Spec, Rules, 11050), 0.5f, 1.e-5f);
	TestEqual(TEXT("Progress at the technical limit is full"), FDASkillLogic::ProgressInLevel(Spec, Rules, int64(1) << 62), 1.f);

	Spec.XpCurveScale = 2.f;
	TestEqual(TEXT("Curve scale doubles each threshold"), FDASkillLogic::XpForLevel(Spec, Rules, 4), int64(1800));

	// Every level costs something more than the one before, for all levels of a big skill.
	FDASkillSpec Big = MakeSkillSpec(SwordsId, TEXT("Weapon.Sword"), 100.f, -1.f, 1000);
	FDASkillRules Tiny = Rules;
	Tiny.CurveBaseXp = 1;
	Tiny.CurveExponent = 1.f;
	bool bIncreasing = true;
	for (int32 Level = 2; Level <= 1000; ++Level)
	{
		bIncreasing &= FDASkillLogic::XpForLevel(Big, Tiny, Level) > FDASkillLogic::XpForLevel(Big, Tiny, Level - 1);
		bIncreasing &= FDASkillLogic::LevelForXp(Big, Tiny, FDASkillLogic::XpForLevel(Big, Tiny, Level)) == Level;
	}
	TestTrue(TEXT("Thresholds strictly increase and round-trip"), bIncreasing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillGainTest, "DA.Gameplay.Skills.Gain.Basic", DASkillTests::TestFlags)
bool FDASkillGainTest::RunTest(const FString& Parameters)
{
	const FDASkillRules Rules = MakeSkillRules();
	const FDASkillCatalog Catalog = MakeSkillCatalog();
	FDASkillSet Set;

	TArray<FDASkillGain> Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword")));
	TestEqual(TEXT("One skill trained"), Gains.Num(), 1);
	TestEqual(TEXT("It is Swords"), Gains[0].SkillId, SwordsId);
	TestEqual(TEXT("Gained XpPerUse"), Gains[0].XpGained, int64(100));
	TestEqual(TEXT("Reached level 2"), Gains[0].NewLevel, 2);
	TestEqual(TEXT("Set holds level 2"), Set.GetLevel(SwordsId), 2);
	TestEqual(TEXT("Unused skills read level 1"), Set.GetLevel(AxesId), 1);

	// A big use crosses several levels at once.
	FDASkillUse Big = MakeSkillUse(TEXT("Weapon.Sword"));
	Big.Weight = 8.f; // 800 more: 900 total = level 4
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, Big);
	TestEqual(TEXT("Several levels in one use"), Gains[0].NewLevel, 4);
	TestEqual(TEXT("Old level reported"), Gains[0].OldLevel, 2);

	// Only the technical limit stops gains.
	FDASkillSet Limit;
	SetSkillLevel(Limit, Catalog, Rules, SwordsId, FDASkillLogic::LevelLimit);
	Gains = FDASkillLogic::RecordUse(Limit, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword")));
	TestTrue(TEXT("At the limit reports AtLevelLimit"), Gains[0].Outcome == EDASkillGainOutcome::AtLevelLimit);

	// Uses nothing trains change nothing.
	const FDASkillSet Before = Set;
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Bow")));
	TestEqual(TEXT("Nothing trained by an unknown activity"), Gains.Num(), 0);
	TestTrue(TEXT("Set unchanged"), Set.Skills == Before.Skills);

	// Bad weights earn nothing.
	FDASkillUse Negative = MakeSkillUse(TEXT("Weapon.Axe"));
	Negative.Weight = -5.f;
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, Negative);
	TestTrue(TEXT("Negative weight earns nothing"), Gains[0].Outcome == EDASkillGainOutcome::NothingEarned);
	TestNull(TEXT("No entry added for nothing"), Set.Find(AxesId));

	// A huge weight counts as at most 100 uses; a broken one as none.
	FDASkillSet Fresh;
	FDASkillUse Flood = MakeSkillUse(TEXT("Weapon.Axe"));
	Flood.Weight = 1.e9f;
	FDASkillCatalog Deep;
	Deep.Add(MakeSkillSpec(AxesId, TEXT("Weapon.Axe"), 100.f, -1.f, 1000));
	Gains = FDASkillLogic::RecordUse(Fresh, nullptr, Deep, Rules, Flood);
	TestEqual(TEXT("Weight capped at 100 uses"), Gains[0].XpGained, int64(10000));
	Flood.Weight = std::numeric_limits<float>::quiet_NaN();
	Gains = FDASkillLogic::RecordUse(Fresh, nullptr, Deep, Rules, Flood);
	TestEqual(TEXT("NaN weight earns nothing"), Gains[0].XpGained, int64(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillMasteryTest, "DA.Gameplay.Skills.Mastery.UncappedWithShrinkingGains", DASkillTests::TestFlags)
bool FDASkillMasteryTest::RunTest(const FString& Parameters)
{
	const FDASkillRules Shipped;
	TestEqual(TEXT("Shipped rules have no total cap"), Shipped.TotalPointCap, 0);

	FDASkillRules Rules = MakeSkillRules();
	Rules.MasteryGainHalfLevels = 25.f;
	TestEqual(TEXT("Full gains below mastery"), FDASkillLogic::MasteryGainMultiplier(Rules, 100, 60), 1.f);
	TestEqual(TEXT("Full gains at mastery"), FDASkillLogic::MasteryGainMultiplier(Rules, 100, 100), 1.f);
	TestEqual(TEXT("Half 25 levels above"), FDASkillLogic::MasteryGainMultiplier(Rules, 100, 125), 0.5f, 1.e-5f);
	TestEqual(TEXT("A fifth 100 levels above"), FDASkillLogic::MasteryGainMultiplier(Rules, 100, 200), 0.2f, 1.e-5f);

	// One skill walks straight through its mastery level (10 here), and each use teaches less than at mastery.
	const FDASkillCatalog Catalog = MakeSkillCatalog();
	FDASkillSet Set;
	SetSkillLevel(Set, Catalog, Rules, SwordsId, 10);
	TArray<FDASkillGain> Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword")));
	TestEqual(TEXT("Full experience at mastery"), Gains[0].XpGained, int64(100));
	FDASkillUse Big = MakeSkillUse(TEXT("Weapon.Sword"));
	Big.Weight = 50.f;
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, Big);
	TestEqual(TEXT("Crosses mastery in one use: 13,200 experience is level 12"), Set.GetLevel(SwordsId), 12);
	SetSkillLevel(Set, Catalog, Rules, SwordsId, 35);
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword")));
	TestEqual(TEXT("25 levels above mastery a use teaches half"), Gains[0].XpGained, int64(50));

	// Every skill can be mastered at once.
	for (const FDASkillSpec& Spec : Catalog.GetAll())
	{
		SetSkillLevel(Set, Catalog, Rules, Spec.SkillId, 400);
	}
	TestTrue(TEXT("Still gains with every skill far past mastery"),
		FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, Big)[0].Outcome == EDASkillGainOutcome::Gained);

	// A master is measured against the top of the world, not their own level.
	Rules.TrivialGap = 25.f;
	Rules.BonusPerLevelAbove = 0.02f;
	Rules.MaxChallengeBonus = 0.5f;
	TestEqual(TEXT("Level 180 on a mastery-level challenge is fair"), FDASkillLogic::ChallengeMultiplier(Rules, 180, 100.f, 100), 1.f);
	TestEqual(TEXT("Between mastery and their level: fair, no bonus"), FDASkillLogic::ChallengeMultiplier(Rules, 180, 150.f, 100), 1.f);
	TestEqual(TEXT("Above their level: the usual bonus"), FDASkillLogic::ChallengeMultiplier(Rules, 180, 190.f, 100), 1.2f, 1.e-5f);
	TestEqual(TEXT("Hares still teach a master nothing"), FDASkillLogic::ChallengeMultiplier(Rules, 180, 5.f, 100), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillRustTest, "DA.Gameplay.Skills.Mastery.Rust", DASkillTests::TestFlags)
bool FDASkillRustTest::RunTest(const FString& Parameters)
{
	constexpr int64 Day = 86400;
	constexpr int64 Start = 1800000000;
	FDASkillRules Rules = MakeSkillRules();
	Rules.RustGraceDays = 7.f;
	Rules.RustHalfLifeDays = 30.f;
	const FDASkillCatalog Catalog = MakeSkillCatalog();
	const FDASkillSpec& SwordSkill = *Catalog.Find(SwordsId);
	const int64 MasteryXp = FDASkillLogic::XpForLevel(SwordSkill, Rules, 10);
	const int64 FullXp = FDASkillLogic::XpForLevel(SwordSkill, Rules, 50);

	auto MakeMaster = [&](EDASkillLock Lock = EDASkillLock::Raise) {
		FDASkillSet Set;
		SetSkillLevel(Set, Catalog, Rules, SwordsId, 50, Lock);
		SetSkillLevel(Set, Catalog, Rules, AxesId, 10);
		Set.Find(SwordsId)->LastUsedAt = Start;
		Set.Find(AxesId)->LastUsedAt = Start;
		return Set;
	};

	FDASkillSet Set = MakeMaster();
	TestEqual(TEXT("Nothing in the grace period"), FDASkillLogic::ApplyRust(Set, Catalog, Rules, Start + 7 * Day).Num(), 0);
	TestEqual(TEXT("Experience untouched"), Set.Find(SwordsId)->Xp, FullXp);

	const TArray<FName> Fallen = FDASkillLogic::ApplyRust(Set, Catalog, Rules, Start + 37 * Day);
	TestEqual(TEXT("Only the skill above mastery fell"), Fallen.Num(), 1);
	TestEqual(TEXT("One half-life takes half of what is above mastery"), Set.Find(SwordsId)->Xp, MasteryXp + (FullXp - MasteryXp) / 2);
	TestEqual(TEXT("Level follows"), Set.GetLevel(SwordsId), FDASkillLogic::LevelForXp(SwordSkill, Rules, Set.Find(SwordsId)->Xp));
	TestEqual(TEXT("A skill at mastery never rusts"), Set.GetLevel(AxesId), 10);

	const int64 Once = Set.Find(SwordsId)->Xp;
	FDASkillLogic::ApplyRust(Set, Catalog, Rules, Start + 37 * Day);
	TestEqual(TEXT("The same days are not charged twice"), Set.Find(SwordsId)->Xp, Once);

	// Checked every hour or once, the result is the same (each check can round by a point at most).
	FDASkillSet Hourly = MakeMaster();
	for (int64 Hour = 1; Hour <= 37 * 24; ++Hour)
	{
		FDASkillLogic::ApplyRust(Hourly, Catalog, Rules, Start + Hour * 3600);
	}
	TestTrue(TEXT("Hourly checks match one check"), FMath::Abs(Hourly.Find(SwordsId)->Xp - Once) <= 30 * 24);

	FDASkillLogic::ApplyRust(Set, Catalog, Rules, Start + 100000 * Day);
	TestEqual(TEXT("Years away: back to mastery, never below"), Set.GetLevel(SwordsId), 10);
	TestTrue(TEXT("Mastery experience kept"), Set.Find(SwordsId)->Xp >= MasteryXp);

	FDASkillSet Locked = MakeMaster(EDASkillLock::Lock);
	FDASkillLogic::ApplyRust(Locked, Catalog, Rules, Start + 37 * Day);
	TestEqual(TEXT("Lock does not hold rust off"), Locked.Find(SwordsId)->Xp, Once);

	// A use restarts the clock, even one that teaches nothing.
	FDASkillSet Used = MakeMaster(EDASkillLock::Lock);
	FDASkillUse Swing = MakeSkillUse(TEXT("Weapon.Sword"));
	Swing.NowUnix = Start + 6 * Day;
	FDASkillLogic::RecordUse(Used, nullptr, Catalog, Rules, Swing);
	FDASkillLogic::ApplyRust(Used, Catalog, Rules, Start + 13 * Day);
	TestEqual(TEXT("Used in time: no rust"), Used.Find(SwordsId)->Xp, FullXp);

	// Old saves have no stamp, and a clock can be set back: both start counting from now.
	FDASkillSet Old = MakeMaster();
	Old.Find(SwordsId)->LastUsedAt = 0;
	FDASkillLogic::ApplyRust(Old, Catalog, Rules, Start);
	TestEqual(TEXT("No stamp: nothing lost"), Old.Find(SwordsId)->Xp, FullXp);
	TestEqual(TEXT("No stamp: starts now"), Old.Find(SwordsId)->LastUsedAt, Start);
	FDASkillLogic::ApplyRust(Old, Catalog, Rules, Start - 5 * Day);
	TestEqual(TEXT("Clock set back: nothing lost"), Old.Find(SwordsId)->Xp, FullXp);

	Rules.RustHalfLifeDays = 0.f;
	FDASkillSet Off = MakeMaster();
	FDASkillLogic::ApplyRust(Off, Catalog, Rules, Start + 1000 * Day);
	TestEqual(TEXT("Half-life 0 turns rust off"), Off.Find(SwordsId)->Xp, FullXp);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillMatchTest, "DA.Gameplay.Skills.Gain.ActivityMatching", DASkillTests::TestFlags)
bool FDASkillMatchTest::RunTest(const FString& Parameters)
{
	const FDASkillRules Rules = MakeSkillRules();
	const FDASkillCatalog Catalog = MakeSkillCatalog();

	TestTrue(TEXT("Equal keys match"), FDASkillLogic::KeyMatches(FName(TEXT("Weapon.Sword")), FName(TEXT("Weapon.Sword"))));
	TestTrue(TEXT("A prefix and a dot match"), FDASkillLogic::KeyMatches(FName(TEXT("Weapon")), FName(TEXT("Weapon.Sword"))));
	TestFalse(TEXT("A prefix without a dot does not"), FDASkillLogic::KeyMatches(FName(TEXT("Weapon.Sword")), FName(TEXT("Weapon.Swordfish"))));
	TestFalse(TEXT("A longer key does not match a shorter use"), FDASkillLogic::KeyMatches(FName(TEXT("Weapon.Sword")), FName(TEXT("Weapon"))));
	TestFalse(TEXT("None never matches"), FDASkillLogic::KeyMatches(NAME_None, FName(TEXT("Weapon"))));

	// The longest key wins: iron uses the Gather.Rock.Iron entry (300 XP), plain rock the Gather.Rock entry.
	FDASkillSet Set;
	TArray<FDASkillGain> Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Gather.Rock.Iron")));
	TestEqual(TEXT("Iron gives the iron entry's experience"), Gains[0].XpGained, int64(300 * 1.14 + 0.5));

	// One use listing two activities that train the same skill gains once.
	FDASkillUse Craft = MakeSkillUse(TEXT("Recipe.Recipe_Sword"));
	Craft.Activities.Add(FName(TEXT("Recipe.Recipe_Sword")));
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, Craft);
	TestEqual(TEXT("A skill gains once per use"), Gains.Num(), 1);
	TestEqual(TEXT("Once means once"), Set.Find(SmithingId)->Xp, int64(100));

	// Two different skills from one use both gain, in ID order.
	FDASkillUse Both = MakeSkillUse(TEXT("Weapon.Sword"));
	Both.Activities.Add(FName(TEXT("Weapon.Axe")));
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, Both);
	TestEqual(TEXT("Two skills"), Gains.Num(), 2);
	TestEqual(TEXT("Axes first"), Gains[0].SkillId, AxesId);
	TestEqual(TEXT("Swords second"), Gains[1].SkillId, SwordsId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillChallengeTest, "DA.Gameplay.Skills.Gain.Challenge", DASkillTests::TestFlags)
bool FDASkillChallengeTest::RunTest(const FString& Parameters)
{
	FDASkillRules Rules = MakeSkillRules();
	Rules.TrivialGap = 20.f;
	Rules.BonusPerLevelAbove = 0.02f;
	Rules.MaxChallengeBonus = 0.5f;
	TestEqual(TEXT("Unknown challenge is fair"), FDASkillLogic::ChallengeMultiplier(Rules, 50, -1.f), 1.f);
	TestEqual(TEXT("Equal challenge is fair"), FDASkillLogic::ChallengeMultiplier(Rules, 50, 50.f), 1.f);
	TestEqual(TEXT("Ten below is half"), FDASkillLogic::ChallengeMultiplier(Rules, 50, 40.f), 0.5f);
	TestEqual(TEXT("At the trivial gap nothing"), FDASkillLogic::ChallengeMultiplier(Rules, 50, 30.f), 0.f);
	TestEqual(TEXT("Far below nothing"), FDASkillLogic::ChallengeMultiplier(Rules, 50, 1.f), 0.f);
	TestEqual(TEXT("Ten above is +20%"), FDASkillLogic::ChallengeMultiplier(Rules, 50, 60.f), 1.2f, 1.e-5f);
	TestEqual(TEXT("Bonus is capped"), FDASkillLogic::ChallengeMultiplier(Rules, 1, 99.f), 1.5f);

	// Climbs: a novice's ledge keeps its base challenge, a higher one is as hard as the level it takes to reach it.
	TestEqual(TEXT("Low ledge"), FDASkillLogic::ClimbChallenge(80.f, 125.f, 25.f), 25.f);
	TestEqual(TEXT("A ledge only level 100 reaches"), FDASkillLogic::ClimbChallenge(125.f + 100.f * FDASkillLogic::ClimbReachPerLevel, 125.f, 25.f), 100.f, 0.01f);

	// A master gains nothing from trivial targets; a novice gains from the same target.
	const FDASkillCatalog Catalog = MakeSkillCatalog();
	FDASkillSet Set;
	SetSkillLevel(Set, Catalog, Rules, SwordsId, 9);
	FDASkillRules Small = MakeSkillRules();
	Small.TrivialGap = 5.f;
	TArray<FDASkillGain> Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Small, MakeSkillUse(TEXT("Weapon.Sword"), 0.0, 2.f));
	TestTrue(TEXT("Trivial target teaches a master nothing"), Gains[0].Outcome == EDASkillGainOutcome::NothingEarned);
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Small, MakeSkillUse(TEXT("Weapon.Axe"), 0.0, 2.f));
	TestEqual(TEXT("Same target teaches a novice with a bonus"), Gains[0].XpGained, int64(102));

	// A fixed activity challenge beats the reported one.
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Small, MakeSkillUse(TEXT("Gather.Rock"), 0.0, 99.f));
	TestEqual(TEXT("Rock uses its own challenge 5 (+8%)"), Gains[0].XpGained, int64(108));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillLockTest, "DA.Gameplay.Skills.Gain.Locks", DASkillTests::TestFlags)
bool FDASkillLockTest::RunTest(const FString& Parameters)
{
	const FDASkillRules Rules = MakeSkillRules();
	const FDASkillCatalog Catalog = MakeSkillCatalog();
	FDASkillSet Set;

	TestTrue(TEXT("Lock a known skill"), FDASkillLogic::SetLock(Set, Catalog, SwordsId, EDASkillLock::Lock));
	TestFalse(TEXT("Unknown skill refused"), FDASkillLogic::SetLock(Set, Catalog, FName(TEXT("Skill_Nope")), EDASkillLock::Lock));
	TestFalse(TEXT("Out-of-range lock refused"), FDASkillLogic::SetLock(Set, Catalog, AxesId, static_cast<EDASkillLock>(7)));
	TestNull(TEXT("Refused lock adds nothing"), Set.Find(AxesId));

	TArray<FDASkillGain> Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword")));
	TestTrue(TEXT("Locked skill does not gain"), Gains[0].Outcome == EDASkillGainOutcome::NotRaising);
	TestEqual(TEXT("Locked experience unchanged"), Set.Find(SwordsId)->Xp, int64(0));

	FDASkillLogic::SetLock(Set, Catalog, SwordsId, EDASkillLock::Lower);
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword")));
	TestTrue(TEXT("Lowered skill does not gain"), Gains[0].Outcome == EDASkillGainOutcome::NotRaising);

	FDASkillLogic::SetLock(Set, Catalog, SwordsId, EDASkillLock::Raise);
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword")));
	TestTrue(TEXT("Raised again, it gains"), Gains[0].Outcome == EDASkillGainOutcome::Gained);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillCapTest, "DA.Gameplay.Skills.Gain.TotalCap", DASkillTests::TestFlags)
bool FDASkillCapTest::RunTest(const FString& Parameters)
{
	FDASkillRules Rules = MakeSkillRules();
	Rules.TotalPointCap = 10;
	const FDASkillCatalog Catalog = MakeSkillCatalog();
	FDASkillSet Set;
	SetSkillLevel(Set, Catalog, Rules, SwordsId, 6); // 5 points
	SetSkillLevel(Set, Catalog, Rules, AxesId, 6);   // 5 points: cap full
	TestEqual(TEXT("At the cap"), FDASkillLogic::TotalPoints(Set, Catalog), 10);

	// Smithing would reach level 2, but there is no room and nothing set to Lower.
	TArray<FDASkillGain> Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Recipe.Recipe_Sword")));
	TestTrue(TEXT("Partial gain still counts as gained"), Gains[0].Outcome == EDASkillGainOutcome::Gained);
	TestTrue(TEXT("Stopped by the cap"), Gains[0].bStoppedByCap);
	TestEqual(TEXT("Stops one point short of level 2"), Set.Find(SmithingId)->Xp, int64(99));
	TestEqual(TEXT("Still level 1"), Set.GetLevel(SmithingId), 1);
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Recipe.Recipe_Sword")));
	TestTrue(TEXT("Nothing more fits: CapFull"), Gains[0].Outcome == EDASkillGainOutcome::CapFull);
	TestEqual(TEXT("CapFull gains nothing"), Gains[0].XpGained, int64(0));

	// Gains inside a level never need a point.
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword")));
	TestEqual(TEXT("Swords still gains inside level 6"), Gains[0].XpGained, int64(100));

	// Mark Axes to Lower: Smithing takes a point from it.
	FDASkillLogic::SetLock(Set, Catalog, AxesId, EDASkillLock::Lower);
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Recipe.Recipe_Sword")));
	TestEqual(TEXT("Smithing reached level 2"), Set.GetLevel(SmithingId), 2);
	TestEqual(TEXT("Axes gave a level"), Set.GetLevel(AxesId), 5);
	TestEqual(TEXT("Axes at the start of level 5"), Set.Find(AxesId)->Xp, FDASkillLogic::XpForLevel(*Catalog.Find(AxesId), Rules, 5));
	TestEqual(TEXT("One lowered skill reported"), Gains[0].LoweredSkills.Num(), 1);
	TestEqual(TEXT("Still at the cap"), FDASkillLogic::TotalPoints(Set, Catalog), 10);

	// A big gain drains the lowered skill level by level, then stops.
	FDASkillUse Big = MakeSkillUse(TEXT("Recipe.Recipe_Sword"));
	Big.Weight = 100.f;
	Gains = FDASkillLogic::RecordUse(Set, nullptr, Catalog, Rules, Big);
	TestEqual(TEXT("Axes drained to level 1"), Set.GetLevel(AxesId), 1);
	TestEqual(TEXT("Smithing got every point Axes gave"), Set.GetLevel(SmithingId), 6);
	TestEqual(TEXT("Cap held"), FDASkillLogic::TotalPoints(Set, Catalog), 10);
	TestTrue(TEXT("And then stopped by the cap"), Gains[0].bStoppedByCap);

	// Skills the catalog does not know never count and are never lowered.
	FDASkillSet Unknown = Set;
	FDASkillProgress& Ghost = Unknown.Skills.AddDefaulted_GetRef();
	Ghost.SkillId = FName(TEXT("Skill_Removed"));
	Ghost.Level = 50;
	Ghost.Lock = EDASkillLock::Lower;
	TestEqual(TEXT("Unknown skills hold no points"), FDASkillLogic::TotalPoints(Unknown, Catalog), 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillRepeatTest, "DA.Gameplay.Skills.AntiFarm.Repeats", DASkillTests::TestFlags)
bool FDASkillRepeatTest::RunTest(const FString& Parameters)
{
	FDASkillRules Rules = MakeSkillRules();
	Rules.RepeatFreeUses = 2;
	Rules.RepeatDecay = 0.5f;
	Rules.RepeatFloor = 0.2f;
	Rules.RepeatWindowSeconds = 100.f;
	FDASkillSpec Spec = MakeSkillSpec(SwordsId, TEXT("Weapon.Sword"), 100.f, -1.f, 1000);
	FDASkillCatalog Catalog;
	Catalog.Add(Spec);
	FDASkillSet Set;
	FDASkillGainTracker Tracker;
	const FName Dummy(TEXT("Dummy"));

	auto Hit = [&](double Now, FName Source) {
		return FDASkillLogic::RecordUse(Set, &Tracker, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword"), Now, -1.f, Source))[0].XpGained;
	};
	TestEqual(TEXT("First use full"), Hit(1.0, Dummy), int64(100));
	TestEqual(TEXT("Second use full"), Hit(2.0, Dummy), int64(100));
	TestEqual(TEXT("Third use halved"), Hit(3.0, Dummy), int64(50));
	TestEqual(TEXT("Fourth use quartered"), Hit(4.0, Dummy), int64(25));
	TestEqual(TEXT("Floor holds"), Hit(5.0, Dummy), int64(20));
	TestEqual(TEXT("Another source is full"), Hit(6.0, FName(TEXT("Wolf"))), int64(100));
	TestEqual(TEXT("No source, no repeat rule"), Hit(7.0, NAME_None), int64(100));
	TestEqual(TEXT("A new window starts fresh"), Hit(200.0, Dummy), int64(100));

	// Only the newest MaxSourcesPerSkill sources are remembered.
	for (int32 I = 0; I < 100; ++I)
	{
		Hit(300.0 + I, FName(*FString::Printf(TEXT("Src%d"), I)));
	}
	TestTrue(TEXT("Source memory stays bounded"), Tracker.Find(SwordsId)->Sources.Num() <= FDASkillGainTracker::MaxSourcesPerSkill);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillFatigueTest, "DA.Gameplay.Skills.AntiFarm.FatigueAndSpacing", DASkillTests::TestFlags)
bool FDASkillFatigueTest::RunTest(const FString& Parameters)
{
	FDASkillRules Rules = MakeSkillRules();
	Rules.FatigueSoftXp = 300;
	Rules.FatigueMultiplier = 0.25f;
	Rules.FatigueHalfLifeSeconds = 100.f;
	Rules.MinSecondsBetweenGains = 1.f;
	FDASkillCatalog Catalog;
	Catalog.Add(MakeSkillSpec(SwordsId, TEXT("Weapon.Sword"), 100.f, -1.f, 1000));
	FDASkillSet Set;
	FDASkillGainTracker Tracker;
	auto Hit = [&](double Now) {
		return FDASkillLogic::RecordUse(Set, &Tracker, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword"), Now))[0].XpGained;
	};
	TestEqual(TEXT("Fresh"), Hit(0.0), int64(100));
	TestEqual(TEXT("Too soon earns nothing"), Hit(0.5), int64(0));
	TestEqual(TEXT("Spaced out is fine"), Hit(1.0), int64(100));
	TestEqual(TEXT("Third"), Hit(2.0), int64(100));
	// About 300 recent experience now (a little faded): just under the soft cap, so still full.
	TestEqual(TEXT("Under the soft cap still full"), Hit(3.0), int64(100));
	TestEqual(TEXT("Over the soft cap: quartered"), Hit(4.0), int64(25));
	// Three half-lives later the recent experience has faded under the soft cap.
	TestEqual(TEXT("Rested: full again"), Hit(400.0), int64(100));

	// Without a tracker (an NPC) none of this applies.
	FDASkillSet Npc;
	for (int32 I = 0; I < 10; ++I)
	{
		FDASkillLogic::RecordUse(Npc, nullptr, Catalog, Rules, MakeSkillUse(TEXT("Weapon.Sword"), 0.0));
	}
	TestEqual(TEXT("NPC without a tracker gains every use"), Npc.Find(SwordsId)->Xp, int64(1000));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillEffectTest, "DA.Gameplay.Skills.Effects", DASkillTests::TestFlags)
bool FDASkillEffectTest::RunTest(const FString& Parameters)
{
	const FDASkillRules Rules = MakeSkillRules();
	const FDASkillCatalog Catalog = MakeSkillCatalog();
	const FDASkillSpec& SwordSkill = *Catalog.Find(SwordsId);
	TestEqual(TEXT("Nothing at level 1"), FDASkillLogic::EffectAtLevel(SwordSkill, Rules, EDASkillEffect::Damage, 1), 0.f);
	TestEqual(TEXT("Full at mastery"), FDASkillLogic::EffectAtLevel(SwordSkill, Rules, EDASkillEffect::Damage, 10), 0.9f, 1.e-5f);
	TestEqual(TEXT("Linear between"), FDASkillLogic::EffectAtLevel(SwordSkill, Rules, EDASkillEffect::Damage, 4), 0.3f, 1.e-5f);
	const float Grandmaster = FDASkillLogic::EffectAtLevel(SwordSkill, Rules, EDASkillEffect::Damage, 60);
	TestEqual(TEXT("50 levels above mastery: half of the extra 20%"), Grandmaster, 0.9f * 1.1f, 1.e-5f);
	TestTrue(TEXT("Higher is always a little stronger"), FDASkillLogic::EffectAtLevel(SwordSkill, Rules, EDASkillEffect::Damage, 200) > Grandmaster);
	TestTrue(TEXT("No level ever passes the extra 20%"),
		FDASkillLogic::EffectAtLevel(SwordSkill, Rules, EDASkillEffect::Damage, FDASkillLogic::LevelLimit) < 0.9f * 1.2f);
	TestEqual(TEXT("Other effects zero"), FDASkillLogic::EffectAtLevel(SwordSkill, Rules, EDASkillEffect::GatherYield, 10), 0.f);

	FDASkillSet Set;
	SetSkillLevel(Set, Catalog, Rules, SwordsId, 10);
	const TArray<FName> SwordUse = {FName(TEXT("Weapon.Sword"))};
	const TArray<FName> AxeUse = {FName(TEXT("Weapon.Axe"))};
	TestEqual(TEXT("Sword damage multiplier"), FDASkillLogic::MultiplierForUse(Set, Catalog, Rules, SwordUse, EDASkillEffect::Damage), 1.9f, 1.e-5f);
	TestEqual(TEXT("Sword skill does nothing for axes"), FDASkillLogic::MultiplierForUse(Set, Catalog, Rules, AxeUse, EDASkillEffect::Damage), 1.f);

	FDASkillCatalog Harsh;
	FDASkillSpec Weak = MakeSkillSpec(AxesId, TEXT("Weapon.Axe"));
	FDASkillEffectSpec Cut;
	Cut.Effect = EDASkillEffect::StaminaCost;
	Cut.AtMastery = -0.9f;
	Weak.Effects.Add(Cut);
	Weak.Effects.Add(Cut);
	Harsh.Add(Weak);
	SetSkillLevel(Set, Harsh, Rules, AxesId, 10);
	TestEqual(TEXT("Multipliers never drop below 0.1"), FDASkillLogic::MultiplierForUse(Set, Harsh, Rules, AxeUse, EDASkillEffect::StaminaCost), 0.1f);

	TestEqual(TEXT("No bonus, same count"), FDASkillLogic::ScaleYield(3, 0.f, 0.f), 3);
	TestEqual(TEXT("Negative bonus never takes away"), FDASkillLogic::ScaleYield(3, -0.5f, 0.f), 3);
	TestEqual(TEXT("Double yield"), FDASkillLogic::ScaleYield(3, 1.f, 0.99f), 6);
	TestEqual(TEXT("Fraction lands on a low roll"), FDASkillLogic::ScaleYield(1, 0.5f, 0.49f), 2);
	TestEqual(TEXT("Fraction misses on a high roll"), FDASkillLogic::ScaleYield(1, 0.5f, 0.5f), 1);
	TestEqual(TEXT("Zero stays zero"), FDASkillLogic::ScaleYield(0, 1.f, 0.f), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillSanitizeTest, "DA.Gameplay.Skills.Sanitize", DASkillTests::TestFlags)
bool FDASkillSanitizeTest::RunTest(const FString& Parameters)
{
	const FDASkillRules Rules = MakeSkillRules();
	const FDASkillCatalog Catalog = MakeSkillCatalog();
	FDASkillSet Set;
	auto Add = [&Set](const TCHAR* Id, int64 Xp, int32 Level, EDASkillLock Lock) {
		FDASkillProgress& P = Set.Skills.AddDefaulted_GetRef();
		P.SkillId = FName(Id);
		P.Xp = Xp;
		P.Level = Level;
		P.Lock = Lock;
	};
	Add(TEXT("Skill_Swords"), 900, 1, EDASkillLock::Raise);           // wrong level
	Add(TEXT("Skill_Swords"), 5, 1, EDASkillLock::Raise);             // duplicate
	Add(TEXT("Skill_Axes"), int64(1) << 40, 99, EDASkillLock::Lower); // past the technical limit
	Add(TEXT("Skill_Mining"), -5, 1, EDASkillLock::Raise);            // negative
	Add(TEXT("Skill_Removed"), 12345, 7, EDASkillLock::Lock);         // unknown: kept as is
	FDASkillLogic::Sanitize(Set, Catalog, Rules);
	TestEqual(TEXT("Three entries left"), Set.Skills.Num(), 3);
	TestEqual(TEXT("Level recomputed"), Set.GetLevel(SwordsId), 4);
	TestEqual(TEXT("First duplicate kept"), Set.Find(SwordsId)->Xp, int64(900));
	TestEqual(TEXT("Clamped to the limit"), Set.Find(AxesId)->Xp, FDASkillLogic::XpForLevel(*Catalog.Find(AxesId), Rules, FDASkillLogic::LevelLimit));
	TestEqual(TEXT("Limit level"), Set.GetLevel(AxesId), FDASkillLogic::LevelLimit);
	TestTrue(TEXT("Lock kept"), Set.Find(AxesId)->Lock == EDASkillLock::Lower);
	TestNull(TEXT("Negative dropped"), Set.Find(MiningId));
	TestEqual(TEXT("Unknown skill kept"), Set.GetLevel(FName(TEXT("Skill_Removed"))), 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillPersistenceTest, "DA.Gameplay.Skills.Persistence", DASkillTests::TestFlags)
bool FDASkillPersistenceTest::RunTest(const FString& Parameters)
{
	FDASkillProgress A;
	A.SkillId = SwordsId;
	A.Xp = 123456789012ll;
	A.Level = 40;
	A.Lock = EDASkillLock::Lower;
	A.LastUsedAt = 1800000000;
	FDASkillProgress B;
	B.SkillId = MiningId;
	B.Xp = 7;
	FDASkillSet Set;
	Set.Skills.Add(A);
	Set.Skills.Add(B);

	TArray<uint8> Data;
	DASkillPersistence::Write(Set, Data);
	FDASkillSet Loaded;
	FString Error;
	TestTrue(TEXT("Round trip reads"), DASkillPersistence::Read(DASkillPersistence::SectionVersion, Data, Loaded, Error));
	TestEqual(TEXT("Two skills"), Loaded.Skills.Num(), 2);
	TestEqual(TEXT("Experience kept"), Loaded.Find(SwordsId)->Xp, A.Xp);
	TestTrue(TEXT("Lock kept"), Loaded.Find(SwordsId)->Lock == EDASkillLock::Lower);
	TestEqual(TEXT("Last use kept"), Loaded.Find(SwordsId)->LastUsedAt, A.LastUsedAt);
	TestEqual(TEXT("Order kept"), Loaded.Skills[1].SkillId, MiningId);

	// Version 1 had no last-used time. It loads with an unknown one, which costs nobody anything.
	FDASaveWriter OldWriter;
	OldWriter.WriteU32(1);
	OldWriter.WriteName(SwordsId);
	OldWriter.WriteI64(A.Xp);
	OldWriter.WriteU8(static_cast<uint8>(EDASkillLock::Lock));
	FDASkillSet FromOld;
	TestTrue(TEXT("Version 1 still loads"), DASkillPersistence::Read(1, OldWriter.GetBuffer(), FromOld, Error));
	TestEqual(TEXT("Version 1 experience kept"), FromOld.Skills.Num() == 1 ? FromOld.Skills[0].Xp : int64(0), A.Xp);
	TestEqual(TEXT("Version 1 last use unknown"), FromOld.Skills.Num() == 1 ? FromOld.Skills[0].LastUsedAt : int64(-1), int64(0));

	FDASkillSet Untouched;
	Untouched.Skills.Add(B);
	TestFalse(TEXT("Newer version refused"), DASkillPersistence::Read(DASkillPersistence::SectionVersion + 1, Data, Untouched, Error));
	TArray<uint8> Short = Data;
	Short.SetNum(Short.Num() - 1);
	TestFalse(TEXT("Truncated refused"), DASkillPersistence::Read(DASkillPersistence::SectionVersion, Short, Untouched, Error));
	TArray<uint8> Long = Data;
	Long.Add(0);
	TestFalse(TEXT("Trailing bytes refused"), DASkillPersistence::Read(DASkillPersistence::SectionVersion, Long, Untouched, Error));
	TArray<uint8> BadLock = Data;
	BadLock[BadLock.Num() - 9] = 9; // second entry's lock, before its 8-byte last-used time
	TestFalse(TEXT("Bad lock refused"), DASkillPersistence::Read(DASkillPersistence::SectionVersion, BadLock, Untouched, Error));
	TArray<uint8> Huge;
	Huge.Add(0xFF); Huge.Add(0xFF); Huge.Add(0xFF); Huge.Add(0x7F);
	TestFalse(TEXT("Huge count refused before allocating"), DASkillPersistence::Read(DASkillPersistence::SectionVersion, Huge, Untouched, Error));

	FDASkillSet Twice;
	Twice.Skills.Add(B);
	Twice.Skills.Add(B);
	TArray<uint8> TwiceData;
	DASkillPersistence::Write(Twice, TwiceData);
	TestFalse(TEXT("Duplicates refused"), DASkillPersistence::Read(DASkillPersistence::SectionVersion, TwiceData, Untouched, Error));

	FDASkillSet Negative;
	FDASkillProgress Neg = B;
	Neg.Xp = -1;
	Negative.Skills.Add(Neg);
	TArray<uint8> NegData;
	DASkillPersistence::Write(Negative, NegData);
	TestFalse(TEXT("Negative experience refused"), DASkillPersistence::Read(DASkillPersistence::SectionVersion, NegData, Untouched, Error));

	TestEqual(TEXT("Failed reads leave the target alone"), Untouched.Skills.Num(), 1);

	FDASkillSet Empty;
	TArray<uint8> EmptyData;
	DASkillPersistence::Write(Empty, EmptyData);
	FDASkillSet EmptyLoaded = Set;
	TestTrue(TEXT("Empty set round trips"), DASkillPersistence::Read(DASkillPersistence::SectionVersion, EmptyData, EmptyLoaded, Error));
	TestEqual(TEXT("Empty means empty"), EmptyLoaded.Skills.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillPresetTest, "DA.Gameplay.Skills.Presets", DASkillTests::TestFlags)
bool FDASkillPresetTest::RunTest(const FString& Parameters)
{
	const TArray<FDASkillSpec> Presets = DASkillPresets::MakeAll();
	FDASkillCatalog Catalog;
	for (const FDASkillSpec& Spec : Presets)
	{
		TestTrue(FString::Printf(TEXT("%s is valid: %s"), *Spec.SkillId.ToString(), *FDASkillLogic::Validate(Spec)), FDASkillLogic::Validate(Spec).IsEmpty());
		TestTrue(FString::Printf(TEXT("%s added once"), *Spec.SkillId.ToString()), !Catalog.Contains(Spec.SkillId) && Catalog.Add(Spec));
	}
	TestEqual(TEXT("Twenty-two preset skills"), Catalog.Num(), 22);

	// Every weapon kind is trained by exactly one skill.
	const TCHAR* Kinds[] = {TEXT("Unarmed"), TEXT("Dagger"), TEXT("Sword"), TEXT("Axe"), TEXT("Spear"), TEXT("Bow"), TEXT("Staff")};
	for (const TCHAR* Kind : Kinds)
	{
		const TArray<FName> Use = {FDASkillLogic::MakeActivity(DASkillPresets::WeaponPrefix, FString(Kind))};
		TestEqual(FString::Printf(TEXT("One skill for %s"), Kind), Catalog.FindMatches(Use).Num(), 1);
	}
	{
		const TArray<FName> Track = {FDASkillLogic::MakeActivity(DASkillPresets::CheckPrefix, TEXT("Track"))};
		TestEqual(TEXT("One skill for reading death sites"), Catalog.FindMatches(Track).Num(), 1);
	}
	const TCHAR* Nodes[] = {TEXT("Tree"), TEXT("Rock"), TEXT("IronVein"), TEXT("HerbPatch"), TEXT("SaltDeposit"),
		TEXT("BlackOak"), TEXT("BarrowYew"), TEXT("DeepVein"), TEXT("PaleVein"), TEXT("MoonwortPatch"), TEXT("MandrakePatch")};
	for (const TCHAR* Node : Nodes)
	{
		const TArray<FName> Use = {FDASkillLogic::MakeActivity(DASkillPresets::GatherPrefix, FString(Node))};
		TestEqual(FString::Printf(TEXT("One skill for %s"), Node), Catalog.FindMatches(Use).Num(), 1);
	}

	// A realistic run: forging swords at level 1 under the shipped rules is steady but slow.
	const FDASkillRules Shipped;
	FDASkillSet Set;
	FDASkillUse Forge;
	Forge.Activities.Add(FDASkillLogic::MakeActivity(DASkillPresets::RecipePrefix, TEXT("Recipe_Sword")));
	Forge.Challenge = 20.f * Shipped.ChallengePerCraftSecond;
	Forge.Weight = 20.f / Shipped.CraftSecondsPerUse;
	FDASkillLogic::RecordUse(Set, nullptr, Catalog, Shipped, Forge);
	TestEqual(TEXT("One sword forge is 4 uses at +50%"), Set.Find(FName(TEXT("Skill_Smithing")))->Xp, int64(600));
	TestEqual(TEXT("Shipped curve: level 2 at 250"), Set.GetLevel(FName(TEXT("Skill_Smithing"))), 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
