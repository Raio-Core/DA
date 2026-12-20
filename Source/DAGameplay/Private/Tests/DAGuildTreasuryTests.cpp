// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for guild deposits and withdrawals (DAGuildTreasury): checks run before any coin moves, a failed step
// is undone, and the total of wallets plus treasury never changes. Plain data with a fake coin bank that can fail.
// Run: Window > Test Automation, filter "DA.Gameplay.Guild.TreasuryTransfer", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Guild;Quit" -unattended -nullrhi -nosound
//
// Helpers live in DAGuildTreasuryTests and are pulled in only inside each test body, so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Guilds/DAGuildTreasury.h"
#include "Math/RandomStream.h"

namespace DAGuildTreasuryTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr int64 Now = 1800000000;

	FDAPlayerKey Player(const TCHAR* Name)
	{
		return FDAPlayerKey(FString(Name));
	}

	/** Wallets in a map. A player missing from the map is offline. Each switch makes one kind of call fail. */
	class FFakeBank : public IDAGuildCoinBank
	{
	public:
		TMap<FDAPlayerKey, int64> Wallets;
		int64 Cap = 1000000;
		bool bFailTake = false;
		bool bFailGive = false;
		int32 Calls = 0;

		virtual bool TakeFromPlayer(const FDAPlayerKey& Who, int64 Amount) override
		{
			++Calls;
			int64* Coins = Wallets.Find(Who);
			if (bFailTake || !Coins || Amount <= 0 || *Coins < Amount)
			{
				return false;
			}
			*Coins -= Amount;
			return true;
		}

		virtual bool GiveToPlayer(const FDAPlayerKey& Who, int64 Amount) override
		{
			++Calls;
			int64* Coins = Wallets.Find(Who);
			if (bFailGive || !Coins || Amount <= 0 || *Coins > Cap - Amount)
			{
				return false;
			}
			*Coins += Amount;
			return true;
		}

		int64 Coins(const FDAPlayerKey& Who) const
		{
			const int64* Found = Wallets.Find(Who);
			return Found ? *Found : -1;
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

	FDAGuildRules Rules()
	{
		FDAGuildRules R;
		R.WithdrawRank = EDAGuildRank::Leader;
		return R;
	}

	/** "lead" founds [ASH] and "mem" joins as a Recruit. "out" is in no guild. All three have 1000 coins. */
	FDAGuildId MakeWorld(FDAGuildRoster& Roster, FFakeBank& Bank, const FDAGuildRules& R)
	{
		FDAGuildId Id;
		Roster.CreateGuild(Player(TEXT("lead")), TEXT("Ashen Wolves"), TEXT("ASH"), Now, R, &Id);
		Roster.Invite(Player(TEXT("lead")), Player(TEXT("mem")), Now, R);
		Roster.AcceptInvite(Player(TEXT("mem")), Id, Now, R);
		Bank.Wallets.Add(Player(TEXT("lead")), 1000);
		Bank.Wallets.Add(Player(TEXT("mem")), 1000);
		Bank.Wallets.Add(Player(TEXT("out")), 1000);
		return Id;
	}

	int64 TreasuryOf(const FDAGuildRoster& Roster, const FDAGuildId& Id)
	{
		const FDAGuild* Guild = Roster.FindGuild(Id);
		return Guild ? Guild->Treasury : -1;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildTreasuryDepositTest, "DA.Gameplay.Guild.TreasuryTransfer.Deposit", DAGuildTreasuryTests::Flags)
bool FDAGuildTreasuryDepositTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTreasuryTests;
	const FDAGuildRules R = Rules();
	FDAGuildRoster Roster;
	FFakeBank Bank;
	const FDAGuildId Id = MakeWorld(Roster, Bank, R);

	FDAGuildId Out;
	TestEqual(TEXT("A recruit may deposit"), DAGuildTreasury::Deposit(Roster, &Bank, Player(TEXT("mem")), 300, &Out), EDAGuildResult::Ok);
	TestEqual(TEXT("Reports the guild"), Out, Id);
	TestEqual(TEXT("Wallet paid"), Bank.Coins(Player(TEXT("mem"))), int64(700));
	TestEqual(TEXT("Treasury credited"), TreasuryOf(Roster, Id), int64(300));
	TestEqual(TEXT("Leader deposits the whole wallet"), DAGuildTreasury::Deposit(Roster, &Bank, Player(TEXT("lead")), 1000), EDAGuildResult::Ok);
	TestEqual(TEXT("Leader wallet empty"), Bank.Coins(Player(TEXT("lead"))), int64(0));
	TestEqual(TEXT("Treasury holds both"), TreasuryOf(Roster, Id), int64(1300));
	TestEqual(TEXT("Nothing made or lost"), Bank.Total() + TreasuryOf(Roster, Id), int64(3000));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildTreasuryDepositRefusalsTest, "DA.Gameplay.Guild.TreasuryTransfer.DepositRefusals", DAGuildTreasuryTests::Flags)
bool FDAGuildTreasuryDepositRefusalsTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTreasuryTests;
	const FDAGuildRules R = Rules();
	FDAGuildRoster Roster;
	FFakeBank Bank;
	const FDAGuildId Id = MakeWorld(Roster, Bank, R);

	// Requests that were always going to fail never reach the bank.
	TestEqual(TEXT("Zero"), DAGuildTreasury::Deposit(Roster, &Bank, Player(TEXT("mem")), 0), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Negative"), DAGuildTreasury::Deposit(Roster, &Bank, Player(TEXT("mem")), -50), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Not in a guild"), DAGuildTreasury::Deposit(Roster, &Bank, Player(TEXT("out")), 10), EDAGuildResult::NotInGuild);
	TestEqual(TEXT("No bank"), DAGuildTreasury::Deposit(Roster, nullptr, Player(TEXT("mem")), 10), EDAGuildResult::NoCoinBank);
	Roster.FindGuild(Id)->Treasury = MAX_int64 - 5;
	TestEqual(TEXT("Treasury would overflow"), DAGuildTreasury::Deposit(Roster, &Bank, Player(TEXT("mem")), 10), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Bank never asked"), Bank.Calls, 0);
	Roster.FindGuild(Id)->Treasury = 0;

	// The bank refuses: nothing changes on either side.
	TestEqual(TEXT("More than the wallet holds"), DAGuildTreasury::Deposit(Roster, &Bank, Player(TEXT("mem")), 1001), EDAGuildResult::CoinTransferFailed);
	Bank.bFailTake = true;
	TestEqual(TEXT("Bank refuses the take"), DAGuildTreasury::Deposit(Roster, &Bank, Player(TEXT("mem")), 10), EDAGuildResult::CoinTransferFailed);
	TestEqual(TEXT("Wallet untouched"), Bank.Coins(Player(TEXT("mem"))), int64(1000));
	TestEqual(TEXT("Treasury untouched"), TreasuryOf(Roster, Id), int64(0));
	TestEqual(TEXT("Nothing made or lost"), Bank.Total() + TreasuryOf(Roster, Id), int64(3000));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildTreasuryWithdrawTest, "DA.Gameplay.Guild.TreasuryTransfer.Withdraw", DAGuildTreasuryTests::Flags)
bool FDAGuildTreasuryWithdrawTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTreasuryTests;
	FDAGuildRules R = Rules();
	FDAGuildRoster Roster;
	FFakeBank Bank;
	const FDAGuildId Id = MakeWorld(Roster, Bank, R);
	Roster.FindGuild(Id)->Treasury = 500;

	TestEqual(TEXT("Leader withdraws"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("lead")), 200, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Leader paid"), Bank.Coins(Player(TEXT("lead"))), int64(1200));
	TestEqual(TEXT("Treasury debited"), TreasuryOf(Roster, Id), int64(300));
	TestEqual(TEXT("Leader empties it"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("lead")), 300, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Treasury empty"), TreasuryOf(Roster, Id), int64(0));
	TestEqual(TEXT("Nothing made or lost"), Bank.Total() + TreasuryOf(Roster, Id), int64(3500));

	// The withdraw rank comes from the rules: an officer may withdraw only once the rules say so.
	Roster.FindGuild(Id)->Treasury = 100;
	TestEqual(TEXT("Make mem an officer"), Roster.SetRank(Player(TEXT("lead")), Player(TEXT("mem")), EDAGuildRank::Officer, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Officer refused under leader-only rules"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("mem")), 50, R), EDAGuildResult::RankTooLow);
	R.WithdrawRank = EDAGuildRank::Officer;
	TestEqual(TEXT("Officer allowed under officer rules"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("mem")), 50, R), EDAGuildResult::Ok);
	TestEqual(TEXT("Officer paid"), Bank.Coins(Player(TEXT("mem"))), int64(1050));
	TestEqual(TEXT("Treasury debited"), TreasuryOf(Roster, Id), int64(50));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildTreasuryWithdrawRefusalsTest, "DA.Gameplay.Guild.TreasuryTransfer.WithdrawRefusals", DAGuildTreasuryTests::Flags)
bool FDAGuildTreasuryWithdrawRefusalsTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTreasuryTests;
	const FDAGuildRules R = Rules();
	FDAGuildRoster Roster;
	FFakeBank Bank;
	const FDAGuildId Id = MakeWorld(Roster, Bank, R);
	Roster.FindGuild(Id)->Treasury = 500;

	TestEqual(TEXT("Recruit can't withdraw"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("mem")), 10, R), EDAGuildResult::RankTooLow);
	TestEqual(TEXT("Outsider can't withdraw"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("out")), 10, R), EDAGuildResult::NotInGuild);
	TestEqual(TEXT("Zero"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("lead")), 0, R), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("Negative"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("lead")), -1, R), EDAGuildResult::InvalidAmount);
	TestEqual(TEXT("More than the treasury"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("lead")), 501, R), EDAGuildResult::NotEnoughTreasury);
	TestEqual(TEXT("No bank"), DAGuildTreasury::Withdraw(Roster, nullptr, Player(TEXT("lead")), 10, R), EDAGuildResult::NoCoinBank);
	TestEqual(TEXT("Bank never asked"), Bank.Calls, 0);
	TestEqual(TEXT("Treasury untouched by refusals"), TreasuryOf(Roster, Id), int64(500));

	// The payment fails after the debit: the treasury gets the coins back and the player gets nothing.
	Bank.bFailGive = true;
	TestEqual(TEXT("Payment refused"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("lead")), 200, R), EDAGuildResult::CoinTransferFailed);
	TestEqual(TEXT("Treasury refunded"), TreasuryOf(Roster, Id), int64(500));
	TestEqual(TEXT("Leader unpaid"), Bank.Coins(Player(TEXT("lead"))), int64(1000));
	Bank.bFailGive = false;

	// At the coin cap the wallet can't take more: same outcome.
	Bank.Cap = 1100;
	TestEqual(TEXT("Wallet would pass the cap"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("lead")), 101, R), EDAGuildResult::CoinTransferFailed);
	TestEqual(TEXT("Treasury refunded at the cap"), TreasuryOf(Roster, Id), int64(500));
	TestEqual(TEXT("Up to the cap is fine"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("lead")), 100, R), EDAGuildResult::Ok);
	Bank.Cap = 1000000;

	// Offline (no wallet to pay): refunded too.
	Bank.Wallets.Remove(Player(TEXT("lead")));
	TestEqual(TEXT("Offline leader can't be paid"), DAGuildTreasury::Withdraw(Roster, &Bank, Player(TEXT("lead")), 50, R), EDAGuildResult::CoinTransferFailed);
	TestEqual(TEXT("Treasury still whole"), TreasuryOf(Roster, Id), int64(400));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildTreasuryConservationTest, "DA.Gameplay.Guild.TreasuryTransfer.NothingMadeOrLost", DAGuildTreasuryTests::Flags)
bool FDAGuildTreasuryConservationTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildTreasuryTests;
	const FDAGuildRules R = Rules();
	FDAGuildRoster Roster;
	FFakeBank Bank;
	const FDAGuildId Id = MakeWorld(Roster, Bank, R);
	Bank.Cap = 2500;
	const int64 Start = Bank.Total() + TreasuryOf(Roster, Id);

	// Seeded, so a failure replays exactly. Random players, amounts (some silly) and bank failures.
	FRandomStream Rng(1234);
	const FDAPlayerKey Players[] = {Player(TEXT("lead")), Player(TEXT("mem")), Player(TEXT("out"))};
	int32 Ok = 0;
	for (int32 Step = 0; Step < 2000; ++Step)
	{
		Bank.bFailTake = Rng.FRand() < 0.1f;
		Bank.bFailGive = Rng.FRand() < 0.1f;
		const FDAPlayerKey& Who = Players[Rng.RandRange(0, 2)];
		const int64 Amount = Rng.RandRange(-20, 1200);
		const EDAGuildResult Result = Rng.FRand() < 0.5f
			? DAGuildTreasury::Deposit(Roster, &Bank, Who, Amount)
			: DAGuildTreasury::Withdraw(Roster, &Bank, Who, Amount, R);
		Ok += Result == EDAGuildResult::Ok ? 1 : 0;
		if (Bank.Total() + TreasuryOf(Roster, Id) != Start || TreasuryOf(Roster, Id) < 0)
		{
			AddError(FString::Printf(TEXT("Coins changed at step %d"), Step));
			return false;
		}
	}
	TestTrue(TEXT("Some transfers went through"), Ok > 100);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
