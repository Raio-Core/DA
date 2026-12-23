// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIEscortMarker.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAQuestComponent.h"
#include "DAUIQuestLogic.h"
#include "DAUISettings.h"
#include "DAUIUserPrefs.h"
#include "DAUIWidgets.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Rendering/DrawElements.h"
#include "SimulationNpc/DASimulationNpc.h"

#define LOCTEXT_NAMESPACE "DAUIEscortMarker"

namespace
{
	/** Room on each side of the arrow. */
	constexpr float ArrowMargin = 12.f;
	constexpr float BodySearchInterval = 0.5f;

	float ArrowSize()
	{
		return FMath::Max(8.f, GetDefault<UDAUISettings>()->EscortArrowSize);
	}
}

TSharedRef<SWidget> UDAUIEscortMarker::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* Pill = WidgetTree->ConstructWidget<UBorder>();
		Pill->SetBrushColor(FLinearColor(0.035f, 0.024f, 0.016f, 0.7f));
		// The arrow is painted in the left padding.
		Pill->SetPadding(FMargin(ArrowSize() + ArrowMargin * 2.f, 6.f, 14.f, 6.f));
		UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>();
		StepText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 14);
		Lines->AddChildToVerticalBox(StepText);
		DistanceText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 12, DAUIBuild::DimTextColor());
		Lines->AddChildToVerticalBox(DistanceText);
		Pill->AddChild(Lines);
		WidgetTree->RootWidget = Pill;
	}
	return Super::RebuildWidget();
}

const ADASimulationNpc* UDAUIEscortMarker::FindBody(FDANpcId Npc, float DeltaSeconds)
{
	const ADASimulationNpc* Known = Body.Get();
	if (Known && Known->GetNpcId() == Npc)
	{
		return Known;
	}
	Body = nullptr;
	SecondsSinceSearch += DeltaSeconds;
	if (SecondsSinceSearch < BodySearchInterval || !GetWorld())
	{
		return nullptr;
	}
	SecondsSinceSearch = 0.f;
	for (TActorIterator<ADASimulationNpc> It(GetWorld()); It; ++It)
	{
		if (It->GetNpcId() == Npc)
		{
			Body = *It;
			break;
		}
	}
	return Body.Get();
}

void UDAUIEscortMarker::Refresh(float DeltaSeconds)
{
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UDAQuestComponent* Quests = PC && PC->PlayerState ? PC->PlayerState->FindComponentByClass<UDAQuestComponent>() : nullptr;
	const FDAQuestView* Quest = nullptr;
	if (Pawn && Quests && StepText && DistanceText && GetDefault<UDAUISettings>()->bShowEscortMarker && UDAUIUserPrefs::Get().bShowQuestTracker)
	{
		Quest = DAUIQuestLogic::PickEscort(Quests->GetActiveView());
	}
	if (!Quest)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const ADASimulationNpc* Npc = FindBody(Quest->EscortedNpc, DeltaSeconds);
	const FVector NpcAt = Npc ? Npc->GetActorLocation() : FVector::ZeroVector;
	const FVector Target = DAUIQuestLogic::EscortTarget(*Quest, Npc ? &NpcAt : nullptr);
	const FVector PlayerAt = Pawn->GetActorLocation();

	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	ArrowAngle = DAUIQuestLogic::ArrowDegrees(PlayerAt, Target, static_cast<float>(ViewRotation.Yaw));

	StepText->SetText(DAUIQuestLogic::EscortStep(*Quest));
	const FText Away = DAUIQuestLogic::Distance(FVector::Dist2D(PlayerAt, Target));
	DistanceText->SetText(Quest->EscortStage == EDAEscortStage::Following
		? FText::Format(LOCTEXT("OnTheWay", "{0}  -  {1}% of the way"), Away, FText::AsNumber(Quest->Progress))
		: Away);
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

int32 UDAUIEscortMarker::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	// The same arrowhead as the player's on the minimap, pointing up at 0 degrees.
	const float S = ArrowSize();
	const FVector2f Centre(ArrowMargin + S * 0.5f, static_cast<float>(AllottedGeometry.GetLocalSize().Y) * 0.5f);
	const float Radians = FMath::DegreesToRadians(ArrowAngle);
	const float C = FMath::Cos(Radians);
	const float N = FMath::Sin(Radians);
	const FVector2f Shape[] = { FVector2f(0.f, -S * 0.5f), FVector2f(-S * 0.36f, S * 0.4f), FVector2f(0.f, S * 0.15f), FVector2f(S * 0.36f, S * 0.4f), FVector2f(0.f, -S * 0.5f) };
	TArray<FVector2f> Points;
	for (const FVector2f& P : Shape)
	{
		Points.Add(Centre + FVector2f(P.X * C - P.Y * N, P.X * N + P.Y * C));
	}
	const float Fade = InWidgetStyle.GetColorAndOpacityTint().A;
	FSlateDrawElement::MakeLines(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
		FLinearColor(0.f, 0.f, 0.f, 0.8f * Fade), true, 5.f);
	const FLinearColor Gold = DAUIBuild::AccentColor();
	FSlateDrawElement::MakeLines(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None,
		FLinearColor(Gold.R, Gold.G, Gold.B, Gold.A * Fade), true, 2.5f);
	return Layer + 2;
}

#undef LOCTEXT_NAMESPACE
