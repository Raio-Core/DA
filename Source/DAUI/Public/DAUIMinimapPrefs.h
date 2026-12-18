// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIMinimapLogic.h"
#include "DAUIMinimapTypes.h"
#include "UObject/Object.h"
#include "DAUIMinimapPrefs.generated.h"

/**
 * The player's own minimap choices: where it sits, how big it is, how far it is zoomed and whether it turns with
 * them. Saved on their machine in GameUserSettings.ini, next to the engine's graphics settings, so each player
 * keeps their own. Client only; nothing here reaches the server. Use Get(), change, then Save().
 */
UCLASS(Config = GameUserSettings)
class DAUI_API UDAUIMinimapPrefs : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config) bool bShown = true;
	UPROPERTY(Config) EDAMinimapCorner Corner = EDAMinimapCorner::TopRight;
	/** Gap from the corner, in HUD units (1080p-equivalent pixels). */
	UPROPERTY(Config) FVector2D Offset = FVector2D(24.0, 24.0);
	/** Edge length in HUD units. 0 uses the widget's default. */
	UPROPERTY(Config) float Size = 0.f;
	/** How far from the player to the edge, in cm. 0 uses the project default. */
	UPROPERTY(Config) float RadiusCm = 0.f;
	/** Off: north stays up and the arrow turns. On: the map turns so you always face up. */
	UPROPERTY(Config) bool bRotateWithPlayer = false;

	FDAMinimapLayout GetLayout(float DefaultSize) const;
	void SetLayout(const FDAMinimapLayout& Layout);

	/** Back to the corner and size a new player gets. Zoom and rotation are kept. */
	void ResetLayout();

	void Save();

	static UDAUIMinimapPrefs& Get() { return *GetMutableDefault<UDAUIMinimapPrefs>(); }
};
