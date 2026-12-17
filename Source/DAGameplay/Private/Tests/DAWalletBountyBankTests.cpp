// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/DACoinPurse.h"
#include "Economy/DAWalletBountyBank.h"
#include "Economy/DAWalletComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/StrongObjectPtr.h"

namespace DAWalletBountyBankTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** One transient actor with a wallet, keyed "Alice", plus a bank that only knows her. */
	struct FFixture
	{
		TStrongObjectPtr<AActor> Owner;
		TStrongObjectPtr<UDAWalletComponent> Wallet;
		TSharedPtr<FDAWalletBountyBank> Bank;
		FDAPlayerKey Alice{TEXT("Alice")};

		FFixture()
		{
			Owner.Reset(NewObject<AActor>(GetTransientPackage()));
			Wallet.Reset(NewObject<UDAWalletComponent>(Owner.Get()));
			UDAWalletComponent* RawWallet = Wallet.Get();
			const FDAPlayerKey Known = Alice;
			Bank = MakeShared<FDAWalletBountyBank>([RawWallet, Known](const FDAPlayerKey& Key) -> UDAWalletComponent*
			{
				return Key == Known ? RawWallet : nullptr;
			});
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWalletBountyBankGiveTakeTest, "DA.Gameplay.Infamy.WalletBank.GiveAndTake", DAWalletBountyBankTests::Flags)
bool FDAWalletBountyBankGiveTakeTest::RunTest(const FString& Parameters)
{
	DAWalletBountyBankTests::FFixture F;
	TestTrue(TEXT("Give 500"), F.Bank->GiveCoins(F.Alice, 500, EDABountyCoinReason::BountyRewardMinted));
	TestEqual(TEXT("Wallet holds 500"), F.Wallet->GetCoins(), (int64)500);
	TestEqual(TEXT("Bank reports 500"), F.Bank->GetCoins(F.Alice), (int64)500);
	TestTrue(TEXT("Take 200"), F.Bank->TakeCoins(F.Alice, 200, EDABountyCoinReason::PlayerBountyEscrow));
	TestEqual(TEXT("300 left"), F.Wallet->GetCoins(), (int64)300);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWalletBountyBankAllOrNothingTest, "DA.Gameplay.Infamy.WalletBank.AllOrNothing", DAWalletBountyBankTests::Flags)
bool FDAWalletBountyBankAllOrNothingTest::RunTest(const FString& Parameters)
{
	DAWalletBountyBankTests::FFixture F;
	F.Bank->GiveCoins(F.Alice, 100, EDABountyCoinReason::BountyRewardMinted);
	TestFalse(TEXT("Can't take more than held"), F.Bank->TakeCoins(F.Alice, 101, EDABountyCoinReason::TargetForfeit));
	TestEqual(TEXT("Nothing taken"), F.Wallet->GetCoins(), (int64)100);
	TestFalse(TEXT("Negative take refused"), F.Bank->TakeCoins(F.Alice, -5, EDABountyCoinReason::TargetForfeit));
	TestFalse(TEXT("Negative give refused"), F.Bank->GiveCoins(F.Alice, -5, EDABountyCoinReason::BountyRewardMinted));
	TestFalse(TEXT("Give past the purse cap refused"), F.Bank->GiveCoins(F.Alice, FDACoinPurse::MaxCoins, EDABountyCoinReason::BountyRewardMinted));
	TestEqual(TEXT("Still 100"), F.Wallet->GetCoins(), (int64)100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWalletBountyBankOfflineTest, "DA.Gameplay.Infamy.WalletBank.OfflinePlayersStayOwed", DAWalletBountyBankTests::Flags)
bool FDAWalletBountyBankOfflineTest::RunTest(const FString& Parameters)
{
	DAWalletBountyBankTests::FFixture F;
	const FDAPlayerKey Bob(TEXT("Bob"));
	TestFalse(TEXT("Give to offline player fails so the reward stays owed"), F.Bank->GiveCoins(Bob, 50, EDABountyCoinReason::BountyRewardMinted));
	TestFalse(TEXT("Take from offline player fails"), F.Bank->TakeCoins(Bob, 50, EDABountyCoinReason::TargetForfeit));
	TestEqual(TEXT("Offline player reports 0"), F.Bank->GetCoins(Bob), (int64)0);
	TestFalse(TEXT("Empty key is never found"), F.Bank->GiveCoins(FDAPlayerKey(), 1, EDABountyCoinReason::BountyRewardMinted));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
