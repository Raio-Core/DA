// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUILoopFeed.generated.h"

class UProgressBar;
class UTextBlock;
class UVerticalBox;

/**
 * The first loop's always-on feedback: a short feed of what just happened ("+2 Log", "+9d", "You need the right tool")
 * on the right of the screen, and a progress bar while a craft runs. Read-only; fed by UDAUILoopSubsystem.
 */
UCLASS()
class DAUI_API UDAUILoopFeed : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Adds a line that fades after a few seconds. The oldest goes when there are too many. */
	void AddLine(const FText& Text, const FLinearColor& Color);

	/** Shows the craft bar for Seconds (0 hides it again at once). */
	void StartCraft(const FText& Name, float Seconds);
	void StopCraft();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	struct FLine
	{
		TObjectPtr<UTextBlock> Text;
		float Age = 0.f;
	};

	UPROPERTY(Transient) TObjectPtr<UVerticalBox> LineBox;
	UPROPERTY(Transient) TObjectPtr<UWidget> CraftBox;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> CraftBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CraftText;

	/** Widgets are also children of LineBox, which keeps them alive. */
	TArray<FLine> Lines;
	float CraftSeconds = 0.f;
	float CraftElapsed = 0.f;
};
