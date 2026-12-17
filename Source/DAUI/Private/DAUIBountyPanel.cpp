// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIBountyPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAPlayerState.h"
#include "DAUIFormat.h"
#include "GameFramework/GameStateBase.h"
#include "Infamy/DAInfamyComponent.h"

#define LOCTEXT_NAMESPACE "DAUIBountyPanel"

namespace
{
	/** Seconds between refreshes while the screen is open. Tier and bounty flag change slowly. */
	constexpr float RefreshInterval = 0.5f;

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

void UDAUIBountyPanel::OnPanelShown()
{
	SecondsSinceRedraw = RefreshInterval;
}

UWidget* UDAUIBountyPanel::BuildLayout(UWidgetTree& Tree)
{
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();

	Column->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("Standing", "Your standing"), 16, DAUIBuild::AccentColor()));
	StandingText = DAUIBuild::Text(Tree, FText::GetEmpty(), 18);
	Column->AddChildToVerticalBox(StandingText)->SetPadding(FMargin(0.f, 4.f, 0.f, 16.f));

	Column->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("Wanted", "Marked players nearby"), 16, DAUIBuild::AccentColor()));
	UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
	WantedList = Tree.ConstructWidget<UVerticalBox>();
	Scroll->AddChild(WantedList);
	Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UTextBlock* Note = DAUIBuild::Text(Tree,
		LOCTEXT("Note", "Bounty sizes stay hidden. Killing a player with a bounty on them as an eligible hunter pays it out. Posting bounties will come with the bounty board."),
		12, DAUIBuild::DimTextColor());
	Note->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(Note)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	return Column;
}

void UDAUIBountyPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	SecondsSinceRedraw += InDeltaTime;
	if (SecondsSinceRedraw >= RefreshInterval)
	{
		SecondsSinceRedraw = 0.f;
		Redraw();
	}
}

void UDAUIBountyPanel::Redraw()
{
	if (!StandingText || !WantedList || !WidgetTree)
	{
		return;
	}

	const ADAPlayerState* Me = GetDAPlayerState();
	const UDAInfamyComponent* MyInfamy = Me ? Me->GetInfamyComponent() : nullptr;
	if (MyInfamy)
	{
		StandingText->SetText(FText::Format(LOCTEXT("MyStanding", "{0}{1}"),
			DAUIFormat::InfamyTier(MyInfamy->GetInfamyTier()),
			MyInfamy->HasBounty() ? LOCTEXT("MyBounty", "  -  there is a bounty on your head") : FText::GetEmpty()));
		StandingText->SetColorAndOpacity(FSlateColor(MyInfamy->HasBounty() ? DAUIBuild::BadColor() : TierColor(MyInfamy->GetInfamyTier())));
	}
	else
	{
		StandingText->SetText(FText::GetEmpty());
	}

	WantedList->ClearChildren();
	int32 Shown = 0;
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (GameState)
	{
		for (const TObjectPtr<APlayerState>& Other : GameState->PlayerArray)
		{
			const ADAPlayerState* OtherState = Cast<ADAPlayerState>(Other.Get());
			const UDAInfamyComponent* Infamy = OtherState ? OtherState->GetInfamyComponent() : nullptr;
			if (!Infamy || OtherState == Me || (Infamy->GetInfamyTier() == EDAInfamyTier::Clean && !Infamy->HasBounty()))
			{
				continue;
			}
			UTextBlock* Row = DAUIBuild::Text(*WidgetTree,
				FText::Format(LOCTEXT("Row", "{0}  -  {1}{2}"), FText::FromString(OtherState->GetPlayerName()),
					DAUIFormat::InfamyTier(Infamy->GetInfamyTier()),
					Infamy->HasBounty() ? LOCTEXT("RowBounty", "  -  BOUNTY") : FText::GetEmpty()),
				15, Infamy->HasBounty() ? DAUIBuild::BadColor() : TierColor(Infamy->GetInfamyTier()));
			WantedList->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 2.f));
			++Shown;
		}
	}
	if (Shown == 0)
	{
		WantedList->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("None", "Nobody is marked."), 14, DAUIBuild::DimTextColor()));
	}
}

#undef LOCTEXT_NAMESPACE
