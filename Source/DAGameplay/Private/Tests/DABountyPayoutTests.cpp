// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for the bounty coin flow (FDABountyPayouts): escrow on post, payout on claim, refund on expiry, owed payments,
// and that no coin is ever created or lost apart from the minted reward of automatic bounties. A small in-memory bank
// stands in for the wallets (the wallet adapter itself is covered by DA.Gameplay.Infamy.WalletBank).
// Run: Window > Test Automation, filter "DA.Gameplay.Infamy.Payouts", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Infamy.Payouts;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DABountyPayoutTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DABountyPayouts.h"
#include "Infamy/DAInfamyLedger.h"

namespace DABountyPayoutTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** All-or-nothing wallets keyed by player, with offline players and a purse cap, as IDABountyCoinBank requires. */
	class FTestBank : public IDABountyCoinBank
	{
	public:
		TMap<FDAPlayerKey, int64> Wallets;
		TArray<FDAPlayerKey> Offline;
		int64 MaxCoins = 1000000;
		/** Coins created by BountyRewardMinted gives, the one faucet. */
		int64 Minted = 0;

		bool IsOnline(const FDAPlayerKey& Player) const { return Player.IsValid() && !Offline.Contains(Player); }

		int64 Held(const FDAPlayerKey& Player) const
		{
			const int64* Coins = Wallets.Find(Player);
			return Coins ? *Coins : 0;
		}

		int64 TotalInWallets() const
		{
			int64 Total = 0;
			for (const TPair<FDAPlayerKey, int64>& Pair : Wallets)
			{
				Total += Pair.Value;
			}
			return Total;
		}

		virtual int64 GetCoins(const FDAPlayerKey& Player) const override
		{
			return IsOnline(Player) ? Held(Player) : 0;
		}

		virtual bool TakeCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) override
		{
			if (Amount < 0 || !IsOnline(Player) || Held(Player) < Amount)
			{
				return false;
			}
			Wallets.FindOrAdd(Player) -= Amount;
			return true;
		}

		virtual bool GiveCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) override
		{
			if (Amount < 0 || !IsOnline(Player) || Held(Player) > MaxCoins - Amount)
			{
				return false;
			}
			Wallets.FindOrAdd(Player) += Amount;
			Minted += Reason == EDABountyCoinReason::BountyRewardMinted ? Amount : 0;
			return true;
		}
	};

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
		R.TargetForfeitBasisPoints = 1000;
		R.WantedThreshold = 100.f;
		R.NotoriousThreshold = 300.f;
		R.InfamousThreshold = 600.f;
		R.WantedBountyReward = 50;
		R.DistinctVictimsForFullReward = 1;
		R.PartialZone = FDAInfamyZoneRules(1.f, 0.f);
		R.BaseInfamyPerKill = 40.f;
		R.MaxGapMultiplier = 3.f;
		return R;
	}

	const FDAPvPSeasonModifiers NeutralSeason;
	const FDAPlayerAssociationQuery NoAssociation;

	/** Hunter (power 50) kills Target (power 10) in the borderland at Time. A strong hunter killing an outlaw gains nothing. */
	FDAKillResolution Hunt(FDAInfamyLedger& Ledger, const FDAPlayerKey& Hunter, const FDAPlayerKey& Target, double Time)
	{
		FDAKillReport Report;
		Report.Killer = Hunter;
		Report.Victim = Target;
		Report.ZoneTier = EDAZoneRiskTier::Partial;
		Report.bHasPowerGap = true;
		Report.KillerPower = 50.f;
		Report.VictimPower = 10.f;
		Report.Time = Time;
		return Ledger.ResolveKill(Report, Rules(), NeutralSeason, NoAssociation);
	}

	/** Coins in wallets + escrow on the board + owed. Must equal what players started with plus everything minted. */
	int64 CoinsInWorld(const FTestBank& Bank, const FDAInfamyLedger& Ledger, const FDABountyPayouts& Payouts)
	{
		int64 Total = Bank.TotalInWallets() + Payouts.GetTotalOwed();
		for (const FDABounty& Bounty : Ledger.Board.Bounties)
		{
			Total += Bounty.EscrowedCoins;
		}
		return Total;
	}

	int32 AsInt(EDAPostBountyResult Result)
	{
		return static_cast<int32>(Result);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABountyPayoutPostTest, "DA.Gameplay.Infamy.Payouts.PostEscrowsFromFunder", DABountyPayoutTests::Flags)
bool FDABountyPayoutPostTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DABountyPayoutTests::Rules();
	const FDAPlayerKey Funder = DABountyPayoutTests::Key(TEXT("Funder"));
	const FDAPlayerKey Target = DABountyPayoutTests::Key(TEXT("Target"));
	DABountyPayoutTests::FTestBank Bank;
	Bank.Wallets.Add(Funder, 500);
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;

	int64 BountyId = 0;
	const EDAPostBountyResult Result = Payouts.PostPlayerBounty(Ledger, &Bank, Funder, Target, 200, 100.0, R, &BountyId);
	TestEqual(TEXT("Posted"), DABountyPayoutTests::AsInt(Result), DABountyPayoutTests::AsInt(EDAPostBountyResult::Success));
	TestTrue(TEXT("Bounty id returned"), BountyId != 0);
	TestEqual(TEXT("Funder paid 200"), Bank.Held(Funder), (int64)300);
	const FDABounty* Bounty = Ledger.Board.Find(BountyId);
	TestNotNull(TEXT("Bounty on the board"), Bounty);
	if (Bounty)
	{
		TestEqual(TEXT("Board holds the 200"), Bounty->EscrowedCoins, (int64)200);
		TestTrue(TEXT("Funder recorded"), Bounty->Funder == Funder);
		TestEqual(TEXT("Expires in 7 days"), Bounty->ExpiresAt, 100.0 + 604800.0, 0.01);
	}
	TestEqual(TEXT("Coins conserved"), DABountyPayoutTests::CoinsInWorld(Bank, Ledger, Payouts), (int64)500);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABountyPayoutInsufficientTest, "DA.Gameplay.Infamy.Payouts.InsufficientFundsChangesNothing", DABountyPayoutTests::Flags)
bool FDABountyPayoutInsufficientTest::RunTest(const FString& Parameters)
{
	using DABountyPayoutTests::AsInt;
	const FDAInfamyRules R = DABountyPayoutTests::Rules();
	const FDAPlayerKey Funder = DABountyPayoutTests::Key(TEXT("Funder"));
	const FDAPlayerKey Target = DABountyPayoutTests::Key(TEXT("Target"));
	DABountyPayoutTests::FTestBank Bank;
	Bank.Wallets.Add(Funder, 50);
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;

	TestEqual(TEXT("Not enough coins"), AsInt(Payouts.PostPlayerBounty(Ledger, &Bank, Funder, Target, 51, 0.0, R)), AsInt(EDAPostBountyResult::NotEnoughCoins));
	TestEqual(TEXT("Wallet untouched"), Bank.Held(Funder), (int64)50);
	TestEqual(TEXT("Board empty"), Ledger.Board.Bounties.Num(), 0);

	TestEqual(TEXT("Below the minimum is refused before any coin moves"), AsInt(Payouts.PostPlayerBounty(Ledger, &Bank, Funder, Target, 9, 0.0, R)),
		AsInt(EDAPostBountyResult::BelowMinimum));
	TestEqual(TEXT("On yourself"), AsInt(Payouts.PostPlayerBounty(Ledger, &Bank, Funder, Funder, 20, 0.0, R)), AsInt(EDAPostBountyResult::FunderIsTarget));
	TestEqual(TEXT("No bank, no escrow"), AsInt(Payouts.PostPlayerBounty(Ledger, nullptr, Funder, Target, 20, 0.0, R)), AsInt(EDAPostBountyResult::NoCoinBank));
	Bank.Offline.Add(Funder);
	TestEqual(TEXT("Offline funder can't pay"), AsInt(Payouts.PostPlayerBounty(Ledger, &Bank, Funder, Target, 20, 0.0, R)), AsInt(EDAPostBountyResult::NotEnoughCoins));
	TestEqual(TEXT("Still 50 after every refusal"), Bank.Held(Funder), (int64)50);
	TestEqual(TEXT("Still no bounty"), Ledger.Board.Bounties.Num(), 0);
	TestEqual(TEXT("Nothing owed"), Payouts.GetTotalOwed(), (int64)0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABountyPayoutClaimTest, "DA.Gameplay.Infamy.Payouts.ClaimPaysHunterFromEscrow", DABountyPayoutTests::Flags)
bool FDABountyPayoutClaimTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DABountyPayoutTests::Rules();
	const FDAPlayerKey Funder = DABountyPayoutTests::Key(TEXT("Funder"));
	const FDAPlayerKey Target = DABountyPayoutTests::Key(TEXT("Target"));
	const FDAPlayerKey Hunter = DABountyPayoutTests::Key(TEXT("Hunter"));
	DABountyPayoutTests::FTestBank Bank;
	Bank.Wallets.Add(Funder, 500);
	Bank.Wallets.Add(Target, 300);
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	Payouts.PostPlayerBounty(Ledger, &Bank, Funder, Target, 200, 0.0, R);

	const FDAKillResolution Result = DABountyPayoutTests::Hunt(Ledger, Hunter, Target, 60.0);
	TestEqual(TEXT("One claim"), Result.Claims.Num(), 1);
	const FDABountyClaimPayout Payout = Payouts.PayClaims(Result, Target, &Bank);
	TestEqual(TEXT("One payout per claim"), Payout.EarnedPerClaim.Num(), Result.Claims.Num());
	if (Payout.EarnedPerClaim.Num() == 1)
	{
		TestEqual(TEXT("Claim reports 200 paid"), Payout.EarnedPerClaim[0], (int64)200);
	}
	TestEqual(TEXT("Hunter has the escrow"), Bank.Held(Hunter), (int64)200);
	TestEqual(TEXT("No forfeit on a player bounty"), Bank.Held(Target), (int64)300);
	// (Killing a much weaker, clean target gives the hunter infamy, so the board may now hold a bounty on the hunter.)
	TestFalse(TEXT("No bounty left on the target"), Ledger.Board.HasBountyOn(Target));
	TestEqual(TEXT("Nothing minted"), Bank.Minted, (int64)0);
	TestEqual(TEXT("Coins conserved"), DABountyPayoutTests::CoinsInWorld(Bank, Ledger, Payouts), (int64)800);

	// The funder can't collect their own bounty: the coins stay on the board.
	Payouts.PostPlayerBounty(Ledger, &Bank, Funder, Target, 100, 0.0, R);
	const FDAKillResolution Own = DABountyPayoutTests::Hunt(Ledger, Funder, Target, 4000.0);
	Payouts.PayClaims(Own, Target, &Bank);
	TestEqual(TEXT("Funder's own kill claims nothing"), Own.Claims.Num(), 0);
	TestEqual(TEXT("Escrow still on the board"), Ledger.Board.GetTotalRewardOn(Target), (int64)100);
	TestEqual(TEXT("Coins still conserved"), DABountyPayoutTests::CoinsInWorld(Bank, Ledger, Payouts), (int64)800);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABountyPayoutSystemClaimTest, "DA.Gameplay.Infamy.Payouts.AutomaticBountyMintsAndTakesForfeit", DABountyPayoutTests::Flags)
bool FDABountyPayoutSystemClaimTest::RunTest(const FString& Parameters)
{
	const FDAPlayerKey Outlaw = DABountyPayoutTests::Key(TEXT("Outlaw"));
	const FDAPlayerKey Hunter = DABountyPayoutTests::Key(TEXT("Hunter"));
	DABountyPayoutTests::FTestBank Bank;
	Bank.Wallets.Add(Outlaw, 1005);
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;

	// 50 automatic reward at Wanted (one distinct victim gives the full reward with these rules).
	Ledger.Board.PostOrRaiseSystemBounty(Outlaw, EDAInfamyTier::Wanted, 50, 0.0);
	Ledger.Records.Add(Outlaw).Infamy = 150.f;

	const FDAKillResolution Result = DABountyPayoutTests::Hunt(Ledger, Hunter, Outlaw, 10.0);
	TestEqual(TEXT("One claim"), Result.Claims.Num(), 1);
	const FDABountyClaimPayout Payout = Payouts.PayClaims(Result, Outlaw, &Bank);
	TestEqual(TEXT("10% of 1005, rounded down"), Payout.ForfeitTaken, (int64)100);
	TestEqual(TEXT("Outlaw lost the forfeit"), Bank.Held(Outlaw), (int64)905);
	TestEqual(TEXT("Hunter got minted reward + forfeit"), Bank.Held(Hunter), (int64)150);
	if (Payout.EarnedPerClaim.Num() == 1)
	{
		TestEqual(TEXT("Claim reports 150"), Payout.EarnedPerClaim[0], (int64)150);
	}
	TestEqual(TEXT("50 minted"), Bank.Minted, (int64)50);
	TestEqual(TEXT("Only the minted reward is new"), DABountyPayoutTests::CoinsInWorld(Bank, Ledger, Payouts), (int64)1005 + Bank.Minted);

	// An offline outlaw forfeits nothing (no wallet to take from) and the hunter still gets the reward.
	DABountyPayoutTests::FTestBank Bank2;
	Bank2.Wallets.Add(Outlaw, 1000);
	Bank2.Offline.Add(Outlaw);
	FDAInfamyLedger Ledger2;
	Ledger2.Board.PostOrRaiseSystemBounty(Outlaw, EDAInfamyTier::Wanted, 50, 0.0);
	Ledger2.Records.Add(Outlaw).Infamy = 150.f;
	FDABountyPayouts Payouts2;
	const FDABountyClaimPayout Payout2 = Payouts2.PayClaims(DABountyPayoutTests::Hunt(Ledger2, Hunter, Outlaw, 10.0), Outlaw, &Bank2);
	TestEqual(TEXT("No forfeit from an offline outlaw"), Payout2.ForfeitTaken, (int64)0);
	TestEqual(TEXT("Offline outlaw keeps their coins"), Bank2.Held(Outlaw), (int64)1000);
	TestEqual(TEXT("Hunter still gets the reward"), Bank2.Held(Hunter), (int64)50);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABountyPayoutRefundTest, "DA.Gameplay.Infamy.Payouts.ExpiryRefundsFunder", DABountyPayoutTests::Flags)
bool FDABountyPayoutRefundTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DABountyPayoutTests::Rules();
	const FDAPlayerKey Funder = DABountyPayoutTests::Key(TEXT("Funder"));
	DABountyPayoutTests::FTestBank Bank;
	Bank.Wallets.Add(Funder, 500);
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	Payouts.PostPlayerBounty(Ledger, &Bank, Funder, DABountyPayoutTests::Key(TEXT("A")), 100, 0.0, R);
	Payouts.PostPlayerBounty(Ledger, &Bank, Funder, DABountyPayoutTests::Key(TEXT("B")), 150, 1000.0, R);
	TestEqual(TEXT("250 escrowed"), Bank.Held(Funder), (int64)250);

	TArray<FDABounty> Expired;
	Ledger.Expire(604800.0, R, Expired);
	TestEqual(TEXT("First bounty expired"), Expired.Num(), 1);
	TestEqual(TEXT("100 refunded"), Payouts.RefundExpired(Expired, &Bank), (int64)100);
	TestEqual(TEXT("Funder has 350"), Bank.Held(Funder), (int64)350);
	TestEqual(TEXT("Second still up"), Ledger.Board.Bounties.Num(), 1);

	// An offline funder's refund is kept owed, then paid when they're back.
	Bank.Offline.Add(Funder);
	Expired.Reset();
	Ledger.Expire(605800.0, R, Expired);
	Payouts.RefundExpired(Expired, &Bank);
	TestEqual(TEXT("Refund kept owed while offline"), Payouts.GetOwedCoins(Funder), (int64)150);
	TestEqual(TEXT("Coins conserved while owed"), DABountyPayoutTests::CoinsInWorld(Bank, Ledger, Payouts), (int64)500);
	TestEqual(TEXT("Retry while offline pays nothing"), Payouts.PayOwed(&Bank), 0);
	Bank.Offline.Reset();
	TestEqual(TEXT("Retry once online pays it"), Payouts.PayOwed(&Bank), 1);
	TestEqual(TEXT("Funder whole again"), Bank.Held(Funder), (int64)500);
	TestEqual(TEXT("Nothing owed"), Payouts.GetTotalOwed(), (int64)0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABountyPayoutOwedTest, "DA.Gameplay.Infamy.Payouts.RefusedPaymentsStayOwed", DABountyPayoutTests::Flags)
bool FDABountyPayoutOwedTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R = DABountyPayoutTests::Rules();
	const FDAPlayerKey Funder = DABountyPayoutTests::Key(TEXT("Funder"));
	const FDAPlayerKey Target = DABountyPayoutTests::Key(TEXT("Target"));
	const FDAPlayerKey Hunter = DABountyPayoutTests::Key(TEXT("Hunter"));
	DABountyPayoutTests::FTestBank Bank;
	Bank.Wallets.Add(Funder, 500);
	Bank.Wallets.Add(Hunter, 0);
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	Payouts.PostPlayerBounty(Ledger, &Bank, Funder, Target, 200, 0.0, R);

	// The hunter logs out the instant they make the kill.
	Bank.Offline.Add(Hunter);
	Payouts.PayClaims(DABountyPayoutTests::Hunt(Ledger, Hunter, Target, 5.0), Target, &Bank);
	TestEqual(TEXT("Reward owed"), Payouts.GetOwedCoins(Hunter), (int64)200);
	TestEqual(TEXT("Not paid yet"), Bank.Held(Hunter), (int64)0);
	TestEqual(TEXT("Coins conserved"), DABountyPayoutTests::CoinsInWorld(Bank, Ledger, Payouts), (int64)500);

	// Back online, but the purse is nearly full: still owed, nothing half-paid.
	Bank.Offline.Reset();
	Bank.MaxCoins = 150;
	TestEqual(TEXT("Full purse refuses"), Payouts.PayOwed(&Bank), 0);
	TestEqual(TEXT("Still owed whole"), Payouts.GetOwedCoins(Hunter), (int64)200);
	Bank.MaxCoins = 1000000;
	TestEqual(TEXT("Paid once there's room"), Payouts.PayOwed(&Bank), 1);
	TestEqual(TEXT("Hunter paid"), Bank.Held(Hunter), (int64)200);
	TestEqual(TEXT("A second retry pays nothing more"), Payouts.PayOwed(&Bank), 0);
	TestEqual(TEXT("Paid exactly once"), Bank.Held(Hunter), (int64)200);

	TestFalse(TEXT("Zero is never owed"), Payouts.Pay(&Bank, Hunter, 0, EDABountyCoinReason::BountyRewardEscrow));
	TestFalse(TEXT("No key is never owed"), Payouts.Pay(&Bank, FDAPlayerKey(), 10, EDABountyCoinReason::BountyRewardEscrow));
	TestEqual(TEXT("Nothing added for those"), Payouts.Owed.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABountyPayoutBasisPointsTest, "DA.Gameplay.Infamy.Payouts.ForfeitShareNeverOverflows", DABountyPayoutTests::Flags)
bool FDABountyPayoutBasisPointsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("10% of 999"), FDABountyPayouts::ApplyBasisPoints(999, 1000), (int64)99);
	TestEqual(TEXT("Nothing from nothing"), FDABountyPayouts::ApplyBasisPoints(0, 1000), (int64)0);
	TestEqual(TEXT("Negative coins"), FDABountyPayouts::ApplyBasisPoints(-50, 1000), (int64)0);
	TestEqual(TEXT("Capped at 100%"), FDABountyPayouts::ApplyBasisPoints(500, 20000), (int64)500);
	const int64 Huge = MAX_int64;
	TestEqual(TEXT("All of int64 max without overflow"), FDABountyPayouts::ApplyBasisPoints(Huge, 10000), Huge);
	TestTrue(TEXT("Half of int64 max is about half"), FDABountyPayouts::ApplyBasisPoints(Huge, 5000) == Huge / 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
