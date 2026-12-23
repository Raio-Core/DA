// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIDamageNumbers.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Combat/DACombatFeedbackSubsystem.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "DAUIUserPrefs.h"
#include "DAUIWidgets.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

TSharedRef<SWidget> UDAUIDamageNumbers::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = Canvas;
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UDAUIDamageNumbers::NativeConstruct()
{
	Super::NativeConstruct();
	UDACombatFeedbackSubsystem* Feedback = GetWorld() ? GetWorld()->GetSubsystem<UDACombatFeedbackSubsystem>() : nullptr;
	if (Feedback && !HitHandle.IsValid())
	{
		HitHandle = Feedback->OnHit.AddUObject(this, &UDAUIDamageNumbers::HandleHit);
	}
}

void UDAUIDamageNumbers::NativeDestruct()
{
	if (UDACombatFeedbackSubsystem* Feedback = GetWorld() ? GetWorld()->GetSubsystem<UDACombatFeedbackSubsystem>() : nullptr)
	{
		Feedback->OnHit.Remove(HitHandle);
	}
	HitHandle.Reset();
	Super::NativeDestruct();
}

void UDAUIDamageNumbers::HandleHit(const FDAHitFeedback& Hit, bool bTaken)
{
	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	if (Hit.Damage <= 0 || !Settings.bDamageNumbers || !UDAUIUserPrefs::Get().bShowDamageNumbers)
	{
		return;
	}
	while (Numbers.Num() >= FMath::Max(1, Settings.MaxNumbers))
	{
		Numbers.RemoveAt(0);
	}
	FNumber& Number = Numbers.AddDefaulted_GetRef();
	Number.Location = Hit.Location;
	Number.Style = FDACombatFeedbackRules::NumberStyle(Hit, bTaken, Settings);
	Number.Damage = Hit.Damage;
	Number.Side = NextSide;
	NextSide = -NextSide;
}

void UDAUIDamageNumbers::Dress(UTextBlock& Label, const FNumber& Number) const
{
	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	FSlateFontInfo Font = Label.GetFont();
	Font.Size = FMath::Max(6, FMath::RoundToInt(Settings.NumberFontSize * Number.Style.SizeScale));
	Label.SetFont(Font);
	Label.SetText(FText::AsNumber(Number.Damage));
	Label.SetColorAndOpacity(FSlateColor(Number.Style.Colour));
}

void UDAUIDamageNumbers::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	const float Life = FMath::Max(0.1f, Settings.NumberSeconds);
	for (FNumber& Number : Numbers)
	{
		Number.Age += InDeltaTime;
	}
	Numbers.RemoveAll([Life](const FNumber& Number) { return Number.Age >= Life; });

	while (Pool.Num() < Numbers.Num() && Canvas && WidgetTree)
	{
		UTextBlock* Label = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), Settings.NumberFontSize);
		Label->SetJustification(ETextJustify::Center);
		Label->SetShadowOffset(FVector2D(1.f, 1.f));
		Label->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Label);
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		Label->SetVisibility(ESlateVisibility::Collapsed);
		Pool.Add(Label);
	}

	APlayerController* PC = GetOwningPlayer();
	FVector ViewLocation = FVector::ZeroVector;
	FRotator ViewRotation = FRotator::ZeroRotator;
	if (PC)
	{
		PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	const FVector Right = FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Y);
	for (int32 Index = 0; Index < Pool.Num(); ++Index)
	{
		UTextBlock* Label = Pool[Index];
		FVector2D Position;
		bool bVisible = false;
		if (PC && Numbers.IsValidIndex(Index))
		{
			const FNumber& Number = Numbers[Index];
			const float Alpha = Number.Age / Life;
			const FVector2D Offset = FDACombatFeedbackRules::NumberOffset(Number.Style.Motion, Alpha, Number.Side) * Settings.NumberTravel;
			const FVector Where = Number.Location + Right * Offset.X + FVector(0.0, 0.0, Offset.Y);
			bVisible = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Where, Position, true);
			if (bVisible)
			{
				Dress(*Label, Number);
				Label->SetRenderOpacity(FDACombatFeedbackRules::NumberOpacity(Alpha));
				if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Label->Slot))
				{
					PanelSlot->SetPosition(Position);
				}
			}
		}
		Label->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}
