// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "DAAdminTypes.h"
#include "DAAdminSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Admin. Saved to Config/DefaultGame.ini.
 * Only the server reads the role settings; a client cannot raise its own role by editing its ini.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Admin"))
class DAADMIN_API UDAAdminSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// ---- Roles ----

	/** Standing grants by player ID. Use "da whoami" in game to see your ID. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles")
	TArray<FDAAdminGrant> Grants;

	/** Everyone playing in the editor (PIE) is a Developer. Never applies to packaged builds. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles|Development")
	bool bDeveloperInPIE = true;

	/** A single-player (standalone) session makes its player a Developer. Ignored in Shipping builds. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles|Development")
	bool bDeveloperInStandalone = true;

	/** The host of a listen server is Owner. Ignored in Shipping builds. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles|Development")
	bool bOwnerForListenHost = true;

	/** Role every other player gets in non-Shipping builds (handy for small private playtests). Shipping always uses Player. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles|Development")
	EDAAdminRole DefaultRoleInDevelopment = EDAAdminRole::None;

	// ---- Commands ----

	/** Change who may run a command, or switch it off. Developer cheats stay compiled out of Shipping whatever is set here. */
	UPROPERTY(Config, EditAnywhere, Category = "Commands")
	TArray<FDAAdminCommandRule> CommandRules;

	/** Most commands one player may send per second. Extra commands are refused, not queued. */
	UPROPERTY(Config, EditAnywhere, Category = "Commands", meta = (ClampMin = "1", UIMin = "1", UIMax = "50"))
	int32 MaxCommandsPerSecond = 10;

	/** How far "da tp target" and "da kill" (no name) look along the camera, in cm. */
	UPROPERTY(Config, EditAnywhere, Category = "Commands", meta = (ClampMin = "100", Units = "cm"))
	float TargetTraceDistance = 50000.f;

	/** Distance "da tpf" moves when no distance is given, in cm. */
	UPROPERTY(Config, EditAnywhere, Category = "Commands", meta = (ClampMin = "10", Units = "cm"))
	float DefaultForwardTeleport = 1000.f;

	/** Largest multiplier "da speed" accepts. */
	UPROPERTY(Config, EditAnywhere, Category = "Commands", meta = (ClampMin = "1.0", UIMax = "50.0"))
	float MaxSpeedMultiplier = 20.f;

	// ---- World ----

	/** How long "da weather <state>" holds when no length is given, in world hours. Then the seeded weather carries on. */
	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (ClampMin = "0.1", Units = "Hours"))
	float DefaultWeatherHours = 6.f;

	/** Largest time ratio "da timescale" accepts (world seconds per real second). */
	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (ClampMin = "1.0"))
	float MaxTimeRatio = 3600.f;

	// ---- Spawning ----

	/** Most enemies, animals or NPCs one "da spawn" / "da npc" makes. */
	UPROPERTY(Config, EditAnywhere, Category = "Spawning", meta = (ClampMin = "1", UIMax = "200"))
	int32 MaxSpawnCount = 30;

	/** Default radius for "da killall" and "da despawn <radius>", in metres. */
	UPROPERTY(Config, EditAnywhere, Category = "Spawning", meta = (ClampMin = "1.0", Units = "m"))
	float DefaultClearRadiusMetres = 30.f;

	/** How far around a spawn point to look for living NPCs to borrow their home region from, in cm. */
	UPROPERTY(Config, EditAnywhere, Category = "Spawning", meta = (ClampMin = "100.0", Units = "cm"))
	float NpcRegionSearchRadius = 30000.f;

	// ---- Overlays ----

	/** How far around a staff member overlays show NPCs, enemies and players, in cm. */
	UPROPERTY(Config, EditAnywhere, Category = "Overlays", meta = (ClampMin = "500.0", Units = "cm"))
	float OverlayRadius = 6000.f;

	/** Seconds between overlay updates from the server. */
	UPROPERTY(Config, EditAnywhere, Category = "Overlays", meta = (ClampMin = "0.1", UIMax = "5.0", Units = "s"))
	float OverlayInterval = 0.5f;

	/** Most world labels sent per update (closest first). */
	UPROPERTY(Config, EditAnywhere, Category = "Overlays", meta = (ClampMin = "1", UIMax = "200"))
	int32 MaxOverlayLabels = 60;

	// ---- Building blocks ----

	/** Grid that "da place" and "da nudge" snap to, in cm. 0 = no snapping. */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "0.0", Units = "cm"))
	float PlaceGridCm = 50.f;

	/** Rotation step for "da rot", in degrees. 0 = free. */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "Degrees"))
	float RotationSnapDegrees = 15.f;

	/** Short names for "da place <name>". Any static mesh path also works ("/Game/DarkAge/Props/SM_Crate.SM_Crate"). */
	UPROPERTY(Config, EditAnywhere, Category = "Building")
	TMap<FString, FSoftObjectPath> PropAliases = {
		{TEXT("cube"), FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube"))},
		{TEXT("sphere"), FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere"))},
		{TEXT("cylinder"), FSoftObjectPath(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"))},
		{TEXT("cone"), FSoftObjectPath(TEXT("/Engine/BasicShapes/Cone.Cone"))},
		{TEXT("plane"), FSoftObjectPath(TEXT("/Engine/BasicShapes/Plane.Plane"))},
	};

	/** Most props "da place" will keep in one map, so a typo in a loop cannot flood the server. */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "1", UIMax = "5000"))
	int32 MaxProps = 1000;

	// ---- Fly and ghost ----

	/** Fly speed while flying or ghosting, before "da speed" is applied, in cm/s. */
	UPROPERTY(Config, EditAnywhere, Category = "Fly", meta = (ClampMin = "100", Units = "cm/s"))
	float FlySpeed = 1800.f;

	/** Held to rise while flying or ghosting. */
	UPROPERTY(Config, EditAnywhere, Category = "Fly")
	FKey FlyUpKey = EKeys::SpaceBar;

	/** Held to sink while flying or ghosting. */
	UPROPERTY(Config, EditAnywhere, Category = "Fly")
	FKey FlyDownKey = EKeys::LeftControl;

	// ---- Panel ----

	/** Opens and closes the admin panel (staff only). */
	UPROPERTY(Config, EditAnywhere, Category = "Panel")
	FKey PanelKey = EKeys::F10;

	/** Lines of command results the panel keeps. */
	UPROPERTY(Config, EditAnywhere, Category = "Panel", meta = (ClampMin = "10", UIMax = "500"))
	int32 PanelLogLines = 80;

	/** Text size in the panel. */
	UPROPERTY(Config, EditAnywhere, Category = "Panel", meta = (ClampMin = "8", UIMax = "24"))
	int32 PanelFontSize = 11;

	/** Extra buttons on the Quick tab: label and the command after "da" (for example Label="Sunrise", Command="time 6"). */
	UPROPERTY(Config, EditAnywhere, Category = "Panel")
	TMap<FString, FString> CustomButtons;

	// ---- Feedback and audit ----

	/** Show command results on screen as well as in the console and log. Non-Shipping only. */
	UPROPERTY(Config, EditAnywhere, Category = "Feedback")
	bool bShowResultsOnScreen = true;

	/** Seconds a result stays on screen. */
	UPROPERTY(Config, EditAnywhere, Category = "Feedback", meta = (ClampMin = "1.0", Units = "s"))
	float OnScreenSeconds = 6.f;

	/** Write every command (who, role, line, result) to Saved/Logs/DAAdminAudit.log on the server. */
	UPROPERTY(Config, EditAnywhere, Category = "Audit")
	bool bWriteAuditLog = true;

	/** Also log refused commands from ordinary players (can be noisy if players probe). */
	UPROPERTY(Config, EditAnywhere, Category = "Audit")
	bool bAuditPlayerAttempts = false;
};
