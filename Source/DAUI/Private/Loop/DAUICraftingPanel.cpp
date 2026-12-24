// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DAUICraftingPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Crafting/DACraftingStation.h"
#include "DAPlayerState.h"
#include "DAUIFormat.h"
#include "DAUISettings.h"
#include "DAUIWidgets.h"
#include "GameFramework/Pawn.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Loop/DAUILoopText.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillCatalogSubsystem.h"
#include "Skills/DASkillComponent.h"

#define LOCTEXT_NAMESPACE "DAUICraftingPanel"

TSharedRef<SWidget> UDAUICraftingPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UWidgetTree& Tree = *WidgetTree;
		const UDAUISettings& Settings = *GetDefault<UDAUISettings>();
		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();

		// ---- Filters ----
		UHorizontalBox* FilterRow = Tree.ConstructWidget<UHorizontalBox>();
		const TPair<EDAUICraftFilter, FText> Filters[] = {
			{EDAUICraftFilter::WithinSkill, LOCTEXT("WithinSkill", "Within my skill")},
			{EDAUICraftFilter::ReadyNow, LOCTEXT("ReadyNow", "Ready to make")},
			{EDAUICraftFilter::All, LOCTEXT("All", "All recipes")},
		};
		FilterButtons.Reset();
		for (const TPair<EDAUICraftFilter, FText>& Choice : Filters)
		{
			UTextBlock* Label = nullptr;
			UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, GroupFilter, static_cast<int32>(Choice.Key), Label, 120.f, 26.f);
			Label->SetText(Choice.Value);
			Button->OnSlotClicked.AddUniqueDynamic(this, &UDAUICraftingPanel::HandleButton);
			FilterRow->AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
			FilterButtons.Add(Button);
		}
		Column->AddChildToVerticalBox(FilterRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

		UHorizontalBox* Body = Tree.ConstructWidget<UHorizontalBox>();
		Column->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		// ---- Left: the recipes ----
		USizeBox* ListSize = Tree.ConstructWidget<USizeBox>();
		ListSize->SetWidthOverride(Settings.CraftingListWidth);
		UScrollBox* ListScroll = Tree.ConstructWidget<UScrollBox>();
		RecipeList = Tree.ConstructWidget<UVerticalBox>();
		ListScroll->AddChild(RecipeList);
		ListSize->AddChild(ListScroll);
		Body->AddChildToHorizontalBox(ListSize)->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));

		// ---- Right: the chosen one ----
		UVerticalBox* Right = Tree.ConstructWidget<UVerticalBox>();
		UScrollBox* DetailScroll = Tree.ConstructWidget<UScrollBox>();
		DetailBox = Tree.ConstructWidget<UVerticalBox>();
		DetailScroll->AddChild(DetailBox);
		Right->AddChildToVerticalBox(DetailScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		StatusText = DAUIBuild::Text(Tree, FText::GetEmpty(), 13, DAUIBuild::DimTextColor());
		StatusText->SetAutoWrapText(true);
		Right->AddChildToVerticalBox(StatusText)->SetPadding(FMargin(0.f, 8.f, 0.f, 6.f));

		UTextBlock* CraftLabel = nullptr;
		CraftButton = DAUIBuild::SlotButton(Tree, 0, 0, CraftLabel, 160.f, 34.f);
		CraftLabel->SetText(LOCTEXT("Craft", "Craft"));
		CraftLabel->SetJustification(ETextJustify::Center);
		CraftButton->OnSlotClicked.AddUniqueDynamic(this, &UDAUICraftingPanel::HandleCraftClicked);
		Right->AddChildToVerticalBox(CraftButton);

		Body->AddChildToHorizontalBox(DAUIBuild::Inset(Tree, Right, FMargin(12.f)))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		WidgetTree->RootWidget = Column;
	}
	return Super::RebuildWidget();
}

void UDAUICraftingPanel::ShowStation(ADACraftingStation* InStation)
{
	Station = InStation;
	Filter = GetDefault<UDAUISettings>()->CraftingDefaultFilter;
	SelectedRecipe = NAME_None;
}

void UDAUICraftingPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bRedrawNextTick)
	{
		Redraw();
	}
}

void UDAUICraftingPanel::Redraw()
{
	bRedrawNextTick = false;
	if (!WidgetTree || !RecipeList || !DetailBox)
	{
		return;
	}
	GatherEntries();
	SelectedRecipe = DAUICraftingLogic::PickSelection(Entries, SelectedRecipe);
	DrawFilters();
	DrawList();
	DrawDetails();
}

const FDAUICraftEntry* UDAUICraftingPanel::FindSelected() const
{
	return Entries.FindByPredicate([this](const FDAUICraftEntry& Entry) { return Entry.Row.RecipeId == SelectedRecipe; });
}

void UDAUICraftingPanel::GatherEntries()
{
	Entries.Reset();
	HiddenCount = 0;
	const ADACraftingStation* StationActor = Station.Get();
	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	const UDAInventoryComponent* Inventory = PS ? PS->GetInventoryComponent() : nullptr;
	if (!StationActor || !Catalog || !Inventory)
	{
		return;
	}
	const UDAUISettings& Settings = *GetDefault<UDAUISettings>();
	const UDASkillComponent* Skills = PS->GetSkillComponent();
	const FDACraftingStationInfo* Info = FDACraftingRules::FindStationInfo(StationActor->GetStationTag());
	const bool bListHandRecipes = !Info || Info->bListHandRecipes;

	for (const FName RecipeId : Catalog->GetRecipeIds())
	{
		const UDARecipeDefinition* Recipe = Catalog->FindRecipeDefinition(RecipeId);
		if (!Recipe || !Recipe->IsWellFormed() || !FDACraftingRules::IsEnabled(*Recipe)
			|| !FDACraftingRules::IsMadeAt(StationActor->GetStationTag(), *Recipe))
		{
			continue;
		}
		const bool bByHand = !FDACraftingRules::GetRequiredStation(*Recipe).IsValid();
		if (bByHand && !bListHandRecipes)
		{
			continue;
		}
		const FDACraftSkillGate Gate = FDACraftingRules::GetSkillGate(*Recipe);
		FDAUICraftEntry Entry;
		Entry.Row = DAUILoopLogic::MakeRecipeRow(*Catalog, *Recipe, Inventory->GetInventory());
		Entry.Name = DAUILoopText::RecipeName(this, RecipeId).ToString();
		Entry.RequiredLevel = Gate.Level;
		Entry.PlayerLevel = Skills && !Gate.Skill.IsNone() ? Skills->GetSkillLevel(Gate.Skill) : 1;
		Entry.bByHand = bByHand;
		if (DAUICraftingLogic::Passes(Entry, Filter, Settings.CraftingLookAheadLevels))
		{
			Entries.Add(MoveTemp(Entry));
		}
		else
		{
			++HiddenCount;
		}
	}
	DAUICraftingLogic::Sort(Entries, Settings.CraftingSort);
}

void UDAUICraftingPanel::DrawFilters()
{
	for (UDAUISlotButton* Button : FilterButtons)
	{
		DAUIBuild::SetButtonColor(Button, Button->Index == static_cast<int32>(Filter) ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
	}
}

void UDAUICraftingPanel::DrawList()
{
	DAUIBuild::Clear(RecipeList);
	const float IconSize = GetDefault<UDAUISettings>()->CraftingIconSize;
	bool bHandHeading = false;
	for (int32 EntryIndex = 0; EntryIndex < Entries.Num(); ++EntryIndex)
	{
		const FDAUICraftEntry& Entry = Entries[EntryIndex];
		if (Entry.bByHand && !bHandHeading)
		{
			bHandHeading = true;
			RecipeList->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("ByHand", "By hand, anywhere"), 13, DAUIBuild::AccentColor()))
				->SetPadding(FMargin(0.f, 6.f, 0.f, 4.f));
		}
		FText Note;
		if (!Entry.IsSkilled())
		{
			Note = FText::Format(LOCTEXT("NoteLevel", "Needs level {0}"), FText::AsNumber(Entry.RequiredLevel));
		}
		else if (Entry.Row.TimesFromStock <= 0)
		{
			Note = LOCTEXT("NoteMaterials", "Missing materials");
		}
		else
		{
			Note = FText::Format(LOCTEXT("NoteTimes", "Materials for {0}"), FText::AsNumber(Entry.Row.TimesFromStock));
		}

		UImage* Icon = nullptr;
		UTextBlock* Label = nullptr;
		UDAUISlotButton* Button = DAUIBuild::ItemSlotButton(*WidgetTree, GroupRecipe, EntryIndex, Icon, Label, 240.f, 44.f, IconSize);
		DAUIBuild::SetRecipeIcon(Icon, this, Entry.Row.RecipeId, IconSize);
		Label->SetText(FText::Format(LOCTEXT("ListRow", "{0}\n{1}"), FText::FromString(Entry.Name), Note));
		if (!Entry.CanMakeNow())
		{
			Label->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
		}
		DAUIBuild::SetButtonColor(Button, Entry.Row.RecipeId == SelectedRecipe ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
		Button->OnSlotClicked.AddUniqueDynamic(this, &UDAUICraftingPanel::HandleButton);
		RecipeList->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
	}

	if (Entries.IsEmpty() || HiddenCount > 0)
	{
		const FText Line = HiddenCount > 0
			? FText::Format(LOCTEXT("Hidden", "{0} more under All recipes."), FText::AsNumber(HiddenCount))
			: LOCTEXT("Nothing", "Nothing is made at this station yet.");
		UTextBlock* Text = DAUIBuild::Text(*WidgetTree, Line, 12, DAUIBuild::DimTextColor());
		Text->SetAutoWrapText(true);
		RecipeList->AddChildToVerticalBox(Text)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
}

void UDAUICraftingPanel::DrawDetails()
{
	DAUIBuild::Clear(DetailBox);
	const FDAUICraftEntry* Entry = FindSelected();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	const UDARecipeDefinition* Recipe = Entry && Catalog ? Catalog->FindRecipeDefinition(Entry->Row.RecipeId) : nullptr;
	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	const UDAInventoryComponent* Inventory = PS ? PS->GetInventoryComponent() : nullptr;
	if (!Recipe || !Inventory)
	{
		StatusText->SetText(LOCTEXT("PickOne", "Pick a recipe on the left."));
		CraftButton->SetIsEnabled(false);
		return;
	}

	// ---- What it is ----
	const float HeadIconSize = GetDefault<UDAUISettings>()->CraftingIconSize * 1.75f;
	UHorizontalBox* Head = WidgetTree->ConstructWidget<UHorizontalBox>();
	UImage* HeadIcon = WidgetTree->ConstructWidget<UImage>();
	DAUIBuild::SetRecipeIcon(HeadIcon, this, Entry->Row.RecipeId, HeadIconSize);
	Head->AddChildToHorizontalBox(HeadIcon)->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	UHorizontalBoxSlot* TitleSlot = Head->AddChildToHorizontalBox(DAUIBuild::BoldText(*WidgetTree, FText::FromString(Entry->Name), 18, DAUIBuild::AccentColor()));
	TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TitleSlot->SetVerticalAlignment(VAlign_Center);
	DetailBox->AddChildToVerticalBox(Head)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

	if (const UDAItemDefinition* Product = Catalog->FindItemDefinition(Entry->Row.Outputs[0].ItemId); Product && !Product->Description.IsEmpty())
	{
		UTextBlock* Description = DAUIBuild::Text(*WidgetTree, Product->Description, 12, DAUIBuild::DimTextColor());
		Description->SetAutoWrapText(true);
		DetailBox->AddChildToVerticalBox(Description)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}

	DrawMaterials(*Entry);

	// ---- Skill and time ----
	const UDASkillComponent* Skills = PS->GetSkillComponent();
	const FName Skill = FDACraftingRules::GetCraftSkill(this, *Recipe);
	if (!Skill.IsNone())
	{
		const FText SkillName = UDASkillCatalogSubsystem::GetSkillName(this, Skill);
		const FText Level = FText::AsNumber(Skills ? Skills->GetSkillLevel(Skill) : 1);
		const FText Line = Entry->RequiredLevel > 1
			? FText::Format(LOCTEXT("SkillGate", "{0}: needs {1}, you have {2}"), SkillName, FText::AsNumber(Entry->RequiredLevel), Level)
			: FText::Format(LOCTEXT("SkillFree", "{0}: you have {1}"), SkillName, Level);
		DetailBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, Line, 13, Entry->IsSkilled() ? FLinearColor::White : DAUIBuild::BadColor()))
			->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}
	const float TimeScale = Skills ? Skills->GetMultiplier(EDASkillEffect::CraftTime, DASkillActivities::ForRecipe(*Recipe)) : 1.f;
	DetailBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree,
		FText::Format(LOCTEXT("Time", "Takes {0} seconds"), FText::AsNumber(FMath::CeilToInt32(Entry->Row.Seconds * TimeScale))), 13));

	if (FDACraftingRules::RollsQuality(*Catalog, *Recipe))
	{
		DrawQuality(*Recipe);
	}

	// ---- The button, and why it is off ----
	const UDAEquipmentComponent* Gear = PS->GetEquipmentComponent();
	const bool bBusy = Inventory->IsCrafting() || (Gear && Gear->IsRepairing());
	CraftButton->SetIsEnabled(Entry->CanMakeNow() && !bBusy);
	FText Status = LOCTEXT("StayClose", "Stay at the station while you work. Walking away stops the work and spends nothing.");
	bool bBad = false;
	if (bBusy)
	{
		Status = LOCTEXT("Busy", "You are working on something. Stay close until it is done.");
	}
	else if (!Entry->CanMakeNow())
	{
		Status = DAUIFormat::InventoryResult(Entry->IsSkilled() ? Entry->Row.Blocker : EDAInventoryResult::NotSkilled);
		bBad = true;
	}
	StatusText->SetText(Status);
	StatusText->SetColorAndOpacity(FSlateColor(bBad ? DAUIBuild::BadColor() : DAUIBuild::DimTextColor()));
}

void UDAUICraftingPanel::DrawMaterials(const FDAUICraftEntry& Entry)
{
	const float IconSize = GetDefault<UDAUISettings>()->CraftingIconSize;
	auto AddItemLine = [this, IconSize](FName ItemId, const FText& Line, const FLinearColor& Color)
	{
		UHorizontalBox* ItemRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		UImage* Icon = WidgetTree->ConstructWidget<UImage>();
		DAUIBuild::SetItemIcon(Icon, this, ItemId, IconSize);
		ItemRow->AddChildToHorizontalBox(Icon)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		ItemRow->AddChildToHorizontalBox(DAUIBuild::Text(*WidgetTree, Line, 13, Color))->SetVerticalAlignment(VAlign_Center);
		DetailBox->AddChildToVerticalBox(ItemRow)->SetPadding(FMargin(0.f, 1.f));
	};

	DetailBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("Materials", "Materials (you have / needed)"), 13, DAUIBuild::AccentColor()));
	for (const FDAUIRecipePart& Part : Entry.Row.Inputs)
	{
		AddItemLine(Part.ItemId, FText::Format(LOCTEXT("Material", "{0}  {1} / {2}"), DAUILoopText::ItemName(this, Part.ItemId),
			FText::AsNumber(Part.Have), FText::AsNumber(Part.Need)), Part.Have >= Part.Need ? DAUIBuild::GoodColor() : DAUIBuild::BadColor());
	}
	DetailBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("Makes", "Makes"), 13, DAUIBuild::AccentColor()))
		->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	for (const FDAUIRecipePart& Part : Entry.Row.Outputs)
	{
		AddItemLine(Part.ItemId, FText::Format(LOCTEXT("Product", "{0} x{1}"), DAUILoopText::ItemName(this, Part.ItemId), FText::AsNumber(Part.Need)),
			FLinearColor::White);
	}
}

void UDAUICraftingPanel::DrawQuality(const UDARecipeDefinition& Recipe)
{
	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	const FDACraftQualityCheck Check = FDACraftingRules::GetQualityCheck(PS, GetOwningPlayerPawn(), Recipe);
	const FDACraftQualityOdds Odds = FDACraftQuality::OddsFor(FDACraftingRules::GetQualityRules(), Check);

	DetailBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree,
		FText::Format(LOCTEXT("Quality", "Quality: {0} chance of sound work or better"), FText::AsPercent(Odds.Success())), 13, DAUIBuild::AccentColor()))
		->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	FNumberFormattingOptions Signed;
	Signed.SetAlwaysSign(true);
	DetailBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree,
		FText::Format(LOCTEXT("QualityRoll", "d20 {0} against {1}"), FText::AsNumber(Check.Modifier, &Signed), FText::AsNumber(Check.Difficulty)), 12, DAUIBuild::DimTextColor()));

	const TPair<EDACraftQualityTier, float> Tiers[] = {
		{EDACraftQualityTier::Crude, Odds.Crude},
		{EDACraftQualityTier::Standard, Odds.Standard},
		{EDACraftQualityTier::Fine, Odds.Fine},
		{EDACraftQualityTier::Masterwork, Odds.Masterwork},
	};
	for (const TPair<EDACraftQualityTier, float>& Tier : Tiers)
	{
		UHorizontalBox* TierRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* NameSize = WidgetTree->ConstructWidget<USizeBox>();
		NameSize->SetWidthOverride(90.f);
		NameSize->AddChild(DAUIBuild::Text(*WidgetTree, DAUILoopText::QualityTier(Tier.Key), 12));
		TierRow->AddChildToHorizontalBox(NameSize);

		UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>();
		Bar->SetPercent(Tier.Value);
		Bar->SetFillColorAndOpacity(Tier.Key == EDACraftQualityTier::Crude ? DAUIBuild::BadColor() : DAUIBuild::GoodColor());
		UHorizontalBoxSlot* BarSlot = TierRow->AddChildToHorizontalBox(Bar);
		BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BarSlot->SetVerticalAlignment(VAlign_Center);

		USizeBox* ChanceSize = WidgetTree->ConstructWidget<USizeBox>();
		ChanceSize->SetWidthOverride(48.f);
		ChanceSize->AddChild(DAUIBuild::Text(*WidgetTree, FText::AsPercent(Tier.Value), 12));
		TierRow->AddChildToHorizontalBox(ChanceSize)->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		DetailBox->AddChildToVerticalBox(TierRow)->SetPadding(FMargin(0.f, 2.f));
	}
}

void UDAUICraftingPanel::HandleButton(UDAUISlotButton* Button)
{
	if (!Button)
	{
		return;
	}
	if (Button->Group == GroupFilter)
	{
		Filter = static_cast<EDAUICraftFilter>(Button->Index);
	}
	else if (Button->Group == GroupRecipe && Entries.IsValidIndex(Button->Index))
	{
		SelectedRecipe = Entries[Button->Index].Row.RecipeId;
	}
	bRedrawNextTick = true;
}

void UDAUICraftingPanel::HandleCraftClicked(UDAUISlotButton* /*Button*/)
{
	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	UDAInventoryComponent* Inventory = PS ? PS->GetInventoryComponent() : nullptr;
	const FDAUICraftEntry* Entry = FindSelected();
	if (Inventory && Entry && Entry->CanMakeNow() && !Inventory->IsCrafting())
	{
		Inventory->RequestCraft(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Entry->Row.RecipeId));
	}
}

#undef LOCTEXT_NAMESPACE
