// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIPartyFrame.h"

#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAAttributeSet.h"
#include "DAPlayerState.h"
#include "DAUIHudLogic.h"
#include "DAUIPartyLogic.h"
#include "DAUIWidgets.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Infamy/DAInfamyTypes.h"

#define LOCTEXT_NAMESPACE "DAUIPartyFrame"

namespace DAUIPartyFramePrivate
{
	FText ResultText(EDAPartyResult Result)
	{
		switch (Result)
		{
		case EDAPartyResult::Ok: return FText::GetEmpty();
		case EDAPartyResult::PartyFull: return LOCTEXT("Full", "That party is full.");
		case EDAPartyResult::NoInvite: return LOCTEXT("NoInvite", "That invite is no longer open.");
		case EDAPartyResult::TargetInParty: return LOCTEXT("TargetInParty", "They are already in a party.");
		case EDAPartyResult::AlreadyInParty: return LOCTEXT("AlreadyInParty", "Leave your party first.");
		case EDAPartyResult::NotLeader: return LOCTEXT("NotLeader", "Only the party leader can do that.");
		case EDAPartyResult::TooManyInvites: return LOCTEXT("TooManyInvites", "They have too many invites waiting.");
		case EDAPartyResult::RateLimited: return LOCTEXT("RateLimited", "Slow down a moment.");
		default: return LOCTEXT("Refused", "The server refused that.");
		}
	}
}

TSharedRef<SWidget> UDAUIPartyFrame::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>();
		FrameBorder = Frame;
		DAUIBuild::StyleWindow(Frame);
		Frame->SetPadding(FMargin(8.f));

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Column->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("Title", "Party"), 14, DAUIBuild::AccentColor()))
			->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

		RowList = WidgetTree->ConstructWidget<UVerticalBox>();
		Column->AddChildToVerticalBox(RowList);

		// An open invite: who, how long, Accept / Decline.
		InviteBox = WidgetTree->ConstructWidget<UVerticalBox>();
		InviteText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 13);
		InviteText->SetAutoWrapText(true);
		InviteBox->AddChildToVerticalBox(InviteText);
		UHorizontalBox* InviteButtons = WidgetTree->ConstructWidget<UHorizontalBox>();
		AcceptButton = DAUIBuild::TextButton(*WidgetTree, LOCTEXT("Accept", "Accept"), 13);
		DeclineButton = DAUIBuild::TextButton(*WidgetTree, LOCTEXT("Decline", "Decline"), 13);
		InviteButtons->AddChildToHorizontalBox(AcceptButton)->SetPadding(FMargin(0.f, 2.f, 4.f, 0.f));
		InviteButtons->AddChildToHorizontalBox(DeclineButton)->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
		InviteBox->AddChildToVerticalBox(InviteButtons);
		Column->AddChildToVerticalBox(InviteBox)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));

		LeaveButton = DAUIBuild::TextButton(*WidgetTree, LOCTEXT("Leave", "Leave party"), 12);
		Column->AddChildToVerticalBox(LeaveButton)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

		FeedbackText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 12, DAUIBuild::BadColor());
		FeedbackText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(FeedbackText);

		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>();
		Width->SetWidthOverride(RowWidth + 16.f);
		Width->AddChild(Column);
		Frame->SetContent(Width);
		WidgetTree->RootWidget = Frame;
	}
	return Super::RebuildWidget();
}

void UDAUIPartyFrame::NativeConstruct()
{
	Super::NativeConstruct();
	if (AcceptButton) { AcceptButton->OnClicked.AddUniqueDynamic(this, &UDAUIPartyFrame::HandleAcceptClicked); }
	if (DeclineButton) { DeclineButton->OnClicked.AddUniqueDynamic(this, &UDAUIPartyFrame::HandleDeclineClicked); }
	if (LeaveButton) { LeaveButton->OnClicked.AddUniqueDynamic(this, &UDAUIPartyFrame::HandleLeaveClicked); }
	bDirty = true;
}

void UDAUIPartyFrame::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

UDAPartyComponent* UDAUIPartyFrame::GetPartyComponent() const
{
	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	return PS ? PS->GetPartyComponent() : nullptr;
}

void UDAUIPartyFrame::Bind()
{
	UDAPartyComponent* Party = GetPartyComponent();
	if (Party == Bound.Get())
	{
		return;
	}
	Unbind();
	if (Party)
	{
		Party->OnPartyViewChanged.AddUniqueDynamic(this, &UDAUIPartyFrame::HandleViewChanged);
		Party->OnPartyResult.AddUniqueDynamic(this, &UDAUIPartyFrame::HandleResult);
		Bound = Party;
		bDirty = true;
	}
}

void UDAUIPartyFrame::Unbind()
{
	if (UDAPartyComponent* Party = Bound.Get())
	{
		Party->OnPartyViewChanged.RemoveDynamic(this, &UDAUIPartyFrame::HandleViewChanged);
		Party->OnPartyResult.RemoveDynamic(this, &UDAUIPartyFrame::HandleResult);
	}
	Bound = nullptr;
}

void UDAUIPartyFrame::HandleViewChanged()
{
	bDirty = true;
}

void UDAUIPartyFrame::HandleResult(EDAPartyAction Action, EDAPartyResult Result)
{
	if (FeedbackText && Result != EDAPartyResult::Ok)
	{
		FeedbackText->SetText(DAUIPartyFramePrivate::ResultText(Result));
		FeedbackSecondsLeft = 4.f;
	}
}

void UDAUIPartyFrame::AcceptInvite()
{
	UDAPartyComponent* Party = GetPartyComponent();
	if (Party && Party->GetInvites().Num() > 0)
	{
		Party->RequestRespondToInvite(Party->GetInvites()[0].InviterKey, true);
	}
}

void UDAUIPartyFrame::DeclineInvite()
{
	UDAPartyComponent* Party = GetPartyComponent();
	if (Party && Party->GetInvites().Num() > 0)
	{
		Party->RequestRespondToInvite(Party->GetInvites()[0].InviterKey, false);
	}
}

void UDAUIPartyFrame::LeaveParty()
{
	if (UDAPartyComponent* Party = GetPartyComponent())
	{
		Party->RequestLeave();
	}
}

void UDAUIPartyFrame::HandleAcceptClicked() { AcceptInvite(); }
void UDAUIPartyFrame::HandleDeclineClicked() { DeclineInvite(); }
void UDAUIPartyFrame::HandleLeaveClicked() { LeaveParty(); }

double UDAUIPartyFrame::GetServerNow() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
}

FString UDAUIPartyFrame::GetSelfKey() const
{
	return FDAPlayerKey::FromPlayerState(GetOwningPlayerState()).ToString();
}

void UDAUIPartyFrame::RebuildRows()
{
	const UDAPartyComponent* Party = Bound.Get();
	if (!RowList)
	{
		return;
	}
	DAUIBuild::Clear(RowList);
	Rows.Reset();

	const TArray<DAUIPartyLogic::FRow> Lines = Party ? DAUIPartyLogic::BuildRows(Party->GetMembers(), GetSelfKey()) : TArray<DAUIPartyLogic::FRow>();
	for (const DAUIPartyLogic::FRow& Line : Lines)
	{
		UVerticalBox* Entry = WidgetTree->ConstructWidget<UVerticalBox>();
		const FString Label = Line.bLeader ? LeaderMarker + Line.Label : Line.Label;
		Entry->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, FText::FromString(Label), NameFontSize,
			Line.bOnline ? FLinearColor::White : AwayColor));

		USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>();
		BarBox->SetWidthOverride(RowWidth);
		BarBox->SetHeightOverride(HealthBarHeight);
		UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>();
		Bar->SetPercent(0.f);
		DAUIBuild::StyleBar(Bar, DAUIBuild::EBar::Health, HealthColor);
		BarBox->AddChild(Bar);
		Entry->AddChildToVerticalBox(BarBox);
		RowList->AddChildToVerticalBox(Entry)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

		FRowWidgets& Widgets = Rows.AddDefaulted_GetRef();
		Widgets.PlayerKey = Line.PlayerKey;
		Widgets.Health = Bar;
	}
	if (LeaveButton)
	{
		LeaveButton->SetVisibility(Party && Party->IsInParty() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	OnPartyRowsRebuilt(Rows.Num());
}

void UDAUIPartyFrame::RefreshHealth()
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState || Rows.Num() == 0)
	{
		return;
	}
	// Player states are always relevant, and health replicates to everyone, so every partymate can be read here.
	for (FRowWidgets& Row : Rows)
	{
		UProgressBar* Bar = Row.Health.Get();
		if (!Bar)
		{
			continue;
		}
		float Fraction = 0.f;
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			const ADAPlayerState* Member = Cast<ADAPlayerState>(PlayerState);
			if (!Member || FDAPlayerKey::FromPlayerState(Member).ToString() != Row.PlayerKey)
			{
				continue;
			}
			if (const UAbilitySystemComponent* ASC = Member->GetAbilitySystemComponent())
			{
				bool bFound = false;
				const float Health = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetHealthAttribute(), bFound);
				const float MaxHealth = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxHealthAttribute(), bFound);
				Fraction = DAUIHudLogic::Fraction(Health, MaxHealth);
			}
			break;
		}
		Bar->SetPercent(Fraction);
	}
}

void UDAUIPartyFrame::RefreshInvite()
{
	const UDAPartyComponent* Party = Bound.Get();
	const bool bHasInvite = Party && Party->GetInvites().Num() > 0;
	if (InviteBox)
	{
		InviteBox->SetVisibility(bHasInvite ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (bHasInvite && InviteText)
	{
		const FDAPartyInviteView& Invite = Party->GetInvites()[0];
		const int32 Left = DAUIPartyLogic::SecondsLeft(Invite.ExpiresAtServerTime, GetServerNow());
		InviteText->SetText(FText::Format(LOCTEXT("Invite", "{0} invites you to a party ({1}s)"),
			FText::FromString(DAUIPartyLogic::InviterLabel(Invite)), FText::AsNumber(Left)));
	}
}

void UDAUIPartyFrame::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Bind();

	if (bDirty)
	{
		bDirty = false;
		RebuildRows();
	}
	// Hide the window, never this widget: a collapsed widget stops ticking and would never come back.
	const UDAPartyComponent* Party = Bound.Get();
	const bool bShow = Party && (Party->IsInParty() || Party->GetInvites().Num() > 0);
	if (FrameBorder)
	{
		FrameBorder->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (!bShow)
	{
		return;
	}
	RefreshHealth();
	RefreshInvite();

	if (FeedbackSecondsLeft > 0.f)
	{
		FeedbackSecondsLeft -= InDeltaTime;
		if (FeedbackSecondsLeft <= 0.f && FeedbackText)
		{
			FeedbackText->SetText(FText::GetEmpty());
		}
	}
}

#undef LOCTEXT_NAMESPACE
