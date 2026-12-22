// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Bank/DABankVault.h"
#include "Components/SceneComponent.h"
#include "Economy/DACoinPurse.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace DABankTests
{
	static constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	class FBankTestCatalog : public FDAItemCatalog
	{
	public:
		FBankTestCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DABankTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		void AddItem(FName ItemId, int32 MaxStack, float Weight = 1.f)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Def->Weight = Weight;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			return nullptr;
		}

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABankTransferItemTest, "DA.Gameplay.Bank.TransferItemConservation", DABankTests::TestFlags)
bool FDABankTransferItemTest::RunTest(const FString& Parameters)
{
	DABankTests::FBankTestCatalog Catalog;
	Catalog.AddItem(TEXT("Ore_Iron"), 20, 1.f);

	FDAInventory Bag;
	Bag.Initialize(4, 100.f);
	Bag.AddItem(Catalog, TEXT("Ore_Iron"), 15);

	FDAInventory Vault;
	Vault.Initialize(1, 0.f);

	TestEqual(TEXT("Invalid count rejected"),
		UDABankComponent::TransferItem(Catalog, Bag, Vault, TEXT("Ore_Iron"), 0),
		EDAInventoryResult::InvalidCount);

	TestEqual(TEXT("Deposit 10 succeeds"),
		UDABankComponent::TransferItem(Catalog, Bag, Vault, TEXT("Ore_Iron"), 10),
		EDAInventoryResult::Success);
	TestEqual(TEXT("Bag has 5 left"), Bag.CountItem(TEXT("Ore_Iron")), 5);
	TestEqual(TEXT("Vault has 10"), Vault.CountItem(TEXT("Ore_Iron")), 10);

	TestEqual(TEXT("Withdraw 10 succeeds"),
		UDABankComponent::TransferItem(Catalog, Vault, Bag, TEXT("Ore_Iron"), 10),
		EDAInventoryResult::Success);
	TestEqual(TEXT("Bag restored to 15"), Bag.CountItem(TEXT("Ore_Iron")), 15);
	TestEqual(TEXT("Vault emptied"), Vault.CountItem(TEXT("Ore_Iron")), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABankCoinsAndReachTest, "DA.Gameplay.Bank.CoinsAndVaultReach", DABankTests::TestFlags)
bool FDABankCoinsAndReachTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("Test world created"), World);
	if (!World)
	{
		return false;
	}

	AActor* Owner = World->SpawnActor<AActor>();
	TestNotNull(TEXT("Owner actor spawned"), Owner);
	if (Owner)
	{
		USceneComponent* Root = NewObject<USceneComponent>(Owner);
		Owner->SetRootComponent(Root);
		Root->RegisterComponent();

		UDAWalletComponent* Wallet = NewObject<UDAWalletComponent>(Owner);
		Wallet->RegisterComponent();
		UDABankComponent* Bank = NewObject<UDABankComponent>(Owner);
		Bank->RegisterComponent();

		int32 BankEvents = 0;
		Bank->OnBankChanged.AddLambda([&BankEvents]() { ++BankEvents; });

		TestTrue(TEXT("Grant 500 coins"), Wallet->AddCoins(500));
		TestTrue(TEXT("Deposit 300 coins"), Bank->ServerDepositCoins(*Wallet, 300));
		TestEqual(TEXT("Wallet has 200"), Wallet->GetCoins(), 200LL);
		TestEqual(TEXT("Bank has 300"), Bank->GetStoredCoins(), 300LL);
		TestEqual(TEXT("OnBankChanged fired once"), BankEvents, 1);

		TestFalse(TEXT("Overdraft deposit rejected"), Bank->ServerDepositCoins(*Wallet, 250));
		TestTrue(TEXT("Withdraw 150 coins"), Bank->ServerWithdrawCoins(*Wallet, 150));
		TestEqual(TEXT("Wallet has 350"), Wallet->GetCoins(), 350LL);
		TestEqual(TEXT("Bank has 150"), Bank->GetStoredCoins(), 150LL);
		TestEqual(TEXT("OnBankChanged fired twice"), BankEvents, 2);

		ADABankVault* Vault = World->SpawnActor<ADABankVault>(FVector(200.f, 0.f, 0.f), FRotator::ZeroRotator);
		TestNotNull(TEXT("Vault spawned"), Vault);
		Owner->SetActorLocation(FVector::ZeroVector);
		TestNotNull(TEXT("Vault in reach at 200 cm"), ADABankVault::FindVaultInReach(*Owner, 450.f));
		Owner->SetActorLocation(FVector(1000.f, 0.f, 0.f));
		TestNull(TEXT("Vault out of reach at 1000 cm"), ADABankVault::FindVaultInReach(*Owner, 450.f));
	}

	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
