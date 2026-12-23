// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DAUILoopSubsystem.h"

#include "AbilitySystemComponent.h"
#include "Components/InputComponent.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "DAUIBankPanel.h"
#include "DAUIFormat.h"
#include "DAUISubsystem.h"
#include "DAUIWidgets.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Interaction/DAInteractable.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Loop/DALoopEvents.h"
#include "Loop/DAUILoopFeed.h"
#include "Loop/DAUILoopLogic.h"
#include "Loop/DAUILoopText.h"
#include "Loot/DALooterComponent.h"

#define LOCTEXT_NAMESPACE "DAUILoopSubsystem"

namespace DAUILoopSubsystemPrivate
{
	/** The window closes once the body is this much further than the target's prompt range. */
	constexpr float CloseRangeScale = 1.6f;
}

bool UDAUILoopSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return Super::ShouldCreateSubsystem(Outer) && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

bool UDAUILoopSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDAUILoopSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAUILoopSubsystem, STATGROUP_Tickables);
}

void UDAUILoopSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	OpenStationHandle = FDALoopClientEvents::OnOpenStation().AddWeakLambda(this, [this](AActor* Target, APawn* Interactor)
	{
		HandleOpen(Target, Interactor, EDAUILoopMode::Crafting);
	});
	OpenMerchantHandle = FDALoopClientEvents::OnOpenMerchant().AddWeakLambda(this, [this](AActor* Target, APawn* Interactor)
	{
		HandleOpen(Target, Interactor, EDAUILoopMode::Merchant);
	});
	OpenLootHandle = FDALoopClientEvents::OnOpenLoot().AddWeakLambda(this, [this](AActor* Target, APawn* Interactor)
	{
		HandleOpen(Target, Interactor, EDAUILoopMode::Loot);
	});
	OpenBankHandle = FDALoopClientEvents::OnOpenBank().AddWeakLambda(this, [this](AActor* Target, APawn* Interactor)
	{
		APlayerController* PC = BoundController.Get();
		if (!Target || Target->GetWorld() != GetWorld() || !PC || !Interactor || Interactor != PC->GetPawn())
		{
			return;
		}
		if (UDAUISubsystem* MainUI = GetWorld()->GetSubsystem<UDAUISubsystem>())
		{
			MainUI->TogglePanel(UDAUIBankPanel::StaticClass());
		}
	});
}

void UDAUILoopSubsystem::Deinitialize()
{
	FDALoopClientEvents::OnOpenStation().Remove(OpenStationHandle);
	FDALoopClientEvents::OnOpenMerchant().Remove(OpenMerchantHandle);
	FDALoopClientEvents::OnOpenLoot().Remove(OpenLootHandle);
	FDALoopClientEvents::OnOpenBank().Remove(OpenBankHandle);
	ReleaseInput(false);
	UnbindPlayer();
	if (Window)
	{
		Window->RemoveFromParent();
		Window = nullptr;
	}
	if (FeedWidget)
	{
		FeedWidget->RemoveFromParent();
		FeedWidget = nullptr;
	}
	Super::Deinitialize();
}

bool UDAUILoopSubsystem::IsWindowOpen() const
{
	return Window && Window->GetMode() != EDAUILoopMode::None;
}

void UDAUILoopSubsystem::HandleOpen(AActor* Target, APawn* Interactor, EDAUILoopMode Mode)
{
	// Several PIE worlds share the event; only act for our own local player.
	APlayerController* PC = BoundController.Get();
	if (!Target || Target->GetWorld() != GetWorld() || !PC || !Interactor || Interactor != PC->GetPawn())
	{
		return;
	}
	// E on the same thing again closes it.
	if (IsWindowOpen() && Window->GetTarget() == Target)
	{
		CloseWindow();
		return;
	}
	Open(Target, Mode);
}

void UDAUILoopSubsystem::Open(AActor* Target, EDAUILoopMode Mode)
{
	APlayerController* PC = BoundController.Get();
	if (!PC || !Window)
	{
		return;
	}
	if (const UDAUISubsystem* MainUI = GetWorld()->GetSubsystem<UDAUISubsystem>(); MainUI && MainUI->IsWindowOpen())
	{
		return; // One window at a time; the character/market window wins.
	}
	Window->ShowFor(Mode, Target);
	if (!bInputTaken)
	{
		bInputTaken = true;
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
		if (!WindowInput)
		{
			WindowInput = NewObject<UInputComponent>(PC, TEXT("DALoopWindowInput"));
			WindowInput->BindKey(EKeys::Escape, IE_Pressed, this, &UDAUILoopSubsystem::CloseWindow);
		}
		PC->PushInputComponent(WindowInput);
	}
}

void UDAUILoopSubsystem::CloseWindow()
{
	if (Window)
	{
		Window->Hide();
	}
	ReleaseInput(true);
}

void UDAUILoopSubsystem::ReleaseInput(bool bRestoreGameInput)
{
	if (!bInputTaken)
	{
		return;
	}
	bInputTaken = false;
	APlayerController* PC = BoundController.Get();
	if (!PC)
	{
		return;
	}
	if (WindowInput)
	{
		PC->PopInputComponent(WindowInput);
	}
	if (bRestoreGameInput)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void UDAUILoopSubsystem::EnsureWidgets(APlayerController* PC)
{
	if (!FeedWidget)
	{
		FeedWidget = CreateWidget<UDAUILoopFeed>(PC, UDAUILoopFeed::StaticClass());
		if (FeedWidget)
		{
			FeedWidget->AddToViewport(15);
			FeedWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
	if (!Window)
	{
		Window = CreateWidget<UDAUILoopWindow>(PC, UDAUILoopWindow::StaticClass());
		if (Window)
		{
			Window->AddToViewport(45);
			Window->Hide();
		}
	}
}

void UDAUILoopSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	using namespace DAUILoopSubsystemPrivate;

	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	if (BoundController.Get() != PC)
	{
		// New controller (travel): start over with fresh widgets owned by it.
		ReleaseInput(false);
		UnbindPlayer();
		if (Window) { Window->RemoveFromParent(); Window = nullptr; }
		if (FeedWidget) { FeedWidget->RemoveFromParent(); FeedWidget = nullptr; }
		WindowInput = nullptr;
		BoundController = PC;
	}
	ADAPlayerState* PS = Cast<ADAPlayerState>(PC->PlayerState);
	if (!PS)
	{
		return;
	}
	EnsureWidgets(PC);
	if (BoundPlayer.Get() != PS)
	{
		UnbindPlayer();
		BindPlayer(PS);
	}

	// Bag changes become feed lines, at most once a tick, so a big trade is one batch of lines.
	QuietSeconds = FMath::Max(0.f, QuietSeconds - DeltaTime);
	if (bCountsDirty)
	{
		bCountsDirty = false;
		if (const UDAInventoryComponent* Inventory = PS->GetInventoryComponent())
		{
			const TMap<FName, int32> Counts = DAUILoopLogic::CountItems(Inventory->GetInventory());
			if (QuietSeconds <= 0.f)
			{
				for (const FDAUIItemDelta& Delta : DAUILoopLogic::DiffCounts(LastCounts, Counts))
				{
					Feed(FText::Format(LOCTEXT("ItemDelta", "{0}{1} {2}"), FText::FromString(Delta.Delta > 0 ? TEXT("+") : TEXT("")),
						FText::AsNumber(Delta.Delta), DAUILoopText::ItemName(this, Delta.ItemId)), Delta.Delta < 0);
				}
			}
			LastCounts = Counts;
		}
		if (Window)
		{
			Window->MarkDirty();
		}
	}

	// Death: say so once. What dropped shows as losses in the feed.
	const UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent();
	const bool bDead = ASC && ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
	if (bDead && !bWasDead)
	{
		Feed(LOCTEXT("Died", "You died. Anything you dropped lies in your remains where you fell; others may take it once your claim runs out."), true);
	}
	bWasDead = bDead;

	// Keep the window honest: close it if the thing is gone, the body walked off or died, or the main window opened.
	if (IsWindowOpen())
	{
		AActor* Target = Window->GetTarget();
		const APawn* Pawn = PC->GetPawn();
		const IDAInteractable* Interactable = Cast<IDAInteractable>(Target);
		const UDAUISubsystem* MainUI = GetWorld()->GetSubsystem<UDAUISubsystem>();
		if (MainUI && MainUI->IsWindowOpen())
		{
			Window->Hide();
			ReleaseInput(false); // The main window owns the mouse now.
		}
		else if (!IsValid(Target) || !Pawn || bDead || !Interactable
			|| FVector::Dist(Pawn->GetActorLocation(), Target->GetActorLocation()) > Interactable->GetInteractionRange() * CloseRangeScale)
		{
			CloseWindow();
		}
	}
	else if (bInputTaken)
	{
		// The window's own Close button hid it.
		ReleaseInput(true);
	}
}

void UDAUILoopSubsystem::BindPlayer(ADAPlayerState* PS)
{
	BoundPlayer = PS;
	QuietSeconds = 1.5f;
	LastCoins = -1;
	bWasDead = false;
	if (UDAInventoryComponent* Inventory = PS->GetInventoryComponent())
	{
		LastCounts = DAUILoopLogic::CountItems(Inventory->GetInventory());
		Inventory->OnSlotChanged.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleSlotChanged);
		Inventory->OnRequestRejected.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleInventoryRejected);
		Inventory->OnCraftStarted.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleCraftStarted);
		Inventory->OnCraftFinished.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleCraftFinished);
		Inventory->OnCraftQualityRolled.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleCraftQualityRolled);
	}
	if (UDAEquipmentComponent* Gear = PS->GetEquipmentComponent())
	{
		Gear->OnRepairStarted.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleRepairStarted);
		Gear->OnRepairFinished.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleRepairFinished);
		Gear->OnRepairRejected.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleRepairRejected);
	}
	if (UDAWalletComponent* Wallet = PS->GetWalletComponent())
	{
		LastCoins = Wallet->GetCoins();
		Wallet->OnCoinsChanged.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleCoinsChanged);
	}
	if (UDAInteractionComponent* Interaction = PS->GetInteractionComponent())
	{
		Interaction->OnInteractResult.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleInteractResult);
		Interaction->OnNotice.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleInteractNotice);
	}
	if (UDAShopperComponent* Shopper = PS->GetShopperComponent())
	{
		Shopper->OnTrade.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleTrade);
	}
	if (UDALooterComponent* Looter = PS->GetLooterComponent())
	{
		Looter->OnRequestRejected.AddUniqueDynamic(this, &UDAUILoopSubsystem::HandleLootRejected);
	}
}

void UDAUILoopSubsystem::UnbindPlayer()
{
	ADAPlayerState* PS = BoundPlayer.Get();
	BoundPlayer = nullptr;
	LastCounts.Reset();
	bCountsDirty = false;
	if (!PS)
	{
		return;
	}
	if (UDAInventoryComponent* Inventory = PS->GetInventoryComponent())
	{
		Inventory->OnSlotChanged.RemoveDynamic(this, &UDAUILoopSubsystem::HandleSlotChanged);
		Inventory->OnRequestRejected.RemoveDynamic(this, &UDAUILoopSubsystem::HandleInventoryRejected);
		Inventory->OnCraftStarted.RemoveDynamic(this, &UDAUILoopSubsystem::HandleCraftStarted);
		Inventory->OnCraftFinished.RemoveDynamic(this, &UDAUILoopSubsystem::HandleCraftFinished);
		Inventory->OnCraftQualityRolled.RemoveDynamic(this, &UDAUILoopSubsystem::HandleCraftQualityRolled);
	}
	if (UDAEquipmentComponent* Gear = PS->GetEquipmentComponent())
	{
		Gear->OnRepairStarted.RemoveDynamic(this, &UDAUILoopSubsystem::HandleRepairStarted);
		Gear->OnRepairFinished.RemoveDynamic(this, &UDAUILoopSubsystem::HandleRepairFinished);
		Gear->OnRepairRejected.RemoveDynamic(this, &UDAUILoopSubsystem::HandleRepairRejected);
	}
	if (UDAWalletComponent* Wallet = PS->GetWalletComponent())
	{
		Wallet->OnCoinsChanged.RemoveDynamic(this, &UDAUILoopSubsystem::HandleCoinsChanged);
	}
	if (UDAInteractionComponent* Interaction = PS->GetInteractionComponent())
	{
		Interaction->OnInteractResult.RemoveDynamic(this, &UDAUILoopSubsystem::HandleInteractResult);
		Interaction->OnNotice.RemoveDynamic(this, &UDAUILoopSubsystem::HandleInteractNotice);
	}
	if (UDAShopperComponent* Shopper = PS->GetShopperComponent())
	{
		Shopper->OnTrade.RemoveDynamic(this, &UDAUILoopSubsystem::HandleTrade);
	}
	if (UDALooterComponent* Looter = PS->GetLooterComponent())
	{
		Looter->OnRequestRejected.RemoveDynamic(this, &UDAUILoopSubsystem::HandleLootRejected);
	}
}

void UDAUILoopSubsystem::Feed(const FText& Text, bool bBad)
{
	if (FeedWidget && !Text.IsEmpty())
	{
		FeedWidget->AddLine(Text, bBad ? DAUIBuild::BadColor() : FLinearColor::White);
	}
}

void UDAUILoopSubsystem::HandleSlotChanged(int32 SlotIndex)
{
	bCountsDirty = true;
}

void UDAUILoopSubsystem::HandleInventoryRejected(EDAInventoryResult Reason)
{
	const FText Text = DAUIFormat::InventoryResult(Reason);
	Feed(Text, true);
	if (IsWindowOpen())
	{
		Window->SetFeedback(Text, true);
	}
}

void UDAUILoopSubsystem::HandleCraftStarted(FName RecipeId, float Seconds)
{
	if (FeedWidget)
	{
		FeedWidget->StartCraft(DAUILoopText::RecipeName(this, RecipeId), Seconds);
	}
	if (Window)
	{
		Window->MarkDirty();
	}
}

void UDAUILoopSubsystem::HandleCraftFinished(FName RecipeId, EDAInventoryResult Result)
{
	if (FeedWidget)
	{
		FeedWidget->StopCraft();
	}
	if (Result != EDAInventoryResult::Success)
	{
		const FText Text = FText::Format(LOCTEXT("CraftFailed", "{0} failed: {1}"), DAUILoopText::RecipeName(this, RecipeId), DAUIFormat::InventoryResult(Result));
		Feed(Text, true);
		if (IsWindowOpen())
		{
			Window->SetFeedback(Text, true);
		}
	}
	if (Window)
	{
		Window->MarkDirty();
	}
}

void UDAUILoopSubsystem::HandleRepairStarted(int32 EquipSlot, float Seconds)
{
	const ADAPlayerState* PS = BoundPlayer.Get();
	const UDAEquipmentComponent* Gear = PS ? PS->GetEquipmentComponent() : nullptr;
	if (FeedWidget && Gear)
	{
		FeedWidget->StartCraft(FText::Format(LOCTEXT("Mending", "Mending {0}"), DAUILoopText::ItemName(this, Gear->GetEquippedItem(EquipSlot))), Seconds);
	}
	if (Window)
	{
		Window->MarkDirty();
	}
}

void UDAUILoopSubsystem::HandleRepairFinished(int32 EquipSlot, EDARepairResult Result)
{
	if (FeedWidget)
	{
		FeedWidget->StopCraft();
	}
	const ADAPlayerState* PS = BoundPlayer.Get();
	const UDAEquipmentComponent* Gear = PS ? PS->GetEquipmentComponent() : nullptr;
	if (Result != EDARepairResult::Success)
	{
		HandleRepairRejected(EquipSlot, Result);
	}
	else if (Gear)
	{
		Feed(FText::Format(LOCTEXT("Mended", "{0} is as good as new."), DAUILoopText::ItemName(this, Gear->GetEquippedItem(EquipSlot))));
	}
	if (Window)
	{
		Window->MarkDirty();
	}
}

void UDAUILoopSubsystem::HandleRepairRejected(int32 EquipSlot, EDARepairResult Reason)
{
	const FText Text = DAUIFormat::RepairResult(Reason);
	Feed(Text, true);
	if (IsWindowOpen())
	{
		Window->SetFeedback(Text, true);
	}
}

void UDAUILoopSubsystem::HandleCraftQualityRolled(FName RecipeId, const FDACraftQualityRoll& Roll)
{
	const bool bCrude = Roll.Tier == EDACraftQualityTier::Crude;
	const FText Text = DAUILoopText::QualityRoll(DAUILoopText::RecipeName(this, RecipeId), Roll);
	Feed(Text, bCrude);
	if (IsWindowOpen())
	{
		Window->SetFeedback(Text, bCrude);
	}
}

void UDAUILoopSubsystem::HandleCoinsChanged(int64 NewCoins)
{
	if (LastCoins >= 0 && NewCoins != LastCoins && QuietSeconds <= 0.f)
	{
		const int64 Delta = NewCoins - LastCoins;
		Feed(FText::Format(LOCTEXT("CoinDelta", "{0}{1}"), FText::FromString(Delta > 0 ? TEXT("+") : TEXT("")), DAUIFormat::Coins(Delta)), Delta < 0);
	}
	LastCoins = NewCoins;
	if (Window)
	{
		Window->MarkDirty();
	}
}

void UDAUILoopSubsystem::HandleInteractResult(AActor* Target, EDAInteractResult Result)
{
	Feed(DAUILoopText::InteractResult(Result), true);
}

void UDAUILoopSubsystem::HandleInteractNotice(const FText& Text, bool bBad)
{
	Feed(Text, bBad);
}

void UDAUILoopSubsystem::HandleTrade(const FDAMerchantTradeReport& Report)
{
	if (Report.Result != EDAMerchantResult::Ok)
	{
		const FText Text = DAUILoopText::MerchantResult(Report.Result);
		Feed(Text, true);
		if (IsWindowOpen())
		{
			Window->SetFeedback(Text, true);
		}
	}
	if (Window)
	{
		Window->MarkDirty();
	}
}

void UDAUILoopSubsystem::HandleLootRejected(EDALootResult Reason)
{
	const FText Text = DAUILoopText::LootResult(Reason);
	Feed(Text, true);
	if (IsWindowOpen())
	{
		Window->SetFeedback(Text, true);
	}
}

#undef LOCTEXT_NAMESPACE
