// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Guilds/DAGuildTreasury.h"
#include "Persistence/DAGuildPersistence.h"
#include <limits>

namespace DAGuildPersistenceTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAGuildMember Member(const TCHAR* Key, EDAGuildRank Rank, int64 Joined)
	{
		FDAGuildMember M;
		M.Player = FDAPlayerKey(Key);
		M.Rank = Rank;
		M.JoinedAt = Joined;
		return M;
	}

	void AddGuild(FDAGuildRoster& Roster, int64 Id, const TCHAR* Name, const TCHAR* Tag, int64 Treasury, std::initializer_list<FDAGuildMember> Members)
	{
		FDAGuild G;
		G.Id = FDAGuildId(Id);
		G.Name = Name;
		G.Tag = Tag;
		G.CreatedAt = 1000 + Id;
		G.Treasury = Treasury;
		for (const FDAGuildMember& M : Members)
		{
			G.Members.Add(M);
			Roster.MemberOf.Add(M.Player, G.Id);
		}
		Roster.Guilds.Add(G.Id, G);
		Roster.NextGuildId = FMath::Max(Roster.NextGuildId, Id + 1);
	}

	/** Two guilds, an invite, a cooldown, two territories (one under an open siege) and one finished siege. */
	void MakeWorld(FDAGuildRoster& Roster, FDATerritoryMap& Map)
	{
		AddGuild(Roster, 1, TEXT("Ash Wardens"), TEXT("ASH"), 5000, {Member(TEXT("A1"), EDAGuildRank::Leader, 10), Member(TEXT("A2"), EDAGuildRank::Officer, 20)});
		AddGuild(Roster, 2, TEXT("Iron Pact"), TEXT("IRN"), 250, {Member(TEXT("B1"), EDAGuildRank::Leader, 11)});
		FDAGuildInvite Invite;
		Invite.Guild = FDAGuildId(1);
		Invite.Invitee = FDAPlayerKey(TEXT("C1"));
		Invite.InvitedBy = FDAPlayerKey(TEXT("A1"));
		Invite.ExpiresAt = 9999;
		Roster.Invites.Add(Invite);
		Roster.JoinCooldownUntil.Add(FDAPlayerKey(TEXT("D1")), 777);

		FDATerritoryState Fort;
		Fort.Definition.TerritoryId = TEXT("Fort");
		Fort.Owner = FDAGuildId(2);
		Fort.HeldSince = 100;
		Fort.ProtectedUntil = 200;
		Fort.NextUpkeepAt = 300;
		Fort.MissedUpkeep = 1;
		Fort.WindowHourOfWeek = 42;
		Fort.WindowChangedAt = 50;
		Fort.SiegeId = 3;
		Map.Territories.Add(TEXT("Fort"), Fort);
		FDATerritoryState Mill;
		Mill.Definition.TerritoryId = TEXT("Mill");
		Mill.SiegeId = 2; // points at a siege that has ended: must be dropped on save
		Map.Territories.Add(TEXT("Mill"), Mill);

		FDASiege Open;
		Open.Id = 3;
		Open.TerritoryId = TEXT("Fort");
		Open.Attacker = FDAGuildId(1);
		Open.Defender = FDAGuildId(2);
		Open.DeclaredBy = FDAPlayerKey(TEXT("A1"));
		Open.DeclaredAt = 400;
		Open.StartsAt = 500;
		Open.EndsAt = 600;
		Open.Phase = EDASiegePhase::Active;
		Open.EscrowedCost = 500;
		Open.Objectives.Add({0.25f, EDASiegeSide::Attacker});
		Open.Objectives.Add({1.f, EDASiegeSide::Defender});
		Open.AllHeldSeconds = 12.5f;
		Map.Sieges.Add(3, Open);
		FDASiege Done = Open;
		Done.Id = 2;
		Done.TerritoryId = TEXT("Mill");
		Done.Phase = EDASiegePhase::DefendersWon;
		Map.Sieges.Add(2, Done);
		Map.NextSiegeId = 4;
		Map.FailedSieges.Add({FDAGuildId(1), TEXT("Mill"), 450});
	}

	bool ReadBack(const TArray<uint8>& Bytes, FDAGuildRoster& Roster, FDATerritoryMap& Map, FString& Error)
	{
		return DAGuildPersistence::Read(DAGuildPersistence::SectionVersion, Bytes, Roster, Map, Error);
	}

	/** Wallets in a map, standing in for the player records saved in the same checkpoint. Can be told to fail. */
	class FWalletsBank : public IDAGuildCoinBank
	{
	public:
		TMap<FDAPlayerKey, int64> Wallets;
		bool bFail = false;

		virtual bool TakeFromPlayer(const FDAPlayerKey& Who, int64 Amount) override
		{
			int64* Coins = Wallets.Find(Who);
			if (bFail || !Coins || Amount <= 0 || *Coins < Amount)
			{
				return false;
			}
			*Coins -= Amount;
			return true;
		}

		virtual bool GiveToPlayer(const FDAPlayerKey& Who, int64 Amount) override
		{
			int64* Coins = Wallets.Find(Who);
			if (bFail || !Coins || Amount <= 0)
			{
				return false;
			}
			*Coins += Amount;
			return true;
		}

		int64 Total() const
		{
			int64 Sum = 0;
			for (const TPair<FDAPlayerKey, int64>& Pair : Wallets)
			{
				Sum += Pair.Value;
			}
			return Sum;
		}
	};

	int64 TotalTreasury(const FDAGuildRoster& Roster)
	{
		int64 Sum = 0;
		for (const TPair<FDAGuildId, FDAGuild>& Pair : Roster.Guilds)
		{
			Sum += Pair.Value.Treasury;
		}
		return Sum;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildPersistenceRoundTripTest, "DA.Gameplay.Persistence.Guilds.RoundTrip", DAGuildPersistenceTests::Flags)
bool FDAGuildPersistenceRoundTripTest::RunTest(const FString& Parameters)
{
	FDAGuildRoster Roster;
	FDATerritoryMap Map;
	DAGuildPersistenceTests::MakeWorld(Roster, Map);
	TArray<uint8> Bytes;
	DAGuildPersistence::Write(Roster, Map, Bytes);

	FDAGuildRoster R2;
	FDATerritoryMap M2;
	FString Error;
	TestTrue(*FString::Printf(TEXT("Reads back (%s)"), *Error), DAGuildPersistenceTests::ReadBack(Bytes, R2, M2, Error));

	TestEqual(TEXT("Two guilds"), R2.Guilds.Num(), 2);
	TestEqual(TEXT("Treasury kept"), R2.Guilds[FDAGuildId(1)].Treasury, (int64)5000);
	TestEqual(TEXT("Members kept"), R2.Guilds[FDAGuildId(1)].Members.Num(), 2);
	TestEqual(TEXT("MemberOf rebuilt"), R2.GetGuildOf(FDAPlayerKey(TEXT("B1"))).Value, (int64)2);
	TestEqual(TEXT("Next guild id kept"), R2.NextGuildId, Roster.NextGuildId);
	TestEqual(TEXT("Invite kept"), R2.Invites.Num(), 1);
	TestEqual(TEXT("Cooldown kept"), R2.JoinCooldownUntil[FDAPlayerKey(TEXT("D1"))], (int64)777);

	const FDATerritoryState& Fort = M2.Territories[TEXT("Fort")];
	TestEqual(TEXT("Owner kept"), Fort.Owner.Value, (int64)2);
	TestEqual(TEXT("Window kept"), Fort.WindowHourOfWeek, 42);
	TestEqual(TEXT("Upkeep timer kept"), Fort.NextUpkeepAt, (int64)300);
	TestEqual(TEXT("Siege link kept"), Fort.SiegeId, (int64)3);
	TestEqual(TEXT("Open siege kept"), M2.Sieges.Num(), 1);
	TestEqual(TEXT("Objective progress kept"), M2.Sieges[3].Objectives[0].Progress, 0.25f);
	TestEqual(TEXT("Objective holder kept"), (int32)M2.Sieges[3].Objectives[1].Holder, (int32)EDASiegeSide::Defender);
	TestEqual(TEXT("Siege escrow kept"), M2.Sieges[3].EscrowedCost, (int64)500);
	TestEqual(TEXT("Finished siege is not saved, and its link is dropped"), M2.Territories[TEXT("Mill")].SiegeId, (int64)0);
	TestEqual(TEXT("Failed siege kept for the cooldown"), M2.FailedSieges.Num(), 1);
	TestEqual(TEXT("Next siege id kept"), M2.NextSiegeId, (int64)4);

	TArray<uint8> Again;
	DAGuildPersistence::Write(R2, M2, Again);
	TestTrue(TEXT("Writing what was read gives the same bytes"), Again == Bytes);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildPersistenceDeterministicTest, "DA.Gameplay.Persistence.Guilds.SameDataSameBytes", DAGuildPersistenceTests::Flags)
bool FDAGuildPersistenceDeterministicTest::RunTest(const FString& Parameters)
{
	FDAGuildRoster A, B;
	FDATerritoryMap MA, MB;
	DAGuildPersistenceTests::MakeWorld(A, MA);
	DAGuildPersistenceTests::MakeWorld(B, MB);
	TArray<uint8> BytesA, BytesB;
	DAGuildPersistence::Write(A, MA, BytesA);
	DAGuildPersistence::Write(B, MB, BytesB);
	TestTrue(TEXT("Map order does not change the bytes"), BytesA == BytesB);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildPersistenceRefusesBadDataTest, "DA.Gameplay.Persistence.Guilds.RefusesBadData", DAGuildPersistenceTests::Flags)
bool FDAGuildPersistenceRefusesBadDataTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildPersistenceTests;
	FDAGuildRoster Good;
	FDATerritoryMap GoodMap;
	MakeWorld(Good, GoodMap);

	// A damaged world is refused whole, and the live data the caller holds stays exactly as it was.
	auto ExpectRefused = [this](const TCHAR* What, const TFunction<void(FDAGuildRoster&, FDATerritoryMap&)>& Damage)
	{
		FDAGuildRoster R;
		FDATerritoryMap M;
		MakeWorld(R, M);
		Damage(R, M);
		TArray<uint8> Bytes;
		DAGuildPersistence::Write(R, M, Bytes);
		FDAGuildRoster Live;
		FDATerritoryMap LiveMap;
		Live.NextGuildId = 77;
		FString Error;
		TestFalse(What, ReadBack(Bytes, Live, LiveMap, Error));
		TestFalse(*FString::Printf(TEXT("%s: gives a reason"), What), Error.IsEmpty());
		TestEqual(*FString::Printf(TEXT("%s: live data untouched"), What), Live.NextGuildId, (int64)77);
	};

	ExpectRefused(TEXT("Negative treasury"), [](FDAGuildRoster& R, FDATerritoryMap&) { R.Guilds[FDAGuildId(1)].Treasury = -1; });
	ExpectRefused(TEXT("Guild with no leader"), [](FDAGuildRoster& R, FDATerritoryMap&) { R.Guilds[FDAGuildId(2)].Members[0].Rank = EDAGuildRank::Member; });
	ExpectRefused(TEXT("Guild with two leaders"), [](FDAGuildRoster& R, FDATerritoryMap&) { R.Guilds[FDAGuildId(1)].Members[1].Rank = EDAGuildRank::Leader; });
	ExpectRefused(TEXT("Player in two guilds"), [](FDAGuildRoster& R, FDATerritoryMap&) { R.Guilds[FDAGuildId(2)].Members.Add(DAGuildPersistenceTests::Member(TEXT("A2"), EDAGuildRank::Member, 1)); });
	ExpectRefused(TEXT("Duplicate tag"), [](FDAGuildRoster& R, FDATerritoryMap&) { R.Guilds[FDAGuildId(2)].Tag = TEXT("asH"); });
	ExpectRefused(TEXT("Guild id at or above NextGuildId"), [](FDAGuildRoster& R, FDATerritoryMap&) { R.NextGuildId = 2; });
	ExpectRefused(TEXT("Invite to a missing guild"), [](FDAGuildRoster& R, FDATerritoryMap&) { R.Invites[0].Guild = FDAGuildId(9); });
	ExpectRefused(TEXT("Territory owned by a missing guild"), [](FDAGuildRoster&, FDATerritoryMap& M) { M.Territories[TEXT("Fort")].Owner = FDAGuildId(9); });
	ExpectRefused(TEXT("Window hour out of range"), [](FDAGuildRoster&, FDATerritoryMap& M) { M.Territories[TEXT("Fort")].WindowHourOfWeek = 168; });
	ExpectRefused(TEXT("Siege defender is not the owner"), [](FDAGuildRoster&, FDATerritoryMap& M) { M.Sieges[3].Defender = FDAGuildId(1); M.Sieges[3].Attacker = FDAGuildId(2); });
	ExpectRefused(TEXT("Siege ends before it starts"), [](FDAGuildRoster&, FDATerritoryMap& M) { M.Sieges[3].EndsAt = 1; });
	ExpectRefused(TEXT("Siege id at or above NextSiegeId"), [](FDAGuildRoster&, FDATerritoryMap& M) { M.NextSiegeId = 3; });
	ExpectRefused(TEXT("NaN objective progress"), [](FDAGuildRoster&, FDATerritoryMap& M) { M.Sieges[3].Objectives[0].Progress = std::numeric_limits<float>::quiet_NaN(); });

	// Damaged bytes.
	TArray<uint8> Bytes;
	DAGuildPersistence::Write(Good, GoodMap, Bytes);
	FDAGuildRoster R;
	FDATerritoryMap M;
	FString Error;
	TArray<uint8> Cut = Bytes;
	Cut.SetNum(Cut.Num() - 3);
	TestFalse(TEXT("Cut short"), ReadBack(Cut, R, M, Error));
	TArray<uint8> Long = Bytes;
	Long.Add(0);
	TestFalse(TEXT("Extra byte"), ReadBack(Long, R, M, Error));
	TestFalse(TEXT("Empty"), ReadBack(TArray<uint8>(), R, M, Error));
	TestFalse(TEXT("Unknown version"), DAGuildPersistence::Read(DAGuildPersistence::SectionVersion + 1, Bytes, R, M, Error));
	TArray<uint8> Huge = Bytes;
	for (int32 i = 8; i < 12; ++i)
	{
		Huge[i] = 0xFF; // guild count far beyond the bytes left
	}
	TestFalse(TEXT("A huge count allocates nothing and is refused"), ReadBack(Huge, R, M, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildPersistenceTreasuryTransfersTest, "DA.Gameplay.Persistence.Guilds.TreasuryAfterTransfers", DAGuildPersistenceTests::Flags)
bool FDAGuildPersistenceTreasuryTransfersTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildPersistenceTests;
	FDAGuildRules Rules;
	Rules.WithdrawRank = EDAGuildRank::Officer;
	const int64 Now = 1800000000;

	// Founded and joined through the real rules, so the save holds what a server would hold.
	FDAGuildRoster Roster;
	FDATerritoryMap Map;
	FDAGuildId Ash;
	TestEqual(TEXT("Found"), Roster.CreateGuild(FDAPlayerKey(TEXT("lead")), TEXT("Ash Wardens"), TEXT("ASH"), Now, Rules, &Ash), EDAGuildResult::Ok);
	Roster.Invite(FDAPlayerKey(TEXT("lead")), FDAPlayerKey(TEXT("off")), Now, Rules);
	Roster.AcceptInvite(FDAPlayerKey(TEXT("off")), Ash, Now, Rules);
	Roster.SetRank(FDAPlayerKey(TEXT("lead")), FDAPlayerKey(TEXT("off")), EDAGuildRank::Officer, Rules);
	Roster.Invite(FDAPlayerKey(TEXT("lead")), FDAPlayerKey(TEXT("rec")), Now, Rules);
	Roster.AcceptInvite(FDAPlayerKey(TEXT("rec")), Ash, Now, Rules);

	FWalletsBank Bank;
	Bank.Wallets.Add(FDAPlayerKey(TEXT("lead")), 1000);
	Bank.Wallets.Add(FDAPlayerKey(TEXT("off")), 500);
	Bank.Wallets.Add(FDAPlayerKey(TEXT("rec")), 250);
	const int64 Start = Bank.Total();

	TestEqual(TEXT("Leader deposits"), DAGuildTreasury::Deposit(Roster, &Bank, FDAPlayerKey(TEXT("lead")), 800), EDAGuildResult::Ok);
	TestEqual(TEXT("Recruit deposits"), DAGuildTreasury::Deposit(Roster, &Bank, FDAPlayerKey(TEXT("rec")), 250), EDAGuildResult::Ok);
	TestEqual(TEXT("Officer withdraws"), DAGuildTreasury::Withdraw(Roster, &Bank, FDAPlayerKey(TEXT("off")), 300, Rules), EDAGuildResult::Ok);
	TestEqual(TEXT("Recruit can't withdraw"), DAGuildTreasury::Withdraw(Roster, &Bank, FDAPlayerKey(TEXT("rec")), 1, Rules), EDAGuildResult::RankTooLow);

	TArray<uint8> Before;
	DAGuildPersistence::Write(Roster, Map, Before);

	// Failed transfers change nothing that is saved.
	Bank.bFail = true;
	TestEqual(TEXT("Failed deposit"), DAGuildTreasury::Deposit(Roster, &Bank, FDAPlayerKey(TEXT("off")), 100), EDAGuildResult::CoinTransferFailed);
	TestEqual(TEXT("Failed withdrawal"), DAGuildTreasury::Withdraw(Roster, &Bank, FDAPlayerKey(TEXT("lead")), 100, Rules), EDAGuildResult::CoinTransferFailed);
	Bank.bFail = false;
	TArray<uint8> After;
	DAGuildPersistence::Write(Roster, Map, After);
	TestTrue(TEXT("Failed transfers leave the saved bytes as they were"), After == Before);

	// Reload, as after a restart. Wallets are the player records from the same checkpoint.
	FDAGuildRoster Loaded;
	FDATerritoryMap LoadedMap;
	FString Error;
	TestTrue(*FString::Printf(TEXT("Reads back (%s)"), *Error), ReadBack(After, Loaded, LoadedMap, Error));
	TestEqual(TEXT("Treasury kept"), TotalTreasury(Loaded), int64(750));
	TestEqual(TEXT("Wallets plus treasury equal what players started with"), Bank.Total() + TotalTreasury(Loaded), Start);

	// The reloaded roster still knows who may do what.
	TestEqual(TEXT("Recruit still can't withdraw after reload"), DAGuildTreasury::Withdraw(Loaded, &Bank, FDAPlayerKey(TEXT("rec")), 1, Rules), EDAGuildResult::RankTooLow);
	TestEqual(TEXT("Officer still can after reload"), DAGuildTreasury::Withdraw(Loaded, &Bank, FDAPlayerKey(TEXT("off")), 750, Rules), EDAGuildResult::Ok);
	TestEqual(TEXT("Zero deposit refused after reload"), DAGuildTreasury::Deposit(Loaded, &Bank, FDAPlayerKey(TEXT("rec")), 0), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Emptied"), TotalTreasury(Loaded), int64(0));
	TestEqual(TEXT("Still nothing made or lost"), Bank.Total() + TotalTreasury(Loaded), Start);

	// The largest treasury survives a round trip.
	Loaded.FindGuild(Ash)->Treasury = MAX_int64;
	TArray<uint8> Max;
	DAGuildPersistence::Write(Loaded, LoadedMap, Max);
	FDAGuildRoster MaxLoaded;
	FDATerritoryMap MaxMap;
	TestTrue(TEXT("Largest treasury reads back"), ReadBack(Max, MaxLoaded, MaxMap, Error));
	TestEqual(TEXT("Largest treasury kept"), TotalTreasury(MaxLoaded), MAX_int64);
	TestEqual(TEXT("Full treasury refuses a deposit"), DAGuildTreasury::Deposit(MaxLoaded, &Bank, FDAPlayerKey(TEXT("lead")), 1), EDAGuildResult::InvalidAmount);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
