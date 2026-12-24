// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for saving infamy and bounties (DAInfamyPersistence): round trip with times rebased onto the new server
// clock, deterministic bytes, refusal of damaged or impossible data, and that escrowed and owed coin survive a restart.
// Run: Window > Test Automation, filter "DA.Gameplay.Persistence.Infamy", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Persistence.Infamy;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DAInfamyPersistenceTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DABountyPayouts.h"
#include "Infamy/DAInfamyLedger.h"
#include "Persistence/DAInfamyPersistence.h"

namespace DAInfamyPersistenceTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAPlayerKey Key(const TCHAR* Name)
	{
		return FDAPlayerKey(FString(Name));
	}

	FDAInfamyRules Rules()
	{
		FDAInfamyRules R;
		R.MinPlayerBounty = 10;
		R.PlayerBountyDurationSeconds = 604800.f;
		R.MaxActiveBountiesPerFunder = 5;
		return R;
	}

	/** A server 1000 seconds into its run: two records, an automatic and a player bounty, histories and an owed payment. */
	void MakeState(FDAInfamyLedger& Ledger, FDABountyPayouts& Payouts, bool bReverseOrder = false)
	{
		const FDAPlayerKey Outlaw = Key(TEXT("Outlaw"));
		const FDAPlayerKey Rogue = Key(TEXT("Rogue"));
		FDAInfamyRecord OutlawRecord;
		OutlawRecord.Infamy = 345.5f;
		OutlawRecord.SecondsUntilDecay = 1200.f;
		OutlawRecord.BountyTier = EDAInfamyTier::Notorious;
		OutlawRecord.RecentVictims = {Key(TEXT("V1")), Key(TEXT("V2"))};
		FDAInfamyRecord RogueRecord;
		RogueRecord.Infamy = 20.f;
		if (bReverseOrder)
		{
			Ledger.Records.Add(Rogue, RogueRecord);
			Ledger.Records.Add(Outlaw, OutlawRecord);
		}
		else
		{
			Ledger.Records.Add(Outlaw, OutlawRecord);
			Ledger.Records.Add(Rogue, RogueRecord);
		}
		Ledger.Board.PostOrRaiseSystemBounty(Outlaw, EDAInfamyTier::Notorious, 150, 400.0);
		Ledger.AddPlayerBounty(Key(TEXT("Funder")), Outlaw, 250, 900.0, Rules());
		FDAInfamyLedger::FKillEntry& Kill = Ledger.RecentKills.AddDefaulted_GetRef();
		Kill.Killer = Outlaw;
		Kill.Victim = Key(TEXT("V2"));
		Kill.Time = 950.0;
		FDAInfamyLedger::FClaimEntry& Claim = Ledger.RecentClaims.AddDefaulted_GetRef();
		Claim.Hunter = Key(TEXT("Hunter"));
		Claim.Target = Rogue;
		Claim.Time = 800.0;
		FDAOwedBountyPayment& Owed = Payouts.Owed.AddDefaulted_GetRef();
		Owed.Player = Key(TEXT("Hunter"));
		Owed.Amount = 75;
		Owed.Reason = EDABountyCoinReason::BountyRewardEscrow;
	}

	bool ReadBack(const TArray<uint8>& Bytes, double Now, FDAInfamyLedger& OutLedger, FDABountyPayouts& OutPayouts, FString& OutError)
	{
		return DAInfamyPersistence::Read(DAInfamyPersistence::SectionVersion, Bytes, Now, OutLedger, OutPayouts, OutError);
	}

	/** Writes a state with one thing changed and expects the read to refuse it. */
	void ExpectRefused(FAutomationTestBase& Test, const TCHAR* What, TFunctionRef<void(FDAInfamyLedger&, FDABountyPayouts&)> Break)
	{
		FDAInfamyLedger Ledger;
		FDABountyPayouts Payouts;
		MakeState(Ledger, Payouts);
		Break(Ledger, Payouts);
		TArray<uint8> Bytes;
		DAInfamyPersistence::Write(Ledger, Payouts, 1000.0, Bytes);
		FDAInfamyLedger Out;
		FDABountyPayouts OutPayouts;
		FString Error;
		Test.TestFalse(What, ReadBack(Bytes, 0.0, Out, OutPayouts, Error));
		Test.TestEqual(*FString::Printf(TEXT("%s leaves the output untouched"), What), Out.Board.Bounties.Num(), 0);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPersistenceRoundTripTest, "DA.Gameplay.Persistence.Infamy.RoundTripRebasesTimes", DAInfamyPersistenceTests::Flags)
bool FDAInfamyPersistenceRoundTripTest::RunTest(const FString& Parameters)
{
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	DAInfamyPersistenceTests::MakeState(Ledger, Payouts);
	TArray<uint8> Bytes;
	DAInfamyPersistence::Write(Ledger, Payouts, 1000.0, Bytes);

	// The new server run starts its clock at 5.
	FDAInfamyLedger L2;
	FDABountyPayouts P2;
	FString Error;
	TestTrue(*FString::Printf(TEXT("Reads back (%s)"), *Error), DAInfamyPersistenceTests::ReadBack(Bytes, 5.0, L2, P2, Error));

	const FDAInfamyRecord* Outlaw = L2.FindRecord(DAInfamyPersistenceTests::Key(TEXT("Outlaw")));
	TestNotNull(TEXT("Outlaw record"), Outlaw);
	if (Outlaw)
	{
		TestEqual(TEXT("Infamy"), Outlaw->Infamy, 345.5f);
		TestEqual(TEXT("Decay delay"), Outlaw->SecondsUntilDecay, 1200.f);
		TestEqual(TEXT("Bounty tier"), static_cast<int32>(Outlaw->BountyTier), static_cast<int32>(EDAInfamyTier::Notorious));
		TestEqual(TEXT("Victims"), Outlaw->RecentVictims.Num(), 2);
	}
	TestEqual(TEXT("Two records"), L2.Records.Num(), 2);
	TestEqual(TEXT("Next bounty id"), L2.Board.NextBountyId, Ledger.Board.NextBountyId);
	TestEqual(TEXT("Two bounties"), L2.Board.Bounties.Num(), 2);
	if (L2.Board.Bounties.Num() == 2)
	{
		const FDABounty& System = L2.Board.Bounties[0];
		const FDABounty& Player = L2.Board.Bounties[1];
		TestEqual(TEXT("System bounty first (board order kept)"), static_cast<int32>(System.Source), static_cast<int32>(EDABountySource::System));
		TestEqual(TEXT("Minted reward"), System.MintedReward, (int64)150);
		TestEqual(TEXT("System bounty never expires"), System.ExpiresAt, 0.0);
		TestEqual(TEXT("Posted 600 s before the save"), System.PostedAt, 5.0 - 600.0, 0.001);
		TestEqual(TEXT("Escrow kept"), Player.EscrowedCoins, (int64)250);
		TestTrue(TEXT("Funder kept"), Player.Funder == DAInfamyPersistenceTests::Key(TEXT("Funder")));
		// Posted at 900 with 7 days: 604700 s were left at the save, and are still left now.
		TestEqual(TEXT("Time left kept across the restart"), Player.ExpiresAt - 5.0, 604700.0, 0.001);
	}
	TestEqual(TEXT("Kill history"), L2.RecentKills.Num(), 1);
	if (L2.RecentKills.Num() == 1)
	{
		TestEqual(TEXT("Kill 50 s before the save"), L2.RecentKills[0].Time, 5.0 - 50.0, 0.001);
	}
	TestEqual(TEXT("Claim history"), L2.RecentClaims.Num(), 1);
	TestEqual(TEXT("Owed kept"), P2.GetOwedCoins(DAInfamyPersistenceTests::Key(TEXT("Hunter"))), (int64)75);
	TestEqual(TEXT("Same coins held"), DAInfamyPersistence::CoinsHeld(L2, P2), DAInfamyPersistence::CoinsHeld(Ledger, Payouts));

	// Saving the loaded state at its own "now" gives the very same bytes.
	TArray<uint8> Again;
	DAInfamyPersistence::Write(L2, P2, 5.0, Again);
	TestTrue(TEXT("Save, load, save is stable"), Again == Bytes);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPersistenceDeterministicTest, "DA.Gameplay.Persistence.Infamy.SameDataSameBytes", DAInfamyPersistenceTests::Flags)
bool FDAInfamyPersistenceDeterministicTest::RunTest(const FString& Parameters)
{
	FDAInfamyLedger A, B;
	FDABountyPayouts PA, PB;
	DAInfamyPersistenceTests::MakeState(A, PA, false);
	DAInfamyPersistenceTests::MakeState(B, PB, true);
	TArray<uint8> BytesA, BytesB;
	DAInfamyPersistence::Write(A, PA, 1000.0, BytesA);
	DAInfamyPersistence::Write(B, PB, 1000.0, BytesB);
	TestTrue(TEXT("Record insertion order doesn't change the bytes"), BytesA == BytesB);

	FDAInfamyLedger Empty;
	FDABountyPayouts NoOwed;
	TArray<uint8> EmptyBytes;
	DAInfamyPersistence::Write(Empty, NoOwed, 0.0, EmptyBytes);
	FDAInfamyLedger L;
	FDABountyPayouts P;
	FString Error;
	TestTrue(TEXT("An empty server saves and loads"), DAInfamyPersistenceTests::ReadBack(EmptyBytes, 0.0, L, P, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPersistenceRefusesBadDataTest, "DA.Gameplay.Persistence.Infamy.RefusesBadData", DAInfamyPersistenceTests::Flags)
bool FDAInfamyPersistenceRefusesBadDataTest::RunTest(const FString& Parameters)
{
	using DAInfamyPersistenceTests::ExpectRefused;
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	DAInfamyPersistenceTests::MakeState(Ledger, Payouts);
	TArray<uint8> Good;
	DAInfamyPersistence::Write(Ledger, Payouts, 1000.0, Good);

	FDAInfamyLedger Out;
	FDABountyPayouts OutPayouts;
	FString Error;
	TestFalse(TEXT("Other version refused"), DAInfamyPersistence::Read(DAInfamyPersistence::SectionVersion + 1, Good, 0.0, Out, OutPayouts, Error));
	TArray<uint8> Truncated = Good;
	Truncated.RemoveAt(Truncated.Num() - 1);
	TestFalse(TEXT("Truncated refused"), DAInfamyPersistenceTests::ReadBack(Truncated, 0.0, Out, OutPayouts, Error));
	TArray<uint8> Trailing = Good;
	Trailing.Add(0);
	TestFalse(TEXT("Trailing byte refused"), DAInfamyPersistenceTests::ReadBack(Trailing, 0.0, Out, OutPayouts, Error));
	TArray<uint8> HugeCount = Good;
	HugeCount[0] = 0xFF; HugeCount[1] = 0xFF; HugeCount[2] = 0xFF; HugeCount[3] = 0x7F;
	TestFalse(TEXT("Absurd record count refused"), DAInfamyPersistenceTests::ReadBack(HugeCount, 0.0, Out, OutPayouts, Error));
	TestEqual(TEXT("Nothing written on refusal"), Out.Records.Num(), 0);
	TestEqual(TEXT("Nothing owed on refusal"), OutPayouts.Owed.Num(), 0);

	ExpectRefused(*this, TEXT("Negative infamy"), [](FDAInfamyLedger& L, FDABountyPayouts&) { L.Records.Find(DAInfamyPersistenceTests::Key(TEXT("Rogue")))->Infamy = -1.f; });
	ExpectRefused(*this, TEXT("Empty record key"), [](FDAInfamyLedger& L, FDABountyPayouts&) { L.Records.Add(FDAPlayerKey(), FDAInfamyRecord()); });
	ExpectRefused(*this, TEXT("Player bounty with a minted reward"), [](FDAInfamyLedger& L, FDABountyPayouts&) { L.Board.Bounties[1].MintedReward = 5; });
	ExpectRefused(*this, TEXT("Player bounty without escrow"), [](FDAInfamyLedger& L, FDABountyPayouts&) { L.Board.Bounties[1].EscrowedCoins = 0; });
	ExpectRefused(*this, TEXT("Player bounty without a funder"), [](FDAInfamyLedger& L, FDABountyPayouts&) { L.Board.Bounties[1].Funder = FDAPlayerKey(); });
	ExpectRefused(*this, TEXT("Automatic bounty holding escrow"), [](FDAInfamyLedger& L, FDABountyPayouts&) { L.Board.Bounties[0].EscrowedCoins = 10; });
	ExpectRefused(*this, TEXT("Two automatic bounties on one target"), [](FDAInfamyLedger& L, FDABountyPayouts&)
	{
		FDABounty Copy = L.Board.Bounties[0];
		Copy.BountyId = L.Board.NextBountyId++;
		L.Board.Bounties.Add(Copy);
	});
	ExpectRefused(*this, TEXT("Duplicated bounty id"), [](FDAInfamyLedger& L, FDABountyPayouts&) { L.Board.Bounties[1].BountyId = L.Board.Bounties[0].BountyId; });
	ExpectRefused(*this, TEXT("Bounty id not below NextBountyId"), [](FDAInfamyLedger& L, FDABountyPayouts&) { L.Board.NextBountyId = L.Board.Bounties[1].BountyId; });
	ExpectRefused(*this, TEXT("Escrow total overflows"), [](FDAInfamyLedger& L, FDABountyPayouts&)
	{
		L.Board.Bounties[1].EscrowedCoins = MAX_int64;
		L.Board.Bounties[0].MintedReward = 10;
	});
	ExpectRefused(*this, TEXT("Zero owed payment"), [](FDAInfamyLedger&, FDABountyPayouts& P) { P.Owed[0].Amount = 0; });
	ExpectRefused(*this, TEXT("Negative owed payment"), [](FDAInfamyLedger&, FDABountyPayouts& P) { P.Owed[0].Amount = -75; });
	ExpectRefused(*this, TEXT("Owed payment to nobody"), [](FDAInfamyLedger&, FDABountyPayouts& P) { P.Owed[0].Player = FDAPlayerKey(); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPersistenceRestartTest, "DA.Gameplay.Persistence.Infamy.EscrowSurvivesRestartAndRefunds", DAInfamyPersistenceTests::Flags)
bool FDAInfamyPersistenceRestartTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DAInfamyPersistenceTests::Rules();
	const FDAPlayerKey Funder = DAInfamyPersistenceTests::Key(TEXT("Funder"));
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	// Posted at 100: due at 604900. Saved at 604000, so 900 s are left.
	Ledger.AddPlayerBounty(Funder, DAInfamyPersistenceTests::Key(TEXT("A")), 300, 100.0, R);
	// Posted long ago and already past due at the save (the server went down before the tick that refunds it).
	Ledger.AddPlayerBounty(Funder, DAInfamyPersistenceTests::Key(TEXT("B")), 40, -1000.0, R);
	TArray<uint8> Bytes;
	DAInfamyPersistence::Write(Ledger, Payouts, 604000.0, Bytes);

	// Restart: the clock starts over at 0.
	FDAInfamyLedger Loaded;
	FDABountyPayouts LoadedPayouts;
	FString Error;
	TestTrue(*FString::Printf(TEXT("Loads (%s)"), *Error), DAInfamyPersistenceTests::ReadBack(Bytes, 0.0, Loaded, LoadedPayouts, Error));
	TestEqual(TEXT("340 coins still held for the funder"), DAInfamyPersistence::CoinsHeld(Loaded, LoadedPayouts), (int64)340);

	TArray<FDABounty> Expired;
	Loaded.Expire(1.0, R, Expired);
	TestEqual(TEXT("The overdue bounty expires on the first tick"), Expired.Num(), 1);
	if (Expired.Num() == 1)
	{
		TestEqual(TEXT("Its escrow comes back"), LoadedPayouts.RefundExpired(Expired, nullptr), (int64)40);
	}
	TestEqual(TEXT("With no bank yet, the refund is kept owed"), LoadedPayouts.GetOwedCoins(Funder), (int64)40);

	Expired.Reset();
	Loaded.Expire(899.0, R, Expired);
	TestEqual(TEXT("Not yet: 900 s were left"), Expired.Num(), 0);
	Loaded.Expire(900.0, R, Expired);
	TestEqual(TEXT("Expires 900 s after the restart"), Expired.Num(), 1);
	LoadedPayouts.RefundExpired(Expired, nullptr);
	TestEqual(TEXT("Every coin owed back to the funder"), LoadedPayouts.GetOwedCoins(Funder), (int64)340);
	TestEqual(TEXT("Board empty"), Loaded.Board.Bounties.Num(), 0);
	return true;
}

namespace DAInfamyPersistenceTests
{
	/** An unseen kill at 900 that goes cold at 1500, and one that never does. */
	void AddPendingCrimes(FDAInfamyLedger& Ledger)
	{
		FDAPendingCrime& Crime = Ledger.PendingCrimes.AddDefaulted_GetRef();
		Crime.CrimeId = 4;
		Crime.Killer = Key(TEXT("Outlaw"));
		Crime.Victim = Key(TEXT("V3"));
		Crime.Infamy = 87.5f;
		Crime.Law.Region = TEXT("Region_Law");
		Crime.Law.Jurisdiction = TEXT("Faction_EmberCrown");
		Crime.CommittedAt = 900.0;
		Crime.ExpiresAt = 1500.0;
		Crime.WitnessFactId = 12;
		Crime.KillerPersonId = 34;
		FDAPendingCrime& Forever = Ledger.PendingCrimes.AddDefaulted_GetRef();
		Forever.CrimeId = 5;
		Forever.Killer = Key(TEXT("Rogue"));
		Forever.Victim = Key(TEXT("V4"));
		Forever.Infamy = 10.f;
		Forever.CommittedAt = 950.0;
		Ledger.NextCrimeId = 6;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPersistencePendingTest, "DA.Gameplay.Persistence.Infamy.PendingCrimesSurviveRestart", DAInfamyPersistenceTests::Flags)
bool FDAInfamyPersistencePendingTest::RunTest(const FString& Parameters)
{
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	DAInfamyPersistenceTests::MakeState(Ledger, Payouts);
	DAInfamyPersistenceTests::AddPendingCrimes(Ledger);
	TArray<uint8> Bytes;
	DAInfamyPersistence::Write(Ledger, Payouts, 1000.0, Bytes);

	FDAInfamyLedger Loaded;
	FDABountyPayouts LoadedPayouts;
	FString Error;
	TestTrue(TEXT("Loads"), DAInfamyPersistenceTests::ReadBack(Bytes, 5.0, Loaded, LoadedPayouts, Error));
	TestEqual(TEXT("Next crime id"), Loaded.NextCrimeId, (int64)6);
	if (!TestEqual(TEXT("Both crimes"), Loaded.PendingCrimes.Num(), 2))
	{
		return false;
	}
	const FDAPendingCrime& Crime = Loaded.PendingCrimes[0];
	TestEqual(TEXT("Id"), Crime.CrimeId, (int64)4);
	TestTrue(TEXT("Killer and victim"), Crime.Killer == DAInfamyPersistenceTests::Key(TEXT("Outlaw")) && Crime.Victim == DAInfamyPersistenceTests::Key(TEXT("V3")));
	TestEqual(TEXT("Infamy"), Crime.Infamy, 87.5f);
	TestEqual(TEXT("Region"), Crime.Law.Region, FName(TEXT("Region_Law")));
	TestEqual(TEXT("Jurisdiction"), Crime.Law.Jurisdiction, FName(TEXT("Faction_EmberCrown")));
	TestEqual(TEXT("500 s left before it goes cold"), Crime.ExpiresAt, 505.0, 0.001);
	TestEqual(TEXT("Fact handle"), Crime.WitnessFactId, (int64)12);
	TestEqual(TEXT("Person handle"), Crime.KillerPersonId, (int64)34);
	TestEqual(TEXT("The other still never expires"), Loaded.PendingCrimes[1].ExpiresAt, 0.0);

	TArray<uint8> Again;
	DAInfamyPersistence::Write(Loaded, LoadedPayouts, 5.0, Again);
	TestTrue(TEXT("Save, load, save is stable"), Again == Bytes);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPersistenceV1Test, "DA.Gameplay.Persistence.Infamy.VersionOneStillLoads", DAInfamyPersistenceTests::Flags)
bool FDAInfamyPersistenceV1Test::RunTest(const FString& Parameters)
{
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	DAInfamyPersistenceTests::MakeState(Ledger, Payouts);
	TArray<uint8> Bytes;
	DAInfamyPersistence::WriteAsVersion(Ledger, Payouts, 1000.0, 1, Bytes);

	FDAInfamyLedger Loaded;
	FDABountyPayouts LoadedPayouts;
	FString Error;
	TestTrue(TEXT("Loads"), DAInfamyPersistence::Read(1, Bytes, 5.0, Loaded, LoadedPayouts, Error));
	TestEqual(TEXT("Records kept"), Loaded.Records.Num(), 2);
	TestEqual(TEXT("Bounties kept"), Loaded.Board.Bounties.Num(), 2);
	TestEqual(TEXT("No pending crimes"), Loaded.PendingCrimes.Num(), 0);
	TestEqual(TEXT("Crime ids start at 1"), Loaded.NextCrimeId, (int64)1);
	for (const TPair<FDAPlayerKey, FDAInfamyRecord>& Pair : Loaded.Records)
	{
		TestEqual(TEXT("Old infamy counts as no one's land"), Pair.Value.GetInfamyInLand(NAME_None), Pair.Value.Infamy, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPersistenceLandsTest, "DA.Gameplay.Persistence.Infamy.LandsAndSentencesSurviveRestart", DAInfamyPersistenceTests::Flags)
bool FDAInfamyPersistenceLandsTest::RunTest(const FString& Parameters)
{
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	DAInfamyPersistenceTests::MakeState(Ledger, Payouts);
	const FName Crown(TEXT("Faction_EmberCrown"));
	const FName Clans(TEXT("Faction_Wyrdkin"));
	TArray<FDAPlayerKey> Keys;
	Ledger.Records.GetKeys(Keys);
	Keys.Sort([](const FDAPlayerKey& A, const FDAPlayerKey& B) { return A.Id < B.Id; });
	if (!TestTrue(TEXT("State has a record"), Keys.Num() > 0))
	{
		return false;
	}
	FDAInfamyRecord& Record = Ledger.Records[Keys[0]];
	Record.InfamyByLand.Reset();
	Record.InfamyByLand.Add(Crown, Record.Infamy * 0.25f);
	Record.InfamyByLand.Add(Clans, Record.Infamy * 0.75f);
	FDASentence& Sentence = Ledger.Sentences.AddDefaulted_GetRef();
	Sentence.Player = Keys[0];
	Sentence.Land = Clans;
	Sentence.Kind = EDASentenceKind::Hindered;
	Sentence.InfamyToClear = 12.5f;
	Sentence.SecondsLeft = 375.f;

	TArray<uint8> Bytes;
	DAInfamyPersistence::Write(Ledger, Payouts, 1000.0, Bytes);
	FDAInfamyLedger Loaded;
	FDABountyPayouts LoadedPayouts;
	FString Error;
	if (!TestTrue(TEXT("Loads"), DAInfamyPersistence::Read(DAInfamyPersistence::SectionVersion, Bytes, 5.0, Loaded, LoadedPayouts, Error)))
	{
		return false;
	}
	const FDAInfamyRecord* Back = Loaded.FindRecord(Keys[0]);
	if (!TestNotNull(TEXT("Record back"), Back))
	{
		return false;
	}
	TestEqual(TEXT("Crown share kept"), Back->GetInfamyInLand(Crown), Record.Infamy * 0.25f, 0.001f);
	TestEqual(TEXT("Clan share kept"), Back->GetInfamyInLand(Clans), Record.Infamy * 0.75f, 0.001f);
	const FDASentence* BackSentence = Loaded.FindSentence(Keys[0]);
	TestTrue(TEXT("Sentence kept, time left and all"), BackSentence && BackSentence->Land == Clans && BackSentence->Kind == EDASentenceKind::Hindered
		&& FMath::IsNearlyEqual(BackSentence->SecondsLeft, 375.f) && FMath::IsNearlyEqual(BackSentence->InfamyToClear, 12.5f));

	// A second sentence for the same player is refused.
	Ledger.Sentences.Add(FDASentence(Sentence));
	DAInfamyPersistence::Write(Ledger, Payouts, 1000.0, Bytes);
	TestFalse(TEXT("Two sentences for one player refused"), DAInfamyPersistence::Read(DAInfamyPersistence::SectionVersion, Bytes, 5.0, Loaded,
		LoadedPayouts, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfamyPersistenceBadCrimeTest, "DA.Gameplay.Persistence.Infamy.RefusesBadPendingCrimes", DAInfamyPersistenceTests::Flags)
bool FDAInfamyPersistenceBadCrimeTest::RunTest(const FString& Parameters)
{
	auto ExpectBad = [this](const TCHAR* What, TFunctionRef<void(FDAInfamyLedger&)> Break)
	{
		DAInfamyPersistenceTests::ExpectRefused(*this, What, [&Break](FDAInfamyLedger& L, FDABountyPayouts&)
		{
			DAInfamyPersistenceTests::AddPendingCrimes(L);
			Break(L);
		});
	};
	ExpectBad(TEXT("Crime with no killer"), [](FDAInfamyLedger& L) { L.PendingCrimes[0].Killer = FDAPlayerKey(); });
	ExpectBad(TEXT("Crime against oneself"), [](FDAInfamyLedger& L) { L.PendingCrimes[0].Victim = L.PendingCrimes[0].Killer; });
	ExpectBad(TEXT("Negative crime infamy"), [](FDAInfamyLedger& L) { L.PendingCrimes[0].Infamy = -1.f; });
	ExpectBad(TEXT("Duplicated crime id"), [](FDAInfamyLedger& L) { L.PendingCrimes[1].CrimeId = L.PendingCrimes[0].CrimeId; });
	ExpectBad(TEXT("Crime id not below NextCrimeId"), [](FDAInfamyLedger& L) { L.NextCrimeId = 5; });
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
