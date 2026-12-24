// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIChatBox.h"

#include "Blueprint/WidgetTree.h"
#include "Chat/DAChatComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAPlayerState.h"
#include "DAUIChatSubsystem.h"
#include "DAUISubsystem.h"
#include "DAUIWidgets.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "DAUIChat"

namespace DAUIChatPrivate
{
	constexpr int32 TabGroup = 1;

	FText TabTitle(EDAChatTab Tab)
	{
		switch (Tab)
		{
		case EDAChatTab::Nearby: return LOCTEXT("TabNearby", "Nearby");
		case EDAChatTab::Region: return LOCTEXT("TabRegion", "Region");
		case EDAChatTab::Guild: return LOCTEXT("TabGuild", "Guild");
		case EDAChatTab::Party: return LOCTEXT("TabParty", "Party");
		case EDAChatTab::Whisper: return LOCTEXT("TabWhisper", "Whisper");
		default: return LOCTEXT("TabAll", "All");
		}
	}

	EDAChatTab TabForChannel(EDAChatChannel Channel)
	{
		switch (Channel)
		{
		case EDAChatChannel::Region: return EDAChatTab::Region;
		case EDAChatChannel::Guild: return EDAChatTab::Guild;
		case EDAChatChannel::Party: return EDAChatTab::Party;
		case EDAChatChannel::Whisper: return EDAChatTab::Whisper;
		default: return EDAChatTab::All;
		}
	}
}

UDAUIChatBox::UDAUIChatBox(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ChannelColors.Add(EDAChatChannel::Nearby, FLinearColor(0.92f, 0.92f, 0.9f));
	ChannelColors.Add(EDAChatChannel::Region, FLinearColor(0.62f, 0.85f, 1.f));
	ChannelColors.Add(EDAChatChannel::Guild, FLinearColor(0.5f, 0.9f, 0.45f));
	ChannelColors.Add(EDAChatChannel::Party, FLinearColor(0.45f, 0.7f, 1.f));
	ChannelColors.Add(EDAChatChannel::Whisper, FLinearColor(0.95f, 0.58f, 0.95f));
	ChannelColors.Add(EDAChatChannel::System, FLinearColor(1.f, 0.82f, 0.35f));
	Tabs = {EDAChatTab::All, EDAChatTab::Nearby, EDAChatTab::Region, EDAChatTab::Guild, EDAChatTab::Party, EDAChatTab::Whisper};
}

TSharedRef<SWidget> UDAUIChatBox::RebuildWidget()
{
	// A Blueprint subclass that supplies its own widget tree keeps it; the C++ layout is only built when it is empty.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UWidgetTree& Tree = *WidgetTree;
		UCanvasPanel* Canvas = Tree.ConstructWidget<UCanvasPanel>();

		Frame = Tree.ConstructWidget<UBorder>();
		DAUIBuild::StyleWindow(Frame);
		Frame->SetPadding(FMargin(6.f));

		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
		Frame->SetContent(Column);

		UHorizontalBox* TabRow = Tree.ConstructWidget<UHorizontalBox>();
		TabButtons.Reset();
		if (Tabs.IsEmpty())
		{
			Tabs.Add(EDAChatTab::All);
		}
		for (int32 Index = 0; Index < Tabs.Num(); ++Index)
		{
			UTextBlock* Label = nullptr;
			UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, DAUIChatPrivate::TabGroup, Index, Label, 56.f, 22.f);
			if (Label)
			{
				Label->SetText(DAUIChatPrivate::TabTitle(Tabs[Index]));
				Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FMath::Max(8, FontSize - 2)));
			}
			Button->OnSlotClicked.AddDynamic(this, &UDAUIChatBox::HandleTabClicked);
			TabRow->AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 2.f, 0.f));
			TabButtons.Add(Button);
		}
		Column->AddChildToVerticalBox(TabRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

		Lines = Tree.ConstructWidget<UScrollBox>();
		Lines->SetAlwaysShowScrollbar(false);
		UVerticalBoxSlot* LinesSlot = Column->AddChildToVerticalBox(Lines);
		LinesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		UHorizontalBox* InputRow = Tree.ConstructWidget<UHorizontalBox>();
		ChannelHint = DAUIBuild::Text(Tree, FText::GetEmpty(), FontSize, DAUIBuild::DimTextColor());
		UHorizontalBoxSlot* HintSlot = InputRow->AddChildToHorizontalBox(ChannelHint);
		HintSlot->SetVerticalAlignment(VAlign_Center);
		HintSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		Input = Tree.ConstructWidget<UEditableTextBox>();
		Input->SetHintText(LOCTEXT("InputHint", "Say something, or /help"));
		Input->OnTextCommitted.AddDynamic(this, &UDAUIChatBox::HandleCommitted);
		Input->OnTextChanged.AddDynamic(this, &UDAUIChatBox::HandleTextChanged);
		InputRow->AddChildToHorizontalBox(Input)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Column->AddChildToVerticalBox(InputRow)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		InputRow->SetVisibility(ESlateVisibility::Collapsed);

		UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(Frame);
		FrameSlot->SetAnchors(FAnchors(0.f, 1.f, 0.f, 1.f));
		FrameSlot->SetAlignment(FVector2D(0.f, 1.f));
		FrameSlot->SetPosition(ScreenOffset);
		FrameSlot->SetSize(BoxSize);

		Tree.RootWidget = Canvas;
		SetTab(EDAChatTab::All);
		ApplyOpacity();
	}
	return Super::RebuildWidget();
}

void UDAUIChatBox::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// The player state (and with it the chat component) can arrive or change after the widget is made.
	UDAChatComponent* Chat = FindChat();
	if (Chat != BoundChat.Get())
	{
		UnbindChat();
		BindChat(Chat);
	}
}

void UDAUIChatBox::NativeDestruct()
{
	UnbindChat();
	Super::NativeDestruct();
}

UDAChatComponent* UDAUIChatBox::FindChat() const
{
	const ADAPlayerState* State = GetOwningPlayerState<ADAPlayerState>();
	return State ? State->GetChatComponent() : nullptr;
}

void UDAUIChatBox::BindChat(UDAChatComponent* Chat)
{
	if (!Chat)
	{
		return;
	}
	BoundChat = Chat;
	Chat->OnChatMessage.AddDynamic(this, &UDAUIChatBox::HandleMessage);
	Chat->OnChatResult.AddDynamic(this, &UDAUIChatBox::HandleResult);
	// Guild refusals have no window of their own yet, so the chat box says why an action was refused.
	const ADAPlayerState* State = GetOwningPlayerState<ADAPlayerState>();
	if (UDAGuildComponent* Guild = State ? State->GetGuildComponent() : nullptr)
	{
		Guild->OnGuildResult.AddUniqueDynamic(this, &UDAUIChatBox::HandleGuildResult);
		BoundGuild = Guild;
	}
	RebuildLines();
}

void UDAUIChatBox::UnbindChat()
{
	if (UDAChatComponent* Chat = BoundChat.Get())
	{
		Chat->OnChatMessage.RemoveDynamic(this, &UDAUIChatBox::HandleMessage);
		Chat->OnChatResult.RemoveDynamic(this, &UDAUIChatBox::HandleResult);
	}
	BoundChat = nullptr;
	if (UDAGuildComponent* Guild = BoundGuild.Get())
	{
		Guild->OnGuildResult.RemoveDynamic(this, &UDAUIChatBox::HandleGuildResult);
	}
	BoundGuild = nullptr;
}

void UDAUIChatBox::OpenInput(const FString& Prefill)
{
	if (!Input)
	{
		return;
	}
	if (UWidget* Row = Input->GetParent())
	{
		Row->SetVisibility(ESlateVisibility::Visible);
	}
	Input->SetText(FText::FromString(Prefill));
	bSwallowSlash = Prefill == TEXT("/");
	const bool bWasOpen = bInputOpen;
	bInputOpen = true;
	UpdateChannelHint();
	ApplyOpacity();

	if (APlayerController* PC = GetOwningPlayer())
	{
		// Opening twice in a row (Enter, then /) must not forget what the cursor was doing before chat.
		if (!bWasOpen)
		{
			bCursorWasShown = PC->bShowMouseCursor;
		}
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(Input->TakeWidget());
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	Input->SetKeyboardFocus();
	OnInputOpened();
}

void UDAUIChatBox::CloseInput()
{
	if (!bInputOpen)
	{
		return;
	}
	bInputOpen = false;
	bSwallowSlash = false;
	if (Input)
	{
		Input->SetText(FText::GetEmpty());
		if (UWidget* Row = Input->GetParent())
		{
			Row->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	ApplyOpacity();

	// Give the game its input back, unless something under chat still wants the cursor: the main window, a
	// conversation with an NPC, or whatever had the cursor out when chat opened (minimap layout, admin panel).
	APlayerController* PC = GetOwningPlayer();
	const UDAUISubsystem* Screens = GetWorld() ? GetWorld()->GetSubsystem<UDAUISubsystem>() : nullptr;
	const bool bCursorStillWanted = bCursorWasShown || (Screens && (Screens->IsWindowOpen() || Screens->IsDialogueOpen()));
	if (PC && !bCursorStillWanted)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
	else if (PC)
	{
		// Keep the cursor, but take keyboard focus off the hidden chat line so clicks reach the window under it.
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	bCursorWasShown = false;
	OnInputClosed();
}

void UDAUIChatBox::HandleTextChanged(const FText& Text)
{
	// Opening with / types a slash; the key's own character can arrive in the box right after.
	if (bSwallowSlash)
	{
		bSwallowSlash = false;
		if (Text.ToString() == TEXT("//"))
		{
			Input->SetText(FText::FromString(TEXT("/")));
		}
	}
}

void UDAUIChatBox::HandleCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (!bInputOpen)
	{
		return;
	}
	if (CommitMethod == ETextCommit::OnEnter)
	{
		const FString Line = Text.ToString();
		CloseInput();
		Submit(Line);
		return;
	}
	// Escape, or clicking away.
	CloseInput();
}

void UDAUIChatBox::Submit(const FString& Line)
{
	UDAChatComponent* Chat = BoundChat.Get();
	const FDAChatParsedLine Parsed = DAChatCommands::ParseLine(Line, DefaultChannel, DefaultTarget, Chat ? Chat->GetLastWhisperFrom() : FString());

	switch (Parsed.Kind)
	{
	case EDAChatLineKind::Nothing:
		return;

	case EDAChatLineKind::Send:
		if (Chat)
		{
			Chat->RequestSend(Parsed.Channel, Parsed.Text, Parsed.Target);
		}
		return;

	case EDAChatLineKind::SetChannel:
		DefaultChannel = Parsed.Channel;
		DefaultTarget = Parsed.Target;
		SetTab(DAUIChatPrivate::TabForChannel(Parsed.Channel));
		// Switching channel leaves the box open so the player can type straight away.
		OpenInput(FString());
		return;

	case EDAChatLineKind::Ignore:
		if (Chat)
		{
			Chat->RequestIgnore(Parsed.Target);
		}
		return;

	case EDAChatLineKind::Unignore:
		if (Chat)
		{
			Chat->RequestUnignore(Parsed.Target);
		}
		return;

	case EDAChatLineKind::ListIgnored:
		if (Chat)
		{
			const TArray<FString>& Names = Chat->GetIgnoredNames();
			Notice(Names.IsEmpty() ? LOCTEXT("IgnoreNone", "You aren't ignoring anyone.").ToString()
								   : FText::Format(LOCTEXT("IgnoreList", "Ignoring: {0}"), FText::FromString(FString::Join(Names, TEXT(", ")))).ToString());
		}
		return;

	case EDAChatLineKind::Help:
		for (const FString& HelpLine : DAChatCommands::HelpLines())
		{
			Notice(HelpLine);
		}
		return;

	case EDAChatLineKind::Unhandled:
	{
		UDAUIChatSubsystem* ChatUI = GetWorld() ? GetWorld()->GetSubsystem<UDAUIChatSubsystem>() : nullptr;
		if (!ChatUI || !ChatUI->TryHandleSlashCommand(Parsed.Command, Parsed.Args))
		{
			Notice(FText::Format(LOCTEXT("UnknownCommand", "Unknown command /{0}. Type /help."), FText::FromString(Parsed.Command)).ToString());
		}
		return;
	}

	case EDAChatLineKind::Invalid:
		Notice(Parsed.Error.ToString());
		return;
	}
}

void UDAUIChatBox::Notice(const FString& Text)
{
	if (UDAChatComponent* Chat = BoundChat.Get())
	{
		Chat->AddLocalNotice(Text);
	}
}

void UDAUIChatBox::HandleTabClicked(UDAUISlotButton* Button)
{
	if (Button && Tabs.IsValidIndex(Button->Index))
	{
		const EDAChatTab Tab = Tabs[Button->Index];
		SetTab(Tab);
		DefaultChannel = DAChatCommands::DefaultChannelForTab(Tab);
		if (DefaultChannel != EDAChatChannel::Whisper)
		{
			DefaultTarget.Reset();
		}
		UpdateChannelHint();
	}
}

void UDAUIChatBox::SetTab(EDAChatTab Tab)
{
	CurrentTab = Tab;
	for (int32 Index = 0; Index < TabButtons.Num(); ++Index)
	{
		DAUIBuild::SetButtonColor(TabButtons[Index], Tabs.IsValidIndex(Index) && Tabs[Index] == Tab ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
	}
	RebuildLines();
	UpdateChannelHint();
}

void UDAUIChatBox::HandleMessage(const FDAChatMessage& Message)
{
	AddLine(Message);
}

void UDAUIChatBox::HandleResult(EDAChatChannel Channel, EDAChatResult Result)
{
	if (Result != EDAChatResult::Ok)
	{
		Notice(DAChatCommands::DescribeResult(Result).ToString());
	}
}

namespace DAUIChatGuildText
{
	FText Describe(EDAGuildResult Result)
	{
		switch (Result)
		{
		case EDAGuildResult::Ok: return FText::GetEmpty();
		case EDAGuildResult::InvalidPlayer: return LOCTEXT("GuildInvalidPlayer", "That player can't be found.");
		case EDAGuildResult::AlreadyInGuild: return LOCTEXT("GuildAlreadyIn", "Leave your guild first.");
		case EDAGuildResult::NotInGuild: return LOCTEXT("GuildNotIn", "You aren't in a guild.");
		case EDAGuildResult::NoSuchGuild: return LOCTEXT("GuildNoSuch", "That guild no longer exists.");
		case EDAGuildResult::NameInvalid: return LOCTEXT("GuildNameInvalid", "That guild name can't be used. Try another.");
		case EDAGuildResult::NameTaken: return LOCTEXT("GuildNameTaken", "Another guild already has that name.");
		case EDAGuildResult::TagInvalid: return LOCTEXT("GuildTagInvalid", "That guild tag can't be used. Try a short one in letters.");
		case EDAGuildResult::TagTaken: return LOCTEXT("GuildTagTaken", "Another guild already has that tag.");
		case EDAGuildResult::RankTooLow: return LOCTEXT("GuildRankTooLow", "Your guild rank is too low for that.");
		case EDAGuildResult::TargetNotInGuild: return LOCTEXT("GuildTargetNotIn", "They aren't in your guild.");
		case EDAGuildResult::TargetOutranks: return LOCTEXT("GuildTargetOutranks", "They rank too high for you to do that.");
		case EDAGuildResult::GuildFull: return LOCTEXT("GuildFull", "The guild is full.");
		case EDAGuildResult::NoInvite: return LOCTEXT("GuildNoInvite", "You have no invite from that guild.");
		case EDAGuildResult::InviteExpired: return LOCTEXT("GuildInviteExpired", "That guild invite has run out.");
		case EDAGuildResult::AlreadyInvited: return LOCTEXT("GuildAlreadyInvited", "They already have an invite from your guild.");
		case EDAGuildResult::TooManyInvites: return LOCTEXT("GuildTooManyInvites", "They have too many guild invites waiting.");
		case EDAGuildResult::JoinCooldown: return LOCTEXT("GuildJoinCooldown", "You left a guild recently. Wait a while before joining another.");
		case EDAGuildResult::LeaderMustTransfer: return LOCTEXT("GuildLeaderMustTransfer", "Hand the leadership to someone else before you leave.");
		case EDAGuildResult::InvalidRank: return LOCTEXT("GuildInvalidRank", "That rank can't be given.");
		case EDAGuildResult::InvalidAmount: return LOCTEXT("GuildInvalidAmount", "That amount can't be moved.");
		case EDAGuildResult::NotEnoughTreasury: return LOCTEXT("GuildNotEnoughTreasury", "The guild treasury doesn't hold that much.");
		case EDAGuildResult::NoCoinBank: return LOCTEXT("GuildNoCoinBank", "The guild treasury is closed on this server.");
		case EDAGuildResult::CoinTransferFailed: return LOCTEXT("GuildCoinTransferFailed", "The coin couldn't be moved. Nothing changed.");
		case EDAGuildResult::SiegeLocked: return LOCTEXT("GuildSiegeLocked", "Not while your guild is in a siege.");
		case EDAGuildResult::RateLimited: return LOCTEXT("GuildRateLimited", "Slow down a moment.");
		case EDAGuildResult::SaveNotReady: return LOCTEXT("GuildSaveNotReady", "Your character isn't saved yet, so no coin can move. Try again shortly.");
		case EDAGuildResult::TreasuryNotEmpty: return LOCTEXT("GuildTreasuryNotEmpty", "The guild treasury still holds coin. Withdraw it before the guild can disband.");
		default: return LOCTEXT("GuildRefused", "The server refused that guild action.");
		}
	}
}

void UDAUIChatBox::HandleGuildResult(EDAGuildAction Action, EDAGuildResult Result)
{
	if (Result != EDAGuildResult::Ok)
	{
		Notice(DAUIChatGuildText::Describe(Result).ToString());
	}
}

void UDAUIChatBox::RebuildLines()
{
	if (!Lines)
	{
		return;
	}
	Lines->ClearChildren();
	if (const UDAChatComponent* Chat = BoundChat.Get())
	{
		const TArray<FDAChatMessage>& History = Chat->GetHistory();
		for (const FDAChatMessage& Message : History)
		{
			AddLine(Message);
		}
	}
	Lines->ScrollToEnd();
}

void UDAUIChatBox::AddLine(const FDAChatMessage& Message)
{
	if (!Lines || !WidgetTree || !DAChatCommands::ShowsInTab(Message.Channel, CurrentTab))
	{
		return;
	}
	// Only follow new lines when the player is already at the bottom, so reading back isn't interrupted.
	const bool bWasAtEnd = Lines->GetScrollOffset() >= Lines->GetScrollOffsetOfEnd() - 1.f;

	// Plain text blocks, not rich text, so nothing a player types can be read as markup.
	UTextBlock* Line = DAUIBuild::Text(*WidgetTree, FText::FromString(DAChatCommands::FormatChatLine(Message)), FontSize, ColorFor(Message.Channel));
	Line->SetAutoWrapText(true);
	Lines->AddChild(Line);
	while (Lines->GetChildrenCount() > FMath::Max(10, MaxLines))
	{
		Lines->RemoveChildAt(0);
	}
	OnLineAdded(Line, Message);
	if (bWasAtEnd)
	{
		Lines->ScrollToEnd();
	}
}

void UDAUIChatBox::UpdateChannelHint()
{
	if (!ChannelHint)
	{
		return;
	}
	const FString Label = DefaultChannel == EDAChatChannel::Whisper && !DefaultTarget.IsEmpty()
		? FString::Printf(TEXT("[To %s]"), *DefaultTarget)
		: DAChatCommands::ChannelLabel(DefaultChannel);
	ChannelHint->SetText(FText::FromString(Label));
	ChannelHint->SetColorAndOpacity(FSlateColor(ColorFor(DefaultChannel)));
}

void UDAUIChatBox::ApplyOpacity()
{
	if (Frame)
	{
		FLinearColor Color = Frame->GetBrushColor();
		Color.A = bInputOpen ? ActiveOpacity : IdleOpacity;
		Frame->SetBrushColor(Color);
	}
}

FLinearColor UDAUIChatBox::ColorFor(EDAChatChannel Channel) const
{
	const FLinearColor* Found = ChannelColors.Find(Channel);
	return Found ? *Found : FLinearColor::White;
}

#undef LOCTEXT_NAMESPACE
