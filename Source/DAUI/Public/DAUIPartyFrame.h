// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Parties/DAPartyComponent.h"
#include "DAUIPartyFrame.generated.h"

class UBorder;
class UButton;
class UProgressBar;
class UTextBlock;
class UVerticalBox;

/**
 * The party frame: one row per partymate (leader first) with their health, an open invite with Accept and Decline,
 * and Leave. Read-only apart from those buttons, which only call the party component's Request* functions; the
 * server decides everything. Health comes from each member's own replicated attributes, so nothing extra is sent.
 *
 * Built in C++ so it works with no asset. For styling, make a Blueprint subclass, change the Style values, and set it
 * as Party Frame Class in Project Settings > Game > DarkAge UI. A subclass that builds its own widget tree replaces
 * the C++ layout entirely and can drive itself from GetRows(), GetInvite() and the Request functions.
 */
UCLASS()
class DAUI_API UDAUIPartyFrame : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Fires after the rows were rebuilt (someone joined, left, went away, or leadership moved). For Blueprint styling. */
	UFUNCTION(BlueprintImplementableEvent, Category = "DA|Party")
	void OnPartyRowsRebuilt(int32 NumRows);

	UFUNCTION(BlueprintCallable, Category = "DA|Party")
	void AcceptInvite();

	UFUNCTION(BlueprintCallable, Category = "DA|Party")
	void DeclineInvite();

	UFUNCTION(BlueprintCallable, Category = "DA|Party")
	void LeaveParty();

	/** The local player's party component, or null before the player state has replicated. */
	UFUNCTION(BlueprintPure, Category = "DA|Party")
	UDAPartyComponent* GetPartyComponent() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// ---- Style (edit in a Blueprint subclass) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	float RowWidth = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	float HealthBarHeight = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	int32 NameFontSize = 13;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor HealthColor = FLinearColor(0.75f, 0.15f, 0.12f);

	/** Name colour for a member who is offline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor AwayColor = FLinearColor(0.5f, 0.5f, 0.5f);

	/** Put in front of the leader's name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FString LeaderMarker = TEXT("* ");

private:
	UFUNCTION() void HandleViewChanged();
	UFUNCTION() void HandleResult(EDAPartyAction Action, EDAPartyResult Result);
	UFUNCTION() void HandleAcceptClicked();
	UFUNCTION() void HandleDeclineClicked();
	UFUNCTION() void HandleLeaveClicked();

	void Bind();
	void Unbind();
	/** /invite <name>, /accept, /decline and /leaveparty in chat. */
	void RegisterChatCommands();
	void UnregisterChatCommands();
	void InviteByName(const FString& Name);
	void AnswerInviteFromChat(bool bAccept);
	/** A line in the player's own chat box (only they see it). */
	void ChatNotice(const FText& Text) const;
	void RebuildRows();
	void RefreshHealth();
	void RefreshInvite();
	double GetServerNow() const;
	FString GetSelfKey() const;

	struct FRowWidgets
	{
		FString PlayerKey;
		TWeakObjectPtr<UProgressBar> Health;
	};

	UPROPERTY(Transient) TObjectPtr<UBorder> FrameBorder;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> RowList;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> InviteBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InviteText;
	UPROPERTY(Transient) TObjectPtr<UButton> AcceptButton;
	UPROPERTY(Transient) TObjectPtr<UButton> DeclineButton;
	UPROPERTY(Transient) TObjectPtr<UButton> LeaveButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;

	TArray<FRowWidgets> Rows;
	TWeakObjectPtr<UDAPartyComponent> Bound;
	float FeedbackSecondsLeft = 0.f;
	bool bDirty = true;
};
