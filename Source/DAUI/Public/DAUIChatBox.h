// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Chat/DAChatCommands.h"
#include "Chat/DAChatTypes.h"
#include "Guilds/DAGuildComponent.h"
#include "Types/SlateEnums.h"
#include "DAUIChatBox.generated.h"

class UBorder;
class UDAChatComponent;
class UDAUISlotButton;
class UEditableTextBox;
class UScrollBox;
class UTextBlock;

/**
 * The chat box: channel tabs, a scrollback of received lines and a line to type in. Built in C++ (no asset needed),
 * styled from a Blueprint subclass through the properties below and the OnLineAdded event.
 *
 * Reads lines from the local player's UDAChatComponent and only ever calls its Request* functions; the server
 * decides who hears what. Slash commands are read by DAChatCommands::ParseLine; ones chat doesn't know are offered
 * to UDAUIChatSubsystem's command handlers (the admin suite can register its own there).
 *
 * Created and opened by UDAUIChatSubsystem: Enter opens it, / opens it with a slash typed, Enter sends, Escape closes.
 */
UCLASS()
class DAUI_API UDAUIChatBox : public UUserWidget
{
	GENERATED_BODY()

public:
	UDAUIChatBox(const FObjectInitializer& ObjectInitializer);

	/** Shows the input line with Prefill in it and gives it keyboard focus. */
	void OpenInput(const FString& Prefill);

	/** Hides the input line and gives input back to the game. */
	void CloseInput();

	bool IsInputOpen() const { return bInputOpen; }

	// ---- Styling (set in a Blueprint subclass) ----

	/** Size of the whole box in slate units. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|Chat")
	FVector2D BoxSize = FVector2D(460.f, 230.f);

	/** Where the box's bottom-left corner sits, measured from the screen's bottom-left. Clear of the vitals by default. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|Chat")
	FVector2D ScreenOffset = FVector2D(24.f, -190.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|Chat", meta = (ClampMin = "8", ClampMax = "32"))
	int32 FontSize = 13;

	/** Lines kept on screen; older ones are dropped from the widget (the component keeps its own history). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|Chat", meta = (ClampMin = "10", ClampMax = "1000"))
	int32 MaxLines = 150;

	/** Background opacity while nobody is typing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|Chat", meta = (ClampMin = "0", ClampMax = "1"))
	float IdleOpacity = 0.35f;

	/** Background opacity while typing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|Chat", meta = (ClampMin = "0", ClampMax = "1"))
	float ActiveOpacity = 0.85f;

	/** Text colour per channel. Missing channels use white. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|Chat")
	TMap<EDAChatChannel, FLinearColor> ChannelColors;

	/** Tabs in order. Remove ones you don't want (an empty list shows just All). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|Chat")
	TArray<EDAChatTab> Tabs;

	// ---- Styling events ----

	/** After a line's text block is made and coloured; restyle it here. */
	UFUNCTION(BlueprintImplementableEvent, Category = "DA|Chat")
	void OnLineAdded(UTextBlock* Line, const FDAChatMessage& Message);

	UFUNCTION(BlueprintImplementableEvent, Category = "DA|Chat")
	void OnInputOpened();

	UFUNCTION(BlueprintImplementableEvent, Category = "DA|Chat")
	void OnInputClosed();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UFUNCTION()
	void HandleTextChanged(const FText& Text);

	UFUNCTION()
	void HandleTabClicked(UDAUISlotButton* Button);

	UFUNCTION()
	void HandleMessage(const FDAChatMessage& Message);

	UFUNCTION()
	void HandleResult(EDAChatChannel Channel, EDAChatResult Result);

	/** A refused guild action (rank too low, treasury not empty...) as a line in chat, so the player knows why. */
	UFUNCTION()
	void HandleGuildResult(EDAGuildAction Action, EDAGuildResult Result);

	UDAChatComponent* FindChat() const;
	void BindChat(UDAChatComponent* Chat);
	void UnbindChat();
	void Submit(const FString& Line);
	void Notice(const FString& Text);
	void SetTab(EDAChatTab Tab);
	void RebuildLines();
	void AddLine(const FDAChatMessage& Message);
	void UpdateChannelHint();
	void ApplyOpacity();
	FLinearColor ColorFor(EDAChatChannel Channel) const;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> Lines;

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> Input;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ChannelHint;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDAUISlotButton>> TabButtons;

	TWeakObjectPtr<UDAChatComponent> BoundChat;
	TWeakObjectPtr<UDAGuildComponent> BoundGuild;
	EDAChatTab CurrentTab = EDAChatTab::All;
	EDAChatChannel DefaultChannel = EDAChatChannel::Nearby;
	FString DefaultTarget;
	bool bInputOpen = false;
	/** Set when / opened the box with a slash already typed, so the key's own character isn't added twice. */
	bool bSwallowSlash = false;
	/** The cursor was already out (dialogue, minimap layout, admin panel) when chat opened, so closing keeps it. */
	bool bCursorWasShown = false;
};
