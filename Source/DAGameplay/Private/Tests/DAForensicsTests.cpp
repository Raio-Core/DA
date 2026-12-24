// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Death-site records, their wording and their save format. Pure: no world or actor.
// Run: Window > Test Automation, filter "DA.Gameplay.Forensics".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Forensics/DAForensicsPersistence.h"
#include "Forensics/DAForensicsReading.h"
#include "Forensics/DAForensicsTypes.h"
#include "Items/DAWeaponTypes.h"

namespace DAForensicsTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDADeathRecord MakeArrowKill(double DeathTime, float Heading)
	{
		FDADeathRecord Out;
		Out.Kind = EDADeathSiteKind::PlayerRemains;
		Out.Location = FVector(1000.0, 2000.0, 50.0);
		Out.DeathWorldTime = DeathTime;
		Out.ExpiresWorldTime = DeathTime + 6.0 * 3600.0;
		Out.Cause = EDAForensicCause::Violence;
		Out.Wound = EDAForensicWound::Arrows;
		Out.WeaponKind = EDAWeaponKind::Bow;
		Out.bWeaponKindKnown = true;
		Out.bHadKiller = true;
		Out.TrackMaker = EDAForensicTrackMaker::Person;
		Out.bHasHeading = true;
		Out.HeadingDegrees = Heading;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAForensicsLedgerTest, "DA.Gameplay.Forensics.LedgerFindsPrunesAndCaps", DAForensicsTests::TestFlags)
bool FDAForensicsLedgerTest::RunTest(const FString& Parameters)
{
	using namespace DAForensicsTests;
	FDADeathSiteLedger Ledger;
	FDADeathRecord Near = MakeArrowKill(100.0, 0.f);
	FDADeathRecord Far = MakeArrowKill(200.0, 0.f);
	Far.Location += FVector(5000.0, 0.0, 0.0);
	const int64 NearId = Ledger.Add(Near, 10);
	const int64 FarId = Ledger.Add(Far, 10);
	TestTrue(TEXT("Ids are new and different"), NearId > 0 && FarId > NearId);

	const FDADeathRecord* Found = Ledger.FindNearest(Near.Location + FVector(100.0, 0.0, 0.0), 400.f, 150.0);
	TestTrue(TEXT("Nearest finds the close site"), Found && Found->Id == NearId);
	TestNull(TEXT("Nothing beyond the radius"), Ledger.FindNearest(Near.Location + FVector(0.0, 1000.0, 0.0), 400.f, 150.0));

	// A closer but older site beats a farther, newer one.
	FDADeathRecord Newer = MakeArrowKill(300.0, 0.f);
	Newer.Location = Near.Location + FVector(300.0, 0.0, 0.0);
	Ledger.Add(Newer, 10);
	Found = Ledger.FindNearest(Near.Location, 400.f, 350.0);
	TestTrue(TEXT("Closer site wins over a newer farther one"), Found && Found->Id == NearId);

	// Expired sites are invisible and pruned.
	const double Late = Near.ExpiresWorldTime + 1.0;
	TestNull(TEXT("Expired site is not found"), Ledger.FindNearest(Near.Location, 50.f, Late));
	TArray<int64> Removed;
	Ledger.Prune(Far.ExpiresWorldTime + 1.0, &Removed);
	TestEqual(TEXT("Prune removed everything that ran out"), Ledger.Num(), 1);
	TestTrue(TEXT("Prune reported the ids"), Removed.Contains(NearId) && Removed.Contains(FarId));

	// The cap drops the oldest first.
	FDADeathSiteLedger Capped;
	TArray<int64> Evicted;
	const int64 First = Capped.Add(MakeArrowKill(10.0, 0.f), 2, &Evicted);
	Capped.Add(MakeArrowKill(20.0, 0.f), 2, &Evicted);
	Capped.Add(MakeArrowKill(30.0, 0.f), 2, &Evicted);
	TestEqual(TEXT("Cap holds"), Capped.Num(), 2);
	TestTrue(TEXT("Oldest went first"), Evicted.Num() == 1 && Evicted[0] == First && Capped.Find(First) == nullptr);

	// Restore never lets ids go backwards.
	FDADeathSiteLedger Restored;
	TArray<FDADeathRecord> Saved;
	Saved.Add(MakeArrowKill(0.0, 0.f));
	Saved[0].Id = 41;
	Restored.Restore(Saved, 5);
	TestTrue(TEXT("Next id is above every loaded id"), Restored.GetNextId() >= 42);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAForensicsCompassTest, "DA.Gameplay.Forensics.CompassFollowsTheMap", DAForensicsTests::TestFlags)
bool FDAForensicsCompassTest::RunTest(const FString& Parameters)
{
	const FVector Origin = FVector::ZeroVector;
	TestEqual(TEXT("+X is north"), FDAForensics::BearingDegrees(Origin, FVector(100.0, 0.0, 0.0)), 0.f, 0.01f);
	TestEqual(TEXT("+Y is east"), FDAForensics::BearingDegrees(Origin, FVector(0.0, 100.0, 0.0)), 90.f, 0.01f);
	TestEqual(TEXT("-X is south"), FDAForensics::BearingDegrees(Origin, FVector(-100.0, 0.0, 0.0)), 180.f, 0.01f);
	TestEqual(TEXT("-Y is west"), FDAForensics::BearingDegrees(Origin, FVector(0.0, -100.0, 0.0)), 270.f, 0.01f);
	TestEqual(TEXT("Height is ignored"), FDAForensics::BearingDegrees(Origin, FVector(100.0, 100.0, 9000.0)), 45.f, 0.01f);

	TestEqual(TEXT("45 is northeast"), FDAForensics::CompassPoint(45.f, true).ToString(), FString(TEXT("northeast")));
	TestEqual(TEXT("350 is north"), FDAForensics::CompassPoint(350.f, true).ToString(), FString(TEXT("north")));
	TestEqual(TEXT("Four points round 45+ to east"), FDAForensics::CompassPoint(46.f, false).ToString(), FString(TEXT("east")));
	TestEqual(TEXT("Negative bearings wrap"), FDAForensics::CompassPoint(-90.f, true).ToString(), FString(TEXT("west")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAForensicsWordsTest, "DA.Gameplay.Forensics.DescriptionReadsTheSite", DAForensicsTests::TestFlags)
bool FDAForensicsWordsTest::RunTest(const FString& Parameters)
{
	using namespace DAForensicsTests;
	const FDAForensicRules ForensicRules;
	const FDADeathRecord Kill = MakeArrowKill(1000.0, 45.f);
	const double FortyMinutesLater = 1000.0 + 40.0 * 60.0;

	// A sharp eye reads it exactly.
	const FString Sharp = FDAForensics::Describe(Kill, FortyMinutesLater, 1.f, 7, ForensicRules).ToString();
	TestTrue(TEXT("Remains are named as such"), Sharp.Contains(TEXT("remains of a traveller")));
	TestTrue(TEXT("Exact age at full precision"), Sharp.Contains(TEXT("about 40 minutes ago")));
	TestTrue(TEXT("Arrows"), Sharp.Contains(TEXT("arrows")));
	TestTrue(TEXT("Eight-point tracks"), Sharp.Contains(TEXT("Footprints lead northeast")));

	// A poor eye reads it roughly, with four points.
	const FString Rough = FDAForensics::Describe(Kill, FortyMinutesLater, 0.f, 7, ForensicRules).ToString();
	TestTrue(TEXT("Rough age"), Rough.Contains(TEXT("within the hour")));
	TestTrue(TEXT("Four-point tracks"), Rough.Contains(TEXT("Footprints lead north")) || Rough.Contains(TEXT("Footprints lead east")));
	TestFalse(TEXT("No eighth points at low precision"), Rough.Contains(TEXT("northeast")));

	// Same inspector, same site: same words. The fuzz never re-rolls.
	TestEqual(TEXT("Deterministic"), FDAForensics::Describe(Kill, FortyMinutesLater, 0.3f, 99, ForensicRules).ToString(),
		FDAForensics::Describe(Kill, FortyMinutesLater, 0.3f, 99, ForensicRules).ToString());

	// Tracks go cold.
	const FString Cold = FDAForensics::Describe(Kill, 1000.0 + FDAForensics::TrackLifetimeFor(ForensicRules, 1.f) + 60.0, 1.f, 7, ForensicRules).ToString();
	TestTrue(TEXT("Cold tracks"), Cold.Contains(TEXT("gone cold")));
	TestFalse(TEXT("No direction once cold"), Cold.Contains(TEXT("lead")));

	// A grave names who lies there; hunger and Rootrot read to anyone.
	FDADeathRecord Grave;
	Grave.Kind = EDADeathSiteKind::NpcGrave;
	Grave.VictimLabel = TEXT("Edda Wainwright, Barrow tanner");
	Grave.Cause = EDAForensicCause::Starvation;
	Grave.bRootrotTouched = true;
	Grave.DeathWorldTime = 0.0;
	Grave.ExpiresWorldTime = 1.0e7;
	const FString GraveText = FDAForensics::Describe(Grave, 2.0 * 86400.0, 0.f, 3, ForensicRules).ToString();
	TestTrue(TEXT("Grave names the dead"), GraveText.Contains(TEXT("Edda Wainwright, Barrow tanner died here")));
	TestTrue(TEXT("Starvation"), GraveText.Contains(TEXT("hunger")));
	TestTrue(TEXT("Rootrot"), GraveText.Contains(TEXT("Rootrot")));
	TestFalse(TEXT("No tracks without a killer"), GraveText.Contains(TEXT("trail")) || GraveText.Contains(TEXT("lead")));

	// A killer who stayed put leaves no clear trail.
	FDADeathRecord Stayed = Kill;
	Stayed.bHasHeading = false;
	TestTrue(TEXT("No clear trail"), FDAForensics::Describe(Stayed, FortyMinutesLater, 1.f, 7, ForensicRules).ToString().Contains(TEXT("No clear trail")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAForensicsWeaponsTest, "DA.Gameplay.Forensics.WeaponsLeaveTheirWounds", DAForensicsTests::TestFlags)
bool FDAForensicsWeaponsTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Bow: arrows"), FDAForensics::WoundFromWeapon(FDAWeaponRules::MakePreset(EDAWeaponKind::Bow)) == EDAForensicWound::Arrows);
	TestTrue(TEXT("Spear: point"), FDAForensics::WoundFromWeapon(FDAWeaponRules::MakePreset(EDAWeaponKind::Spear)) == EDAForensicWound::Point);
	TestTrue(TEXT("Sword: blade"), FDAForensics::WoundFromWeapon(FDAWeaponRules::MakePreset(EDAWeaponKind::Sword)) == EDAForensicWound::Blade);
	TestTrue(TEXT("Staff: blunt"), FDAForensics::WoundFromWeapon(FDAWeaponRules::MakePreset(EDAWeaponKind::Staff)) == EDAForensicWound::Blunt);
	TestTrue(TEXT("Fists: blunt"), FDAForensics::WoundFromWeapon(FDAWeaponRules::MakePreset(EDAWeaponKind::Unarmed)) == EDAForensicWound::Blunt);

	// Only a sharp eye names the weapon.
	FDADeathRecord Cut;
	Cut.Wound = EDAForensicWound::Blade;
	Cut.WeaponKind = EDAWeaponKind::Axe;
	Cut.bWeaponKindKnown = true;
	TestEqual(TEXT("Sharp eye names the axe"), FDAForensics::WoundPhrase(Cut, 1.f).ToString(), FString(TEXT("an axe")));
	TestEqual(TEXT("Middling eye sees a blade"), FDAForensics::WoundPhrase(Cut, 0.5f).ToString(), FString(TEXT("an edged blade")));
	TestEqual(TEXT("Poor eye sees cuts"), FDAForensics::WoundPhrase(Cut, 0.f).ToString(), FString(TEXT("deep cuts")));

	// Precision: training never hurts and tops out at 1.
	TestEqual(TEXT("No skill = base"), FDAForensics::PrecisionFromSkill(0, 0.5f), 0.5f, 0.001f);
	TestTrue(TEXT("Level 1 is no worse than base"), FDAForensics::PrecisionFromSkill(1, 0.5f) >= 0.5f);
	TestEqual(TEXT("Level 100 is 1"), FDAForensics::PrecisionFromSkill(100, 0.5f), 1.f, 0.001f);
	for (uint32 Salt = 0; Salt < 1000; ++Salt)
	{
		const float Value = FDAForensics::Roll(0xFFFFFFFFFFFFFFFFull - Salt, Salt);
		if (Value < 0.f || Value >= 1.f)
		{
			AddError(FString::Printf(TEXT("Roll out of range: %f"), Value));
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAForensicsSaveTest, "DA.Gameplay.Forensics.SaveKeepsAgesAndRefusesDamage", DAForensicsTests::TestFlags)
bool FDAForensicsSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAForensicsTests;
	FDADeathSiteLedger Ledger;
	Ledger.Add(MakeArrowKill(1000.0, 45.f), 10);
	FDADeathRecord Grave;
	Grave.Kind = EDADeathSiteKind::NpcGrave;
	Grave.VictimLabel = TEXT("Osric Fenn, Coldford miller");
	Grave.Cause = EDAForensicCause::OldAge;
	Grave.DeathWorldTime = 500.0;
	Grave.ExpiresWorldTime = 1.0e6;
	Ledger.Add(Grave, 10);
	FDADeathRecord Gone = MakeArrowKill(0.0, 0.f);
	Gone.ExpiresWorldTime = 10.0;
	Ledger.Add(Gone, 10);

	TArray<uint8> Bytes;
	DAForensicsPersistence::Write(Ledger, 2000.0, Bytes);

	// Read on a clock that moved on (a restart with a different clock): ages stay the same.
	TArray<FDADeathRecord> Loaded;
	int64 LoadedNextId = 0;
	FString Error;
	TestTrue(TEXT("Reads back"), DAForensicsPersistence::Read(DAForensicsPersistence::SectionVersion, Bytes, 50000.0, Loaded, LoadedNextId, Error));
	TestEqual(TEXT("Expired site was not saved"), Loaded.Num(), 2);
	TestTrue(TEXT("Next id kept"), LoadedNextId == Ledger.GetNextId());
	const FDADeathRecord* Kill = Loaded.FindByPredicate([](const FDADeathRecord& Entry) { return Entry.Kind == EDADeathSiteKind::PlayerRemains; });
	const FDADeathRecord* LoadedGrave = Loaded.FindByPredicate([](const FDADeathRecord& Entry) { return Entry.Kind == EDADeathSiteKind::NpcGrave; });
	if (TestNotNull(TEXT("Kill loaded"), Kill) && TestNotNull(TEXT("Grave loaded"), LoadedGrave))
	{
		TestEqual(TEXT("Age kept"), Kill->DeathWorldTime, 50000.0 - 1000.0, 1.0);
		TestEqual(TEXT("Heading kept"), Kill->HeadingDegrees, 45.f, 0.01f);
		TestTrue(TEXT("Wound kept"), Kill->Wound == EDAForensicWound::Arrows && Kill->bWeaponKindKnown && Kill->bHasHeading);
		TestTrue(TEXT("Remains never outlive a restart"), Kill->bRemainsGone);
		TestEqual(TEXT("Label kept"), LoadedGrave->VictimLabel, FString(TEXT("Osric Fenn, Coldford miller")));
		TestTrue(TEXT("Cause kept"), LoadedGrave->Cause == EDAForensicCause::OldAge);
	}

	// Damage is refused whole.
	TArray<uint8> Cut = Bytes;
	Cut.SetNum(Cut.Num() - 3);
	TArray<FDADeathRecord> Untouched;
	TestFalse(TEXT("Truncated section refused"), DAForensicsPersistence::Read(DAForensicsPersistence::SectionVersion, Cut, 0.0, Untouched, LoadedNextId, Error));
	TestEqual(TEXT("Nothing handed back on failure"), Untouched.Num(), 0);
	TestFalse(TEXT("Unknown version refused"), DAForensicsPersistence::Read(DAForensicsPersistence::SectionVersion + 1, Bytes, 0.0, Untouched, LoadedNextId, Error));
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATrackingFactorsTest, "DA.Gameplay.Forensics.Tracking.EveryFactorCounts", DAForensicsTests::TestFlags)
bool FDATrackingFactorsTest::RunTest(const FString& Parameters)
{
	const FDATrackingTuning Tuning;
	FDAForensicReadInput Fresh;
	Fresh.SkillLevel = 50;
	Fresh.ElapsedSeconds = 2.0 * 3600.0;
	const float Baseline = FDAForensicReading::Compute(Tuning, Fresh).Clarity;

	auto ClarityWith = [&Tuning, &Fresh](TFunctionRef<void(FDAForensicReadInput&)> Change)
	{
		FDAForensicReadInput Changed = Fresh;
		Change(Changed);
		return FDAForensicReading::Compute(Tuning, Changed).Clarity;
	};

	TestTrue(TEXT("Skill helps"), ClarityWith([](FDAForensicReadInput& In) { In.SkillLevel = 100; }) > Baseline);
	TestTrue(TEXT("Age hurts"), ClarityWith([](FDAForensicReadInput& In) { In.ElapsedSeconds = 10.0 * 3600.0; }) < Baseline);
	TestTrue(TEXT("A fresh site is easier"), ClarityWith([](FDAForensicReadInput& In) { In.ElapsedSeconds = 600.0; }) > Baseline);
	TestTrue(TEXT("Rain washes tracks"), ClarityWith([](FDAForensicReadInput& In) { In.Washout = 2.f; }) < Baseline);
	TestTrue(TEXT("Traffic tramples them"), ClarityWith([](FDAForensicReadInput& In) { In.Traffic = 4; }) < Baseline);
	TestTrue(TEXT("Darkness hides them"), ClarityWith([](FDAForensicReadInput& In) { In.Light = 0.f; }) < Baseline);
	TestTrue(TEXT("Soft ground keeps them"), ClarityWith([](FDAForensicReadInput& In) { In.Softness = 1.f; }) > Baseline);
	TestTrue(TEXT("Stone loses them"), ClarityWith([](FDAForensicReadInput& In) { In.Softness = 0.f; }) < Baseline);
	TestTrue(TEXT("A heavy killer sinks in"), ClarityWith([](FDAForensicReadInput& In) { In.Heft = 1.f; }) > Baseline);
	TestTrue(TEXT("A careful killer hides"), ClarityWith([](FDAForensicReadInput& In) { In.Stealth = 1.f; }) < Baseline);
	TestTrue(TEXT("The Rootrot muddles"), ClarityWith([](FDAForensicReadInput& In) { In.bRootrot = true; }) < Baseline);

	// Caps: a storm of rain can't take more than WashoutCap.
	const float Drowned = ClarityWith([](FDAForensicReadInput& In) { In.Washout = 1000.f; });
	TestTrue(TEXT("Washout is capped"), Drowned >= FMath::Max(0.f, Baseline - Tuning.WashoutCap) - 0.001f);

	// Harder sites read as harder, for training.
	FDAForensicReadInput Hard = Fresh;
	Hard.Washout = 3.f;
	Hard.Traffic = 5;
	TestTrue(TEXT("Difficulty rises with penalties"), FDAForensicReading::Compute(Tuning, Hard).Difficulty > FDAForensicReading::Compute(Tuning, Fresh).Difficulty);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATrackingRevealsTest, "DA.Gameplay.Forensics.Tracking.DesignerThresholds", DAForensicsTests::TestFlags)
bool FDATrackingRevealsTest::RunTest(const FString& Parameters)
{
	FDATrackingTuning Tuning;
	FDAForensicReadInput Master;
	Master.SkillLevel = 100;
	Master.ElapsedSeconds = 300.0;
	Master.Softness = 0.8f;
	const FDAForensicReading Sharp = FDAForensicReading::Compute(Tuning, Master);
	TestTrue(TEXT("A master on a fresh site reads it all"), Sharp.bExactTime && Sharp.WoundDetail == 2 && Sharp.AttackerDetail == 2
		&& Sharp.DirectionPoints == 8 && Sharp.bDistance && Sharp.bTrailSigns);

	FDAForensicReadInput Novice;
	Novice.SkillLevel = 0;
	Novice.ElapsedSeconds = 20.0 * 3600.0;
	Novice.Washout = 4.f;
	Novice.Light = 0.f;
	const FDAForensicReading Dim = FDAForensicReading::Compute(Tuning, Novice);
	TestTrue(TEXT("A novice on an old, rained-on site at night reads little"), !Dim.bExactTime && Dim.WoundDetail == 0
		&& Dim.AttackerDetail == 0 && Dim.DirectionPoints == 0 && !Dim.bTrailSigns);
	TestTrue(TEXT("Age fuzz shrinks with clarity"), Dim.AgeFuzz > Sharp.AgeFuzz);

	// Every threshold is the designer's: above 1 means never.
	Tuning.TrailSignsAt = 1.1f;
	Tuning.AttackersExactAt = 1.1f;
	Tuning.FineDirectionAt = 1.1f;
	const FDAForensicReading Limited = FDAForensicReading::Compute(Tuning, Master);
	TestFalse(TEXT("No trail signs when switched off"), Limited.bTrailSigns);
	TestEqual(TEXT("Attackers only roughly"), Limited.AttackerDetail, 1);
	TestEqual(TEXT("Four points only"), Limited.DirectionPoints, 4);

	// Tables.
	TestEqual(TEXT("Mud is soft"), Tuning.SoftnessFor(TEXT("PM_WetMud_01")), 0.9f, 0.001f);
	TestEqual(TEXT("Unknown ground is the default"), Tuning.SoftnessFor(TEXT("PM_Marble")), Tuning.DefaultSoftness, 0.001f);
	TestTrue(TEXT("Plate is heavier than cloth"), Tuning.HeftFor(EDAArmourClass::Plate) > Tuning.HeftFor(EDAArmourClass::Cloth));
	TestTrue(TEXT("Storms wash more than rain, dry washes nothing"),
		Tuning.WashPerHour(EDAForensicWeather::Storm) > Tuning.WashPerHour(EDAForensicWeather::Rain) && Tuning.WashPerHour(EDAForensicWeather::Dry) == 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATrackingWordsTest, "DA.Gameplay.Forensics.Tracking.WordsFollowTheReading", DAForensicsTests::TestFlags)
bool FDATrackingWordsTest::RunTest(const FString& Parameters)
{
	using namespace DAForensicsTests;
	const FDAForensicRules ForensicRules;
	FDADeathRecord Kill = MakeArrowKill(1000.0, 45.f);
	Kill.AttackerCount = 3;
	Kill.TrackDistance = 3000.f;
	Kill.TrailPoints = {FVector(1500.0, 2500.0, 50.0), FVector(2000.0, 3000.0, 50.0)};

	FDAForensicReading Full = FDAForensicReading::FromPrecision(1.f);
	Full.AttackerDetail = 2;
	Full.bDistance = true;
	Full.bTrailSigns = true;
	const FString Sharp = FDAForensics::DescribeReading(Kill, 1600.0, Full, 5, ForensicRules).ToString();
	TestTrue(TEXT("Exact attackers"), Sharp.Contains(TEXT("There were 3 attackers.")));
	TestTrue(TEXT("Distance in paces"), Sharp.Contains(TEXT("Footprints lead northeast for some 40 paces.")));
	TestTrue(TEXT("Trail signs"), Sharp.Contains(TEXT("follow it")));

	FDAForensicReading Rough = Full;
	Rough.AttackerDetail = 1;
	Rough.bDistance = false;
	Rough.bTrailSigns = false;
	const FString Partly = FDAForensics::DescribeReading(Kill, 1600.0, Rough, 5, ForensicRules).ToString();
	TestTrue(TEXT("Rough attackers"), Partly.Contains(TEXT("more than one attacker")));
	TestFalse(TEXT("No distance"), Partly.Contains(TEXT("paces")));

	FDAForensicReading Cold = Full;
	Cold.DirectionPoints = 0;
	TestTrue(TEXT("Below the direction threshold the tracks are cold"),
		FDAForensics::DescribeReading(Kill, 1600.0, Cold, 5, ForensicRules).ToString().Contains(TEXT("gone cold")));

	// The old single-precision path reads exactly as before.
	TestEqual(TEXT("Legacy describe unchanged"), FDAForensics::Describe(Kill, 1600.0, 0.6f, 5, ForensicRules).ToString(),
		FDAForensics::DescribeReading(Kill, 1600.0, FDAForensicReading::FromPrecision(0.6f), 5, ForensicRules).ToString());
	TestEqual(TEXT("Paces round to fives, then tens"), FDAForensics::PacesFor(600.f), 10);
	TestEqual(TEXT("Paces round to tens far out"), FDAForensics::PacesFor(7500.f), 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATrackingSaveTest, "DA.Gameplay.Forensics.Tracking.SaveKeepsFactors", DAForensicsTests::TestFlags)
bool FDATrackingSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAForensicsTests;
	FDADeathSiteLedger Ledger;
	FDADeathRecord Kill = MakeArrowKill(100.0, 90.f);
	Kill.AttackerCount = 2;
	Kill.Softness = 0.9f;
	Kill.Heft = 0.7f;
	Kill.Stealth = 0.25f;
	Kill.Washout = 1.5f;
	Kill.Traffic = 3;
	Kill.TrackDistance = 1200.f;
	Kill.TrailPoints = {FVector(1.0, 2.0, 3.0), FVector(4.0, 5.0, 6.0)};
	Ledger.Add(Kill, 10);

	TArray<uint8> Bytes;
	DAForensicsPersistence::Write(Ledger, 200.0, Bytes);
	TArray<FDADeathRecord> Loaded;
	int64 LoadedNextId = 0;
	FString Error;
	TestTrue(TEXT("Reads back"), DAForensicsPersistence::Read(DAForensicsPersistence::SectionVersion, Bytes, 200.0, Loaded, LoadedNextId, Error));
	if (TestEqual(TEXT("One site"), Loaded.Num(), 1))
	{
		const FDADeathRecord& Back = Loaded[0];
		TestTrue(TEXT("Factors kept"), Back.AttackerCount == 2 && Back.Traffic == 3 && FMath::IsNearlyEqual(Back.Softness, 0.9f)
			&& FMath::IsNearlyEqual(Back.Heft, 0.7f) && FMath::IsNearlyEqual(Back.Stealth, 0.25f) && FMath::IsNearlyEqual(Back.Washout, 1.5f)
			&& FMath::IsNearlyEqual(Back.TrackDistance, 1200.f));
		TestTrue(TEXT("Trail kept"), Back.TrailPoints.Num() == 2 && Back.TrailPoints[1].Equals(FVector(4.0, 5.0, 6.0)));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
