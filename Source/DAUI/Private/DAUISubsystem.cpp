// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUISubsystem.h"

#include "Components/InputComponent.h"
#include "DADialogue.h"
#include "DAQuestComponent.h"
#include "Combat/DACombatFeedbackSubsystem.h"
#include "Combat/DADeathReplayComponent.h"
#include "DAUIDamageNumbers.h"
#include "DAUIBuildMode.h"
#include "DAUIDeathReplay.h"
#include "DAUIDeathReplayLogic.h"
#include "DAUIDialogueWindow.h"
#include "DAUINameplates.h"
#include "EngineUtils.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "DAPlayerState.h"
#include "DAUI.h"
#include "DAUIHud.h"
#include "DAUIMinimap.h"
#include "DAUIMinimapSettings.h"
#include "DAUIRoot.h"
#include "DAUIUserPrefs.h"
#include "DAUISettingsPanel.h"
#include "DAUIQuestLogic.h"
#include "DAUIQuestPanel.h"
#include "DAUIMarketPanel.h"
#include "DAUIMapPanel.h"
#include "DAUIJobBoardPanel.h"
#include "DAUIHirePanel.h"
#include "DAUICharacterPanel.h"
#include "DAUIBountyPanel.h"
#include "DAUISettings.h"
#include "DAUIStallPanel.h"
#include "DAUITheme.h"
#include "DAUIWidgets.h"
#include "Guide/DAUIGuideSubsystem.h"
#include "Misc/PackageName.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Stalls/DAStallComponent.h"

bool UDAUISubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return Super::ShouldCreateSubsystem(Outer) && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

bool UDAUISubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDAUISubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAUISubsystem, STATGROUP_Tickables);
}

void UDAUISubsystem::Deinitialize()
{
	if (BuildMode)
	{
		BuildMode->Stop();
		BuildMode = nullptr;
	}
	DAUIBuild::SetTheme(nullptr);
	if (Root)
	{
		Root->RemoveFromParent();
		Root = nullptr;
	}
	if (Hud)
	{
		Hud->RemoveFromParent();
		Hud = nullptr;
	}
	if (Nameplates)
	{
		Nameplates->RemoveFromParent();
		Nameplates = nullptr;
	}
	if (DamageNumbers)
	{
		DamageNumbers->RemoveFromParent();
		DamageNumbers = nullptr;
	}
	ForgetDeathReplay();
	if (Dialogue)
	{
		Dialogue->RemoveFromParent();
		Dialogue = nullptr;
	}
	if (UDAQuestComponent* Quests = BoundQuests.Get())
	{
		Quests->OnDialogueReceived.RemoveDynamic(this, &UDAUISubsystem::HandleDialogue);
		Quests->OnBoardReceived.RemoveDynamic(this, &UDAUISubsystem::HandleBoard);
		Quests->OnQuestResult.RemoveDynamic(this, &UDAUISubsystem::HandleQuestResult);
	}
	BoundQuests = nullptr;
	BindStalls(nullptr);
	Super::Deinitialize();
}

void UDAUISubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// The pawn, controller and player state arrive at different times, and the controller can change on travel.
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	if (BoundController.Get() != PC)
	{
		if (BuildMode)
		{
			BuildMode->Stop();
		}
		if (Root)
		{
			Root->RemoveFromParent();
			Root = nullptr;
			bOpen = false;
		}
		if (Hud)
		{
			Hud->RemoveFromParent();
			Hud = nullptr;
		}
		if (Nameplates)
		{
			Nameplates->RemoveFromParent();
			Nameplates = nullptr;
		}
		if (DamageNumbers)
		{
			DamageNumbers->RemoveFromParent();
			DamageNumbers = nullptr;
		}
		ForgetDeathReplay();
		if (Dialogue)
		{
			Dialogue->NotifyHidden();
			Dialogue->RemoveFromParent();
			Dialogue = nullptr;
		}
		bDialogueOpen = false;
		if (UDAQuestComponent* Quests = BoundQuests.Get())
		{
			Quests->OnDialogueReceived.RemoveDynamic(this, &UDAUISubsystem::HandleDialogue);
			Quests->OnBoardReceived.RemoveDynamic(this, &UDAUISubsystem::HandleBoard);
			Quests->OnQuestResult.RemoveDynamic(this, &UDAUISubsystem::HandleQuestResult);
		}
		BoundQuests = nullptr;
		BindStalls(nullptr);
		BoundController = nullptr;
		bKeysBound = false;
	}
	if (!Root && Cast<ADAPlayerState>(PC->PlayerState))
	{
		TryCreate();
	}
	if (Root && BoundController.Get() == PC && PC->InputComponent && !bKeysBound)
	{
		BindKeys(PC);
	}

	if (Root && BoundController.Get() == PC)
	{
		PollHotkeys(PC);
		UpdateDeathReplay(PC);
	}
	if (IsBuilding())
	{
		BuildMode->Tick(DeltaTime, !bOpen && !bDialogueOpen && !bKeyCapture && !IsMinimapLayoutMode());
	}

	if (Hud && Hud->GetMinimap())
	{
		Hud->GetMinimap()->SetWindowOpen(bOpen);
	}
	// The quest component lives on the player state, which can replicate after the window is made.
	if (Root && !BoundQuests.IsValid())
	{
		BindQuests(PC);
	}
	if (Root && !BoundStalls.IsValid())
	{
		BindStalls(PC);
	}
	if (bDialogueOpen)
	{
		CheckDialogueRange();
	}

	// Look for something to interact with a few times a second, not every frame.
	SecondsSinceInteractScan += DeltaTime;
	if (Root && SecondsSinceInteractScan >= 0.1f)
	{
		SecondsSinceInteractScan = 0.f;
		UpdateInteraction();
	}
}

void UDAUISubsystem::UpdateInteraction()
{
	APlayerController* PC = BoundController.Get();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	AActor* Found = nullptr;
	FText Prompt;
	if (Pawn && !bOpen && !bDialogueOpen && GetWorld())
	{
		FVector Location;
		FRotator Rotation;
		PC->GetPlayerViewPoint(Location, Rotation);
		constexpr float MaxScan = 400.f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAUIInteract), false, Pawn);
		if (GetWorld()->SweepSingleByChannel(Hit, Location, Location + Rotation.Vector() * MaxScan, FQuat::Identity, ECC_Visibility,
			FCollisionShape::MakeSphere(30.f), Params))
		{
			AActor* HitActor = Hit.GetActor();
			if (const IDAInteractable* Interactable = Cast<IDAInteractable>(HitActor))
			{
				// Range is measured from the pawn, not the camera, so a far-back camera cannot extend reach.
				if (FVector::Dist(Pawn->GetActorLocation(), HitActor->GetActorLocation()) <= Interactable->GetInteractionRange())
				{
					Prompt = Interactable->GetInteractionPrompt(Pawn);
					if (!Prompt.IsEmpty())
					{
						Found = HitActor;
					}
				}
			}
		}
	}
	InteractTarget = Found;
	if (Hud)
	{
		Hud->SetInteractionPrompt(UDAUIUserPrefs::Get().GetHotkey(EDAUIHotkey::Interact).GetDisplayName(), Found ? Prompt : FText::GetEmpty());
	}
}

void UDAUISubsystem::Interact()
{
	APlayerController* PC = BoundController.Get();
	AActor* Target = InteractTarget.Get();
	if (bOpen || bDialogueOpen || !PC || !Target)
	{
		return;
	}
	if (IDAInteractable* Interactable = Cast<IDAInteractable>(Target))
	{
		Interactable->OnInteractLocal(PC->GetPawn());
	}
}

void UDAUISubsystem::Steal()
{
	APlayerController* PC = BoundController.Get();
	AActor* Target = InteractTarget.Get();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (bOpen || bDialogueOpen || !Pawn || !Target)
	{
		return;
	}
	// Intent only: the server checks range, the target and the odds.
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Pawn))
	{
		Interaction->RequestSteal(Target);
	}
}

void UDAUISubsystem::TryCreate()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	TSubclassOf<UDAUIRoot> Class = RootClass.IsNull() ? nullptr : RootClass.LoadSynchronous();
	if (!Class)
	{
		Class = UDAUIRoot::StaticClass();
	}
	// The theme is optional: a missing or unset asset leaves the plain built-in look.
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	Theme = nullptr;
	if (!Settings->Theme.IsNull() && FPackageName::DoesPackageExist(Settings->Theme.ToSoftObjectPath().GetLongPackageName()))
	{
		Theme = Settings->Theme.LoadSynchronous();
	}
	DAUIBuild::SetTheme(Theme);
	// Saved volumes apply from the first frame, not only once Settings is opened.
	DAUIAudio::Apply(this);

	Root = CreateWidget<UDAUIRoot>(PC, Class);
	if (!Root)
	{
		return;
	}
	Hud = CreateWidget<UDAUIHud>(PC, UDAUIHud::StaticClass());
	if (Hud)
	{
		Hud->AddToViewport(10);
	}
	// Names sit under the HUD so prompts and bars stay readable over a crowd.
	Nameplates = CreateWidget<UDAUINameplates>(PC, UDAUINameplates::StaticClass());
	if (Nameplates)
	{
		Nameplates->AddToViewport(5);
	}
	DamageNumbers = CreateWidget<UDAUIDamageNumbers>(PC, UDAUIDamageNumbers::StaticClass());
	if (DamageNumbers)
	{
		DamageNumbers->AddToViewport(6);
	}
	if (UDACombatFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UDACombatFeedbackSubsystem>())
	{
		Feedback->SetPlayerShakeScale(UDAUIUserPrefs::Get().bCameraShake ? 1.f : 0.f);
	}
	Root->AddToViewport(50);
	Root->SetVisibility(ESlateVisibility::Collapsed);
	BoundController = PC;
	bOpen = false;
	if (PC->InputComponent)
	{
		BindKeys(PC);
	}
}

void UDAUISubsystem::BindKeys(APlayerController* PC)
{
	bKeysBound = true;
	// Raw key bindings sit next to the Enhanced Input mapping contexts and do not change them.
	// Screen keys and interact are polled from the player's own bindings in PollHotkeys; only Escape is fixed.
	PC->InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &UDAUISubsystem::HandleEscape);

	const UDAUIMinimapSettings* Minimap = GetDefault<UDAUIMinimapSettings>();
	if (Minimap->bEnabled)
	{
		if (Minimap->ToggleKey.IsValid())
		{
			PC->InputComponent->BindKey(Minimap->ToggleKey, IE_Pressed, this, &UDAUISubsystem::HandleMinimapToggleKey);
		}
		if (Minimap->ZoomInKey.IsValid())
		{
			PC->InputComponent->BindKey(Minimap->ZoomInKey, IE_Pressed, this, &UDAUISubsystem::MinimapZoomIn);
		}
		if (Minimap->ZoomOutKey.IsValid())
		{
			PC->InputComponent->BindKey(Minimap->ZoomOutKey, IE_Pressed, this, &UDAUISubsystem::MinimapZoomOut);
		}
		PC->InputComponent->BindKey(EKeys::Add, IE_Pressed, this, &UDAUISubsystem::MinimapZoomIn);
		PC->InputComponent->BindKey(EKeys::Subtract, IE_Pressed, this, &UDAUISubsystem::MinimapZoomOut);
	}
}

void UDAUISubsystem::HandleMinimapToggleKey()
{
	UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr;
	APlayerController* PC = BoundController.Get();
	if (!Minimap || !PC)
	{
		return;
	}
	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	if (Minimap->IsInLayoutMode())
	{
		SetMinimapLayoutMode(false);
	}
	else if (bShift)
	{
		SetMinimapLayoutMode(true);
	}
	else
	{
		Minimap->ToggleVisible();
	}
}

void UDAUISubsystem::MinimapZoomIn()
{
	if (UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr)
	{
		Minimap->Zoom(-1);
	}
}

void UDAUISubsystem::MinimapZoomOut()
{
	if (UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr)
	{
		Minimap->Zoom(1);
	}
}

bool UDAUISubsystem::IsMinimapLayoutMode() const
{
	const UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr;
	return Minimap && Minimap->IsInLayoutMode();
}

void UDAUISubsystem::SetMinimapLayoutMode(bool bOn)
{
	UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr;
	APlayerController* PC = BoundController.Get();
	if (!Minimap || !PC || Minimap->IsInLayoutMode() == bOn)
	{
		return;
	}
	if (bOn && bOpen)
	{
		CloseWindow();
	}
	if (bOn && bDialogueOpen)
	{
		CloseDialogue();
	}
	Minimap->SetLayoutMode(bOn);
	if (bOn)
	{
		// The mouse is needed to drag; the game keeps its keys (the toggle key ends layout mode).
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(Minimap->TakeWidget());
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	else if (!bOpen && !bDialogueOpen)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void UDAUISubsystem::PollHotkeys(APlayerController* PC)
{
	if (bKeyCapture || IsMinimapLayoutMode())
	{
		return;
	}
	const UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	auto Pressed = [PC, &Prefs](EDAUIHotkey Which)
	{
		const FKey Key = Prefs.GetHotkey(Which);
		return Key.IsValid() && PC->WasInputKeyJustPressed(Key);
	};
	if (Pressed(EDAUIHotkey::Interact))
	{
		Interact();
		return;
	}
	if (Pressed(EDAUIHotkey::Build))
	{
		ToggleBuildMode();
		return;
	}
	// Before the hint: both use Backspace by default.
	if (DeathReplay && DeathReplay->IsShowing())
	{
		const UDAUISettings* Settings = GetDefault<UDAUISettings>();
		if (Settings->DeathReplaySkipKey.IsValid() && PC->WasInputKeyJustPressed(Settings->DeathReplaySkipKey))
		{
			DeathReplay->Stop();
			return;
		}
		if (Settings->DeathReplayAgainKey.IsValid() && PC->WasInputKeyJustPressed(Settings->DeathReplayAgainKey))
		{
			DeathReplay->Restart();
			return;
		}
	}
	if (Pressed(EDAUIHotkey::DismissHint))
	{
		if (UDAUIGuideSubsystem* Guide = GetWorld()->GetSubsystem<UDAUIGuideSubsystem>())
		{
			Guide->DismissHint();
		}
		return;
	}
	if (Pressed(EDAUIHotkey::Steal))
	{
		Steal();
		return;
	}
	const TPair<EDAUIHotkey, UClass*> Screens[] = {
		{ EDAUIHotkey::Character, UDAUICharacterPanel::StaticClass() },
		{ EDAUIHotkey::Quests, UDAUIQuestPanel::StaticClass() },
		{ EDAUIHotkey::Market, UDAUIMarketPanel::StaticClass() },
		{ EDAUIHotkey::Map, UDAUIMapPanel::StaticClass() },
		{ EDAUIHotkey::Bounties, UDAUIBountyPanel::StaticClass() },
		{ EDAUIHotkey::Hirelings, UDAUIHirePanel::StaticClass() },
	};
	for (const TPair<EDAUIHotkey, UClass*>& Screen : Screens)
	{
		if (Pressed(Screen.Key))
		{
			TogglePanel(Screen.Value);
			return;
		}
	}
}

void UDAUISubsystem::HandleEscape()
{
	if (bKeyCapture)
	{
		return; // the settings screen takes this Escape as "cancel"
	}
	if (IsMinimapLayoutMode())
	{
		SetMinimapLayoutMode(false);
		return;
	}
	if (bDialogueOpen || bOpen)
	{
		CloseWindow();
		return;
	}
	if (IsBuilding())
	{
		BuildMode->Stop();
		return;
	}
	if (DeathReplay && DeathReplay->IsShowing())
	{
		DeathReplay->Stop();
		return;
	}
	OpenPanel(UDAUISettingsPanel::StaticClass());
}

bool UDAUISubsystem::IsBuilding() const
{
	return BuildMode && BuildMode->IsOn();
}

void UDAUISubsystem::ToggleBuildMode()
{
	if (IsBuilding())
	{
		BuildMode->Stop();
		return;
	}
	if (bDialogueOpen)
	{
		CloseDialogue();
	}
	CloseWindow();
	if (!BuildMode)
	{
		BuildMode = NewObject<UDAUIBuildMode>(this);
	}
	BuildMode->Start(BoundController.Get());
}

void UDAUISubsystem::TogglePanel(const UClass* PanelClass)
{
	const int32 Index = Root ? Root->FindTabByClass(PanelClass) : INDEX_NONE;
	if (Index != INDEX_NONE)
	{
		if (bDialogueOpen)
		{
			CloseDialogue();
		}
		ToggleTab(Index);
	}
}

void UDAUISubsystem::OpenPanel(const UClass* PanelClass)
{
	const int32 Index = Root ? Root->FindTabByClass(PanelClass) : INDEX_NONE;
	if (Index != INDEX_NONE)
	{
		if (bDialogueOpen)
		{
			CloseDialogue();
		}
		OpenTab(Index);
	}
}

void UDAUISubsystem::HandleBoard(FName Region, const TArray<FDAQuestView>& Offers)
{
	UDAUIJobBoardPanel* Board = Root ? Root->FindPanel<UDAUIJobBoardPanel>() : nullptr;
	if (!Board)
	{
		return;
	}
	OpenPanel(UDAUIJobBoardPanel::StaticClass());
	Board->ReceiveBoard(Region, Offers);
}

void UDAUISubsystem::HandleQuestResult(int64 QuestId, EDAQuestResult Result)
{
	// A purse too full for the reward follows right after an arrival, and is the news that matters then.
	if (Hud && (DAUIQuestLogic::IsEscortResult(Result) || Result == EDAQuestResult::CannotPayReward))
	{
		Hud->PushToast(DAUIQuestLogic::QuestResult(Result), 5.f);
	}
}

void UDAUISubsystem::ToggleTab(int32 Index)
{
	if (!Root)
	{
		return;
	}
	if (bOpen && Root->GetCurrentTab() == Index)
	{
		CloseWindow();
		return;
	}
	OpenTab(Index);
}

void UDAUISubsystem::OpenTab(int32 Index)
{
	APlayerController* PC = BoundController.Get();
	if (!Root || !PC)
	{
		return;
	}
	SetMinimapLayoutMode(false);
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Root->ShowTab(Index);
	if (!bOpen)
	{
		bOpen = true;
		Root->PlayOpen();
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
}

void UDAUISubsystem::CloseWindow()
{
	APlayerController* PC = BoundController.Get();
	if (bDialogueOpen)
	{
		CloseDialogue();
		return;
	}
	if (!Root || !bOpen)
	{
		return;
	}
	Root->NotifyClosed();
	Root->SetVisibility(ESlateVisibility::Collapsed);
	bOpen = false;
	if (PC)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void UDAUISubsystem::BindQuests(APlayerController* PC)
{
	UDAQuestComponent* Quests = PC && PC->PlayerState ? PC->PlayerState->FindComponentByClass<UDAQuestComponent>() : nullptr;
	if (Quests)
	{
		Quests->OnDialogueReceived.AddUniqueDynamic(this, &UDAUISubsystem::HandleDialogue);
		Quests->OnBoardReceived.AddUniqueDynamic(this, &UDAUISubsystem::HandleBoard);
		Quests->OnQuestResult.AddUniqueDynamic(this, &UDAUISubsystem::HandleQuestResult);
		BoundQuests = Quests;
	}
}

void UDAUISubsystem::BindStalls(APlayerController* PC)
{
	if (UDAStallComponent* Old = BoundStalls.Get())
	{
		Old->OnOpened.RemoveDynamic(this, &UDAUISubsystem::HandleStallOpened);
	}
	UDAStallComponent* StallSide = PC && PC->PlayerState ? PC->PlayerState->FindComponentByClass<UDAStallComponent>() : nullptr;
	if (StallSide)
	{
		StallSide->OnOpened.AddUniqueDynamic(this, &UDAUISubsystem::HandleStallOpened);
	}
	BoundStalls = StallSide;
}

void UDAUISubsystem::HandleStallOpened(FName Town)
{
	if (UDAUIStallPanel* Panel = Root ? Root->FindPanel<UDAUIStallPanel>() : nullptr)
	{
		Panel->LookIn(Town);
		OpenPanel(UDAUIStallPanel::StaticClass());
	}
}

void UDAUISubsystem::UpdateDeathReplay(APlayerController* PC)
{
	if (!BoundReplays.IsValid())
	{
		const ADAPlayerState* PlayerState = PC->GetPlayerState<ADAPlayerState>();
		if (UDADeathReplayComponent* Replays = PlayerState ? PlayerState->GetDeathReplayComponent() : nullptr)
		{
			ReplayHandle = Replays->OnReplay.AddUObject(this, &UDAUISubsystem::HandleDeathReplay);
			BoundReplays = Replays;
		}
	}
	if (!bReplayWaiting)
	{
		return;
	}
	const APawn* Pawn = PC->GetPawn();
	if (GetDefault<UDAUISettings>()->bDeathReplayOnWaking && (!Pawn || Pawn == DiedAs.Get()))
	{
		return;
	}
	bReplayWaiting = false;
	if (!DeathReplay)
	{
		DeathReplay = CreateWidget<UDAUIDeathReplay>(PC, UDAUIDeathReplay::StaticClass());
		if (DeathReplay)
		{
			// Over the HUD, under any screen the player opens.
			DeathReplay->AddToViewport(40);
		}
	}
	if (DeathReplay && BoundReplays.IsValid())
	{
		DeathReplay->Play(BoundReplays->GetLastReplay());
	}
}

void UDAUISubsystem::HandleDeathReplay()
{
	const UDADeathReplayComponent* Replays = BoundReplays.Get();
	const APlayerController* PC = BoundController.Get();
	if (Replays && PC && DAUIDeathReplayLogic::IsWanted(UDAUIUserPrefs::Get().DeathReplay, Replays->GetLastReplay().bKilledByPlayer))
	{
		bReplayWaiting = true;
		DiedAs = PC->GetPawn();
	}
}

void UDAUISubsystem::ForgetDeathReplay()
{
	if (DeathReplay)
	{
		DeathReplay->RemoveFromParent();
		DeathReplay = nullptr;
	}
	if (UDADeathReplayComponent* Replays = BoundReplays.Get())
	{
		Replays->OnReplay.Remove(ReplayHandle);
	}
	BoundReplays = nullptr;
	ReplayHandle.Reset();
	bReplayWaiting = false;
}

void UDAUISubsystem::SetMenuInput(bool bMenu)
{
	APlayerController* PC = BoundController.Get();
	if (!PC)
	{
		return;
	}
	if (bMenu)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void UDAUISubsystem::HandleDialogue(const FDADialogueResult& Result)
{
	APlayerController* PC = BoundController.Get();
	if (!PC)
	{
		return;
	}
	if (bOpen)
	{
		CloseWindow();
	}
	if (!Dialogue)
	{
		Dialogue = CreateWidget<UDAUIDialogueWindow>(PC, UDAUIDialogueWindow::StaticClass());
		if (!Dialogue)
		{
			return;
		}
		Dialogue->OnCloseRequested.BindUObject(this, &UDAUISubsystem::CloseDialogue);
		Dialogue->AddToViewport(60);
	}
	DialogueNpc = nullptr;
	for (TActorIterator<ADASimulationNpc> It(GetWorld()); It; ++It)
	{
		if (It->GetNpcId() == Result.Npc)
		{
			DialogueNpc = *It;
			break;
		}
	}
	SetMinimapLayoutMode(false);
	Dialogue->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	FDADialogueResult Shown = Result;
	if (UDAUIGuideSubsystem* Guide = GetWorld()->GetSubsystem<UDAUIGuideSubsystem>())
	{
		Guide->AddDialogueHint(Shown, DialogueNpc.Get());
	}
	Dialogue->ShowDialogue(Shown);
	bDialogueOpen = true;
	if (Hud)
	{
		Hud->SetInteractionPrompt(FText::GetEmpty());
	}
	SetMenuInput(true);
}

void UDAUISubsystem::CloseDialogue()
{
	if (!bDialogueOpen)
	{
		return;
	}
	bDialogueOpen = false;
	DialogueNpc = nullptr;
	if (Dialogue)
	{
		Dialogue->NotifyHidden();
		Dialogue->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetMenuInput(false);
}

void UDAUISubsystem::CheckDialogueRange()
{
	const APlayerController* PC = BoundController.Get();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const ADASimulationNpc* Npc = DialogueNpc.Get();
	// No body here at all (talked through some other way, e.g. a board): nothing to walk away from.
	if (!Npc && DialogueNpc.IsExplicitlyNull())
	{
		return;
	}
	const float Limit = GetDefault<UDAUISettings>()->TalkWalkAwayDistance;
	if (!Pawn || !Npc || Npc->IsDead() || FVector::Dist(Pawn->GetActorLocation(), Npc->GetActorLocation()) > Limit)
	{
		CloseDialogue();
	}
}
