// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DAAdminTypes.h"
#include "DAAdminPanel.generated.h"

class UDAAdminComponent;
class UDAAdminPanel;
class UEditableTextBox;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWidgetSwitcher;
class UWrapBox;
class UWidget;

/**
 * A button that runs one command template when clicked. Templates are "da" command lines with optional
 * {player}, {item} and {count} filled from the panel's fields, or panel actions starting with "#".
 */
UCLASS()
class DAADMINUI_API UDAAdminCommandButton : public UButton
{
	GENERATED_BODY()

public:
	UPROPERTY(Transient)
	FString Command;

	TWeakObjectPtr<UDAAdminPanel> Panel;

	virtual void PostInitProperties() override;

private:
	UFUNCTION()
	void HandleClicked();
};

/**
 * The staff admin panel (F10 by default). Built entirely in C++: tabs for quick actions, players, world, spawning
 * and help, a command line, and a log of results. It has no authority of its own: every button becomes a command
 * line sent through UDAAdminComponent::RunCommand, so the server checks the role exactly as for the console.
 */
UCLASS()
class DAADMINUI_API UDAAdminPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Runs a button's template: a panel action ("#tab:2", "#players", "#select:Name", "#enemies") or a command line. */
	void RunTemplate(const FString& Template);

	/** Called when the panel is shown: refresh lists that may have changed. */
	void OnShown();

	/** Adds a line to the log (also used for local notes). */
	void AddLogLine(const FString& Line, bool bOk);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleResult(bool bOk, const FString& Message);

	UFUNCTION()
	void HandleRoleChanged(EDAAdminRole NewRole);

	UFUNCTION()
	void HandleCommandCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	void Build();
	void RefreshTitle();
	void RefreshPlayers();
	void RefreshEnemies();
	FString Fill(const FString& Template) const;
	UDAAdminComponent* GetAdmin() const;

	// Builders (need the widget tree).
	UTextBlock* MakeText(const FString& Text, int32 SizeDelta = 0, const FLinearColor& Color = FLinearColor(0.92f, 0.88f, 0.78f));
	UDAAdminCommandButton* MakeButton(const FString& Label, const FString& Template);
	/** A text field inside a fixed-width box; returns the box to add, the field in OutField. */
	UWidget* MakeField(const FString& Hint, float Width, TObjectPtr<UEditableTextBox>& OutField);
	UWrapBox* MakeButtonGroup(UVerticalBox* Page, const FString& Heading);

	UPROPERTY(Transient) TObjectPtr<UTextBlock> Title;
	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Pages;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> PlayerField;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> ItemField;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> CountField;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> FilterField;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> CommandField;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> NameField;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> PlayerList;
	UPROPERTY(Transient) TObjectPtr<UWrapBox> EnemyList;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> LogBox;

	TWeakObjectPtr<UDAAdminComponent> BoundAdmin;
	bool bBuilt = false;
};
