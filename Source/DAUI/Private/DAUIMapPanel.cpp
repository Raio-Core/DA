// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMapPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAPlayerState.h"
#include "DAUIFormat.h"
#include "DAUIMapLogic.h"
#include "DAUISettings.h"
#include "Discovery/DADiscoveryComponent.h"
#include "Discovery/DADiscoveryLogic.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Market/DAMarketComponent.h"
#include "Market/DAMarketRegionVolume.h"
#include "Zones/DAZoneRiskVolume.h"

#define LOCTEXT_NAMESPACE "DAUIMapPanel"

namespace
{
	FLinearColor ZoneColor(EDAZoneRiskTier Tier)
	{
		switch (Tier)
		{
		case EDAZoneRiskTier::Safe:    return FLinearColor(0.2f, 0.7f, 0.3f, 0.30f);
		case EDAZoneRiskTier::Partial: return FLinearColor(0.85f, 0.65f, 0.15f, 0.30f);
		default:                       return FLinearColor(0.85f, 0.2f, 0.15f, 0.30f);
		}
	}

	/** "MarketRegion_Heartland" -> "Heartland". */
	FText RegionLabel(FName RegionId)
	{
		FString Name = RegionId.ToString();
		Name.RemoveFromStart(TEXT("MarketRegion_"));
		return FText::FromString(Name);
	}
}

FText UDAUIMapPanel::GetTabTitle() const
{
	return LOCTEXT("Title", "Map (M)");
}

UWidget* UDAUIMapPanel::BuildLayout(UWidgetTree& Tree)
{
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();

	USizeBox* Box = Tree.ConstructWidget<USizeBox>();
	Canvas = Tree.ConstructWidget<UCanvasPanel>();
	Box->AddChild(Canvas);
	Column->AddChildToVerticalBox(Box)->SetHorizontalAlignment(HAlign_Center);

	CoordText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::DimTextColor());
	Column->AddChildToVerticalBox(CoordText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	RegionText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::AccentColor());
	Column->AddChildToVerticalBox(RegionText);

	UTextBlock* Legend = DAUIBuild::Text(Tree,
		LOCTEXT("Legend", "Green: safe  -  Amber: borderland, some loot drops  -  Red: wilds, everything but Tether gear drops  -  $: market  -  +: place found  -  ?: seen from a lookout"),
		12, DAUIBuild::DimTextColor());
	Legend->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(Legend)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));

	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	MapSize = FVector2D(560.0, 480.0);
	Box->SetWidthOverride(MapSize.X);
	Box->SetHeightOverride(MapSize.Y);
	WorldMin = Settings->WorldMin;
	WorldMax = Settings->WorldMax;
	return Column;
}

void UDAUIMapPanel::OnPanelShown()
{
	bNeedsRebuild = true;
}

FVector2D UDAUIMapPanel::WorldToMapPixels(const FVector& World, bool& bInside) const
{
	return DAUIMapLogic::WorldToMap(FVector2D(World.X, World.Y), WorldMin, WorldMax, MapSize, bInside);
}

void UDAUIMapPanel::RebuildStatic()
{
	bNeedsRebuild = false;
	UWorld* World = GetWorld();
	if (!Canvas || !WidgetTree || !World)
	{
		return;
	}
	Canvas->ClearChildren();

	// Background: the map picture, or flat parchment.
	UImage* Background = WidgetTree->ConstructWidget<UImage>();
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	UTexture2D* Texture = Settings->MapTexture.IsNull() ? nullptr : Settings->MapTexture.LoadSynchronous();
	if (Texture)
	{
		Background->SetBrushFromTexture(Texture);
	}
	else
	{
		Background->SetColorAndOpacity(FLinearColor(0.55f, 0.47f, 0.33f, 1.f));
	}
	UCanvasPanelSlot* BackgroundSlot = Canvas->AddChildToCanvas(Background);
	BackgroundSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BackgroundSlot->SetOffsets(FMargin(0.f));

	// Zone risk areas, lowest priority first so a safe town sits on top of the wilds around it.
	TArray<const ADAZoneRiskVolume*> Zones;
	for (TActorIterator<ADAZoneRiskVolume> It(World); It; ++It)
	{
		Zones.Add(*It);
	}
	Zones.Sort([](const ADAZoneRiskVolume& A, const ADAZoneRiskVolume& B) { return A.GetPriority() < B.GetPriority(); });
	for (const ADAZoneRiskVolume* Zone : Zones)
	{
		const FBox Bounds = Zone->GetComponentsBoundingBox(true);
		if (!Bounds.IsValid)
		{
			continue;
		}
		bool bInsideA = false;
		bool bInsideB = false;
		// Top-left pixel is the north-west corner (max X, min Y).
		const FVector2D TopLeft = WorldToMapPixels(FVector(Bounds.Max.X, Bounds.Min.Y, 0.0), bInsideA);
		const FVector2D BottomRight = WorldToMapPixels(FVector(Bounds.Min.X, Bounds.Max.Y, 0.0), bInsideB);
		UImage* Patch = WidgetTree->ConstructWidget<UImage>();
		Patch->SetColorAndOpacity(ZoneColor(Zone->GetZoneInfo().Tier));
		UCanvasPanelSlot* PatchSlot = Canvas->AddChildToCanvas(Patch);
		PatchSlot->SetPosition(TopLeft);
		PatchSlot->SetSize(FVector2D(FMath::Max(2.0, BottomRight.X - TopLeft.X), FMath::Max(2.0, BottomRight.Y - TopLeft.Y)));
	}

	// Market regions.
	for (TActorIterator<ADAMarketRegionVolume> It(World); It; ++It)
	{
		bool bInside = false;
		const FVector2D Pixel = WorldToMapPixels(It->GetActorLocation(), bInside);
		UTextBlock* Marker = DAUIBuild::Text(*WidgetTree, FText::Format(LOCTEXT("MarketPin", "$ {0}"), RegionLabel(It->GetRegionId())), 13, DAUIBuild::AccentColor());
		UCanvasPanelSlot* MarkerSlot = Canvas->AddChildToCanvas(Marker);
		MarkerSlot->SetAutoSize(true);
		MarkerSlot->SetAlignment(FVector2D(0.5, 0.5));
		MarkerSlot->SetPosition(Pixel);
	}

	// Places you have found, and the ones you have only seen from a lookout.
	const ADAPlayerState* PS = GetDAPlayerState();
	if (const UDADiscoveryComponent* Journal = PS ? PS->FindComponentByClass<UDADiscoveryComponent>() : nullptr)
	{
		for (const FDADiscoveryEntry& Entry : Journal->GetEntries())
		{
			bool bInside = false;
			const FVector2D Pixel = WorldToMapPixels(Entry.Location, bInside);
			if (!Entry.HasPin() || !bInside)
			{
				continue;
			}
			const FDADiscoveryPlace* Place = FDADiscoveryCatalog::Get().FindPlace(Entry.Id);
			const bool bFound = Entry.Has(DADiscoveryState::Found);
			const bool bStudied = Entry.Has(DADiscoveryState::Studied);
			UTextBlock* Pin = DAUIBuild::BoldText(*WidgetTree, bFound ? LOCTEXT("PlacePin", "+") : LOCTEXT("SeenPin", "?"), 16,
				bStudied ? DAUIBuild::DimTextColor() : DAUIBuild::AccentColor());
			Pin->SetToolTipText(bFound && Place ? FText::FromString(Place->Name) : LOCTEXT("SeenPinTip", "Something you saw from a lookout"));
			Pin->SetVisibility(ESlateVisibility::Visible);
			UCanvasPanelSlot* PinSlot = Canvas->AddChildToCanvas(Pin);
			PinSlot->SetAutoSize(true);
			PinSlot->SetAlignment(FVector2D(0.5, 0.5));
			PinSlot->SetPosition(Pixel);
		}
	}

	// You, on top of everything.
	PlayerMarker = DAUIBuild::Text(*WidgetTree, LOCTEXT("You", "^"), 26, FLinearColor::White);
	UCanvasPanelSlot* PlayerSlot = Canvas->AddChildToCanvas(PlayerMarker);
	PlayerSlot->SetAutoSize(true);
	PlayerSlot->SetAlignment(FVector2D(0.5, 0.5));
	PlayerMarker->SetRenderTransformPivot(FVector2D(0.5, 0.5));
}

void UDAUIMapPanel::UpdatePlayer()
{
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!PlayerMarker || !Pawn)
	{
		return;
	}
	bool bInside = true;
	const FVector Location = Pawn->GetActorLocation();
	const FVector2D Pixel = WorldToMapPixels(Location, bInside);
	if (UCanvasPanelSlot* MarkerSlot = Cast<UCanvasPanelSlot>(PlayerMarker->Slot))
	{
		MarkerSlot->SetPosition(Pixel);
	}
	// The arrow points up (north) at yaw 0; UMG rotates clockwise, like a compass heading.
	const float Heading = DAUIMapLogic::HeadingDegrees(PC->GetControlRotation().Yaw);
	PlayerMarker->SetRenderTransformAngle(Heading);
	PlayerMarker->SetColorAndOpacity(FSlateColor(bInside ? FLinearColor::White : DAUIBuild::BadColor()));

	CoordText->SetText(FText::Format(LOCTEXT("Coords", "Facing {0}  -  {1} m east, {2} m north{3}"),
		FText::FromString(DAUIMapLogic::HeadingLabel(Heading)),
		FText::AsNumber(FMath::RoundToInt(Location.Y / 100.0)), FText::AsNumber(FMath::RoundToInt(Location.X / 100.0)),
		bInside ? FText::GetEmpty() : LOCTEXT("Off", "  (off the map)")));

	const ADAPlayerState* PS = GetDAPlayerState();
	const UDAMarketComponent* Market = PS ? PS->GetMarketComponent() : nullptr;
	const FName Region = Market ? Market->GetCurrentRegion() : NAME_None;
	RegionText->SetText(Region.IsNone() ? FText::GetEmpty() : FText::Format(LOCTEXT("InMarket", "In market: {0}"), RegionLabel(Region)));
}

void UDAUIMapPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bNeedsRebuild)
	{
		RebuildStatic();
	}
	UpdatePlayer();
}

#undef LOCTEXT_NAMESPACE
