// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "Styling/SlateBrush.h"
#include "DAUIMinimapSettings.generated.h"

class AActor;

/** Which screen corner the minimap hangs from. Its offset is measured from that corner, so it stays put when the window resizes. */
UENUM(BlueprintType)
enum class EDAMinimapCorner : uint8
{
	TopLeft,
	TopRight,
	BottomLeft,
	BottomRight,
};

UENUM(BlueprintType)
enum class EDAMinimapShape : uint8
{
	/** Works with square frames from the UI kits, and shows the map picture. */
	Square,
	/** Round, drawn with rounded brushes. Shows the map picture only through a Background Material. */
	Circle,
};

/**
 * One kind of thing the minimap shows: every actor of ActorClass (and its subclasses) in the level the client has.
 * The class is a soft reference by path, so the UI module does not depend on the module that owns it, and a
 * missing class is just skipped. Add a row to show something new; nothing in C++ has to change.
 */
USTRUCT(BlueprintType)
struct DAUI_API FDAMinimapMarkerRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Marker")
	bool bEnabled = true;

	/** Shown in the layout-mode legend. */
	UPROPERTY(EditAnywhere, Category = "Marker")
	FText DisplayName;

	UPROPERTY(EditAnywhere, Category = "Marker")
	TSoftClassPtr<AActor> ActorClass;

	/** If set, only actors with this actor tag. */
	UPROPERTY(EditAnywhere, Category = "Marker")
	FName RequiredActorTag;

	/** Moving things (people, animals): positions are read every frame. Fixed things are only re-scanned every few seconds. */
	UPROPERTY(EditAnywhere, Category = "Marker")
	bool bMoves = false;

	/**
	 * Hides dead ones: the name of a bool property or of a no-argument bool function on the actor that is true once
	 * it has died (bDead on simulation NPCs, IsDead on enemies). Checked every frame for moving things. None = always drawn.
	 */
	UPROPERTY(EditAnywhere, Category = "Marker")
	FName DeadFlag;

	/** Icon from a UI kit. Empty draws a round dot of Color. The icon is tinted by Color, so use white art or set Color to white. */
	UPROPERTY(EditAnywhere, Category = "Look")
	FSlateBrush Icon;

	UPROPERTY(EditAnywhere, Category = "Look")
	FLinearColor Color = FLinearColor::White;

	/**
	 * Enemy characters only: skittish and defensive animals (from the enemy definition's Animal settings, read by
	 * name so the UI does not depend on the encounters module) use Calm Animal Color; wolves, monsters and people keep Color.
	 */
	UPROPERTY(EditAnywhere, Category = "Look")
	bool bColourCalmAnimals = false;

	UPROPERTY(EditAnywhere, Category = "Look", meta = (EditCondition = "bColourCalmAnimals"))
	FLinearColor CalmAnimalColor = FLinearColor(0.85f, 0.75f, 0.45f, 1.f);

	/** Size on screen in pixels (before UI scale). */
	UPROPERTY(EditAnywhere, Category = "Look", meta = (ClampMin = "2.0", UIMax = "48.0"))
	float Size = 8.f;

	/** Things outside the minimap stay on its rim, pointing the way (good for towns and quest targets, noisy for people). */
	UPROPERTY(EditAnywhere, Category = "Look")
	bool bPinToEdge = false;

	/** Hide when farther than this from the player. 0 = no limit (the minimap edge still limits it). */
	UPROPERTY(EditAnywhere, Category = "Look", meta = (ClampMin = "0.0", Units = "m"))
	float MaxDistanceMetres = 0.f;

	/** Only draw when the minimap shows at most this many metres from centre to edge. 0 = at every zoom. */
	UPROPERTY(EditAnywhere, Category = "Look", meta = (ClampMin = "0.0", Units = "m"))
	float HideWhenZoomedOutPastMetres = 0.f;

	/** Draw a ring at the actor's radius (settlements, hunting grounds). Read by name from a float property on the actor. */
	UPROPERTY(EditAnywhere, Category = "Area")
	bool bDrawRadius = false;

	UPROPERTY(EditAnywhere, Category = "Area", meta = (EditCondition = "bDrawRadius"))
	FName RadiusProperty = TEXT("Radius");

	UPROPERTY(EditAnywhere, Category = "Area", meta = (EditCondition = "bDrawRadius"))
	FLinearColor RadiusColor = FLinearColor(1.f, 1.f, 1.f, 0.35f);

	/** Name, string, text or primary-asset-id property to show as a label. None = no label. */
	UPROPERTY(EditAnywhere, Category = "Label")
	FName LabelProperty;

	/** Labels only show when zoomed in to at most this many metres from centre to edge. */
	UPROPERTY(EditAnywhere, Category = "Label", meta = (ClampMin = "0.0", Units = "m"))
	float LabelMaxZoomMetres = 600.f;

	/** At most this many of this kind, nearest first. */
	UPROPERTY(EditAnywhere, Category = "Performance", meta = (ClampMin = "1", UIMax = "500"))
	int32 MaxCount = 100;
};

/** A road layout file for one level, made by scripts/editor/plan_settlements.py: {"sites":[{id,x,y}], "roads":[{from,to}]}. */
USTRUCT(BlueprintType)
struct DAUI_API FDAMinimapRoadFile
{
	GENERATED_BODY()

	/** The level's short name, for example Lvl_SunderedReach. */
	UPROPERTY(EditAnywhere, Category = "Roads")
	FString LevelName;

	/** Path relative to the project folder. For packaged builds add its folder to Packaging > Additional Non-Asset Directories To Copy. */
	UPROPERTY(EditAnywhere, Category = "Roads")
	FString JsonFile;
};

/**
 * Project Settings > Game > DarkAge UI - Minimap. The corner minimap on the HUD: what it shows, how it looks, its
 * starting place and size, and its keys. Each player can then move, resize and zoom it; that is saved per player
 * (UDAUIMinimapPrefs, GameUserSettings.ini) and never changes these defaults.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge UI - Minimap"))
class DAUI_API UDAUIMinimapSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAUIMinimapSettings();

	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	UPROPERTY(Config, EditAnywhere, Category = "General")
	bool bEnabled = true;

	// ---- Layout (defaults; each player can change them) ----

	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	EDAMinimapCorner DefaultCorner = EDAMinimapCorner::TopRight;

	/** Distance from the corner, in pixels before UI scale. */
	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	FVector2D DefaultOffset = FVector2D(24.0, 24.0);

	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	FVector2D DefaultSize = FVector2D(240.0, 240.0);

	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	FVector2D MinSize = FVector2D(120.0, 120.0);

	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	FVector2D MaxSize = FVector2D(560.0, 560.0);

	/** Resizing keeps width = height. Off lets players make a wide strip (Square shape only). */
	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	bool bKeepSquare = true;

	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	bool bPlayerCanMove = true;

	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	bool bPlayerCanResize = true;

	/** Size of the drag handle in the inner corner while editing the layout. */
	UPROPERTY(Config, EditAnywhere, Category = "Layout", meta = (ClampMin = "8.0", UIMax = "40.0"))
	float ResizeHandleSize = 18.f;

	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	EDAMinimapShape Shape = EDAMinimapShape::Square;

	/** Default for new players: turn the map so the way you face is up. Off keeps north up and turns the arrow. */
	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	bool bDefaultRotateWithPlayer = false;

	/** Hide the minimap while the big window (I, B, M, J) is open. */
	UPROPERTY(Config, EditAnywhere, Category = "Layout")
	bool bHideWhileWindowOpen = false;

	// ---- Zoom ----

	/** The zoom steps, in metres from the centre to the edge, smallest (closest) first. */
	UPROPERTY(Config, EditAnywhere, Category = "Zoom")
	TArray<float> ZoomLevelsMetres;

	UPROPERTY(Config, EditAnywhere, Category = "Zoom", meta = (ClampMin = "5.0", Units = "m"))
	float DefaultZoomMetres = 150.f;

	UPROPERTY(Config, EditAnywhere, Category = "Zoom")
	bool bPlayerCanZoom = true;

	// ---- Look ----

	/** Drawn behind everything; set from a UI kit (Draw As Box for 9-slice). Empty uses Background Color. Square shape only. */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	FSlateBrush BackgroundBrush;

	UPROPERTY(Config, EditAnywhere, Category = "Look")
	FLinearColor BackgroundColor = FLinearColor(0.09f, 0.075f, 0.055f, 0.82f);

	/**
	 * Optional material for the map picture, for round maps or a painted look. It gets scalar parameters CenterU,
	 * CenterV, SpanU, SpanV (the visible part of the map, 0..1 across the picture) and Angle (degrees, map turn), and
	 * the texture parameter MapTexture. Unset draws the plain picture (Square shape, north up only).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Look", meta = (AllowedClasses = "/Script/Engine.MaterialInterface"))
	FSoftObjectPath BackgroundMaterial;

	/** Draw the map picture from DarkAge UI > Map (same picture and world bounds as the M screen). */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	bool bUseMapPicture = true;

	/**
	 * With no map picture and no Background Material, draw a live top-down camera view of the ground under the
	 * markers, so the minimap shows terrain, buildings and trees with no art. Square minimaps only. Costs one small
	 * extra render a few times a second, and only while the minimap is on screen.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Ground View")
	bool bLiveGroundView = true;

	/** Long side of the ground view texture in pixels. 512 is sharp at the default size. */
	UPROPERTY(Config, EditAnywhere, Category = "Ground View", meta = (EditCondition = "bLiveGroundView", ClampMin = "64", ClampMax = "2048"))
	int32 GroundViewResolution = 512;

	/** Seconds between ground pictures. Lower is smoother and costs more. */
	UPROPERTY(Config, EditAnywhere, Category = "Ground View", meta = (EditCondition = "bLiveGroundView", ClampMin = "0.02", Units = "s"))
	float GroundViewInterval = 0.1f;

	/** How high above the player the camera floats. Must clear the tallest ground nearby. */
	UPROPERTY(Config, EditAnywhere, Category = "Ground View", meta = (EditCondition = "bLiveGroundView", ClampMin = "1000.0", Units = "cm"))
	float GroundViewHeight = 50000.f;

	/** On draws the lit scene (dark at night); off draws plain surface colours, readable at any hour. */
	UPROPERTY(Config, EditAnywhere, Category = "Ground View", meta = (EditCondition = "bLiveGroundView"))
	bool bGroundViewLit = false;

	/** Drawn over the edge; set from a UI kit. Empty draws a thin border of Border Color. */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	FSlateBrush FrameBrush;

	UPROPERTY(Config, EditAnywhere, Category = "Look")
	FLinearColor BorderColor = FLinearColor(0.80f, 0.62f, 0.28f, 0.95f);

	UPROPERTY(Config, EditAnywhere, Category = "Look", meta = (ClampMin = "0.0", UIMax = "8.0"))
	float BorderThickness = 2.f;

	/** Faint grid lines every so many metres, so movement reads even without a map picture. 0 = none. */
	UPROPERTY(Config, EditAnywhere, Category = "Look", meta = (ClampMin = "0.0", Units = "m"))
	float GridSpacingMetres = 100.f;

	UPROPERTY(Config, EditAnywhere, Category = "Look")
	FLinearColor GridColor = FLinearColor(1.f, 1.f, 1.f, 0.06f);

	/** The player's arrow from a UI kit, pointing up. Empty draws a chevron. */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	FSlateBrush PlayerIcon;

	UPROPERTY(Config, EditAnywhere, Category = "Look")
	FLinearColor PlayerColor = FLinearColor(1.f, 0.95f, 0.8f, 1.f);

	UPROPERTY(Config, EditAnywhere, Category = "Look", meta = (ClampMin = "6.0", UIMax = "48.0"))
	float PlayerSize = 16.f;

	/** Show the view cone in front of the player arrow. */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	bool bShowViewCone = true;

	UPROPERTY(Config, EditAnywhere, Category = "Look")
	bool bShowCompassLetters = true;

	/** Facing and position in metres under the minimap. */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	bool bShowCoordinates = true;

	UPROPERTY(Config, EditAnywhere, Category = "Look", meta = (ClampMin = "6", UIMax = "24"))
	int32 LabelFontSize = 10;

	UPROPERTY(Config, EditAnywhere, Category = "Look")
	FLinearColor LabelColor = FLinearColor(0.95f, 0.90f, 0.78f, 1.f);

	/** Removed from the front of labels, then underscores become spaces. "Region_city_01" -> "city 01". */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	TArray<FString> LabelPrefixesToStrip;

	// ---- What it shows ----

	UPROPERTY(Config, EditAnywhere, Category = "Markers")
	TArray<FDAMinimapMarkerRule> Markers;

	// ---- Roads ----

	UPROPERTY(Config, EditAnywhere, Category = "Roads")
	bool bShowRoads = true;

	UPROPERTY(Config, EditAnywhere, Category = "Roads")
	TArray<FDAMinimapRoadFile> RoadFiles;

	/** Actors with this tag are drawn as roads: along their spline if they have one, otherwise along their longest side. */
	UPROPERTY(Config, EditAnywhere, Category = "Roads")
	FName RoadActorTag = TEXT("MinimapRoad");

	UPROPERTY(Config, EditAnywhere, Category = "Roads")
	FLinearColor RoadColor = FLinearColor(0.78f, 0.66f, 0.46f, 0.85f);

	/** Road width in the world; the line thickens as you zoom in, within the min and max below. */
	UPROPERTY(Config, EditAnywhere, Category = "Roads", meta = (ClampMin = "0.5", Units = "m"))
	float RoadWidthMetres = 4.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Roads", meta = (ClampMin = "0.5", UIMax = "6.0"))
	float RoadMinThickness = 1.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Roads", meta = (ClampMin = "1.0", UIMax = "16.0"))
	float RoadMaxThickness = 6.f;

	/** Also mark the road file's sites (towns, holds, hamlets) where no settlement marker is already within 60 m. */
	UPROPERTY(Config, EditAnywhere, Category = "Roads")
	bool bShowRoadFileSites = true;

	UPROPERTY(Config, EditAnywhere, Category = "Roads")
	FLinearColor SiteColor = FLinearColor(0.95f, 0.78f, 0.35f, 1.f);

	// ---- Performance ----

	/** How often fixed things (settlements, areas, roads) are re-scanned, for streamed-in level cells. */
	UPROPERTY(Config, EditAnywhere, Category = "Performance", meta = (ClampMin = "0.5", Units = "s"))
	float RescanSeconds = 3.f;

	// ---- Keys (raw keys, next to Enhanced Input) ----

	/** Show or hide the minimap. With Shift held: edit its layout (drag to move, drag the handle to resize, wheel to zoom). */
	UPROPERTY(Config, EditAnywhere, Category = "Keys")
	FKey ToggleKey = EKeys::N;

	UPROPERTY(Config, EditAnywhere, Category = "Keys")
	FKey ZoomInKey = EKeys::Equals;

	UPROPERTY(Config, EditAnywhere, Category = "Keys")
	FKey ZoomOutKey = EKeys::Hyphen;
};

/**
 * One player's minimap layout, saved in GameUserSettings.ini on their machine (never sent anywhere).
 * Until bSaved is true the project defaults above are used.
 */
UCLASS(Config = GameUserSettings)
class DAUI_API UDAUIMinimapPrefs : public UObject
{
	GENERATED_BODY()

public:
	static UDAUIMinimapPrefs* Get() { return GetMutableDefault<UDAUIMinimapPrefs>(); }

	/** Fills unset values from the project defaults. */
	void ApplyDefaultsIfUnsaved(const UDAUIMinimapSettings& Settings);

	void Save();

	/** Back to the project defaults, and saved. */
	void Reset(const UDAUIMinimapSettings& Settings);

	UPROPERTY(Config) bool bSaved = false;
	UPROPERTY(Config) bool bVisible = true;
	UPROPERTY(Config) EDAMinimapCorner Corner = EDAMinimapCorner::TopRight;
	UPROPERTY(Config) FVector2D Offset = FVector2D(24.0, 24.0);
	UPROPERTY(Config) FVector2D Size = FVector2D(240.0, 240.0);
	UPROPERTY(Config) float ZoomMetres = 150.f;
	UPROPERTY(Config) bool bRotateWithPlayer = false;
};
