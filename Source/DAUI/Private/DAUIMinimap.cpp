// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMinimap.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "DAUIMapLogic.h"
#include "DAUIMinimapCapture.h"
#include "DAUIMinimapPrefs.h"
#include "DAUISettings.h"
#include "DAUITheme.h"
#include "DAUIWidgets.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "SimulationNpc/DASimulationNpc.h"

#define LOCTEXT_NAMESPACE "DAUIMinimap"

namespace
{
	/** Put this tag on any actor (in its Class Defaults or placed instance) to keep it off the minimap. */
	const FName MinimapHiddenTag(TEXT("Minimap.Hidden"));

	/** How much wider the map picture is drawn when it turns, so its corners never show empty. sqrt(2), rounded up. */
	constexpr float TurningExtent = 1.4143f;

	void Fill(UOverlaySlot* OverlaySlot)
	{
		OverlaySlot->SetHorizontalAlignment(HAlign_Fill);
		OverlaySlot->SetVerticalAlignment(VAlign_Fill);
	}

	UButton* SmallButton(UWidgetTree& Tree, UHorizontalBox* Row, const FText& Label, UTextBlock** OutLabel = nullptr)
	{
		UButton* Button = DAUIBuild::TextButton(Tree, Label, 12);
		Row->AddChildToHorizontalBox(Button)->SetPadding(FMargin(1.f, 0.f));
		if (OutLabel)
		{
			*OutLabel = Cast<UTextBlock>(Button->GetContent());
		}
		return Button;
	}
}

TSharedRef<SWidget> UDAUIMinimap::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Frame = WidgetTree->ConstructWidget<UBorder>();
		Frame->SetPadding(FMargin(FrameThickness));
		const UDAUITheme* Theme = DAUIBuild::GetTheme();
		if (Theme && UDAUITheme::IsSet(Theme->MinimapFrame))
		{
			Frame->SetBrush(Theme->MinimapFrame);
		}
		else
		{
			Frame->SetBrushColor(FrameColor);
		}

		Body = WidgetTree->ConstructWidget<UOverlay>();
		// The turning map picture is drawn larger than the box; keep it inside.
		Body->SetClipping(EWidgetClipping::ClipToBounds);
		Frame->SetContent(Body);

		MapImage = WidgetTree->ConstructWidget<UImage>();
		MapImage->SetColorAndOpacity(PlainColor);
		MapImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		MapImage->SetRenderTransformPivot(FVector2D(0.5, 0.5));
		Fill(Body->AddChildToOverlay(MapImage));

		MarkerLayer = WidgetTree->ConstructWidget<UCanvasPanel>();
		MarkerLayer->SetVisibility(ESlateVisibility::HitTestInvisible);
		Fill(Body->AddChildToOverlay(MarkerLayer));

		NorthText = DAUIBuild::Text(*WidgetTree, LOCTEXT("North", "N"), 13, DAUIBuild::AccentColor());
		UCanvasPanelSlot* NorthSlot = MarkerLayer->AddChildToCanvas(NorthText);
		NorthSlot->SetAutoSize(true);
		NorthSlot->SetAlignment(FVector2D(0.5, 0.5));
		NorthSlot->SetZOrder(20);

		PlayerArrow = DAUIBuild::Text(*WidgetTree, LOCTEXT("You", "^"), PlayerArrowSize, PlayerColor);
		PlayerArrow->SetRenderTransformPivot(FVector2D(0.5, 0.5));
		UCanvasPanelSlot* ArrowSlot = MarkerLayer->AddChildToCanvas(PlayerArrow);
		ArrowSlot->SetAutoSize(true);
		ArrowSlot->SetAlignment(FVector2D(0.5, 0.5));
		ArrowSlot->SetZOrder(30);

		// Buttons along the inner edge, shown only while a screen is open.
		Controls = WidgetTree->ConstructWidget<UBorder>();
		Controls->SetBrushColor(ControlsColor);
		Controls->SetPadding(FMargin(2.f));
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		SmallButton(*WidgetTree, Row, LOCTEXT("ZoomOut", "-"))->OnClicked.AddDynamic(this, &UDAUIMinimap::HandleZoomOut);
		SmallButton(*WidgetTree, Row, LOCTEXT("ZoomIn", "+"))->OnClicked.AddDynamic(this, &UDAUIMinimap::HandleZoomIn);
		SmallButton(*WidgetTree, Row, LOCTEXT("NorthUp", "N up"), &RotateLabel)->OnClicked.AddDynamic(this, &UDAUIMinimap::HandleRotate);
		SmallButton(*WidgetTree, Row, LOCTEXT("Reset", "Reset"))->OnClicked.AddDynamic(this, &UDAUIMinimap::HandleReset);
		Controls->SetContent(Row);
		UOverlaySlot* ControlsSlot = Body->AddChildToOverlay(Controls);
		ControlsSlot->SetHorizontalAlignment(HAlign_Left);
		ControlsSlot->SetVerticalAlignment(VAlign_Bottom);

		Grip = WidgetTree->ConstructWidget<UImage>();
		Grip->SetDesiredSizeOverride(FVector2D(14.0, 14.0));
		Grip->SetColorAndOpacity(DAUIBuild::AccentColor());
		Grip->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* GripSlot = Body->AddChildToOverlay(Grip);
		GripSlot->SetHorizontalAlignment(HAlign_Left);
		GripSlot->SetVerticalAlignment(VAlign_Bottom);

		WidgetTree->RootWidget = Frame;
	}
	return Super::RebuildWidget();
}

void UDAUIMinimap::NativeConstruct()
{
	Super::NativeConstruct();

	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	const UDAUIMinimapPrefs& Prefs = UDAUIMinimapPrefs::Get();
	WorldMin = Settings->WorldMin;
	WorldMax = Settings->WorldMax;
	RadiusCm = DAUIMinimapLogic::ZoomRadius(Prefs.RadiusCm > 0.f ? Prefs.RadiusCm : Settings->MinimapDefaultRadius, 0,
		Settings->MinimapMinRadius, Settings->MinimapMaxRadius);
	bRotateWithPlayer = Prefs.bRotateWithPlayer;
	bShown = Prefs.bShown;
	Layout = DAUIMinimapLogic::Clamp(Prefs.GetLayout(DefaultSize), GetHudSize(), MinSize, MaxSize);
	LastHudSize = FVector2D::ZeroVector;
	SecondsSinceScan = MarkerScanInterval;

	SetupBackground();
	if (RotateLabel)
	{
		RotateLabel->SetText(bRotateWithPlayer ? LOCTEXT("Turning", "Turn") : LOCTEXT("NorthUp", "N up"));
	}
	ApplyLayout();
	ApplyVisibility();
}

void UDAUIMinimap::NativeDestruct()
{
	EndDrag(true);
	if (IsValid(Capture))
	{
		Capture->Destroy();
	}
	Capture = nullptr;
	Super::NativeDestruct();
}

void UDAUIMinimap::SetupBackground()
{
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	Background = Settings->MinimapBackground;
	UWorld* World = GetWorld();
	if (!MapImage)
	{
		return;
	}

	if (Background == EDAMinimapBackground::SceneCapture && World && !Capture)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Capture = World->SpawnActor<ADAUIMinimapCapture>(ADAUIMinimapCapture::StaticClass(), FTransform::Identity, Params);
		if (Capture)
		{
			Capture->Configure(Settings->MinimapCaptureResolution, Settings->MinimapCaptureInterval, Settings->MinimapCaptureHeight, Settings->bMinimapCaptureLit);
		}
		if (Capture && Capture->GetRenderTarget())
		{
			MapImage->SetBrushResourceObject(Capture->GetRenderTarget());
			MapImage->SetColorAndOpacity(FLinearColor::White);
			return;
		}
		// No capture (should not happen on a client): fall through to the next best background.
		Background = EDAMinimapBackground::MapTexture;
	}

	if (Background == EDAMinimapBackground::MapTexture)
	{
		MapTexture = Settings->MapTexture.IsNull() ? nullptr : Settings->MapTexture.LoadSynchronous();
		if (MapTexture)
		{
			MapImage->SetColorAndOpacity(FLinearColor::White);
			LastUVMin = LastUVMax = FVector2D(-1.0, -1.0);
			return;
		}
		Background = EDAMinimapBackground::Plain;
	}

	MapImage->SetColorAndOpacity(PlainColor);
}

void UDAUIMinimap::UpdateBackground(const FVector& Centre, float TopHeading)
{
	if (Background == EDAMinimapBackground::SceneCapture && Capture)
	{
		// The camera turns itself, so the picture never needs rotating here.
		Capture->SetView(Centre, RadiusCm, TopHeading);
		return;
	}
	if (Background != EDAMinimapBackground::MapTexture || !MapTexture)
	{
		return;
	}

	const float Extent = bRotateWithPlayer ? TurningExtent : 1.f;
	FVector2D UVMin;
	FVector2D UVMax;
	DAUIMinimapLogic::TextureUVRegion(FVector2D(Centre.X, Centre.Y), RadiusCm, WorldMin, WorldMax, Extent, UVMin, UVMax);
	// Rebuilding the brush every frame would be wasteful; only do it once the crop has moved visibly.
	if ((UVMin - LastUVMin).GetAbsMax() > 1.e-4 || (UVMax - LastUVMax).GetAbsMax() > 1.e-4)
	{
		LastUVMin = UVMin;
		LastUVMax = UVMax;
		FSlateBrush Brush;
		Brush.SetResourceObject(MapTexture);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.SetUVRegion(FBox2f(FVector2f(static_cast<float>(UVMin.X), static_cast<float>(UVMin.Y)), FVector2f(static_cast<float>(UVMax.X), static_cast<float>(UVMax.Y))));
		MapImage->SetBrush(Brush);
	}
	// UMG turns clockwise; to bring TopHeading to the top the north-up picture turns the other way.
	MapImage->SetRenderTransformAngle(-TopHeading);
	MapImage->SetRenderScale(FVector2D(Extent, Extent));
}

void UDAUIMinimap::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// The window can change size at any time; keep the box on screen.
	const FVector2D Hud = GetHudSize();
	if (Hud.X > 1.0 && Hud.Y > 1.0 && !Hud.Equals(LastHudSize, 0.5))
	{
		LastHudSize = Hud;
		if (Drag == EDrag::None)
		{
			Layout = DAUIMinimapLogic::Clamp(Layout, Hud, MinSize, MaxSize);
			ApplyLayout();
		}
	}

	// A Blueprint subclass that drew its own widget tree in the designer has none of these; it only tunes values.
	if (!MarkerLayer || !PlayerArrow || !NorthText || !MapImage)
	{
		return;
	}

	APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		PlayerArrow->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const FVector Centre = Pawn->GetActorLocation();
	const float CameraHeading = DAUIMapLogic::HeadingDegrees(PC->GetControlRotation().Yaw);
	const float TopHeading = bRotateWithPlayer ? CameraHeading : 0.f;

	UpdateBackground(Centre, TopHeading);

	SecondsSinceScan += InDeltaTime;
	if (SecondsSinceScan >= MarkerScanInterval)
	{
		SecondsSinceScan = 0.f;
		ScanMarkers(Pawn, Centre);
	}
	UpdateMarkers(Centre, TopHeading);

	const float Inner = InnerSize();
	PlayerArrow->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* ArrowSlot = Cast<UCanvasPanelSlot>(PlayerArrow->Slot))
	{
		ArrowSlot->SetPosition(FVector2D(Inner * 0.5, Inner * 0.5));
	}
	// The arrow shows which way the body faces; the turning map follows the camera, like most games.
	PlayerArrow->SetRenderTransformAngle(DAUIMinimapLogic::ArrowAngle(DAUIMapLogic::HeadingDegrees(Pawn->GetActorRotation().Yaw), TopHeading));

	if (UCanvasPanelSlot* NorthSlot = Cast<UCanvasPanelSlot>(NorthText->Slot))
	{
		NorthSlot->SetPosition(DAUIMinimapLogic::NorthMarker(Inner, TopHeading, 10.f));
	}
}

void UDAUIMinimap::ScanMarkers(const APawn* OwnPawn, const FVector& Centre)
{
	Tracked.Reset();
	UWorld* World = GetWorld();
	if (!World || MaxMarkers <= 0)
	{
		return;
	}

	const bool bShowPlayers = GetDefault<UDAUISettings>()->bMinimapShowOtherPlayers;
	// A turning square reaches sqrt(2) times the radius in its corners.
	const double Reach = RadiusCm * TurningExtent;
	const double ReachSquared = Reach * Reach;

	struct FCandidate
	{
		FTracked Entry;
		double DistanceSquared = 0.0;
	};
	TArray<FCandidate> Candidates;

	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Pawn = *It;
		if (!Pawn || Pawn == OwnPawn || Pawn->IsHidden())
		{
			continue;
		}
		const double DistanceSquared = FVector::DistSquared2D(Pawn->GetActorLocation(), Centre);
		if (DistanceSquared > ReachSquared)
		{
			continue;
		}

		DAUIMinimapLogic::FMarkerFacts Facts;
		Facts.bTaggedHidden = Pawn->ActorHasTag(MinimapHiddenTag);
		Facts.bPlayerControlled = Pawn->IsPlayerControlled();
		if (const ADAEnemyCharacter* Enemy = Cast<ADAEnemyCharacter>(Pawn))
		{
			Facts.bEnemy = true;
			Facts.bDead = Enemy->IsDead();
			if (const UDAEnemyDefinition* Definition = Enemy->GetDefinition())
			{
				Facts.bAnimal = Definition->IsAnimal();
				Facts.bAggressiveAnimal = Definition->Animal.Temperament == EDAAnimalTemperament::Aggressive;
			}
		}
		else if (const ADASimulationNpc* Npc = Cast<ADASimulationNpc>(Pawn))
		{
			Facts.bNpc = true;
			Facts.bDead = Npc->GetHealthFraction() <= 0.f;
		}

		const EDAMinimapMarker Kind = DAUIMinimapLogic::ResolveMarker(Facts, bShowPlayers);
		if (Kind != EDAMinimapMarker::None)
		{
			FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
			Candidate.Entry.Pawn = Pawn;
			Candidate.Entry.Kind = Kind;
			Candidate.DistanceSquared = DistanceSquared;
		}
	}

	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.DistanceSquared < B.DistanceSquared; });
	const int32 Count = FMath::Min(Candidates.Num(), MaxMarkers);
	Tracked.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Tracked.Add(Candidates[Index].Entry);
	}
}

void UDAUIMinimap::UpdateMarkers(const FVector& Centre, float TopHeading)
{
	const float Inner = InnerSize();
	const FVector2D CentreXY(Centre.X, Centre.Y);
	int32 Used = 0;
	for (const FTracked& Entry : Tracked)
	{
		const APawn* Pawn = Entry.Pawn.Get();
		if (!Pawn)
		{
			continue;
		}
		const FVector Location = Pawn->GetActorLocation();
		bool bInside = false;
		const FVector2D Pixel = DAUIMinimapLogic::WorldToMinimap(FVector2D(Location.X, Location.Y), CentreXY, RadiusCm, Inner, TopHeading, bInside);
		if (!bInside)
		{
			continue;
		}
		UImage* Dot = GetDot(Used++);
		Dot->SetColorAndOpacity(MarkerColor(Entry.Kind));
		Dot->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* DotSlot = Cast<UCanvasPanelSlot>(Dot->Slot))
		{
			DotSlot->SetPosition(Pixel);
		}
	}
	for (int32 Index = Used; Index < Dots.Num(); ++Index)
	{
		Dots[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}
}

UImage* UDAUIMinimap::GetDot(int32 Index)
{
	while (Dots.Num() <= Index)
	{
		UImage* Dot = WidgetTree->ConstructWidget<UImage>();
		// A rounded box with no texture: a plain dot, no art needed.
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		Brush.TintColor = FSlateColor(FLinearColor::White);
		Dot->SetBrush(Brush);
		Dot->SetVisibility(ESlateVisibility::Collapsed);
		UCanvasPanelSlot* DotSlot = MarkerLayer->AddChildToCanvas(Dot);
		DotSlot->SetSize(FVector2D(MarkerSize, MarkerSize));
		DotSlot->SetAlignment(FVector2D(0.5, 0.5));
		DotSlot->SetZOrder(10);
		Dots.Add(Dot);
	}
	return Dots[Index];
}

FLinearColor UDAUIMinimap::MarkerColor(EDAMinimapMarker Kind) const
{
	switch (Kind)
	{
	case EDAMinimapMarker::OtherPlayer: return OtherPlayerColor;
	case EDAMinimapMarker::Hostile:     return HostileColor;
	case EDAMinimapMarker::Animal:      return AnimalColor;
	case EDAMinimapMarker::Npc:         return NpcColor;
	default:                            return FLinearColor::Transparent;
	}
}

float UDAUIMinimap::InnerSize() const
{
	return FMath::Max(1.f, Layout.Size - 2.f * FrameThickness);
}

FVector2D UDAUIMinimap::GetHudSize() const
{
	const UPanelWidget* Parent = GetParent();
	return Parent ? FVector2D(Parent->GetCachedGeometry().GetLocalSize()) : FVector2D::ZeroVector;
}

FVector2D UDAUIMinimap::MouseInHud(const FPointerEvent& InMouseEvent) const
{
	const UPanelWidget* Parent = GetParent();
	return Parent ? FVector2D(Parent->GetCachedGeometry().AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition())) : FVector2D::ZeroVector;
}

void UDAUIMinimap::ApplyLayout()
{
	const FVector2D Anchor = DAUIMinimapLogic::CornerAnchor(Layout.Corner);
	const bool bLeft = Anchor.X < 0.5;
	const bool bTop = Anchor.Y < 0.5;
	if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Slot))
	{
		CanvasSlot->SetAutoSize(false);
		CanvasSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		CanvasSlot->SetAlignment(Anchor);
		CanvasSlot->SetPosition(FVector2D(bLeft ? Layout.Offset.X : -Layout.Offset.X, bTop ? Layout.Offset.Y : -Layout.Offset.Y));
		CanvasSlot->SetSize(FVector2D(Layout.Size, Layout.Size));
	}
	// The grip sits on the inner corner and the buttons along the inner edge, starting from the outer side.
	if (Grip)
	{
		if (UOverlaySlot* GripSlot = Cast<UOverlaySlot>(Grip->Slot))
		{
			GripSlot->SetHorizontalAlignment(bLeft ? HAlign_Right : HAlign_Left);
			GripSlot->SetVerticalAlignment(bTop ? VAlign_Bottom : VAlign_Top);
		}
	}
	if (Controls)
	{
		if (UOverlaySlot* ControlsSlot = Cast<UOverlaySlot>(Controls->Slot))
		{
			ControlsSlot->SetHorizontalAlignment(bLeft ? HAlign_Left : HAlign_Right);
			ControlsSlot->SetVerticalAlignment(bTop ? VAlign_Bottom : VAlign_Top);
		}
	}
}

void UDAUIMinimap::ApplyVisibility()
{
	if (!bShown)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		// Visible takes the mouse; when the cursor is captured by the game nothing reaches the HUD anyway.
		SetVisibility(bEditable ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
	}
	const ESlateVisibility EditOnly = bEditable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
	if (Controls)
	{
		Controls->SetVisibility(EditOnly);
	}
	if (Grip)
	{
		Grip->SetVisibility(bEditable ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Capture)
	{
		Capture->SetCapturing(bShown);
	}
}

void UDAUIMinimap::SetEditable(bool bInEditable)
{
	if (bEditable == bInEditable)
	{
		return;
	}
	bEditable = bInEditable;
	if (!bEditable)
	{
		EndDrag(true);
	}
	ApplyVisibility();
}

void UDAUIMinimap::ToggleShown()
{
	bShown = !bShown;
	UDAUIMinimapPrefs& Prefs = UDAUIMinimapPrefs::Get();
	Prefs.bShown = bShown;
	Prefs.Save();
	if (!bShown)
	{
		EndDrag(true);
	}
	ApplyVisibility();
}

void UDAUIMinimap::ZoomBy(int32 StepsIn)
{
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	RadiusCm = DAUIMinimapLogic::ZoomRadius(RadiusCm, StepsIn, Settings->MinimapMinRadius, Settings->MinimapMaxRadius);
	// Rescan now so dots at the new edge appear without waiting.
	SecondsSinceScan = MarkerScanInterval;
	UDAUIMinimapPrefs& Prefs = UDAUIMinimapPrefs::Get();
	Prefs.RadiusCm = RadiusCm;
	Prefs.Save();
}

void UDAUIMinimap::ToggleRotation()
{
	bRotateWithPlayer = !bRotateWithPlayer;
	if (RotateLabel)
	{
		RotateLabel->SetText(bRotateWithPlayer ? LOCTEXT("Turning", "Turn") : LOCTEXT("NorthUp", "N up"));
	}
	if (MapImage && Background != EDAMinimapBackground::MapTexture)
	{
		MapImage->SetRenderTransformAngle(0.f);
		MapImage->SetRenderScale(FVector2D(1.0, 1.0));
	}
	LastUVMin = LastUVMax = FVector2D(-1.0, -1.0);
	UDAUIMinimapPrefs& Prefs = UDAUIMinimapPrefs::Get();
	Prefs.bRotateWithPlayer = bRotateWithPlayer;
	Prefs.Save();
}

void UDAUIMinimap::ResetLayout()
{
	EndDrag(false);
	UDAUIMinimapPrefs& Prefs = UDAUIMinimapPrefs::Get();
	Prefs.ResetLayout();
	Layout = DAUIMinimapLogic::Clamp(Prefs.GetLayout(DefaultSize), GetHudSize(), MinSize, MaxSize);
	bShown = Prefs.bShown;
	Prefs.Save();
	ApplyLayout();
	ApplyVisibility();
}

void UDAUIMinimap::SaveLayout()
{
	UDAUIMinimapPrefs& Prefs = UDAUIMinimapPrefs::Get();
	Prefs.SetLayout(Layout);
	Prefs.Save();
}

void UDAUIMinimap::EndDrag(bool bSave)
{
	if (Drag == EDrag::None)
	{
		return;
	}
	Drag = EDrag::None;
	if (bSave)
	{
		SaveLayout();
	}
}

void UDAUIMinimap::HandleZoomIn() { ZoomBy(1); }
void UDAUIMinimap::HandleZoomOut() { ZoomBy(-1); }
void UDAUIMinimap::HandleRotate() { ToggleRotation(); }
void UDAUIMinimap::HandleReset() { ResetLayout(); }

FReply UDAUIMinimap::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bEditable || InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}

	const FVector2D Local = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
	const FVector2D Size = InGeometry.GetLocalSize();
	const FVector2D Anchor = DAUIMinimapLogic::CornerAnchor(Layout.Corner);
	const FVector2D GripCorner(Anchor.X < 0.5 ? Size.X : 0.0, Anchor.Y < 0.5 ? Size.Y : 0.0);

	Drag = (Local - GripCorner).GetAbsMax() <= GripSize ? EDrag::Resize : EDrag::Move;
	DragStartMouse = MouseInHud(InMouseEvent);
	DragStartTopLeft = DAUIMinimapLogic::TopLeft(Layout, GetHudSize());
	DragStartSize = Layout.Size;
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UDAUIMinimap::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Drag == EDrag::None)
	{
		return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	}

	const FVector2D Hud = GetHudSize();
	const FVector2D Delta = MouseInHud(InMouseEvent) - DragStartMouse;
	if (Drag == EDrag::Move)
	{
		Layout = DAUIMinimapLogic::FromTopLeft(DragStartTopLeft + Delta, Layout.Size, Hud, MinSize, MaxSize);
	}
	else
	{
		FDAMinimapLayout Resized = Layout;
		Resized.Size = DAUIMinimapLogic::ResizeFromDrag(DragStartSize, Layout.Corner, Delta);
		Layout = DAUIMinimapLogic::Clamp(Resized, Hud, MinSize, MaxSize);
	}
	ApplyLayout();
	return FReply::Handled();
}

FReply UDAUIMinimap::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Drag == EDrag::None || InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
	}
	EndDrag(true);
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UDAUIMinimap::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bEditable || FMath::IsNearlyZero(InMouseEvent.GetWheelDelta()))
	{
		return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
	}
	ZoomBy(InMouseEvent.GetWheelDelta() > 0.f ? 1 : -1);
	return FReply::Handled();
}

void UDAUIMinimap::NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	EndDrag(true);
	Super::NativeOnMouseCaptureLost(CaptureLostEvent);
}

#undef LOCTEXT_NAMESPACE
