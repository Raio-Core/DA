// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the justice designer options: where prisoners are held (placed sites and fallbacks), what happens
// to their gear (custody, fees, lockers, bribes, unclaimed gear) and arrest instead of kill (the law's choice, taking
// someone in, surrender, bounty terms). Plain data with fixed numbers: no world, actor or network.
// Run: Automation RunTests DA.Gameplay.JusticeOptions
//
// Everything is qualified with DAJusticeOptionsTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DABountyPayouts.h"
#include "Infamy/DAInfamyLedger.h"
#include "Infamy/DAInfamyTypes.h"
#include "Infamy/DAJusticeOptions.h"
#include "Persistence/DAInfamyPersistence.h"

namespace DAJusticeOptionsTests
{
	constexpr EAutomationTestFlags OptionsFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName Crown(TEXT("Faction_EmberCrown"));
	const FName Clan(TEXT("Faction_Wyrdkin"));

	FDAPrisonSiteInfo Site(const TCHAR* Id, FName Land, bool bJail, bool bPrison, const FVector& Where, float Security = 0.f, int32 Capacity = 20)
	{
		FDAPrisonSiteInfo Info;
		Info.Id = FName(Id);
		Info.Land = Land;
		Info.bHoldsJail = bJail;
		Info.bHoldsPrison = bPrison;
		Info.Location = Where;
		Info.Security = Security;
		Info.Capacity = Capacity;
		return Info;
	}

	FDAPlayerKey Key(const TCHAR* Name)
	{
		return FDAPlayerKey(FString(Name));
	}

	/** A ledger where Offender has Kind on their record in Crown land (seen), with a system bounty. */
	FDAInfamyLedger Wanted(const FDAPlayerKey& Offender, EDACrimeKind Kind, const FDAInfamyRules& Rules)
	{
		FDAInfamyLedger Ledger;
		FDACrimeReport Report;
		Report.Offender = Offender;
		Report.Kind = Kind;
		Report.Magnitude = 3.f;
		Report.Law.Jurisdiction = Crown;
		Report.Witnessing = EDAKillWitnessing::Witnessed;
		const FDAPvPSeasonModifiers NoSeason;
		Ledger.ResolveCrime(Report, Rules, NoSeason, [](const FDAPlayerKey&, const FDAPlayerKey&) { return false; });
		Ledger.Board.PostOrRaiseSystemBounty(Offender, EDAInfamyTier::Wanted, 100, 0.0);
		return Ledger;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeOptionsSitesTest, "DA.Gameplay.JusticeOptions.Sites.ChosenByLandKindCrowdingAndSecurity", DAJusticeOptionsTests::OptionsFlags)
bool FDAJusticeOptionsSitesTest::RunTest(const FString& Parameters)
{
	const FDAPrisonSiteRules Rules;
	const FVector Here = FVector::ZeroVector;
	const TArray<FDAPrisonSiteInfo> Sites = {
		DAJusticeOptionsTests::Site(TEXT("CrownCells"), DAJusticeOptionsTests::Crown, true, false, FVector(1000, 0, 0)),
		DAJusticeOptionsTests::Site(TEXT("CrownKeep"), DAJusticeOptionsTests::Crown, false, true, FVector(50000, 0, 0), 3.f),
		DAJusticeOptionsTests::Site(TEXT("Stockade"), DAJusticeOptionsTests::Crown, false, true, FVector(2000, 0, 0), 0.f),
		DAJusticeOptionsTests::Site(TEXT("SaltMine"), NAME_None, false, true, FVector(3000, 0, 0), 2.f),
	};
	const TArray<int32> Empty = {0, 0, 0, 0};

	FDAPrisonSiteChoice Jail = FDAJusticeOptions::ChooseSite(Sites, Empty, DAJusticeOptionsTests::Crown, false, 3, Here, Rules);
	TestTrue(TEXT("Jail goes to the land's cells"), Jail.bFound && Jail.Index == 0 && Jail.Fallback == EDAPrisonFallback::SiteOfLand);

	// A murderer (severity 8 wants 3.2 security) goes to the keep despite the distance; a minor prisoner to the stockade.
	const FDAPrisonSiteChoice Murderer = FDAJusticeOptions::ChooseSite(Sites, Empty, DAJusticeOptionsTests::Crown, true, 8, Here, Rules);
	TestTrue(TEXT("High walls for a murderer"), Murderer.Index == 1);
	const FDAPrisonSiteChoice Minor = FDAJusticeOptions::ChooseSite(Sites, Empty, DAJusticeOptionsTests::Crown, true, 1, Here, Rules);
	TestTrue(TEXT("The stockade for a lesser crime"), Minor.Index == 2);
	// Crowding: a full keep loses out even for a murderer.
	const TArray<int32> KeepFull = {0, 60, 0, 0};
	TestTrue(TEXT("A crowded keep sends them elsewhere"),
		FDAJusticeOptions::ChooseSite(Sites, KeepFull, DAJusticeOptionsTests::Crown, true, 8, Here, Rules).Index != 1);

	// Other lands: no site of their own, so the shared salt mine, then a town.
	const FDAPrisonSiteChoice Clan = FDAJusticeOptions::ChooseSite(Sites, Empty, DAJusticeOptionsTests::Clan, true, 5, Here, Rules);
	TestTrue(TEXT("Shared prison for a land without its own"), Clan.Index == 3 && Clan.Fallback == EDAPrisonFallback::AnySite);
	const FDAPrisonSiteChoice ClanJail = FDAJusticeOptions::ChooseSite(Sites, Empty, DAJusticeOptionsTests::Clan, false, 3, Here, Rules);
	TestTrue(TEXT("No jail anywhere for them: a town"), ClanJail.bFound && ClanJail.Index == INDEX_NONE && ClanJail.Fallback == EDAPrisonFallback::TownOfLand);

	// Capital fallback: a land whose only site is its capital jail still uses it for prison.
	TArray<FDAPrisonSiteInfo> CapitalOnly = {DAJusticeOptionsTests::Site(TEXT("ClanHall"), DAJusticeOptionsTests::Clan, true, false, FVector(500, 0, 0))};
	CapitalOnly[0].bCapital = true;
	FDAPrisonSiteRules NoShared = Rules;
	NoShared.Fallbacks = {EDAPrisonFallback::SiteOfLand, EDAPrisonFallback::CapitalOfLand};
	const FDAPrisonSiteChoice Capital = FDAJusticeOptions::ChooseSite(CapitalOnly, {0}, DAJusticeOptionsTests::Clan, true, 5, Here, NoShared);
	TestTrue(TEXT("The capital takes prisoners when nothing else fits"), Capital.Index == 0 && Capital.Fallback == EDAPrisonFallback::CapitalOfLand);
	FDAPrisonSiteRules SitesOnly = Rules;
	SitesOnly.Fallbacks = {EDAPrisonFallback::SiteOfLand};
	TestFalse(TEXT("With no town fallback, nowhere"), FDAJusticeOptions::ChooseSite(Sites, Empty, DAJusticeOptionsTests::Clan, false, 3, Here, SitesOnly).bFound);

	// Inside and what's offered.
	FDAPrisonSiteInfo Cells = Sites[0];
	TestTrue(TEXT("Inside the radius"), Cells.IsInside(FVector(1000, 2000, 0)));
	TestFalse(TEXT("Outside it"), Cells.IsInside(FVector(1000, 5000, 0)));
	TestTrue(TEXT("No list: everything offered"), Cells.Offers(TEXT("Jail_Dice")));
	Cells.Activities = {TEXT("Jail_Chores")};
	TestFalse(TEXT("A short list leaves the rest out"), Cells.Offers(TEXT("Jail_Dice")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeOptionsGearTest, "DA.Gameplay.JusticeOptions.Gear.PoliciesFeesBribesAndLockers", DAJusticeOptionsTests::OptionsFlags)
bool FDAJusticeOptionsGearTest::RunTest(const FString& Parameters)
{
	const FDAGearRules Rules;
	TestTrue(TEXT("Ready-made policies"), Rules.Policies.Contains(TEXT("Standard")) && Rules.Policies.Contains(TEXT("Lenient"))
		&& Rules.Policies.Contains(TEXT("Strict")) && Rules.Policies.Contains(TEXT("Crooked")));

	FDAGearItemFacts Shiv; Shiv.bContraband = true; Shiv.bWeapon = true;
	FDAGearItemFacts Sword; Sword.bWeapon = true;
	FDAGearItemFacts Mail; Mail.bArmour = true;
	FDAGearItemFacts Tethered = Sword; Tethered.bTether = true;
	TestFalse(TEXT("Nothing taken"), FDAJusticeOptions::TakesItem(EDAGearCustody::Nothing, Shiv));
	TestTrue(TEXT("Contraband only: the shiv"), FDAJusticeOptions::TakesItem(EDAGearCustody::ContrabandOnly, Shiv)
		&& !FDAJusticeOptions::TakesItem(EDAGearCustody::ContrabandOnly, Sword));
	TestTrue(TEXT("Weapons: the sword, not the mail"), FDAJusticeOptions::TakesItem(EDAGearCustody::WeaponsAndContraband, Sword)
		&& !FDAJusticeOptions::TakesItem(EDAGearCustody::WeaponsAndContraband, Mail));
	TestTrue(TEXT("Everything: the mail too"), FDAJusticeOptions::TakesItem(EDAGearCustody::AllButTether, Mail));
	TestFalse(TEXT("Never a Tether slot"), FDAJusticeOptions::TakesItem(EDAGearCustody::AllButTether, Tethered));

	// Per land and per site.
	FDAGearRules Mapped = Rules;
	Mapped.ByLand.Add(DAJusticeOptionsTests::Crown, TEXT("Strict"));
	TestTrue(TEXT("Crown runs a strict lock-up"), Mapped.PolicyFor(DAJusticeOptionsTests::Crown, NAME_None).Custody == EDAGearCustody::AllButTether);
	TestTrue(TEXT("A site can override"), Mapped.PolicyFor(DAJusticeOptionsTests::Crown, TEXT("Lenient")).Custody == EDAGearCustody::ContrabandOnly);
	TestTrue(TEXT("Others use the default"), Mapped.PolicyFor(DAJusticeOptionsTests::Clan, NAME_None).Custody == EDAGearCustody::WeaponsAndContraband);

	// Fees grow with stacks, infamy (smoothly, bounded) and severity; a free policy is free.
	const FDAGearPolicy& Standard = Rules.Policies[TEXT("Standard")];
	const int64 Few = FDAJusticeOptions::ReleaseFee(Standard, 2, 0.f, 1);
	TestTrue(TEXT("More stacks, more fee"), FDAJusticeOptions::ReleaseFee(Standard, 10, 0.f, 1) > Few);
	TestTrue(TEXT("More infamy, more fee"), FDAJusticeOptions::ReleaseFee(Standard, 2, 300.f, 1) > Few);
	TestTrue(TEXT("...but never more than double for infamy"), FDAJusticeOptions::ReleaseFee(Standard, 2, 1e7f, 1) <= Few * 2 + 1);
	TestTrue(TEXT("Worse crimes, more fee"), FDAJusticeOptions::ReleaseFee(Standard, 2, 0.f, 8) > Few);
	TestEqual(TEXT("Lenient keepers charge nothing"), FDAJusticeOptions::ReleaseFee(Rules.Policies[TEXT("Lenient")], 10, 500.f, 8), static_cast<int64>(0));

	// Bribes: more offered, more bent keepers, a smoother tongue; less with alert guards or infamy.
	FDAGearBribeContext Bribe;
	Bribe.Offer = 30;
	Bribe.Fee = 10;
	const float Base = FDAJusticeOptions::JudgeBribe(Bribe, Standard, Rules).AcceptChance;
	FDAGearBribeContext Big = Bribe; Big.Offer = 120;
	TestTrue(TEXT("A bigger offer"), FDAJusticeOptions::JudgeBribe(Big, Standard, Rules).AcceptChance > Base);
	FDAGearBribeContext Smooth = Bribe; Smooth.HagglingLevel = 100;
	TestTrue(TEXT("A smooth talker"), FDAJusticeOptions::JudgeBribe(Smooth, Standard, Rules).AcceptChance > Base);
	TestTrue(TEXT("Crooked keepers"), FDAJusticeOptions::JudgeBribe(Bribe, Rules.Policies[TEXT("Crooked")], Rules).AcceptChance > Base);
	FDAGearBribeContext Watched = Bribe; Watched.GuardAlertness = 2.f; Watched.InfamyTier = 3;
	const FDAGearBribeOdds WatchedOdds = FDAJusticeOptions::JudgeBribe(Watched, Standard, Rules);
	TestTrue(TEXT("Watched and infamous: harder, and likelier reported"), WatchedOdds.AcceptChance < Base
		&& WatchedOdds.ReportChance > FDAJusticeOptions::JudgeBribe(Bribe, Standard, Rules).ReportChance);
	TestTrue(TEXT("Accept and report never add past one"), WatchedOdds.AcceptChance + WatchedOdds.ReportChance <= 1.f + 1e-5f);
	FDAGearPolicy Honest = Standard; Honest.bBribable = false;
	TestEqual(TEXT("Honest keepers take nothing"), FDAJusticeOptions::JudgeBribe(Big, Honest, Rules).AcceptChance, 0.f);

	// The locker on the way out.
	FDALockerContext Grab;
	Grab.LockpickingLevel = 50;
	const float Middling = FDAJusticeOptions::LockerChance(Grab, Standard, Rules);
	FDALockerContext Picker = Grab; Picker.LockpickingLevel = 100;
	TestTrue(TEXT("A better picker"), FDAJusticeOptions::LockerChance(Picker, Standard, Rules) > Middling);
	TestTrue(TEXT("Stronger lockers"), FDAJusticeOptions::LockerChance(Grab, Rules.Policies[TEXT("Strict")], Rules) < Middling);
	FDAGearPolicy Bolted = Standard; Bolted.bLockerStealable = false;
	TestEqual(TEXT("A bolted store can't be stolen from"), FDAJusticeOptions::LockerChance(Picker, Bolted, Rules), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeOptionsLockerTest, "DA.Gameplay.JusticeOptions.Gear.LockersAreKeptReleasedAndExpire", DAJusticeOptionsTests::OptionsFlags)
bool FDAJusticeOptionsLockerTest::RunTest(const FString& Parameters)
{
	FDAInfamyRules R;
	R.Gear.ByLand.Add(DAJusticeOptionsTests::Crown, TEXT("Strict"));
	const FDAPlayerKey Lag = DAJusticeOptionsTests::Key(TEXT("Lag"));
	const FDAPlayerKey Kept = DAJusticeOptionsTests::Key(TEXT("Kept"));
	FDAInfamyLedger Ledger;
	const FDALockedItem Swords[] = {{TEXT("Item_Sword"), 1}, {TEXT("Item_Arrow"), 20}};
	Ledger.StoreInLocker(Lag, DAJusticeOptionsTests::Crown, TEXT("CrownKeep"), TEXT("Strict"), MakeArrayView(Swords), 10.0);
	const FDALockedItem More[] = {{TEXT("Item_Arrow"), 5}};
	Ledger.StoreInLocker(Lag, DAJusticeOptionsTests::Crown, TEXT("CrownKeep"), TEXT("Strict"), MakeArrayView(More), 20.0);
	const FDAGearLocker* Locker = Ledger.FindLocker(Lag);
	TestTrue(TEXT("Stacks merge"), Locker && Locker->Items.Num() == 2 && Locker->Items[1].Count == 25 && Locker->TakenAt == 10.0);

	TArray<FDAGearLocker> Gone;
	Ledger.ExpireLockers(1e9, R, Gone);
	TestEqual(TEXT("Never expires while still serving"), Gone.Num(), 0);

	Ledger.ReleaseLocker(Lag, 40, 100.0);
	Ledger.StoreInLocker(Kept, DAJusticeOptionsTests::Clan, NAME_None, TEXT("Lenient"), MakeArrayView(More), 0.0);
	Ledger.ReleaseLocker(Kept, 0, 100.0);
	const float Wait = R.Gear.Policies[TEXT("Strict")].UnclaimedSeconds;
	Ledger.ExpireLockers(100.0 + Wait - 1.0, R, Gone);
	TestEqual(TEXT("Not yet"), Gone.Num(), 0);
	Ledger.ExpireLockers(100.0 + Wait + 1.0, R, Gone);
	TestTrue(TEXT("The strict keepers sell it off"), Gone.Num() == 1 && Gone[0].Player == Lag && Gone[0].Fee == 40);
	TestTrue(TEXT("Lenient keepers keep it forever"), Ledger.FindLocker(Kept) != nullptr);

	FDAGearLocker Back;
	TestTrue(TEXT("Taken out to hand back"), Ledger.TakeLocker(Kept, Back) && Back.Items.Num() == 1 && !Ledger.FindLocker(Kept));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeOptionsArrestTest, "DA.Gameplay.JusticeOptions.Arrest.TheLawWeighsArrestAgainstKill", DAJusticeOptionsTests::OptionsFlags)
bool FDAJusticeOptionsArrestTest::RunTest(const FString& Parameters)
{
	const FDAArrestRules Rules;
	const FDAArrestPolicy& Policy = Rules.Default;

	FDALawResponseContext Thief;
	Thief.WorstSeverity = 3;
	Thief.InfamyTier = 1;
	FDALawResponseContext Murderer;
	Murderer.WorstSeverity = 8;
	Murderer.InfamyTier = 3;
	const FDALawResponseWeights ThiefW = FDAJusticeOptions::JudgeResponse(Thief, Policy);
	const FDALawResponseWeights MurdererW = FDAJusticeOptions::JudgeResponse(Murderer, Policy);
	TestTrue(TEXT("Weights add to one"), FMath::IsNearlyEqual(ThiefW.Ignore + ThiefW.Warn + ThiefW.Arrest + ThiefW.Kill, 1.f, 1e-4f));
	TestTrue(TEXT("A thief is more likely arrested than killed"), ThiefW.Arrest > ThiefW.Kill);
	TestTrue(TEXT("A notorious murderer is more likely killed than a thief"), MurdererW.Kill > ThiefW.Kill);
	FDALawResponseContext Resisting = Thief;
	Resisting.TimesResisted = 2;
	Resisting.bWeaponOut = true;
	TestTrue(TEXT("Resisting with a blade out raises the stakes"), FDAJusticeOptions::JudgeResponse(Resisting, Policy).Kill > ThiefW.Kill);
	FDALawResponseContext Petty;
	TestTrue(TEXT("Petty offenders are mostly let be or warned"), FDAJusticeOptions::JudgeResponse(Petty, Policy).Ignore
		+ FDAJusticeOptions::JudgeResponse(Petty, Policy).Warn > ThiefW.Ignore + ThiefW.Warn);
	FDALawResponseContext Warned = Thief;
	Warned.bWarned = true;
	TestTrue(TEXT("No second warning"), FDAJusticeOptions::JudgeResponse(Warned, Policy).Warn < ThiefW.Warn);
	FDAArrestPolicy Merciful = Policy;
	Merciful.Mercy = 4.f;
	TestTrue(TEXT("A merciful land arrests more"), FDAJusticeOptions::JudgeResponse(Murderer, Merciful).Arrest > MurdererW.Arrest);
	TestTrue(TEXT("Picking: the start is Ignore"), ThiefW.Pick(0.f) == EDALawResponse::Ignore);
	TestTrue(TEXT("Picking: the end is Kill"), ThiefW.Pick(0.99999f) == EDALawResponse::Kill || ThiefW.Kill < 1e-4f);

	// Taking someone in.
	FDAArrestContext Fresh;
	TestFalse(TEXT("Can't arrest someone at full strength"), FDAJusticeOptions::JudgeArrest(Fresh, Rules).bCanTry);
	FDAArrestContext Worn;
	Worn.TargetHealth = 0.2f;
	Worn.TargetStamina = 0.3f;
	Worn.ArresterBrawling = 50;
	const FDAArrestOdds WornOdds = FDAJusticeOptions::JudgeArrest(Worn, Rules);
	TestTrue(TEXT("Worn down: can try"), WornOdds.bCanTry && WornOdds.HoldChance > 0.f && WornOdds.HoldChance < 1.f);
	FDAArrestContext Help = Worn; Help.Helpers = 3;
	TestTrue(TEXT("Helpers make it surer"), FDAJusticeOptions::JudgeArrest(Help, Rules).HoldChance > WornOdds.HoldChance);
	FDAArrestContext Slippery = Worn; Slippery.TargetAcrobatics = 100; Slippery.TargetBrawling = 100; Slippery.bTargetArmed = true;
	TestTrue(TEXT("A skilled, armed target slips free more"), FDAJusticeOptions::JudgeArrest(Slippery, Rules).HoldChance < WornOdds.HoldChance);
	FDAArrestContext Gave; Gave.bSurrendered = true;
	TestEqual(TEXT("Surrender is certain"), FDAJusticeOptions::JudgeArrest(Gave, Rules).HoldChance, 1.f);
	TestTrue(TEXT("Surrender is worth less the more infamous"),
		FDAJusticeOptions::SurrenderShare(Policy, 1) > FDAJusticeOptions::SurrenderShare(Policy, 3) && FDAJusticeOptions::SurrenderShare(Policy, 3) > 0.f);

	// Terms.
	TestTrue(TEXT("Thieves wanted alive"), FDAJusticeOptions::TermsFor(Policy, EDACrimeKind::Theft) == EDABountyTerms::AliveOnly);
	TestTrue(TEXT("Murderers dead or alive"), FDAJusticeOptions::TermsFor(Policy, EDACrimeKind::Murder) == EDABountyTerms::DeadOrAlive);
	TestFalse(TEXT("Alive only: a kill claims nothing"), FDAJusticeOptions::KillClaims(EDABountyTerms::AliveOnly));
	TestFalse(TEXT("Dead only: a capture claims nothing"), FDAJusticeOptions::CaptureClaims(EDABountyTerms::DeadOnly));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeOptionsBountyTermsTest, "DA.Gameplay.JusticeOptions.Arrest.BountyTermsDecideKillOrCapture", DAJusticeOptionsTests::OptionsFlags)
bool FDAJusticeOptionsBountyTermsTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R;
	const FDAPvPSeasonModifiers NoSeason;
	const auto NotAssociated = [](const FDAPlayerKey&, const FDAPlayerKey&) { return false; };
	const FDAPlayerKey Thief = DAJusticeOptionsTests::Key(TEXT("Thief"));
	const FDAPlayerKey Hunter = DAJusticeOptionsTests::Key(TEXT("Hunter"));

	FDAInfamyLedger Ledger = DAJusticeOptionsTests::Wanted(Thief, EDACrimeKind::Theft, R);
	TestTrue(TEXT("A thief is wanted alive"), Ledger.GetBountyTerms(Thief, R) == EDABountyTerms::AliveOnly);
	FDAKillReport Kill;
	Kill.Killer = Hunter;
	Kill.Victim = Thief;
	Kill.Time = 100.0;
	const FDAKillResolution Killed = Ledger.ResolveKill(Kill, R, NoSeason, NotAssociated);
	TestTrue(TEXT("Killing them claims nothing"), Killed.Claims.Num() == 0 && Killed.Blocked.Num() == 1
		&& Killed.Blocked[0].Reason == EDABountyClaimBlock::Terms);

	FDAInfamyLedger Fresh = DAJusticeOptionsTests::Wanted(Thief, EDACrimeKind::Theft, R);
	const FDAKillResolution Caught = Fresh.CaptureBounties(Thief, Hunter, 100.0, R, NotAssociated);
	TestTrue(TEXT("Bringing them in claims it, with the alive bonus"), Caught.Claims.Num() == 1
		&& Caught.Claims[0].Bounty.MintedReward == 100 + static_cast<int64>(100 * R.Arrest.Default.AliveBonus));
	TestFalse(TEXT("And it's gone from the board"), Fresh.Board.HasBountyOn(Thief));
	TestEqual(TEXT("Nobody brings themselves in"), Fresh.CaptureBounties(Thief, Thief, 100.0, R, NotAssociated).Claims.Num(), 0);

	FDAInfamyRules DeadOnly = R;
	DeadOnly.Arrest.Default.TermsByCrime.Add(EDACrimeKind::Theft, EDABountyTerms::DeadOnly);
	FDAInfamyLedger Grim = DAJusticeOptionsTests::Wanted(Thief, EDACrimeKind::Theft, DeadOnly);
	TestEqual(TEXT("Dead only: a capture claims nothing"), Grim.CaptureBounties(Thief, Hunter, 100.0, DeadOnly, NotAssociated).Claims.Num(), 0);

	const FDAPlayerKey Killer = DAJusticeOptionsTests::Key(TEXT("Killer"));
	FDAInfamyLedger Murder = DAJusticeOptionsTests::Wanted(Killer, EDACrimeKind::Murder, R);
	FDAKillReport Ended = Kill;
	Ended.Victim = Killer;
	TestEqual(TEXT("A murderer's bounty is claimed by a kill"), Murder.ResolveKill(Ended, R, NoSeason, NotAssociated).Claims.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeOptionsPersistenceTest, "DA.Gameplay.JusticeOptions.Persistence.SitesAndLockersSurviveRestart", DAJusticeOptionsTests::OptionsFlags)
bool FDAJusticeOptionsPersistenceTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R;
	const FDAPlayerKey Lag = DAJusticeOptionsTests::Key(TEXT("Lag"));
	const FDAPlayerKey Free = DAJusticeOptionsTests::Key(TEXT("Free"));
	FDAInfamyLedger Ledger = DAJusticeOptionsTests::Wanted(Lag, EDACrimeKind::Murder, R);
	float Seconds = 0.f;
	Ledger.StartSentence(Lag, DAJusticeOptionsTests::Crown, EDASentenceKind::Prison, R, Seconds);
	Ledger.SetSentenceSite(Lag, TEXT("CrownKeep"));
	const FDALockedItem Held[] = {{TEXT("Item_Sword"), 1}, {TEXT("Item_Shiv"), 2}};
	Ledger.StoreInLocker(Lag, DAJusticeOptionsTests::Crown, TEXT("CrownKeep"), TEXT("Strict"), MakeArrayView(Held), 50.0);
	Ledger.StoreInLocker(Free, DAJusticeOptionsTests::Clan, NAME_None, TEXT("Standard"), MakeArrayView(Held), 20.0);
	Ledger.ReleaseLocker(Free, 33, 60.0);

	TArray<uint8> Bytes;
	const FDABountyPayouts Payouts;
	DAInfamyPersistence::Write(Ledger, Payouts, 100.0, Bytes);
	FDAInfamyLedger Loaded;
	FDABountyPayouts LoadedPayouts;
	FString Error;
	if (!TestTrue(TEXT("Loads"), DAInfamyPersistence::Read(DAInfamyPersistence::SectionVersion, Bytes, 100.0, Loaded, LoadedPayouts, Error)))
	{
		AddError(Error);
		return false;
	}
	const FDASentence* Sentence = Loaded.FindSentence(Lag);
	TestTrue(TEXT("The site is kept"), Sentence && Sentence->SiteId == FName(TEXT("CrownKeep")));
	const FDAGearLocker* Serving = Loaded.FindLocker(Lag);
	TestTrue(TEXT("A serving prisoner's locker is kept"), Serving && Serving->Items.Num() == 2 && Serving->Items[1].Count == 2
		&& Serving->Policy == FName(TEXT("Strict")) && Serving->ReleasedAt == 0.0 && FMath::IsNearlyEqual(Serving->TakenAt, 50.0, 0.01));
	const FDAGearLocker* Waiting = Loaded.FindLocker(Free);
	TestTrue(TEXT("A released locker keeps its fee and time"), Waiting && Waiting->Fee == 33 && FMath::IsNearlyEqual(Waiting->ReleasedAt, 60.0, 0.01));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
