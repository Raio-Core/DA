// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUIMinimapLogic.h"
#include "DAUIMinimapTypes.h"
#include "DAUIMinimap.generated.h"

class ADAUIMinimapCapture;
class APawn;
class UBorder;
class UButton;
class UCanvasPanel;
class UImage;
class UOverlay;
class UTextBlock;
class UTexture2D;

/**
 * The HUD minimap: a square in a screen corner showing the ground around the player (a live top-down camera, the
 * map picture, or plain parchment), an arrow for the player, dots for nearby NPCs, animals and enemies, and an "N"
 * that shows where north is when the map turns with the player.
 *
 * While a screen is open (the mouse cursor is free) it can be dragged anywhere and snaps to the nearest corner,
 * resized by the grip on its inner corner, and zoomed with the mouse wheel or its buttons. N hides and shows it and
 * + / - zoom at any time. Position, size, zoom and rotation are saved per player in UDAUIMinimapPrefs.
 *
 * Read-only: it only looks at actors the client already has and never sends anything to the server.
 * The layout is built in C++; a Blueprint subclass (named in Project Settings > DarkAge UI > Minimap Class) only
 * changes the tuning values below.
 */
UCLASS(Blueprintable)
class DAUI_API UDAUIMinimap : public UUserWidget
{
	GENERATED_BODY()

public:
	/** True while the cursor is free: shows the buttons and grip and lets the mouse move, resize and zoom the map. */
	void SetEditable(bool bInEditable);
	bool IsEditable() const { return bEditable; }

	/** Positive zooms in (shows less ground), negative zooms out. Saved. */
	void ZoomBy(int32 StepsIn);

	/** Hide or show the minimap. Saved. */
	void ToggleShown();
	bool IsShown() const { return bShown; }

	/** Back to the default corner and size. Saved. */
	void ResetLayout();

	/** Turn the map with the player, or keep north up. Saved. */
	void ToggleRotation();

protected:
	// ---- Size (HUD units, roughly pixels at 1080p) ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Size", meta = (ClampMin = "64.0"))
	float DefaultSize = 240.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Size", meta = (ClampMin = "64.0"))
	float MinSize = 140.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Size", meta = (ClampMin = "64.0"))
	float MaxSize = 560.f;
	/** How close to the inner corner a press counts as grabbing the resize grip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Size", meta = (ClampMin = "4.0"))
	float GripSize = 18.f;

	// ---- Look ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Look", meta = (ClampMin = "0.0"))
	float FrameThickness = 3.f;
	/** Used when the theme has no Minimap Frame brush. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Look")
	FLinearColor FrameColor = FLinearColor(0.08f, 0.07f, 0.06f, 0.9f);
	/** Ground colour for the Plain background, and under the picture while it loads. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Look")
	FLinearColor PlainColor = FLinearColor(0.55f, 0.47f, 0.33f, 1.f);
	/** Behind the buttons along the edge while editing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Look")
	FLinearColor ControlsColor = FLinearColor(0.f, 0.f, 0.f, 0.55f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Markers", meta = (ClampMin = "2.0"))
	float MarkerSize = 8.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Markers", meta = (ClampMin = "8"))
	int32 PlayerArrowSize = 24;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Markers")
	FLinearColor PlayerColor = FLinearColor::White;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Markers")
	FLinearColor OtherPlayerColor = FLinearColor(0.35f, 0.65f, 1.f, 1.f);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Markers")
	FLinearColor HostileColor = FLinearColor(0.9f, 0.2f, 0.15f, 1.f);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Markers")
	FLinearColor AnimalColor = FLinearColor(0.85f, 0.75f, 0.45f, 1.f);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Markers")
	FLinearColor NpcColor = FLinearColor(0.35f, 0.85f, 0.4f, 1.f);

	// ---- Cost ----

	/** Seconds between looks for nearby NPCs and creatures. Dots still move every frame. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Performance", meta = (ClampMin = "0.05", Units = "s"))
	float MarkerScanInterval = 0.25f;
	/** Most dots drawn at once; the nearest win. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minimap|Performance", meta = (ClampMin = "0"))
	int32 MaxMarkers = 64;

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;

private:
	enum class EDrag : uint8 { None, Move, Resize };

	struct FTracked
	{
		TWeakObjectPtr<APawn> Pawn;
		EDAMinimapMarker Kind = EDAMinimapMarker::None;
	};

	UFUNCTION() void HandleZoomIn();
	UFUNCTION() void HandleZoomOut();
	UFUNCTION() void HandleRotate();
	UFUNCTION() void HandleReset();

	void SetupBackground();
	void UpdateBackground(const FVector& Centre, float TopHeading);
	void ScanMarkers(const APawn* OwnPawn, const FVector& Centre);
	void UpdateMarkers(const FVector& Centre, float TopHeading);
	UImage* GetDot(int32 Index);
	FLinearColor MarkerColor(EDAMinimapMarker Kind) const;

	void ApplyLayout();
	void ApplyVisibility();
	void SaveLayout();
	void EndDrag(bool bSave);
	FVector2D GetHudSize() const;
	FVector2D MouseInHud(const FPointerEvent& InMouseEvent) const;
	float InnerSize() const;

	UPROPERTY(Transient) TObjectPtr<UBorder> Frame;
	UPROPERTY(Transient) TObjectPtr<UOverlay> Body;
	UPROPERTY(Transient) TObjectPtr<UImage> MapImage;
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> MarkerLayer;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PlayerArrow;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NorthText;
	UPROPERTY(Transient) TObjectPtr<UBorder> Controls;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RotateLabel;
	UPROPERTY(Transient) TObjectPtr<UImage> Grip;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> Dots;

	/** Ours alone, spawned on this machine for the Scene Capture background. */
	UPROPERTY(Transient) TObjectPtr<ADAUIMinimapCapture> Capture;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> MapTexture;

	TArray<FTracked> Tracked;

	FDAMinimapLayout Layout;
	EDAMinimapBackground Background = EDAMinimapBackground::Plain;
	FVector2D WorldMin = FVector2D(-100000.0, -100000.0);
	FVector2D WorldMax = FVector2D(100000.0, 100000.0);
	FVector2D LastHudSize = FVector2D::ZeroVector;
	FVector2D LastUVMin = FVector2D(-1.0, -1.0);
	FVector2D LastUVMax = FVector2D(-1.0, -1.0);
	float RadiusCm = 6000.f;
	float SecondsSinceScan = 0.f;
	bool bRotateWithPlayer = false;
	bool bShown = true;
	bool bEditable = false;

	EDrag Drag = EDrag::None;
	FVector2D DragStartMouse = FVector2D::ZeroVector;
	FVector2D DragStartTopLeft = FVector2D::ZeroVector;
	float DragStartSize = 0.f;
};
