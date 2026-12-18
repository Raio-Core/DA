// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Fonts/SlateFontInfo.h"
#include "DAAdminPanel.generated.h"

class UDAAdminComponent;
class UEditableTextBox;
class UScrollBox;
class UTextBlock;
class UWrapBox;
class UBorder;
class UWidgetTree;

DECLARE_MULTICAST_DELEGATE_OneParam(FDAAdminCommandButtonClicked, const FString& /*CommandLine*/);

/** A panel button that sends one command line when clicked (dynamic delegates cannot carry it). */
UCLASS()
class DAADMIN_API UDAAdminCommandButton : public UButton
{
	GENERATED_BODY()

public:
	UPROPERTY(Transient)
	FString CommandLine;

	FDAAdminCommandButtonClicked OnCommand;

	virtual void PostInitProperties() override;

private:
	UFUNCTION()
	void HandleClicked();
};

/** One quick button on the panel. */
USTRUCT(BlueprintType)
struct DAADMIN_API FDAAdminQuickCommand
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	FText Label;

	/** Sent as typed, e.g. "god", "time 22", "watch stats". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	FString Command;
};

/**
 * The in-game admin panel: quick buttons, a command line, and the server's replies (watched views included).
 * Built in C++ so it works with no asset; a Blueprint subclass can restyle it through the Style properties, add its
 * own quick buttons, or replace the layout entirely by giving the widget tree a root. It only ever sends command
 * text through UDAAdminComponent::RequestCommand: the server checks the role and does the work.
 *
 * Open or close it with the console command DA.Admin.Panel. Never available in Shipping.
 */
UCLASS(Blueprintable)
class DAADMIN_API UDAAdminPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Opens the panel for the local player of World, or closes it if open. Returns true when it is now open. */
	static bool Toggle(UWorld* World);

	/** Sends a command line as the local player. */
	UFUNCTION(BlueprintCallable, Category = "DA|Admin")
	void SendCommand(const FString& CommandLine);

	UFUNCTION(BlueprintCallable, Category = "DA|Admin")
	void ClosePanel();

	/** Called for every reply, after the panel shows it. */
	UFUNCTION(BlueprintImplementableEvent, Category = "DA|Admin")
	void OnReplyReceived(bool bSucceeded, const FString& Command, const TArray<FString>& Lines);

	// ---- Style (set in a Blueprint subclass's defaults) ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Style")
	FLinearColor BackgroundColor = FLinearColor(0.02f, 0.02f, 0.03f, 0.9f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Style")
	FLinearColor TextColor = FLinearColor(0.85f, 0.85f, 0.85f, 1.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Style")
	FLinearColor AccentColor = FLinearColor(0.85f, 0.68f, 0.30f, 1.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Style")
	FLinearColor ErrorColor = FLinearColor(0.9f, 0.35f, 0.3f, 1.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Style")
	FLinearColor ButtonColor = FLinearColor(0.15f, 0.15f, 0.18f, 1.f);

	/** Leave the font object empty for the engine default. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Style")
	FSlateFontInfo Font;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "8", ClampMax = "32"))
	int32 FontSize = 11;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Style")
	FVector2D PanelSize = FVector2D(720.f, 640.f);

	/** Most reply lines kept in the log area. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "20"))
	int32 MaxLogLines = 300;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Commands")
	TArray<FDAAdminQuickCommand> QuickCommands;

	UDAAdminPanel(const FObjectInitializer& ObjectInitializer);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** Builds the C++ layout. Only used when the widget tree has no root (no Blueprint layout). */
	virtual UWidget* BuildLayout(UWidgetTree& Tree);

private:
	UDAAdminComponent* GetAdminComponent() const;
	UTextBlock* MakeText(UWidgetTree& Tree, const FString& Content, const FLinearColor& Color, int32 Size) const;
	void HandleReply(bool bSucceeded, const FString& Command, const TArray<FString>& Lines);
	void AddLogLine(const FString& Line, const FLinearColor& Color);
	void RefreshHeader();

	UFUNCTION()
	void HandleCommandCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> CommandBox;

	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> LogBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WatchText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeaderText;

	TArray<FString> History;
	FDelegateHandle ReplyHandle;
};
