// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Journal/DAUIJournalLogic.h"
#include "DAUIDiscoveryBanner.generated.h"

class UBorder;
class UTextBlock;

/** The banner under the compass when you find or learn something. Shows one at a time and fades between them. */
UCLASS()
class DAUI_API UDAUIDiscoveryBanner : public UUserWidget
{
	GENERATED_BODY()

public:
	void Enqueue(const FDAUIJournalBanner& Banner);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void ShowNext();

	UPROPERTY(Transient) TObjectPtr<UBorder> Frame;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BodyText;

	TArray<FDAUIJournalBanner> Queue;
	/** Seconds the current banner has been up, and how long it stays. */
	float Age = 0.f;
	float Life = 0.f;
};
