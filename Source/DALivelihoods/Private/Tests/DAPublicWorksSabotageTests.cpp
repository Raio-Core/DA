// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Sabotage of public works outside sieges: the law by place, both contests as smooth multi-factor curves (no flat
// odds), harm, infamy and standing, jams, poison, hidden weakening and how villagers deal with them, theft from repair
// rounds with conservation, and both save sections.
// Run: Automation RunTests DA.Livelihoods.PublicWorks.Sabotage

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAItemDefinition.h"
#include "Persistence/DASaveCodec.h"
#include "PublicWorks/DAPublicWorks.h"
#include "PublicWorks/DAPublicWorksPersistence.h"
#include "PublicWorks/DAPublicWorksSabotage.h"
#include "Tests/DALivelihoodTestCatalog.h"

namespace DAPublicWorksSabotageTests
{
	const FName SabRegion(TEXT("Region_SabotageTest"));
	const FName SabPlank(TEXT("Item_Plank"));
	const FName SabLand(TEXT("Faction_SabotageLand"));

	/** A sound stone bridge at noon in clear weather, nobody about, an average saboteur with no tools. */
	FDAPublicWorkSabotageContext MakeScene(EDAPublicWorkSabotageKind Kind = EDAPublicWorkSabotageKind::Smash)
	{
		FDAPublicWorkSabotageContext C;
		C.Kind = Kind;
		C.Care = 0.5f;
		C.Light = 1.f;
		C.DistanceToHomesCm = 3000.f;
		C.WorkKind = EDAPublicWorkKind::Bridge;
		C.Material = EDAPublicWorkMaterial::Auto;
		C.Condition = EDAPublicWorkCondition::Working;
		C.Integrity = 100.f;
		C.SkillLevels.Add(TEXT("Mining"), 40);
		C.SkillLevels.Add(TEXT("Woodcutting"), 40);
		C.SkillLevels.Add(TEXT("Acrobatics"), 40);
		return C;
	}

	/** Dusk by a lonely bridge, a practised saboteur with a pickaxe: odds in the middle, where changes show. */
	FDAPublicWorkSabotageContext MakeWatchScene()
	{
		FDAPublicWorkSabotageContext C = MakeScene();
		C.Light = 0.3f;
		C.DistanceToHomesCm = 8000.f;
		C.SkillLevels.Add(TEXT("Mining"), 60);
		C.SkillLevels.Add(TEXT("Woodcutting"), 60);
		C.SkillLevels.Add(TEXT("Acrobatics"), 60);
		C.ToolsHeld.Add(TEXT("Item_Pickaxe"), 1);
		return C;
	}

	FDAPublicWorkDefinitionData MakeSabBridge(const TCHAR* Id, float Integrity)
	{
		FDAPublicWorkDefinitionData Def = FDAPublicWorkDefinitionData::MakePreset(EDAPublicWorkKind::Bridge, Id, SabRegion);
		Def.StartingIntegrity = Integrity;
		Def.DecayPercentPerWorldDay = 0.f;
		Def.FloodChancePerWorldDay = 0.f;
		Def.bVillageFunds = false;
		return Def;
	}

	FDAPublicWorkSabotageOutcome MakeOutcome(EDAPublicWorkSabotageKind Kind, EDAPublicWorkSabotageDetection Detection)
	{
		FDAPublicWorkSabotageOutcome Out;
		Out.Kind = Kind;
		Out.Detection = Detection;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPwSabotageLawTest, "DA.Livelihoods.PublicWorks.Sabotage.LawFollowsZoneLandGuildAndSiege", DALivelihoodTests::Flags)
bool FDAPwSabotageLawTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksSabotageTests;
	FDAPublicWorkSabotageRules Rules;
	FString Error;
	TestTrue(TEXT("Default rules validate"), Rules.Validate(Error));

	const FDAPublicWorkSabotageLaw Heartland = FDAPublicWorksSabotage::ResolveLaw(Rules, EDAZoneRiskTier::Safe, NAME_None, false, false);
	TestEqual(TEXT("A crime in the heartland"), Heartland.Access, EDAPublicWorkSabotageAccess::Crime);
	TestTrue(TEXT("Counting double"), Heartland.InfamyScale > 1.5f);
	TestTrue(TEXT("With a floor one saboteur can't break through"), Heartland.IntegrityFloor > 0.f);
	TestEqual(TEXT("Lawful in the wilds"), FDAPublicWorksSabotage::ResolveLaw(Rules, EDAZoneRiskTier::Full, NAME_None, false, false).Access,
		EDAPublicWorkSabotageAccess::Lawful);

	FDAPublicWorkSabotageLandRule Strict;
	Strict.bOverrideAccess = true;
	Strict.Access = EDAPublicWorkSabotageAccess::Forbidden;
	Strict.WatchPoints = 1.5f;
	Strict.OtherFactionStandingPerHarm.Add(TEXT("Faction_Ally"), 2.f);
	Rules.FactionLand.Add(SabLand, Strict);
	const FDAPublicWorkSabotageLaw Land = FDAPublicWorksSabotage::ResolveLaw(Rules, EDAZoneRiskTier::Full, SabLand, false, false);
	TestEqual(TEXT("A faction can forbid it on its land even in the wilds"), Land.Access, EDAPublicWorkSabotageAccess::Forbidden);
	TestEqual(TEXT("Its patrols watch"), Land.WatchPoints, Rules.FullZone.WatchPoints + 1.5f);
	TestEqual(TEXT("The land is named"), Land.LandFaction, SabLand);

	TestEqual(TEXT("The guild holding the territory may pull its own works down"),
		FDAPublicWorksSabotage::ResolveLaw(Rules, EDAZoneRiskTier::Safe, SabLand, true, false).Access, EDAPublicWorkSabotageAccess::Lawful);
	TestEqual(TEXT("A siege fighter is at war, not committing a crime"),
		FDAPublicWorksSabotage::ResolveLaw(Rules, EDAZoneRiskTier::Safe, NAME_None, false, true).Access, EDAPublicWorkSabotageAccess::Lawful);
	Rules.bOwnerGuildRule = false;
	Rules.bActiveSiegeRule = false;
	TestEqual(TEXT("With both rules off, the land's law holds for everyone"),
		FDAPublicWorksSabotage::ResolveLaw(Rules, EDAZoneRiskTier::Safe, SabLand, true, true).Access, EDAPublicWorkSabotageAccess::Forbidden);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPwSabotageCraftTest, "DA.Livelihoods.PublicWorks.Sabotage.HowWellItGoesIsASmoothContest", DALivelihoodTests::Flags)
bool FDAPwSabotageCraftTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksSabotageTests;
	const FDAPublicWorkSabotageRules Rules;
	const FDAPublicWorkSabotageContext Base = MakeScene();
	const FDAPublicWorkSabotageOdds BaseOdds = FDAPublicWorksSabotage::Judge(Base, Rules);
	TestTrue(TEXT("Never certain, never hopeless"), BaseOdds.EffectStrength > 0.f && BaseOdds.EffectStrength < 1.f);

	float Previous = -1.f;
	bool bRising = true;
	for (int32 Level = 1; Level <= 100; Level += 9)
	{
		FDAPublicWorkSabotageContext C = Base;
		C.SkillLevels.Add(TEXT("Mining"), Level);
		const float Strength = FDAPublicWorksSabotage::Judge(C, Rules).EffectStrength;
		bRising &= Strength > Previous;
		Previous = Strength;
	}
	TestTrue(TEXT("Every Mining level makes it go a little better (no steps)"), bRising);

	FDAPublicWorkSabotageContext WithPick = Base;
	WithPick.ToolsHeld.Add(TEXT("Item_Pickaxe"), 1);
	const FDAPublicWorkSabotageOdds PickOdds = FDAPublicWorksSabotage::Judge(WithPick, Rules);
	TestTrue(TEXT("A pickaxe helps"), PickOdds.EffectStrength > BaseOdds.EffectStrength);
	FDAPublicWorkSabotageContext TwoTools = WithPick;
	TwoTools.ToolsHeld.Add(TEXT("Item_Axe"), 1);
	const float Second = FDAPublicWorksSabotage::Judge(TwoTools, Rules).Tools - PickOdds.Tools;
	TestTrue(TEXT("A second tool helps less than the first"), Second > 0.f && Second < PickOdds.Tools);

	FDAPublicWorkSabotageContext Timber = Base;
	Timber.Material = EDAPublicWorkMaterial::Timber;
	TestTrue(TEXT("Timber gives way more easily than stone"), FDAPublicWorksSabotage::Judge(Timber, Rules).EffectStrength > BaseOdds.EffectStrength);
	FDAPublicWorkSabotageContext Ruin = Base;
	Ruin.Integrity = 30.f;
	TestTrue(TEXT("A ruin crumbles more easily"), FDAPublicWorksSabotage::Judge(Ruin, Rules).EffectStrength > BaseOdds.EffectStrength);
	FDAPublicWorkSabotageContext Weak = Base;
	Weak.Weakness = 5.f;
	TestTrue(TEXT("Earlier weakening softens it"), FDAPublicWorksSabotage::Judge(Weak, Rules).EffectStrength > BaseOdds.EffectStrength);
	FDAPublicWorkSabotageContext Dark = Base;
	Dark.Light = 0.f;
	TestTrue(TEXT("Fumbling in the dark goes worse"), FDAPublicWorksSabotage::Judge(Dark, Rules).EffectStrength < BaseOdds.EffectStrength);
	FDAPublicWorkSabotageContext Careful = Base;
	Careful.Care = 1.f;
	TestTrue(TEXT("Careful work goes better"), FDAPublicWorksSabotage::Judge(Careful, Rules).EffectStrength > BaseOdds.EffectStrength);
	FDAPublicWorkSabotageContext Storm = Base;
	Storm.Weather = EDAWeatherState::Storm;
	TestTrue(TEXT("Wet rope and numb hands in a storm"), FDAPublicWorksSabotage::Judge(Storm, Rules).EffectStrength < BaseOdds.EffectStrength);
	TestTrue(TEXT("Careful work takes longer"), FDAPublicWorksSabotage::AttemptSeconds(EDAPublicWorkSabotageKind::Smash, 1.f, Rules)
		> FDAPublicWorksSabotage::AttemptSeconds(EDAPublicWorkSabotageKind::Smash, 0.f, Rules));

	FDAPublicWorkSabotageContext Poison = MakeScene(EDAPublicWorkSabotageKind::Poison);
	Poison.WorkKind = EDAPublicWorkKind::Well;
	const float NoMaterial = FDAPublicWorksSabotage::Judge(Poison, Rules).Hardness;
	TestEqual(TEXT("Stone doesn't stop poison"), NoMaterial, 0.f);
	Poison.ToolsHeld.Add(TEXT("Item_BlightedMeat"), 2);
	Poison.ToolsHeld.Add(TEXT("Item_SpoiledMeat"), 1);
	const FDAPublicWorkSabotageOdds PoisonOdds = FDAPublicWorksSabotage::Judge(Poison, Rules);
	TestEqual(TEXT("The strongest poison is used"), PoisonOdds.ConsumedTool, FName(TEXT("Item_BlightedMeat")));
	TestTrue(TEXT("And its potency counts"), PoisonOdds.Potency > 1.f);
	TestTrue(TEXT("The skill system gets a challenge level"), BaseOdds.Challenge >= 1.f && BaseOdds.Challenge <= Rules.SkillLevelScale);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPwSabotageWatchTest, "DA.Livelihoods.PublicWorks.Sabotage.WhoSeesDependsOnTheScene", DALivelihoodTests::Flags)
bool FDAPwSabotageWatchTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksSabotageTests;
	const FDAPublicWorkSabotageRules Rules;
	const FDAPublicWorkSabotageContext Base = MakeWatchScene();
	const FDAPublicWorkSabotageOdds BaseOdds = FDAPublicWorksSabotage::Judge(Base, Rules);
	TestTrue(TEXT("The three outcomes add up"), FMath::IsNearlyEqual(BaseOdds.UnseenChance + BaseOdds.NoticedChance + BaseOdds.IdentifiedChance, 1.f, 1e-4f));

	FDAPublicWorkSabotageContext Night = Base;
	Night.Light = 0.05f;
	TestTrue(TEXT("Night hides you"), FDAPublicWorksSabotage::Judge(Night, Rules).UnseenChance > BaseOdds.UnseenChance);

	FDAPublicWorkSabotageContext Guarded = Base;
	Guarded.Watchers = 2;
	const FDAPublicWorkSabotageOdds GuardOdds = FDAPublicWorksSabotage::Judge(Guarded, Rules);
	TestTrue(TEXT("Guards see more"), GuardOdds.UnseenChance < BaseOdds.UnseenChance);
	TestTrue(TEXT("And recognise more"), GuardOdds.IdentifiedChance > BaseOdds.IdentifiedChance);
	FDAPublicWorkSabotageContext ThreeGuards = Guarded;
	ThreeGuards.Watchers = 3;
	const float FirstTwo = BaseOdds.UnseenChance - GuardOdds.UnseenChance;
	const float Third = GuardOdds.UnseenChance - FDAPublicWorksSabotage::Judge(ThreeGuards, Rules).UnseenChance;
	TestTrue(TEXT("Each extra guard adds less (smooth, not a cliff)"), Third > 0.f && Third < FirstTwo);

	FDAPublicWorkSabotageContext Sleeping = Base;
	Sleeping.Sleepers = 4.f;
	FDAPublicWorkSabotageContext Awake = Base;
	Awake.Bystanders = 4.f;
	TestTrue(TEXT("Sleepers notice less than people about"),
		FDAPublicWorksSabotage::Judge(Sleeping, Rules).UnseenChance > FDAPublicWorksSabotage::Judge(Awake, Rules).UnseenChance);

	FDAPublicWorkSabotageContext Rain = Base;
	Rain.Weather = EDAWeatherState::Rain;
	const FDAPublicWorkSabotageOdds RainOdds = FDAPublicWorksSabotage::Judge(Rain, Rules);
	TestTrue(TEXT("Rain masks the hammering"), RainOdds.NoiseHeard < BaseOdds.NoiseHeard);
	TestTrue(TEXT("And hides you"), RainOdds.UnseenChance > BaseOdds.UnseenChance);
	FDAPublicWorkSabotageContext Turning = Base;
	Turning.NextWeather = EDAWeatherState::Rain;
	Turning.WeatherBlend = 0.5f;
	const float Half = FDAPublicWorksSabotage::Judge(Turning, Rules).WeatherCover;
	TestTrue(TEXT("Weather turning counts part way"), Half > 0.f && Half < RainOdds.WeatherCover);

	FDAPublicWorkSabotageContext Quiet = MakeScene(EDAPublicWorkSabotageKind::Poison);
	TestTrue(TEXT("Poison is quieter than smashing"), FDAPublicWorksSabotage::Judge(Quiet, Rules).NoiseHeard < BaseOdds.NoiseHeard);

	FDAPublicWorkSabotageContext Wary = Base;
	Wary.Alertness = 3.f;
	TestTrue(TEXT("A wary village sees more"), FDAPublicWorksSabotage::Judge(Wary, Rules).UnseenChance < BaseOdds.UnseenChance);
	FDAPublicWorkSabotageContext Known = Base;
	Known.Infamy = EDAInfamyTier::Notorious;
	Known.Record = 2.f;
	TestTrue(TEXT("A known face is recognised"), FDAPublicWorksSabotage::Judge(Known, Rules).IdentifiedChance > BaseOdds.IdentifiedChance);
	FDAPublicWorkSabotageContext Ruin = Base;
	Ruin.Condition = EDAPublicWorkCondition::Broken;
	TestTrue(TEXT("Nobody tends a ruin"), FDAPublicWorksSabotage::Judge(Ruin, Rules).UnseenChance > BaseOdds.UnseenChance);
	FDAPublicWorkSabotageContext Remote = Base;
	Remote.DistanceToHomesCm = 20000.f;
	TestTrue(TEXT("Far from homes is safer"), FDAPublicWorksSabotage::Judge(Remote, Rules).UnseenChance > BaseOdds.UnseenChance);
	FDAPublicWorkSabotageContext Mail = Base;
	Mail.GearNoise = 1.f;
	TestTrue(TEXT("Clanking armour gives you away"), FDAPublicWorksSabotage::Judge(Mail, Rules).UnseenChance < BaseOdds.UnseenChance);

	FDAPublicWorkSabotageContext Master = Base;
	Master.Light = 0.f;
	Master.Weather = EDAWeatherState::Fog;
	Master.DistanceToHomesCm = 100000.f;
	Master.Condition = EDAPublicWorkCondition::Broken;
	Master.SkillLevels.Add(TEXT("Acrobatics"), 100);
	const FDAPublicWorkSabotageOdds Best = FDAPublicWorksSabotage::Judge(Master, Rules);
	TestTrue(TEXT("Even at best someone may notice"), Best.UnseenChance <= 1.f - Rules.MinNoticed + 1e-5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPwSabotageResolveTest, "DA.Livelihoods.PublicWorks.Sabotage.RollsPickTheOutcomeAndSpread", DALivelihoodTests::Flags)
bool FDAPwSabotageResolveTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksSabotageTests;
	const FDAPublicWorkSabotageRules Rules;
	const FDAPublicWorkSabotageContext C = MakeWatchScene();
	const FDAPublicWorkSabotageOdds Odds = FDAPublicWorksSabotage::Judge(C, Rules);
	TestEqual(TEXT("A low roll stays unseen"), FDAPublicWorksSabotage::Resolve(C, Rules, 0.5, 0.0).Detection, EDAPublicWorkSabotageDetection::Unseen);
	TestEqual(TEXT("A roll past unseen is noticed"),
		FDAPublicWorksSabotage::Resolve(C, Rules, 0.5, Odds.UnseenChance + Odds.NoticedChance * 0.5).Detection, EDAPublicWorkSabotageDetection::Noticed);
	TestEqual(TEXT("The top roll is recognised"), FDAPublicWorksSabotage::Resolve(C, Rules, 0.5, 0.99999).Detection, EDAPublicWorkSabotageDetection::Identified);

	const FDAPublicWorkSabotageOutcome Mid = FDAPublicWorksSabotage::Resolve(C, Rules, 0.5, 0.0);
	TestTrue(TEXT("A middle roll lands on the curve"), FMath::IsNearlyEqual(Mid.Strength, Odds.EffectStrength, 1e-5f));
	TestTrue(TEXT("Effect is in the kind's units"), FMath::IsNearlyEqual(Mid.Effect, Rules.Smash.MaxEffect * Mid.Strength, 1e-3f));
	const FDAPublicWorkSabotageOutcome High = FDAPublicWorksSabotage::Resolve(C, Rules, 1.0, 0.0);
	const FDAPublicWorkSabotageOutcome Low = FDAPublicWorksSabotage::Resolve(C, Rules, 0.0, 0.0);
	TestTrue(TEXT("The spread stays within its share"), High.Strength <= Odds.EffectStrength * (1.f + Rules.EffectSpread) + 1e-5f
		&& Low.Strength >= Odds.EffectStrength * (1.f - Rules.EffectSpread) - 1e-5f && High.Strength > Low.Strength);
	TestTrue(TEXT("Every try teaches something"), Low.LearnWeight > 0.f && High.LearnWeight > Low.LearnWeight);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPwSabotageHarmTest, "DA.Livelihoods.PublicWorks.Sabotage.HarmInfamyAndStanding", DALivelihoodTests::Flags)
bool FDAPwSabotageHarmTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksSabotageTests;
	FDAPublicWorkSabotageRules Rules;
	const float FullSmash = FDAPublicWorksSabotage::HarmOf(EDAPublicWorkSabotageKind::Smash, Rules.Smash.MaxEffect, 0, 0, Rules);
	TestTrue(TEXT("A full smash is one unit of harm"), FMath::IsNearlyEqual(FullSmash, Rules.Smash.Severity, 1e-4f));
	TestTrue(TEXT("Theft weighs by what was taken"), FDAPublicWorksSabotage::HarmOf(EDAPublicWorkSabotageKind::StealMaterials, 0.f, 20, 0, Rules)
		> FDAPublicWorksSabotage::HarmOf(EDAPublicWorkSabotageKind::StealMaterials, 0.f, 5, 0, Rules));

	const FDAPublicWorkSabotageLaw Crime = FDAPublicWorksSabotage::ResolveLaw(Rules, EDAZoneRiskTier::Partial, SabLand, false, false);
	const FDAPublicWorkSabotageLaw Wilds = FDAPublicWorksSabotage::ResolveLaw(Rules, EDAZoneRiskTier::Full, SabLand, false, false);
	const float One = FDAPublicWorksSabotage::SuggestedInfamy(EDAPublicWorkSabotageKind::Smash, 1.f, EDAPublicWorkSabotageDetection::Identified, Crime, Rules);
	const float Two = FDAPublicWorksSabotage::SuggestedInfamy(EDAPublicWorkSabotageKind::Smash, 2.f, EDAPublicWorkSabotageDetection::Identified, Crime, Rules);
	const float Ten = FDAPublicWorksSabotage::SuggestedInfamy(EDAPublicWorkSabotageKind::Smash, 10.f, EDAPublicWorkSabotageDetection::Identified, Crime, Rules);
	TestTrue(TEXT("More harm, more infamy"), One > 0.f && Two > One);
	TestTrue(TEXT("But it is soft-capped"), Ten < One * 10.f && Ten <= Rules.Smash.BaseInfamy * 3.f + 1e-3f);
	TestEqual(TEXT("No name, no infamy"), FDAPublicWorksSabotage::SuggestedInfamy(EDAPublicWorkSabotageKind::Smash, 1.f,
		EDAPublicWorkSabotageDetection::Noticed, Crime, Rules), 0.f);
	TestEqual(TEXT("No law, no infamy"), FDAPublicWorksSabotage::SuggestedInfamy(EDAPublicWorkSabotageKind::Smash, 1.f,
		EDAPublicWorkSabotageDetection::Identified, Wilds, Rules), 0.f);

	TMap<FName, float> Deltas;
	FDAPublicWorksSabotage::StandingDeltas(EDAPublicWorkSabotageKind::Poison, EDAPublicWorkKind::Well, 1.f, EDAPublicWorkSabotageDetection::Identified, Crime,
		Rules, Deltas);
	TestTrue(TEXT("The land's faction thinks less of you"), Deltas.Contains(SabLand) && Deltas[SabLand] < 0.f);
	TestTrue(TEXT("So do the Wellkeepers, wherever the well is"), Deltas.Contains(TEXT("Faction_Wellkeepers")) && Deltas[TEXT("Faction_Wellkeepers")] < 0.f);
	FDAPublicWorksSabotage::StandingDeltas(EDAPublicWorkSabotageKind::Poison, EDAPublicWorkKind::Well, 1.f, EDAPublicWorkSabotageDetection::Noticed, Crime,
		Rules, Deltas);
	TestEqual(TEXT("Only a name costs standing by default"), Deltas.Num(), 0);
	Rules.NoticedStandingShare = 0.5f;
	FDAPublicWorksSabotage::StandingDeltas(EDAPublicWorkSabotageKind::Smash, EDAPublicWorkKind::Bridge, 1.f, EDAPublicWorkSabotageDetection::Noticed, Crime,
		Rules, Deltas);
	TestTrue(TEXT("Unless the designer says suspicion costs too"), Deltas.Contains(SabLand));
	FDAPublicWorksSabotage::StandingDeltas(EDAPublicWorkSabotageKind::Smash, EDAPublicWorkKind::Bridge, 1.f, EDAPublicWorkSabotageDetection::Identified, Wilds,
		Rules, Deltas);
	TestTrue(TEXT("Factions remember even where there is no law"), Deltas.Contains(SabLand) && Deltas[SabLand] < 0.f);

	TestTrue(TEXT("Masters carry off more"), FDAPublicWorksSabotage::StealUnitCap(1.f, 1.f, Rules) > FDAPublicWorksSabotage::StealUnitCap(0.f, 1.f, Rules));
	TestTrue(TEXT("A clean job carries off more"), FDAPublicWorksSabotage::StealCoinCap(0.5f, 1.f, Rules) > FDAPublicWorksSabotage::StealCoinCap(0.5f, 0.f, Rules));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPwSabotageLedgerTest, "DA.Livelihoods.PublicWorks.Sabotage.JamsPoisonWeaknessAndVillagers", DALivelihoodTests::Flags)
bool FDAPwSabotageLedgerTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksSabotageTests;
	const FDAPublicWorkSabotageRules Rules;
	FDAPublicWorksSabotage Ledger;
	const FName Bridge(TEXT("Bridge_Sab"));
	const FName Well(TEXT("Well_Sab"));
	const FName Mill(TEXT("Mill_Sab"));
	const double Now = 240.0; // World day 10.

	Ledger.Record(Bridge, SabRegion, TEXT("P1"), MakeOutcome(EDAPublicWorkSabotageKind::Jam, EDAPublicWorkSabotageDetection::Unseen), 12.f, 1.f, 0.25f, Now,
		Rules);
	FDAPublicWorkOverlay Overlay = Ledger.OverlayFor(Bridge, Now, Rules);
	TestTrue(TEXT("A jammed bridge is out of action"), Overlay.bJammed && Overlay.EffectScale == 0.f);
	TestTrue(TEXT("A jam is plain to see: the village grows wary even unseen"), Ledger.GetAlertness(SabRegion, Now, Rules) > 0.f);
	TestFalse(TEXT("Twelve hours on it works again"), Ledger.OverlayFor(Bridge, Now + 12.5, Rules).bJammed);

	Ledger.Record(Well, SabRegion, TEXT("P1"), MakeOutcome(EDAPublicWorkSabotageKind::Poison, EDAPublicWorkSabotageDetection::Identified), 3.f, 2.f, 1.f, Now,
		Rules);
	Overlay = Ledger.OverlayFor(Well, Now, Rules);
	TestTrue(TEXT("A poisoned well gives no clean water"), Overlay.bPoisoned && Overlay.EffectScale == 0.f);
	TestTrue(TEXT("Being named goes on the record"), Ledger.GetRecord(TEXT("P1"), Now, Rules) > 0.9f);
	TestTrue(TEXT("The village wants it put right"), Overlay.FundingScale > 1.f);

	const float AlertBefore = Ledger.GetAlertness(SabRegion, Now, Rules);
	Ledger.Record(Mill, SabRegion, TEXT("P2"), MakeOutcome(EDAPublicWorkSabotageKind::WeakenSupports, EDAPublicWorkSabotageDetection::Unseen), 4.f, 1.f,
		0.5f, Now, Rules);
	TestEqual(TEXT("Hidden weakening, unseen, wakes nobody"), Ledger.GetAlertness(SabRegion, Now, Rules), AlertBefore);
	TestTrue(TEXT("But wear and floods bite harder"), Ledger.OverlayFor(Mill, Now, Rules).HarmScale > 1.f);
	TestEqual(TEXT("No record for an unseen saboteur"), Ledger.GetRecord(TEXT("P2"), Now, Rules), 0.f);

	FDAPublicWorkSabotageDayContext Day;
	Day.VillagersIn = [](FName) { return 12; };
	Day.RegionOf = [](FName) { return SabRegion; };
	TMap<FName, float> Safety;
	Ledger.StepDays(Day, Now, Rules, Safety);
	TestEqual(TEXT("The first pass only marks the day"), Safety.Num(), 0);

	// A long jam to watch villagers clear it.
	Ledger.Record(Bridge, SabRegion, TEXT("P1"), MakeOutcome(EDAPublicWorkSabotageKind::Jam, EDAPublicWorkSabotageDetection::Unseen), 96.f, 1.f, 0.25f, Now,
		Rules);
	const double JamBefore = Ledger.FindState(Bridge)->JamUntilHours;
	const TArray<FDAPublicWorkSabotageReaction> Reactions = Ledger.StepDays(Day, Now + 24.0, Rules, Safety);
	TestTrue(TEXT("Villagers clear part of the jam"), Ledger.FindState(Bridge)->JamUntilHours < JamBefore);
	TestTrue(TEXT("The poisoned well frightens the region"), Safety.Contains(SabRegion) && Safety[SabRegion] > 0.f);
	TestTrue(TEXT("Poison fades faster than a day a day with villagers bailing"), Ledger.FindState(Well)->PoisonDays < 2.f);
	TestTrue(TEXT("Something was reported"), Reactions.Num() > 0);

	FDAPublicWorksSabotage Empty;
	Empty.Record(Mill, SabRegion, TEXT("P2"), MakeOutcome(EDAPublicWorkSabotageKind::WeakenSupports, EDAPublicWorkSabotageDetection::Unseen), 6.f, 1.f,
		0.8f, Now, Rules);
	FDAPublicWorkSabotageDayContext Busy = Day;
	Busy.VillagersIn = [](FName) { return 40; };
	Busy.ConditionOf = [](FName) { return EDAPublicWorkCondition::Repairing; };
	Empty.StepDays(Busy, Now, Rules, Safety);
	float Found = 0.f;
	for (int32 DayIndex = 1; DayIndex <= 60 && Found <= 0.f; ++DayIndex)
	{
		for (const FDAPublicWorkSabotageReaction& Reaction : Empty.StepDays(Busy, Now + 24.0 * DayIndex, Rules, Safety))
		{
			Found += Reaction.FoundDamage;
		}
	}
	TestTrue(TEXT("A busy village finds the cut timbers in time, and takes them out"), Found > 0.f);
	TestEqual(TEXT("Then the weakness is gone"), Empty.FindState(Mill)->Weakness, 0.f);

	FDAPublicWorksSabotage Again;
	Again.StepDays(Busy, Now, Rules, Safety);
	FDAPublicWorksSabotage Twin;
	Twin.StepDays(Busy, Now, Rules, Safety);
	Again.Record(Mill, SabRegion, TEXT("P2"), MakeOutcome(EDAPublicWorkSabotageKind::WeakenSupports, EDAPublicWorkSabotageDetection::Unseen), 6.f, 1.f, 0.8f,
		Now, Rules);
	Twin.Record(Mill, SabRegion, TEXT("P2"), MakeOutcome(EDAPublicWorkSabotageKind::WeakenSupports, EDAPublicWorkSabotageDetection::Unseen), 6.f, 1.f, 0.8f,
		Now, Rules);
	int32 FoundDayA = -1;
	int32 FoundDayB = -1;
	for (int32 DayIndex = 1; DayIndex <= 60; ++DayIndex)
	{
		if (FoundDayA < 0 && Again.StepDays(Busy, Now + 24.0 * DayIndex, Rules, Safety).Num() > 0)
		{
			FoundDayA = DayIndex;
		}
		if (FoundDayB < 0 && Twin.StepDays(Busy, Now + 24.0 * DayIndex, Rules, Safety).Num() > 0)
		{
			FoundDayB = DayIndex;
		}
	}
	TestEqual(TEXT("Finding it is seeded: the same world finds it the same day"), FoundDayA, FoundDayB);

	TestTrue(TEXT("The daily harm limit counts what was done today"),
		Ledger.HarmRoomToday(Well, Now, Rules) < Rules.MaxHarmPerWorkPerWorldDay);
	TestEqual(TEXT("And starts again tomorrow"), Ledger.HarmRoomToday(Well, Now + 24.0, Rules), Rules.MaxHarmPerWorkPerWorldDay);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPwSabotageWorksTest, "DA.Livelihoods.PublicWorks.Sabotage.TheftOverlaysAndConservation", DALivelihoodTests::Flags)
bool FDAPwSabotageWorksTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksSabotageTests;
	const FDAPublicWorksRules Rules;
	FDAPublicWorks Works;
	const FName Standing(TEXT("Bridge_Standing"));
	const FName Ruin(TEXT("Bridge_Ruin"));
	TestTrue(TEXT("Register a standing bridge"), Works.RegisterWork(MakeSabBridge(TEXT("Bridge_Standing"), 100.f), Rules));
	TestTrue(TEXT("And a ruin"), Works.RegisterWork(MakeSabBridge(TEXT("Bridge_Ruin"), 0.f), Rules));

	FDAPublicWorkOverlay Jammed;
	Jammed.EffectScale = 0.f;
	Jammed.bJammed = true;
	Works.SetOverlay(Standing, Jammed);
	TestEqual(TEXT("A jam does not touch integrity"), Works.FindState(Standing)->Integrity, 100.f);
	TestFalse(TEXT("But the crossing is closed"), Works.IsCrossingOpen(Standing, Rules));
	Works.SetOverlay(Standing, FDAPublicWorkOverlay());
	TestTrue(TEXT("Cleared, it opens again"), Works.IsCrossingOpen(Standing, Rules));

	FDAPublicWorkDefinitionData Worn = MakeSabBridge(TEXT("Bridge_Standing"), 100.f);
	Worn.DecayPercentPerWorldDay = 1.f;
	Works.RegisterWork(Worn, Rules);
	FDAPublicWorkOverlay Weakened;
	Weakened.HarmScale = 2.f;
	Works.SetOverlay(Standing, Weakened);
	FDAPublicWorksStepContext First(Rules, 0.0, EDASeason::Spring);
	Works.Step(First);
	FDAPublicWorksStepContext Next(Rules, 24.0, EDASeason::Spring);
	Works.Step(Next);
	TestTrue(TEXT("Hidden weakening doubles the day's wear"), FMath::IsNearlyEqual(Works.FindState(Standing)->Integrity, 98.f, 1e-3f));

	FDAPublicWorkDonor Giver;
	Giver.Key = TEXT("P1");
	Giver.Name = TEXT("P1");
	int32 Given = 0;
	Works.ContributeItems(Ruin, Giver, SabPlank, 10, 1.0, Rules, Given);
	int64 GivenCoin = 0;
	Works.ContributeCoins(Ruin, Giver, 50, 1.0, Rules, GivenCoin);
	TestEqual(TEXT("Ten planks pledged"), Works.GetPledged(Ruin, SabPlank), int64(10));
	const int32 NeedBefore = Works.GetItemsNeeded(Ruin, SabPlank);

	int64 Taken = 0;
	TArray<FDAPublicWorkEvent> Events;
	TestEqual(TEXT("A thief takes planks"), Works.TakeFromRound(Ruin, SabPlank, 4, 2.0, Rules, Taken, &Events), EDAPublicWorksResult::Ok);
	TestEqual(TEXT("Four of them"), Taken, int64(4));
	TestEqual(TEXT("The line asks again for what was taken"), Works.GetItemsNeeded(Ruin, SabPlank), NeedBefore + 4);
	bool bPlundered = false;
	for (const FDAPublicWorkEvent& Event : Events)
	{
		bPlundered |= Event.Type == EDAPublicWorkEventType::Plundered && Event.Count == 4;
	}
	TestTrue(TEXT("The theft is an event"), bPlundered);
	FString Error;
	TestTrue(*FString::Printf(TEXT("Conservation holds after a theft (%s)"), *Error), Works.CheckConservation(Error));
	Works.TakeFromRound(Ruin, SabPlank, 100, 2.0, Rules, Taken);
	TestEqual(TEXT("Never more than is pledged"), Taken, int64(6));
	Works.UndoTake(Ruin, SabPlank, 6);
	TestEqual(TEXT("A theft the bags refused goes back"), Works.GetPledged(Ruin, SabPlank), int64(6));
	Works.TakeFromRound(Ruin, NAME_None, 20, 2.0, Rules, Taken);
	TestEqual(TEXT("Coin too"), Taken, int64(20));
	TestTrue(*FString::Printf(TEXT("Conservation still holds (%s)"), *Error), Works.CheckConservation(Error));
	TestEqual(TEXT("A standing bridge has nothing to steal"), Works.TakeFromRound(Standing, SabPlank, 1, 2.0, Rules, Taken), EDAPublicWorksResult::NothingNeeded);
	TestEqual(TEXT("Thieves are counted"), Works.GetTotals().UnitsTaken, int64(4));

	TArray<uint8> Bytes;
	DAPublicWorksPersistence::Write(Works.GetSortedStates(), Works.GetTotals(), Works.GetLastRegionDay(), Bytes);
	TArray<FDAPublicWorkState> Loaded;
	FDAPublicWorksTotals LoadedTotals;
	int64 RegionDay = 0;
	TestTrue(*FString::Printf(TEXT("A save with thefts reads back (%s)"), *Error),
		DAPublicWorksPersistence::Read(DAPublicWorksPersistence::SectionVersion, Bytes, Loaded, LoadedTotals, RegionDay, Error));
	TestEqual(TEXT("With what was carried off"), LoadedTotals.CoinTaken, int64(20));

	// A version 1 section (from before sabotage) with no works still loads.
	FDASaveWriter Old;
	Old.WriteI64(-1);
	for (int32 Index = 0; Index < 6; ++Index)
	{
		Old.WriteI64(0);
	}
	Old.WriteU32(0);
	TestTrue(*FString::Printf(TEXT("A version 1 section still loads (%s)"), *Error),
		DAPublicWorksPersistence::Read(1, Old.GetBuffer(), Loaded, LoadedTotals, RegionDay, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPwSabotageSaveTest, "DA.Livelihoods.PublicWorks.Sabotage.SaveRoundTripsAndRefusesDamage", DALivelihoodTests::Flags)
bool FDAPwSabotageSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksSabotageTests;
	const FDAPublicWorkSabotageRules Rules;
	FDAPublicWorksSabotage Ledger;
	Ledger.Record(TEXT("Bridge_Save"), SabRegion, TEXT("P1"), MakeOutcome(EDAPublicWorkSabotageKind::Jam, EDAPublicWorkSabotageDetection::Identified), 10.f,
		1.f, 0.2f, 50.0, Rules);
	Ledger.Record(TEXT("Well_Save"), SabRegion, TEXT("P2"), MakeOutcome(EDAPublicWorkSabotageKind::Poison, EDAPublicWorkSabotageDetection::Noticed), 2.f, 1.5f,
		0.8f, 50.0, Rules);
	TArray<uint8> Bytes;
	DAPublicWorksSabotagePersistence::Write(Ledger, Bytes);
	FDAPublicWorksSabotage Loaded;
	FString Error;
	TestTrue(*FString::Printf(TEXT("Reads back (%s)"), *Error), DAPublicWorksSabotagePersistence::Read(DAPublicWorksSabotagePersistence::SectionVersion, Bytes,
		Loaded, Error));
	TestEqual(TEXT("Two works"), Loaded.GetSortedStates().Num(), 2);
	TestTrue(TEXT("The jam survives"), FMath::IsNearlyEqual(Loaded.FindState(TEXT("Bridge_Save"))->JamUntilHours, 60.0, 1e-3));
	TestEqual(TEXT("The poison's strength survives"), Loaded.FindState(TEXT("Well_Save"))->PoisonPotency, 1.5f);
	TestTrue(TEXT("The village stays wary"), FMath::IsNearlyEqual(Loaded.GetAlertness(SabRegion, 50.0, Rules), Ledger.GetAlertness(SabRegion, 50.0, Rules), 1e-4f));
	TestTrue(TEXT("The law remembers"), Loaded.GetRecord(TEXT("P1"), 50.0, Rules) > 0.f);

	TArray<uint8> Damaged = Bytes;
	Damaged.Add(7);
	FDAPublicWorksSabotage Untouched = Loaded;
	TestFalse(TEXT("Trailing bytes are refused"), DAPublicWorksSabotagePersistence::Read(DAPublicWorksSabotagePersistence::SectionVersion, Damaged, Untouched,
		Error));
	TestEqual(TEXT("And a refused section changes nothing"), Untouched.GetSortedStates().Num(), 2);
	TestFalse(TEXT("A newer version is refused"), DAPublicWorksSabotagePersistence::Read(DAPublicWorksSabotagePersistence::SectionVersion + 1, Bytes,
		Untouched, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPwSabotageDefaultsTest, "DA.Livelihoods.PublicWorks.Sabotage.DefaultsUseRealItems", DALivelihoodTests::Flags)
bool FDAPwSabotageDefaultsTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksSabotageTests;
	const FDAPublicWorkSabotageRules Rules;
	const DALivelihoodTests::FPresetCatalog Catalog;
	for (int32 Index = 0; Index < DANumPublicWorkSabotageKinds; ++Index)
	{
		const EDAPublicWorkSabotageKind Kind = static_cast<EDAPublicWorkSabotageKind>(Index);
		const FDAPublicWorkSabotageKindRules& K = Rules.ForKind(Kind);
		TestTrue(*FString::Printf(TEXT("%s has craft skills"), LexToString(Kind)), K.CraftSkills.Num() > 0);
		TestTrue(*FString::Printf(TEXT("%s has an effect"), LexToString(Kind)), K.MaxEffect > 0.f);
		for (const FDAPublicWorkSabotageTool& Tool : K.Tools)
		{
			TestNotNull(*FString::Printf(TEXT("%s tool %s exists"), LexToString(Kind), *Tool.ItemId.ToString()), Catalog.FindItemDefinition(Tool.ItemId));
		}
	}
	TestTrue(TEXT("Poison is for wells"), Rules.Poison.AllowsWork(EDAPublicWorkKind::Well) && !Rules.Poison.AllowsWork(EDAPublicWorkKind::Bridge));
	TestTrue(TEXT("Smashing works on anything"), Rules.Smash.AllowsWork(EDAPublicWorkKind::SaltTrench));
	TestEqual(TEXT("Wells are stone"), FDAPublicWorksSabotage::DefaultMaterial(EDAPublicWorkKind::Well), EDAPublicWorkMaterial::Stone);
	FDAPublicWorkSabotageRules Broken = Rules;
	Broken.IdentifiedMidpoint = Broken.UnseenMidpoint + 1.f;
	FString Error;
	TestFalse(TEXT("Midpoints out of order are refused"), Broken.Validate(Error));
	return true;
}

#endif
