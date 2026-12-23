// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminPanel.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "DAAdminCommands.h"
#include "DAAdminComponent.h"
#include "DAAdminSettings.h"
#include "DAAdminUISubsystem.h"
#include "Enemies/DAEnemyPresets.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

namespace DAAdminPanelStyle
{
	const FLinearColor Window(0.05f, 0.04f, 0.035f, 0.92f);
	const FLinearColor Button(0.22f, 0.17f, 0.11f, 1.f);
	const FLinearColor TabButton(0.30f, 0.22f, 0.10f, 1.f);
	const FLinearColor Heading(0.95f, 0.78f, 0.42f);
	const FLinearColor Ok(0.85f, 0.85f, 0.75f);
	const FLinearColor Bad(0.95f, 0.45f, 0.35f);
}

// ---- Button ----

void UDAAdminCommandButton::PostInitProperties()
{
	Super::PostInitProperties();
	OnClicked.AddUniqueDynamic(this, &UDAAdminCommandButton::HandleClicked);
}

void UDAAdminCommandButton::HandleClicked()
{
	if (UDAAdminPanel* Owner = Panel.Get())
	{
		Owner->RunTemplate(Command);
	}
}

// ---- Panel ----

UDAAdminComponent* UDAAdminPanel::GetAdmin() const
{
	return UDAAdminComponent::FindFor(GetOwningPlayer());
}

TSharedRef<SWidget> UDAAdminPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Build();
	}
	return Super::RebuildWidget();
}

void UDAAdminPanel::NativeConstruct()
{
	Super::NativeConstruct();
	if (UDAAdminComponent* Admin = GetAdmin())
	{
		Admin->OnCommandResult.AddUniqueDynamic(this, &UDAAdminPanel::HandleResult);
		Admin->OnRoleChanged.AddUniqueDynamic(this, &UDAAdminPanel::HandleRoleChanged);
		BoundAdmin = Admin;
	}
	RefreshTitle();
}

void UDAAdminPanel::NativeDestruct()
{
	if (UDAAdminComponent* Admin = BoundAdmin.Get())
	{
		Admin->OnCommandResult.RemoveDynamic(this, &UDAAdminPanel::HandleResult);
		Admin->OnRoleChanged.RemoveDynamic(this, &UDAAdminPanel::HandleRoleChanged);
	}
	BoundAdmin.Reset();
	Super::NativeDestruct();
}

void UDAAdminPanel::OnShown()
{
	RefreshTitle();
	RefreshPlayers();
}

// ---- Builders ----

UTextBlock* UDAAdminPanel::MakeText(const FString& Text, int32 SizeDelta, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = FMath::Max(6, GetDefault<UDAAdminSettings>()->PanelFontSize + SizeDelta);
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetAutoWrapText(true);
	return Block;
}

UDAAdminCommandButton* UDAAdminPanel::MakeButton(const FString& Label, const FString& Template)
{
	UDAAdminCommandButton* Button = WidgetTree->ConstructWidget<UDAAdminCommandButton>(UDAAdminCommandButton::StaticClass());
	Button->Command = Template;
	Button->Panel = this;
	Button->SetBackgroundColor(Template.StartsWith(TEXT("#tab:")) ? DAAdminPanelStyle::TabButton : DAAdminPanelStyle::Button);
	Button->SetToolTipText(FText::FromString(Template.StartsWith(TEXT("#")) ? Label : TEXT("da ") + Template));
	UTextBlock* Text = MakeText(Label, -1);
	Text->SetAutoWrapText(false);
	if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Button->AddChild(Text)))
	{
		ButtonSlot->SetPadding(FMargin(6.f, 2.f));
	}
	return Button;
}

/** Text boxes come with the engine's large default font; match them to the rest of the panel (hint text included). */
static void DAAdminStyleField(UEditableTextBox& Field)
{
	FEditableTextBoxStyle Style = Field.GetWidgetStyle();
	Style.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FMath::Max(6, GetDefault<UDAAdminSettings>()->PanelFontSize)));
	Field.SetWidgetStyle(Style);
}

UWidget* UDAAdminPanel::MakeField(const FString& Hint, float Width, TObjectPtr<UEditableTextBox>& OutField)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(Width);
	OutField = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	OutField->SetHintText(FText::FromString(Hint));
	DAAdminStyleField(*OutField);
	Box->AddChild(OutField);
	return Box;
}

UWrapBox* UDAAdminPanel::MakeButtonGroup(UVerticalBox* Page, const FString& Heading)
{
	if (UVerticalBoxSlot* HeadSlot = Page->AddChildToVerticalBox(MakeText(Heading, 1, DAAdminPanelStyle::Heading)))
	{
		HeadSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 2.f));
	}
	UWrapBox* Group = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass());
	Group->SetInnerSlotPadding(FVector2D(4.f, 4.f));
	Page->AddChildToVerticalBox(Group);
	return Group;
}

namespace DAAdminPanelBuild
{
	struct FButtonSpec
	{
		const TCHAR* Label;
		const TCHAR* Command;
	};

	static void AddButtons(UWrapBox* Group, TFunctionRef<UDAAdminCommandButton*(const FString&, const FString&)> Make,
		std::initializer_list<FButtonSpec> Buttons)
	{
		for (const FButtonSpec& B : Buttons)
		{
			Group->AddChildToWrapBox(Make(B.Label, B.Command));
		}
	}
}
using DAAdminPanelBuild::AddButtons;

void UDAAdminPanel::Build()
{
	using namespace DAAdminPanelStyle;
	bBuilt = true;
	const auto Make = [this](const FString& Label, const FString& Template) { return MakeButton(Label, Template); };

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Canvas;

	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(Window);
	Frame->SetPadding(FMargin(10.f));
	if (UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(Frame))
	{
		// Right side of the screen, full height minus margins, fixed width.
		FrameSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 1.f));
		FrameSlot->SetAlignment(FVector2D(1.f, 0.f));
		FrameSlot->SetOffsets(FMargin(-12.f, 70.f, 560.f, 70.f));
	}

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Frame->SetContent(Column);

	// Title row: role and close.
	UHorizontalBox* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Title = MakeText(TEXT("Admin"), 3, Heading);
	if (UHorizontalBoxSlot* TitleSlot = TitleRow->AddChildToHorizontalBox(Title))
	{
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	TitleRow->AddChildToHorizontalBox(MakeButton(TEXT("Close"), TEXT("#close")));
	Column->AddChildToVerticalBox(TitleRow);

	// Tabs.
	UWrapBox* Tabs = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass());
	Tabs->SetInnerSlotPadding(FVector2D(4.f, 4.f));
	AddButtons(Tabs, Make, {
		{TEXT("Quick"), TEXT("#tab:0")}, {TEXT("Players"), TEXT("#tab:1")}, {TEXT("World"), TEXT("#tab:2")},
		{TEXT("Spawn"), TEXT("#tab:3")}, {TEXT("Help"), TEXT("#tab:4")}, {TEXT("Build"), TEXT("#tab:5")}});
	if (UVerticalBoxSlot* TabSlot = Column->AddChildToVerticalBox(Tabs))
	{
		TabSlot->SetPadding(FMargin(0.f, 6.f));
	}

	Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass());
	if (UVerticalBoxSlot* PagesSlot = Column->AddChildToVerticalBox(Pages))
	{
		PagesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	const auto NewPage = [this]()
	{
		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Scroll->AddChild(Page);
		Pages->AddChild(Scroll);
		return Page;
	};

	// ---- Quick ----
	{
		UVerticalBox* Page = NewPage();
		AddButtons(MakeButtonGroup(Page, TEXT("Me")), Make, {
			{TEXT("Fly"), TEXT("fly")}, {TEXT("Ghost"), TEXT("ghost")}, {TEXT("Walk"), TEXT("walk")}, {TEXT("God"), TEXT("god")},
			{TEXT("Heal"), TEXT("heal")}, {TEXT("Speed 1"), TEXT("speed 1")}, {TEXT("Speed 3"), TEXT("speed 3")},
			{TEXT("Speed 10"), TEXT("speed 10")}, {TEXT("Teleport to aim"), TEXT("tp target")}, {TEXT("Forward 10 m"), TEXT("tpf")},
			{TEXT("Where am I"), TEXT("where")}, {TEXT("Who am I"), TEXT("whoami")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Around me")), Make, {
			{TEXT("Inspect aimed"), TEXT("inspect")}, {TEXT("Inspect me"), TEXT("inspect me")}, {TEXT("Kill aimed"), TEXT("kill")}, {TEXT("Kill all 30 m"), TEXT("killall")}, {TEXT("Remove aimed"), TEXT("despawn")},
			{TEXT("Remove all 40 m"), TEXT("despawn 40")}, {TEXT("Remove my spawns"), TEXT("despawn spawned")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Info")), Make, {
			{TEXT("Clock"), TEXT("clock")}, {TEXT("Simulation"), TEXT("sim")}, {TEXT("Players"), TEXT("players")},
			{TEXT("Weather"), TEXT("weather")}, {TEXT("Quest boards"), TEXT("quests")}, {TEXT("My standing"), TEXT("standing")}});

		AddButtons(MakeButtonGroup(Page, TEXT("Overlays")), Make, {
			{TEXT("NPCs"), TEXT("overlay npcs")}, {TEXT("Enemies"), TEXT("overlay enemies")}, {TEXT("Players"), TEXT("overlay players")},
			{TEXT("Sim"), TEXT("overlay sim")}, {TEXT("Perf"), TEXT("overlay perf")}, {TEXT("Nav mesh"), TEXT("overlay nav")},
			{TEXT("All"), TEXT("overlay all on")}, {TEXT("Off"), TEXT("overlay off")}});

		const TMap<FString, FString>& Custom = GetDefault<UDAAdminSettings>()->CustomButtons;
		if (Custom.Num() > 0)
		{
			UWrapBox* Group = MakeButtonGroup(Page, TEXT("Custom (Project Settings > DarkAge Admin)"));
			for (const TPair<FString, FString>& Pair : Custom)
			{
				Group->AddChildToWrapBox(MakeButton(Pair.Key, Pair.Value));
			}
		}
	}

	// ---- Players ----
	{
		UVerticalBox* Page = NewPage();
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Row->AddChildToHorizontalBox(MakeField(TEXT("Player (empty = me)"), 220.f, PlayerField));
		Row->AddChildToHorizontalBox(MakeButton(TEXT("Refresh list"), TEXT("#players")));
		Page->AddChildToVerticalBox(Row);

		AddButtons(MakeButtonGroup(Page, TEXT("Selected player")), Make, {
			{TEXT("Go to"), TEXT("goto {player}")}, {TEXT("Bring"), TEXT("bring {player}")}, {TEXT("Heal"), TEXT("heal {player}")},
			{TEXT("God on"), TEXT("god on {player}")}, {TEXT("God off"), TEXT("god off {player}")}, {TEXT("Where"), TEXT("where {player}")},
			{TEXT("Standing"), TEXT("standing {player}")}, {TEXT("Inspect"), TEXT("inspect {player}")}, {TEXT("Kick"), TEXT("kick {player}")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Moderation (saved)")), Make, {
			{TEXT("Mute 1h"), TEXT("mute {player} 1h")}, {TEXT("Unmute"), TEXT("unmute {player}")},
			{TEXT("Ban 1d"), TEXT("ban {player} 1d")}, {TEXT("Ban 7d"), TEXT("ban {player} 7d")}, {TEXT("Ban perm"), TEXT("ban {player} perm")},
			{TEXT("Unban"), TEXT("unban {player}")}, {TEXT("Bans"), TEXT("bans")}, {TEXT("Mutes"), TEXT("mutes")}, {TEXT("Saved roles"), TEXT("roles")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Role (saved)")), Make, {
			{TEXT("Player"), TEXT("role {player} none")}, {TEXT("Moderator"), TEXT("role {player} mod")},
			{TEXT("Game Master"), TEXT("role {player} gm")}, {TEXT("Developer"), TEXT("role {player} dev")}});

		if (UVerticalBoxSlot* HeadSlot = Page->AddChildToVerticalBox(MakeText(TEXT("Online"), 1, Heading)))
		{
			HeadSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 2.f));
		}
		PlayerList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Page->AddChildToVerticalBox(PlayerList);
	}

	// ---- World ----
	{
		UVerticalBox* Page = NewPage();
		AddButtons(MakeButtonGroup(Page, TEXT("Time of day")), Make, {
			{TEXT("Midnight"), TEXT("time 0")}, {TEXT("Dawn"), TEXT("time 6")}, {TEXT("Morning"), TEXT("time 9")}, {TEXT("Noon"), TEXT("time 12")},
			{TEXT("Afternoon"), TEXT("time 15")}, {TEXT("Dusk"), TEXT("time 18")}, {TEXT("Night"), TEXT("time 21")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Time speed")), Make, {
			{TEXT("Pause"), TEXT("timescale pause")}, {TEXT("Normal"), TEXT("timescale reset")}, {TEXT("x10"), TEXT("timescale 10")},
			{TEXT("x60"), TEXT("timescale 60")}, {TEXT("x600"), TEXT("timescale 600")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Skip ahead")), Make, {
			{TEXT("1 hour"), TEXT("skip 1h")}, {TEXT("6 hours"), TEXT("skip 6h")}, {TEXT("1 day"), TEXT("skip 1d")}, {TEXT("1 week"), TEXT("skip 7d")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Weather everywhere")), Make, {
			{TEXT("Clear"), TEXT("weather clear")}, {TEXT("Overcast"), TEXT("weather overcast")}, {TEXT("Rain"), TEXT("weather rain")},
			{TEXT("Storm"), TEXT("weather storm")}, {TEXT("Fog"), TEXT("weather fog")}, {TEXT("Snow"), TEXT("weather snow")},
			{TEXT("List regions"), TEXT("weather")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Quests")), Make, {
			{TEXT("Boards"), TEXT("quests")}, {TEXT("Refill boards"), TEXT("quests refresh")}});
	}

	// ---- Spawn ----
	{
		UVerticalBox* Page = NewPage();
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Row->AddChildToHorizontalBox(MakeField(TEXT("Count"), 70.f, CountField));
		Row->AddChildToHorizontalBox(MakeField(TEXT("Filter enemies"), 180.f, FilterField));
		Row->AddChildToHorizontalBox(MakeButton(TEXT("Filter"), TEXT("#enemies")));
		Page->AddChildToVerticalBox(Row);

		if (UVerticalBoxSlot* HeadSlot = Page->AddChildToVerticalBox(MakeText(TEXT("Enemies and animals (spawn where you aim)"), 1, Heading)))
		{
			HeadSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 2.f));
		}
		EnemyList = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass());
		EnemyList->SetInnerSlotPadding(FVector2D(4.f, 4.f));
		Page->AddChildToVerticalBox(EnemyList);

		UVerticalBox* Items = Page;
		if (UVerticalBoxSlot* HeadSlot = Items->AddChildToVerticalBox(MakeText(TEXT("Items and coin (to the Players tab's player, or me)"), 1, Heading)))
		{
			HeadSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 2.f));
		}
		UHorizontalBox* ItemRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ItemRow->AddChildToHorizontalBox(MakeField(TEXT("Item ID"), 200.f, ItemField));
		ItemRow->AddChildToHorizontalBox(MakeButton(TEXT("Give"), TEXT("give {item} {count} {player}")));
		Items->AddChildToVerticalBox(ItemRow);
		AddButtons(MakeButtonGroup(Page, TEXT("Coin")), Make, {
			{TEXT("+1 shilling"), TEXT("coin 1s {player}")}, {TEXT("+1 pound"), TEXT("coin 1l {player}")},
			{TEXT("+10 pounds"), TEXT("coin 10l {player}")}, {TEXT("-1 pound"), TEXT("takecoin 1l {player}")}});
		RefreshEnemies();
	}

	// ---- Help ----
	{
		UVerticalBox* Page = NewPage();
		Page->AddChildToVerticalBox(MakeText(TEXT(
			"Every button sends a \"da\" command to the server, which checks your role first. "
			"Hover a button to see its command. Type any command in the line below (without \"da\") and press Enter. "
			"Fields: Player (Players tab, empty = you), Count and Item ID (Spawn tab).")));
		AddButtons(MakeButtonGroup(Page, TEXT("Lists")), Make, {
			{TEXT("All my commands"), TEXT("help")}, {TEXT("Enemy IDs"), TEXT("enemies")}, {TEXT("Factions"), TEXT("factions")}});
	}

	// ---- Build (page 5) ----
	{
		UVerticalBox* Page = NewPage();
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Row->AddChildToHorizontalBox(MakeField(TEXT("Name (bookmark or test state)"), 240.f, NameField));
		Page->AddChildToVerticalBox(Row);
		AddButtons(MakeButtonGroup(Page, TEXT("Bookmarks (this map)")), Make, {
			{TEXT("Save here"), TEXT("mark {name}")}, {TEXT("Go"), TEXT("go {name}")}, {TEXT("Delete"), TEXT("unmark {name}")},
			{TEXT("List"), TEXT("marks")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Test states (position, bag, coin, time, weather)")), Make, {
			{TEXT("Save"), TEXT("state save {name}")}, {TEXT("Load"), TEXT("state load {name}")}, {TEXT("Delete"), TEXT("state delete {name}")},
			{TEXT("List"), TEXT("state list")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Place block-out props (where you aim)")), Make, {
			{TEXT("Cube"), TEXT("place cube")}, {TEXT("Big cube"), TEXT("place cube 4")}, {TEXT("Sphere"), TEXT("place sphere")},
			{TEXT("Cylinder"), TEXT("place cylinder")}, {TEXT("Cone"), TEXT("place cone")}, {TEXT("Plane"), TEXT("place plane 4")},
			{TEXT("Select aimed"), TEXT("select")}, {TEXT("Grid"), TEXT("grid")}});
		AddButtons(MakeButtonGroup(Page, TEXT("Edit selected prop")), Make, {
			{TEXT("X+"), TEXT("nudge 1 0 0")}, {TEXT("X-"), TEXT("nudge -1 0 0")}, {TEXT("Y+"), TEXT("nudge 0 1 0")}, {TEXT("Y-"), TEXT("nudge 0 -1 0")},
			{TEXT("Up"), TEXT("nudge 0 0 1")}, {TEXT("Down"), TEXT("nudge 0 0 -1")}, {TEXT("Turn +15"), TEXT("rot 15")}, {TEXT("Turn -15"), TEXT("rot -15")},
			{TEXT("Scale 1"), TEXT("scale 1")}, {TEXT("Scale 2"), TEXT("scale 2")}, {TEXT("Duplicate"), TEXT("dup")}, {TEXT("Delete"), TEXT("del")}});
		AddButtons(MakeButtonGroup(Page, TEXT("All props on this map")), Make, {
			{TEXT("Save"), TEXT("props save")}, {TEXT("Load"), TEXT("props load")}, {TEXT("Remove all"), TEXT("props clear")}, {TEXT("Count"), TEXT("props list")}});
	}

	// Command line and log, under the pages.
	UHorizontalBox* CommandRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	CommandField = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	CommandField->SetHintText(FText::FromString(TEXT("Command, e.g. weather storm 0.8 2h")));
	DAAdminStyleField(*CommandField);
	CommandField->OnTextCommitted.AddUniqueDynamic(this, &UDAAdminPanel::HandleCommandCommitted);
	if (UHorizontalBoxSlot* FieldSlot = CommandRow->AddChildToHorizontalBox(CommandField))
	{
		FieldSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	if (UVerticalBoxSlot* CommandSlot = Column->AddChildToVerticalBox(CommandRow))
	{
		CommandSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 4.f));
	}

	USizeBox* LogSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LogSize->SetHeightOverride(220.f);
	LogBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	LogSize->AddChild(LogBox);
	Column->AddChildToVerticalBox(LogSize);
}

// ---- Behaviour ----

void UDAAdminPanel::RefreshTitle()
{
	if (Title)
	{
		const UDAAdminComponent* Admin = GetAdmin();
		Title->SetText(FText::FromString(FString::Printf(TEXT("Admin - %s"),
			*DAAdmin::RoleName(Admin ? Admin->GetRole() : EDAAdminRole::None))));
	}
}

void UDAAdminPanel::RefreshPlayers()
{
	if (!PlayerList)
	{
		return;
	}
	PlayerList->ClearChildren();
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	for (const APlayerState* PS : GameState->PlayerArray)
	{
		if (!PS)
		{
			continue;
		}
		const FString Name = PS->GetPlayerName();
		const FString Quoted = TEXT("\"") + Name + TEXT("\"");
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(MakeText(Name)))
		{
			NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			NameSlot->SetVerticalAlignment(VAlign_Center);
		}
		Row->AddChildToHorizontalBox(MakeButton(TEXT("Select"), TEXT("#select:") + Name));
		Row->AddChildToHorizontalBox(MakeButton(TEXT("Go to"), TEXT("goto ") + Quoted));
		Row->AddChildToHorizontalBox(MakeButton(TEXT("Bring"), TEXT("bring ") + Quoted));
		Row->AddChildToHorizontalBox(MakeButton(TEXT("Heal"), TEXT("heal ") + Quoted));
		if (UVerticalBoxSlot* RowSlot = PlayerList->AddChildToVerticalBox(Row))
		{
			RowSlot->SetPadding(FMargin(0.f, 2.f));
		}
	}
}

void UDAAdminPanel::RefreshEnemies()
{
	if (!EnemyList)
	{
		return;
	}
	EnemyList->ClearChildren();
	const FString Filter = FilterField ? FilterField->GetText().ToString().TrimStartAndEnd() : FString();
	for (const FName Id : DAEnemyPresets::GetAllIds())
	{
		const FString Name = Id.ToString();
		if (Filter.IsEmpty() || Name.Contains(Filter, ESearchCase::IgnoreCase))
		{
			EnemyList->AddChildToWrapBox(MakeButton(Name.Replace(TEXT("Enemy_"), TEXT("")).Replace(TEXT("Animal_"), TEXT("")),
				TEXT("spawn ") + Name + TEXT(" {count}")));
		}
	}
}

FString UDAAdminPanel::Fill(const FString& Template) const
{
	const FString Player = PlayerField ? PlayerField->GetText().ToString().TrimStartAndEnd() : FString();
	const FString Item = ItemField ? ItemField->GetText().ToString().TrimStartAndEnd() : FString();
	FString Count = CountField ? CountField->GetText().ToString().TrimStartAndEnd() : FString();
	if (Count.IsEmpty() || !Count.IsNumeric())
	{
		Count = TEXT("1");
	}
	FString Out = Template;
	Out.ReplaceInline(TEXT("{player}"), Player.IsEmpty() ? TEXT("me") : *(TEXT("\"") + Player + TEXT("\"")));
	Out.ReplaceInline(TEXT("{item}"), *Item);
	Out.ReplaceInline(TEXT("{count}"), *Count);
	Out.ReplaceInline(TEXT("{name}"), *(NameField ? NameField->GetText().ToString().TrimStartAndEnd() : FString()));
	return Out;
}

void UDAAdminPanel::RunTemplate(const FString& Template)
{
	if (Template.StartsWith(TEXT("#tab:")))
	{
		if (Pages)
		{
			Pages->SetActiveWidgetIndex(FCString::Atoi(*Template.Mid(5)));
		}
		if (Template == TEXT("#tab:1"))
		{
			RefreshPlayers();
		}
		return;
	}
	if (Template == TEXT("#players"))
	{
		RefreshPlayers();
		return;
	}
	if (Template == TEXT("#enemies"))
	{
		RefreshEnemies();
		return;
	}
	if (Template.StartsWith(TEXT("#select:")))
	{
		if (PlayerField)
		{
			PlayerField->SetText(FText::FromString(Template.Mid(8)));
		}
		return;
	}
	if (Template == TEXT("#close"))
	{
		if (UDAAdminUISubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UDAAdminUISubsystem>() : nullptr)
		{
			Subsystem->SetPanelOpen(false);
		}
		return;
	}

	if (Template.Contains(TEXT("{name}")) && (!NameField || NameField->GetText().IsEmpty()))
	{
		AddLogLine(TEXT("Type a name first."), false);
		return;
	}
	if (Template.Contains(TEXT("{item}")) && (!ItemField || ItemField->GetText().IsEmpty()))
	{
		AddLogLine(TEXT("Type an item ID first."), false);
		return;
	}
	if (UDAAdminComponent* Admin = GetAdmin())
	{
		const FString Line = Fill(Template);
		AddLogLine(TEXT("> ") + Line, true);
		Admin->RunCommand(Line);
	}
}

void UDAAdminPanel::HandleCommandCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod != ETextCommit::OnEnter)
	{
		return;
	}
	FString Line = Text.ToString().TrimStartAndEnd();
	if (Line.StartsWith(TEXT("da ")))
	{
		Line.RightChopInline(3);
	}
	if (!Line.IsEmpty())
	{
		RunTemplate(Line);
	}
	if (CommandField)
	{
		CommandField->SetText(FText::GetEmpty());
	}
}

void UDAAdminPanel::HandleResult(bool bOk, const FString& Message)
{
	TArray<FString> Lines;
	Message.ParseIntoArrayLines(Lines, /*bCullEmpty*/ true);
	for (const FString& Line : Lines)
	{
		AddLogLine(Line, bOk);
	}
}

void UDAAdminPanel::HandleRoleChanged(EDAAdminRole NewRole)
{
	RefreshTitle();
}

void UDAAdminPanel::AddLogLine(const FString& Line, bool bOk)
{
	if (!LogBox || !WidgetTree)
	{
		return;
	}
	LogBox->AddChild(MakeText(Line, -1, bOk ? DAAdminPanelStyle::Ok : DAAdminPanelStyle::Bad));
	const int32 MaxLines = GetDefault<UDAAdminSettings>()->PanelLogLines;
	while (LogBox->GetChildrenCount() > MaxLines)
	{
		LogBox->RemoveChildAt(0);
	}
	LogBox->ScrollToEnd();
}
