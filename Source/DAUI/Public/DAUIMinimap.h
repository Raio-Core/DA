// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "DAUIMinimapSettings.h"
#include "DAUIMinimap.generated.h"

class ADAUIMinimapCapture;
class UMaterialInstanceDynamic;
class UTexture2D;

/**
 * The corner minimap. Everything is painted directly (no child widgets), so hundreds of markers cost one widget.
 * Shows the player's arrow, roads, settlements, hunting grounds, people and creatures, as set in
 * Project Settings > Game > DarkAge UI - Minimap. Read-only: it only looks at actors the client already has.
 *
 * Players move, resize and zoom it in layout mode (Shift + the toggle key, N by default): drag to move, drag the
 * handle in the inner corner to resize, mouse wheel to zoom, R to turn the map with the player, Backspace to reset.
 * The layout is saved per player in UDAUIMinimapPrefs.
 *
 * Must sit in a UCanvasPanel slot (UDAUIHud puts it there); it positions its own slot.
 */
UCLASS()
class DAUI_API UDAUIMinimap : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Show the layout handles and take the mouse, or go back to a passive HUD element (and save). */
	void SetLayoutMode(bool bOn);
	bool IsInLayoutMode() const { return bLayoutMode; }

	/** Negative = closer. Saved. */
	void Zoom(int32 Steps);
	void ToggleVisible();
	void ToggleRotateWithPlayer();
	/** Back to the project defaults. */
	void ResetLayout();

	/** UDAUISubsystem: hides the minimap while the big window is open, if the settings ask for it. */
	void SetWindowOpen(bool bOpen);

	/** Places the canvas slot from the saved layout. Called on construct and when the screen size changes. */
	void ApplyLayout();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	struct FMarker
	{
		TWeakObjectPtr<AActor> Actor;
		/** Index into the settings' Markers, or INDEX_NONE for a road-file site. */
		int32 Rule = INDEX_NONE;
		FVector2D WorldXY = FVector2D::ZeroVector;
		float RadiusCm = 0.f;
		FString Label;
		/** From the rule's Dead Flag: dead ones are not drawn. */
		bool bDead = false;
		/** From the rule's Colour Calm Animals: skittish and defensive animals get their own colour. */
		bool bCalmAnimal = false;
	};

	enum class EDrag : uint8 { None, Move, Resize };

	void ResolveClasses();
	void Rescan();
	void LoadRoadFile();
	void AddTaggedRoad(const AActor& Actor);
	void UpdateVisibility();
	void UpdateBackgroundMaterial(const FVector2D& HalfSize);
	/** Spawns the live ground camera when the settings ask for it and there is no map picture or material. */
	void SetupGroundView();
	void UpdateGroundView(const FVector2D& Size);
	/** Re-reads the rule's Dead Flag on markers that move. */
	void UpdateDeadFlags();
	FVector2D GetViewportSizeLocal() const;
	FVector2D GetCurrentTopLeft() const;
	/** Sets the slot from a top-left and size (snapping to the nearest corner) and stores it in the prefs, unsaved. */
	void PlaceAt(const FVector2D& TopLeft, const FVector2D& Size);
	bool IsOverResizeHandle(const FGeometry& Geometry, const FVector2D& ScreenPosition) const;
	/** Where the resize handle sits in local pixels (top-left of its square). */
	FVector2D GetResizeHandleOrigin(const FVector2D& Size) const;
	double GetPixelsPerCm(const FVector2D& HalfSize) const;
	double GetMapTurn() const;
	FSlateFontInfo GetFont(int32 Size) const;

	TArray<TWeakObjectPtr<UClass>> RuleClasses;
	TArray<FMarker> Markers;
	TArray<FMarker> SiteMarkers;
	TArray<FMarker> RoadFileSites;
	TArray<TArray<FVector2D>> FileRoads;
	TArray<TArray<FVector2D>> TaggedRoads;
	FString RoadFileLevel;
	bool bRoadFileTried = false;

	FVector2D PlayerXY = FVector2D::ZeroVector;
	/** Which way the character faces (the arrow) and the camera looks (the map turn), degrees clockwise from north. */
	float PlayerHeading = 0.f;
	float CameraHeading = 0.f;
	bool bHasPlayer = false;
	TWeakObjectPtr<AActor> PlayerPawn;

	float SecondsToRescan = 0.f;
	float ZoomLabelSeconds = 0.f;
	FVector2D LastViewportSize = FVector2D::ZeroVector;

	bool bLayoutMode = false;
	bool bWindowOpen = false;
	EDrag Drag = EDrag::None;
	FVector2D DragStartMouse = FVector2D::ZeroVector;
	FVector2D DragStartTopLeft = FVector2D::ZeroVector;
	FVector2D DragStartSize = FVector2D::ZeroVector;
	FVector2D DragAnchor = FVector2D::ZeroVector;
	float DragScale = 1.f;

	FSlateBrush SolidBrush;
	FSlateBrush DotBrush;
	FSlateBrush RoundBackgroundBrush;
	FSlateBrush RoundFrameBrush;
	FSlateBrush KitCircleRingBrush;
	FSlateBrush MapBrush;
	FSlateBrush MaterialBrush;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MapTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BackgroundMID;

	/** Ours alone, spawned on this machine for the live ground view. */
	UPROPERTY(Transient)
	TObjectPtr<ADAUIMinimapCapture> GroundCapture;

	FSlateBrush GroundBrush;
	double PlayerZ = 0.0;

	FVector2D WorldMin = FVector2D::ZeroVector;
	FVector2D WorldMax = FVector2D::ZeroVector;
};
