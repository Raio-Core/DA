// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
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
#include "Components/WrapBox.h"
#include "DAAdmin.h"
#include "DAAdminComponent.h"
#include "DAAdminCore.h"
#include "DAAdminSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"

void UDAAdminCommandButton::PostInitProperties()
{
	Super::PostInitProperties();
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		OnClicked.AddUniqueDynamic(this, &UDAAdminCommandButton::HandleClicked);
	}
}

void UDAAdminCommandButton::HandleClicked()
{
	OnCommand.Broadcast(CommandLine);
}

UDAAdminPanel::UDAAdminPanel(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	auto Quick = [this](const TCHAR* Label, const TCHAR* Command)
	{
		FDAAdminQuickCommand Entry;
		Entry.Label = FText::FromString(Label);
		Entry.Command = Command;
		QuickCommands.Add(Entry);
	};
	Quick(TEXT("Help"), TEXT("help"));
	Quick(TEXT("Who am I"), TEXT("whoami"));
	Quick(TEXT("Players"), TEXT("players"));
	Quick(TEXT("Watch stats"), TEXT("watch stats"));
	Quick(TEXT("Watch sim"), TEXT("watch sim"));
	Quick(TEXT("Watch off"), TEXT("watch off"));
	Quick(TEXT("Heal"), TEXT("heal"));
	Quick(TEXT("God"), TEXT("god"));
	Quick(TEXT("Fly"), TEXT("fly"));
	Quick(TEXT("Noclip"), TEXT("noclip"));
	Quick(TEXT("Walk"), TEXT("walk"));
	Quick(TEXT("Go to aim"), TEXT("tpaim"));
	Quick(TEXT("Morning"), TEXT("time 7"));
	Quick(TEXT("Night"), TEXT("time 22"));
	Quick(TEXT("Pause sim"), TEXT("simpause"));
	Quick(TEXT("Zone"), TEXT("zone"));
	Quick(TEXT("NPCs near"), TEXT("npcs"));
	Quick(TEXT("Markets"), TEXT("market"));
	Quick(TEXT("Guilds"), TEXT("guilds"));
	Quick(TEXT("Audit"), TEXT("audit"));
	Quick(TEXT("Block"), TEXT("block"));
	Quick(TEXT("Wall"), TEXT("prefab wall"));
	Quick(TEXT("Undo build"), TEXT("blocks undo"));
}

bool UDAAdminPanel::Toggle(UWorld* World)
{
#if WITH_DA_ADMIN
	APlayerController* Controller = GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr;
	UDAAdminComponent* Admin = UDAAdminComponent::FindFor(Controller);
	if (!Admin)
	{
		UE_LOG(LogDAAdmin, Warning, TEXT("Admin panel: no admin channel yet (not connected to a server with the admin suite?)."));
		return false;
	}
	if (UDAAdminPanel* Open = Admin->LocalPanel.Get())
	{
		Open->ClosePanel();
		return false;
	}
	TSubclassOf<UDAAdminPanel> PanelClass = GetDefault<UDAAdminSettings>()->PanelClass.LoadSynchronous();
	if (!PanelClass)
	{
		PanelClass = UDAAdminPanel::StaticClass();
	}
	UDAAdminPanel* Panel = CreateWidget<UDAAdminPanel>(Controller, PanelClass);
	if (!Panel)
	{
		return false;
	}
	Panel->AddToViewport(1000);
	Admin->LocalPanel = Panel;
	Admin->bLocalPanelOpen = true;
	return true;
#else
	return false;
#endif
}

void UDAAdminPanel::SendCommand(const FString& CommandLine)
{
	const FString Trimmed = CommandLine.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return;
	}
	AddLogLine(FString::Printf(TEXT("> %s"), *Trimmed), AccentColor);
	History.Add(Trimmed);
	if (UDAAdminComponent* Admin = GetAdminComponent())
	{
		Admin->RequestCommand(Trimmed);
	}
	else
	{
		AddLogLine(TEXT("No admin channel."), ErrorColor);
	}
}

void UDAAdminPanel::ClosePanel()
{
	RemoveFromParent();
}

UDAAdminComponent* UDAAdminPanel::GetAdminComponent() const
{
	return UDAAdminComponent::FindFor(GetOwningPlayer());
}

TSharedRef<SWidget> UDAAdminPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		WidgetTree->RootWidget = BuildLayout(*WidgetTree);
	}
	return Super::RebuildWidget();
}

UTextBlock* UDAAdminPanel::MakeText(UWidgetTree& Tree, const FString& Content, const FLinearColor& Color, int32 Size) const
{
	UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
	Block->SetText(FText::FromString(Content));
	FSlateFontInfo UseFont = Font.FontObject ? Font : FCoreStyle::GetDefaultFontStyle("Regular", Size);
	UseFont.Size = Size;
	Block->SetFont(UseFont);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetAutoWrapText(true);
	return Block;
}

UWidget* UDAAdminPanel::BuildLayout(UWidgetTree& Tree)
{
	UCanvasPanel* Canvas = Tree.ConstructWidget<UCanvasPanel>();

	USizeBox* Size = Tree.ConstructWidget<USizeBox>();
	Size->SetWidthOverride(PanelSize.X);
	Size->SetHeightOverride(PanelSize.Y);
	if (UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Size))
	{
		CanvasSlot->SetAutoSize(true);
		CanvasSlot->SetPosition(FVector2D(40.f, 40.f));
	}

	UBorder* Frame = Tree.ConstructWidget<UBorder>();
	Frame->SetBrushColor(BackgroundColor);
	Frame->SetPadding(FMargin(10.f));
	Size->AddChild(Frame);

	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
	Frame->SetContent(Column);

	HeaderText = MakeText(Tree, TEXT("DarkAge admin"), AccentColor, FontSize + 3);
	Column->AddChildToVerticalBox(HeaderText);

	UWrapBox* Buttons = Tree.ConstructWidget<UWrapBox>();
	Buttons->SetInnerSlotPadding(FVector2D(4.f, 4.f));
	for (const FDAAdminQuickCommand& Quick : QuickCommands)
	{
		UDAAdminCommandButton* Button = Tree.ConstructWidget<UDAAdminCommandButton>();
		Button->CommandLine = Quick.Command;
		Button->SetBackgroundColor(ButtonColor);
		Button->SetToolTipText(FText::FromString(Quick.Command));
		Button->AddChild(MakeText(Tree, Quick.Label.ToString(), TextColor, FontSize));
		Button->OnCommand.AddUObject(this, &UDAAdminPanel::SendCommand);
		Buttons->AddChildToWrapBox(Button);
	}
	if (UVerticalBoxSlot* ButtonsSlot = Column->AddChildToVerticalBox(Buttons))
	{
		ButtonsSlot->SetPadding(FMargin(0.f, 6.f));
	}

	WatchText = MakeText(Tree, FString(), AccentColor, FontSize);
	Column->AddChildToVerticalBox(WatchText);

	LogBox = Tree.ConstructWidget<UScrollBox>();
	if (UVerticalBoxSlot* LogSlot = Column->AddChildToVerticalBox(LogBox))
	{
		LogSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LogSlot->SetPadding(FMargin(0.f, 6.f));
	}

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	CommandBox = Tree.ConstructWidget<UEditableTextBox>();
	CommandBox->SetHintText(FText::FromString(TEXT("Type a command (help) and press Enter")));
	CommandBox->OnTextCommitted.AddDynamic(this, &UDAAdminPanel::HandleCommandCommitted);
	if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(CommandBox))
	{
		BoxSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	UDAAdminCommandButton* Close = Tree.ConstructWidget<UDAAdminCommandButton>();
	Close->SetBackgroundColor(ButtonColor);
	Close->AddChild(MakeText(Tree, TEXT("Close"), TextColor, FontSize));
	Close->OnClicked.AddDynamic(this, &UDAAdminPanel::ClosePanel);
	if (UHorizontalBoxSlot* CloseSlot = Row->AddChildToHorizontalBox(Close))
	{
		CloseSlot->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	}
	Column->AddChildToVerticalBox(Row);
	return Canvas;
}

void UDAAdminPanel::NativeConstruct()
{
	Super::NativeConstruct();
	if (UDAAdminComponent* Admin = GetAdminComponent())
	{
		ReplyHandle = Admin->OnReplyNative.AddUObject(this, &UDAAdminPanel::HandleReply);
		Admin->OnWatchNative.AddWeakLambda(this, [this](const FString& Command, const TArray<FString>& Lines)
		{
			if (WatchText)
			{
				WatchText->SetText(FText::FromString(FString::Join(Lines, TEXT("\n"))));
			}
		});
		Admin->bLocalPanelOpen = true;
		Admin->LocalPanel = this;
	}
	RefreshHeader();
	if (APlayerController* Controller = GetOwningPlayer())
	{
		FInputModeGameAndUI Mode;
		if (CommandBox)
		{
			Mode.SetWidgetToFocus(CommandBox->TakeWidget());
		}
		Mode.SetHideCursorDuringCapture(false);
		Controller->SetInputMode(Mode);
		Controller->SetShowMouseCursor(true);
	}
	AddLogLine(TEXT("Admin panel. Commands run on the server and need a role; try help."), TextColor);
}

void UDAAdminPanel::NativeDestruct()
{
	if (UDAAdminComponent* Admin = GetAdminComponent())
	{
		Admin->OnReplyNative.Remove(ReplyHandle);
		Admin->OnWatchNative.RemoveAll(this);
		Admin->bLocalPanelOpen = false;
		Admin->LocalPanel.Reset();
	}
	if (APlayerController* Controller = GetOwningPlayer())
	{
		Controller->SetInputMode(FInputModeGameOnly());
		Controller->SetShowMouseCursor(false);
	}
	Super::NativeDestruct();
}

void UDAAdminPanel::RefreshHeader()
{
	if (!HeaderText)
	{
		return;
	}
	const UDAAdminComponent* Admin = GetAdminComponent();
	const EDAAdminRole Role = Admin ? Admin->GetRole() : EDAAdminRole::None;
	HeaderText->SetText(FText::FromString(FString::Printf(TEXT("DarkAge admin  -  role: %s"), FDAAdminPermissions::RoleName(Role))));
}

void UDAAdminPanel::HandleReply(bool bSucceeded, const FString& Command, const TArray<FString>& Lines)
{
	for (const FString& Line : Lines)
	{
		AddLogLine(Line, bSucceeded ? TextColor : ErrorColor);
	}
	RefreshHeader();
	OnReplyReceived(bSucceeded, Command, Lines);
}

void UDAAdminPanel::AddLogLine(const FString& Line, const FLinearColor& Color)
{
	if (!LogBox || !WidgetTree)
	{
		return;
	}
	LogBox->AddChild(MakeText(*WidgetTree, Line, Color, FontSize));
	while (LogBox->GetChildrenCount() > MaxLogLines)
	{
		LogBox->RemoveChildAt(0);
	}
	LogBox->ScrollToEnd();
}

void UDAAdminPanel::HandleCommandCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod != ETextCommit::OnEnter)
	{
		return;
	}
	SendCommand(Text.ToString());
	if (CommandBox)
	{
		CommandBox->SetText(FText::GetEmpty());
		CommandBox->SetKeyboardFocus();
	}
}
