// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAdminTypes.generated.h"

/**
 * How much a player may do with admin commands. Order matters: each role can do everything the roles below it can.
 * Decided on the server only (see FDAAdminPermissions::ResolveRole); the client only ever sees a copy for its UI.
 */
UENUM(BlueprintType)
enum class EDAAdminRole : uint8
{
	/** An ordinary player. Can run help and whoami, nothing else. */
	None UMETA(DisplayName = "None"),
	/** Read-only debug views: stats, NPCs, markets, zones, guilds. Changes nothing. */
	Observer UMETA(DisplayName = "Observer"),
	/** Moves and heals people: teleport, bring, heal, watch views. Creates nothing. */
	Moderator UMETA(DisplayName = "Moderator"),
	/** Changes the game: items, coin, infamy, zone tiers, guilds and sieges, time, NPCs, god mode, fly, noclip. */
	GameMaster UMETA(DisplayName = "Game master"),
	/** Everything, including building blocks and granting roles for the session. */
	Developer UMETA(DisplayName = "Developer"),
};

/** One config entry: a player's unique net ID and the role it gets on this server. */
USTRUCT(BlueprintType)
struct DAADMIN_API FDAAdminGrant
{
	GENERATED_BODY()

	/** The player's unique net ID as the server sees it (shown by the whoami and players commands). Case-sensitive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	FString PlayerId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	EDAAdminRole Role = EDAAdminRole::None;
};

/** Which movement cheat a player has on. Server decides; the owning client mirrors it so prediction agrees. */
UENUM(BlueprintType)
enum class EDAAdminMovement : uint8
{
	Normal,
	Fly,
	/** Flying with collision off. */
	Noclip,
};
