// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/DADeathReplay.h"
#include "DAUIDeathReplay.generated.h"

class UTextBlock;
class UVerticalBox;
struct FDAHitFeedback;

/** The fight seen from above, north up: bodies, the way they face, and an arrow for every blow. Draws one moment at a time. */
UCLASS()
class DAUI_API UDAUIDeathReplayPlan : public UUserWidget
{
	GENERATED_BODY()

public:
	void Show(const FDADeathReplay* InReplay, float InSeconds, double InRadius);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	/** The owning UDAUIDeathReplay's, which outlives this. */
	const FDADeathReplay* Replay = nullptr;
	float Seconds = 0.f;
	double Radius = 1000.0;
};

/**
 * Plays a player's last seconds back to them: the plan in slow motion, and under it each blow as it lands with how its
 * damage was worked out. Never takes the mouse or keyboard, so the player can walk on meanwhile. UDAUISubsystem creates
 * it and handles its keys. Speed, keys and what is shown are in Project Settings > DarkAge UI > Death Replay.
 */
UCLASS()
class DAUI_API UDAUIDeathReplay : public UUserWidget
{
	GENERATED_BODY()

public:
	void Play(const FDADeathReplay& InReplay);
	void Restart();
	void Stop();
	bool IsShowing() const { return bShowing; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void HandleHit(const FDAHitFeedback& Hit, bool bTaken);
	/** Lists the blows up to now. */
	void RefreshRows();

	UPROPERTY(Transient) TObjectPtr<UDAUIDeathReplayPlan> Plan;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SpeedText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> KeysText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LessonText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> Rows;

	FDADeathReplay Replay;
	FDelegateHandle HitHandle;
	double Radius = 1000.0;
	/** Seconds into the replay; past its end while it holds the last picture. */
	float Seconds = 0.f;
	float HeldSeconds = 0.f;
	int32 HitsListed = INDEX_NONE;
	bool bShowing = false;
};
