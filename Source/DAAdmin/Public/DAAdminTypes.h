// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAdminTypes.generated.h"

/**
 * Who may run which admin command. Ordered: each role can do everything the roles below it can.
 * Roles are decided on the server only (UDAAdminSubsystem); the client copy is for display.
 */
UENUM(BlueprintType)
enum class EDAAdminRole : uint8
{
	/** Ordinary player. Can only run commands whose minimum role is None (whoami). */
	None,
	/** Can see players, teleport to them, bring them, kick them. */
	Moderator,
	/** Live-game helper: teleport anywhere, fly, ghost, heal, take coin. */
	GameMaster,
	/** Builds and tests the game: every command, including the developer cheats in non-Shipping builds. */
	Developer,
	/** Server owner. Can hand out any role, including Developer. */
	Owner,
};

/** How the admin's own body moves. Server-authoritative; the owning client mirrors it so prediction agrees. */
UENUM(BlueprintType)
enum class EDAAdminMoveMode : uint8
{
	/** Normal walking with collision. */
	Walk,
	/** Flying with collision. */
	Fly,
	/** Flying through walls and terrain (no collision). */
	Ghost,
};

/** Debug overlay layers, as bits. "da overlay <name>" toggles them. */
namespace EDAAdminOverlay
{
	enum Type : uint8
	{
		None    = 0,
		Npcs    = 1 << 0,  // simulated NPC bodies: name, faction, action, needs, coin
		Enemies = 1 << 1,  // enemies and animals: ID, health, brain state
		Players = 1 << 2,  // other players: name, role, health
		Sim     = 1 << 3,  // HUD lines: NPC simulation and world clock
		Perf    = 1 << 4,  // HUD lines: server frame time, actors, connections; client fps and ping
		Nav     = 1 << 5,  // the navigation mesh (client view flag; needs nav data on the client, e.g. PIE)
		All     = Npcs | Enemies | Players | Sim | Perf,
	};
}

/** One label floating in the world for a staff member's overlay. Built on the server, drawn on the client. */
USTRUCT()
struct DAADMIN_API FDAAdminOverlayEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize Location;

	/** Lines separated by \n. */
	UPROPERTY()
	FString Text;

	UPROPERTY()
	FColor Color = FColor::White;
};

/** One standing role grant, keyed by the player's platform ID (PlayerState unique net ID as a string). */
USTRUCT(BlueprintType)
struct DAADMIN_API FDAAdminGrant
{
	GENERATED_BODY()

	/** Unique net ID string, as printed by the "whoami" and "players" commands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	FString PlayerId;

	/** Free text so the list stays readable ("Raioix main account"). Not used for matching. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	FString Note;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	EDAAdminRole Role = EDAAdminRole::Moderator;
};

/** Designer override for one command: raise or lower who may run it, or switch it off. */
USTRUCT(BlueprintType)
struct DAADMIN_API FDAAdminCommandRule
{
	GENERATED_BODY()

	/** Command name as typed, without "da" (for example "tp" or "give"). Aliases do not match; use the main name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	FName Command;

	/** Lowest role allowed to run it. Replaces the command's built-in default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	EDAAdminRole MinRole = EDAAdminRole::Developer;

	/** Switch the command off for everyone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	bool bDisabled = false;
};
