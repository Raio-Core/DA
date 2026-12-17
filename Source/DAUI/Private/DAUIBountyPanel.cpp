// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIBountyPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAPlayerState.h"
#include "DAUIFormat.h"
#include "Economy/DACoinPurse.h"
#include "Economy/DAWalletComponent.h"
#include "GameFramework/PlayerState.h"
#include "Infamy/DAInfamyComponent.h"

#define LOCTEXT_NAMESPACE "DAUIBountyPanel"

namespace
{
	/** Seconds between board refreshes while the screen is open. */
	constexpr float BoardRefreshInterval = 5.f;

	FLinearColor TierColor(EDAInfamyTier Tier)
	{
		switch (Tier)
		{
		case EDAInfamyTier::Wanted:    return FLinearColor(0.9f, 0.8f, 0.3f);
		case EDAInfamyTier::Notorious: return FLinearColor(0.95f, 0.55f, 0.2f);
		case EDAInfamyTier::Infamous:  return FLinearColor(0.9f, 0.2f, 0.2f);
		default:                       return FLinearColor::White;
		}
	}
}

FText UDAUIBountyPanel::GetTabTitle() const
{
	return LOCTEXT("Title", "Bounties (J)");
}

UDAInfamyComponent* UDAUIBountyPanel::GetInfamy() const
{
	const ADAPlayerState* PS = GetDAPlayerState();
	return PS ? PS->GetInfamyComponent() : nullptr;
}

UWidget* UDAUIBountyPanel::BuildLayout(UWidgetTree& Tree)
{
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();

	Column->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("Standing", "Your standing"), 16, DAUIBuild::AccentColor()));
	StandingText = DAUIBuild::Text(Tree, FText::GetEmpty(), 18);
	Column->AddChildToVerticalBox(StandingText)->SetPadding(FMargin(0.f, 4.f, 0.f, 12.f));

	Column->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("Board", "Bounty board (players online)"), 16, DAUIBuild::AccentColor()));
	UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
	BoardList = Tree.ConstructWidget<UVerticalBox>();
	Scroll->AddChild(BoardList);
	Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Order form.
	UHorizontalBox* Form = Tree.ConstructWidget<UHorizontalBox>();
	SelectedText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	Form->AddChildToHorizontalBox(SelectedText)->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	AmountBox = Tree.ConstructWidget<UEditableTextBox>();
	AmountBox->SetHintText(LOCTEXT("AmountHint", "Amount, e.g. 5s or 120"));
	Form->AddChildToHorizontalBox(AmountBox)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	PlaceButton = DAUIBuild::TextButton(Tree, LOCTEXT("Place", "Place bounty"));
	Form->AddChildToHorizontalBox(PlaceButton)->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	Column->AddChildToVerticalBox(Form)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	FeedbackText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	UTextBlock* Note = DAUIBuild::Text(Tree,
		LOCTEXT("Note", "Your coin is held until someone kills the target, or refunded if it runs out. Funders are never shown."),
		12, DAUIBuild::DimTextColor());
	Note->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(Note)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	return Column;
}

void UDAUIBountyPanel::NativeConstruct()
{
	Super::NativeConstruct();
	PlaceButton->OnClicked.AddUniqueDynamic(this, &UDAUIBountyPanel::HandlePlaceClicked);
	AmountBox->OnTextChanged.AddUniqueDynamic(this, &UDAUIBountyPanel::HandleAmountChanged);
	Bind();
	bFormDirty = true;
}

void UDAUIBountyPanel::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UDAUIBountyPanel::Bind()
{
	UDAInfamyComponent* Infamy = GetInfamy();
	if (Infamy && BoundInfamy.Get() != Infamy)
	{
		Unbind();
		Infamy->OnBountyBoard.AddUniqueDynamic(this, &UDAUIBountyPanel::HandleBoard);
		Infamy->OnBountyPostResult.AddUniqueDynamic(this, &UDAUIBountyPanel::HandlePostResult);
		BoundInfamy = Infamy;
	}
}

void UDAUIBountyPanel::Unbind()
{
	if (UDAInfamyComponent* Infamy = BoundInfamy.Get())
	{
		Infamy->OnBountyBoard.RemoveDynamic(this, &UDAUIBountyPanel::HandleBoard);
		Infamy->OnBountyPostResult.RemoveDynamic(this, &UDAUIBountyPanel::HandlePostResult);
	}
	BoundInfamy.Reset();
}

void UDAUIBountyPanel::OnPanelShown()
{
	bShown = true;
	Bind();
	SecondsSinceRefresh = BoardRefreshInterval; // ask for the board right away
	bFormDirty = true;
}

void UDAUIBountyPanel::OnPanelHidden()
{
	bShown = false;
}

void UDAUIBountyPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!BoundInfamy.IsValid())
	{
		Bind();
	}
	RedrawStanding();

	SecondsSinceRefresh += InDeltaTime;
	if (bShown && SecondsSinceRefresh >= BoardRefreshInterval)
	{
		SecondsSinceRefresh = 0.f;
		if (UDAInfamyComponent* Infamy = BoundInfamy.Get())
		{
			Infamy->RequestBountyBoard();
		}
	}
	if (bBoardDirty)
	{
		bBoardDirty = false;
		RedrawBoard();
	}
	if (bFormDirty)
	{
		bFormDirty = false;
		RefreshForm();
	}
}

void UDAUIBountyPanel::HandleBoard(const TArray<FDABountyListing>& Listings)
{
	Board = Listings;
	bBoardDirty = true;
}

void UDAUIBountyPanel::HandlePostResult(EDAPostBountyResult Result)
{
	FeedbackText->SetText(DAUIFormat::PostBountyResult(Result));
	FeedbackText->SetColorAndOpacity(FSlateColor(Result == EDAPostBountyResult::Success ? DAUIBuild::AccentColor() : DAUIBuild::BadColor()));
	if (Result == EDAPostBountyResult::Success)
	{
		AmountBox->SetText(FText::GetEmpty());
	}
}

void UDAUIBountyPanel::HandleRowClicked(UDAUISlotButton* Button)
{
	if (Button && Board.IsValidIndex(Button->Index))
	{
		Selected = Board[Button->Index].Target;
		bBoardDirty = true;
		bFormDirty = true;
	}
}

void UDAUIBountyPanel::HandleAmountChanged(const FText& /*Text*/)
{
	bFormDirty = true;
}

void UDAUIBountyPanel::HandlePlaceClicked()
{
	UDAInfamyComponent* Infamy = BoundInfamy.Get();
	APlayerState* Target = Selected.Get();
	int64 Coins = 0;
	if (!Infamy || !Target || !DAUIFormat::ParseCoins(AmountBox->GetText().ToString(), Coins) || Coins <= 0)
	{
		return;
	}
	FeedbackText->SetText(FText::GetEmpty());
	Infamy->RequestPostBounty(Target, Coins);
}

void UDAUIBountyPanel::RedrawStanding()
{
	const ADAPlayerState* Me = GetDAPlayerState();
	const UDAInfamyComponent* MyInfamy = Me ? Me->GetInfamyComponent() : nullptr;
	if (!StandingText || !MyInfamy)
	{
		return;
	}
	StandingText->SetText(FText::Format(LOCTEXT("MyStanding", "{0}{1}"),
		DAUIFormat::InfamyTier(MyInfamy->GetInfamyTier()),
		MyInfamy->HasBounty() ? LOCTEXT("MyBounty", "  -  there is a bounty on your head") : FText::GetEmpty()));
	StandingText->SetColorAndOpacity(FSlateColor(MyInfamy->HasBounty() ? DAUIBuild::BadColor() : TierColor(MyInfamy->GetInfamyTier())));
}

void UDAUIBountyPanel::RedrawBoard()
{
	if (!BoardList || !WidgetTree)
	{
		return;
	}
	BoardList->ClearChildren();
	if (Board.IsEmpty())
	{
		BoardList->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("None", "Nobody online has a bounty."), 14, DAUIBuild::DimTextColor()));
		return;
	}
	for (int32 i = 0; i < Board.Num(); ++i)
	{
		const FDABountyListing& Row = Board[i];
		const APlayerState* Target = Row.Target;
		const FText Name = Target ? FText::FromString(Target->GetPlayerName()) : LOCTEXT("Unknown", "Unknown");
		UTextBlock* Label = nullptr;
		UDAUISlotButton* Button = DAUIBuild::SlotButton(*WidgetTree, 1, i, Label, 600.f, 28.f);
		Label->SetText(Row.bIsViewer
			? FText::Format(LOCTEXT("RowMe", "{0} (you)  -  {1} on your head"), Name, DAUIFormat::Coins(Row.TotalReward))
			: FText::Format(LOCTEXT("Row", "{0}  -  {1}{2}"), Name, DAUIFormat::Coins(Row.TotalReward),
				Row.bFundedByViewer ? LOCTEXT("RowMine", "  (includes yours)") : FText::GetEmpty()));
		DAUIBuild::SetButtonColor(Button, Selected.Get() == Target && Target ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
		Button->OnSlotClicked.AddDynamic(this, &UDAUIBountyPanel::HandleRowClicked);
		BoardList->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
	}
}

void UDAUIBountyPanel::RefreshForm()
{
	const APlayerState* Target = Selected.Get();
	SelectedText->SetText(Target ? FText::Format(LOCTEXT("Target", "Target: {0}"), FText::FromString(Target->GetPlayerName()))
		: LOCTEXT("PickTarget", "Pick a player above"));

	// Advisory only: the server checks the minimum, the cap and the funds.
	int64 Coins = 0;
	const bool bParsed = DAUIFormat::ParseCoins(AmountBox->GetText().ToString(), Coins) && Coins > 0 && Coins <= FDACoinPurse::MaxCoins;
	const ADAPlayerState* Me = GetDAPlayerState();
	const UDAWalletComponent* Wallet = Me ? Me->GetWalletComponent() : nullptr;
	const bool bAfford = Wallet && Wallet->CanAfford(Coins);
	PlaceButton->SetIsEnabled(Target && Target != Me && bParsed && bAfford);
}

#undef LOCTEXT_NAMESPACE
