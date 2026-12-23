// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// A guild can't disband (or lose its last member) while its treasury holds coin, so coin leaves a treasury only by a
// withdrawal into a wallet and the economy's totals stay whole.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Guild.Disband;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Guilds/DAGuildRoster.h"
#include "Guilds/DAGuildTreasury.h"

namespace DAGuildDisbandTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr int64 StartTime = 1800000000;

	/** Wallets in a map; every coin that leaves one arrives in another or in the treasury. */
	class FWalletBank : public IDAGuildCoinBank
	{
	public:
		TMap<FDAPlayerKey, int64> Wallets;

		virtual bool TakeFromPlayer(const FDAPlayerKey& Who, int64 Amount) override
		{
			int64* Coins = Wallets.Find(Who);
			if (!Coins || Amount <= 0 || *Coins < Amount)
			{
				return false;
			}
			*Coins -= Amount;
			return true;
		}

		virtual bool GiveToPlayer(const FDAPlayerKey& Who, int64 Amount) override
		{
			int64* Coins = Wallets.Find(Who);
			if (!Coins || Amount <= 0)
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuildDisbandTreasuryTest, "DA.Gameplay.Guild.Disband.KeepsTreasuryCoin", DAGuildDisbandTests::Flags)
bool FDAGuildDisbandTreasuryTest::RunTest(const FString& Parameters)
{
	using namespace DAGuildDisbandTests;
	const FDAGuildRules GuildRules;
	const FDAPlayerKey Leader(TEXT("leader"));

	FDAGuildRoster Roster;
	FDAGuildId Guild;
	TestEqual(TEXT("Founded"), Roster.CreateGuild(Leader, TEXT("Ash Wardens"), TEXT("ASH"), StartTime, GuildRules, &Guild), EDAGuildResult::Ok);

	FWalletBank Bank;
	Bank.Wallets.Add(Leader, 1000);
	TestEqual(TEXT("Deposit"), DAGuildTreasury::Deposit(Roster, &Bank, Leader, 600), EDAGuildResult::Ok);
	const int64 Start = Bank.Total() + Roster.FindGuild(Guild)->Treasury;

	// With coin inside, neither way of ending the guild is allowed, and nothing changes.
	TestEqual(TEXT("Disband refused while coin is in the treasury"), Roster.Disband(Leader, StartTime, GuildRules), EDAGuildResult::TreasuryNotEmpty);
	TestEqual(TEXT("Last member can't leave while coin is in the treasury"), Roster.Leave(Leader, StartTime, GuildRules), EDAGuildResult::TreasuryNotEmpty);
	const FDAGuild* Still = Roster.FindGuild(Guild);
	if (TestNotNull(TEXT("Guild still exists"), Still))
	{
		TestEqual(TEXT("Treasury untouched"), Still->Treasury, int64(600));
		TestTrue(TEXT("Leader still in it"), Roster.GetGuildOf(Leader) == Guild);
	}
	TestEqual(TEXT("No coin made or lost"), Bank.Total() + Roster.FindGuild(Guild)->Treasury, Start);

	// Withdraw everything, then the guild can go, and every coin is back in a wallet.
	TestEqual(TEXT("Withdraw all"), DAGuildTreasury::Withdraw(Roster, &Bank, Leader, 600, GuildRules), EDAGuildResult::Ok);
	FDAGuildId Disbanded;
	TestEqual(TEXT("Empty guild disbands"), Roster.Disband(Leader, StartTime, GuildRules, &Disbanded), EDAGuildResult::Ok);
	TestTrue(TEXT("The right guild went"), Disbanded == Guild && Roster.FindGuild(Guild) == nullptr);
	TestEqual(TEXT("Every coin is in a wallet"), Bank.Total(), Start);

	// The last-member path with an empty treasury still works as before.
	FDAGuildId Second;
	Roster.CreateGuild(Leader, TEXT("Iron Pact"), TEXT("IRN"), StartTime + 100000, GuildRules, &Second);
	TestEqual(TEXT("Last member leaves an empty guild"), Roster.Leave(Leader, StartTime + 100000, GuildRules), EDAGuildResult::Ok);
	TestNull(TEXT("And it is gone"), Roster.FindGuild(Second));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
