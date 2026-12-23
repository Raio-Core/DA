// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Character/DACharacterCreation.h"
#include "Subsystems/WorldSubsystem.h"
#include "DACharacterSubsystem.generated.h"

class APlayerState;

/**
 * Server-side character creation: checks requests, keeps names unique, hands out the homeland's skill levels once,
 * and saves characters with the player's own file and the name list with the world, in the same checkpoint.
 *
 * One character per player for now: inventory, coin, guild, infamy and market records are all keyed by the player's
 * online ID, so a second character needs those keyed by character first.
 */
UCLASS()
class DAGAMEPLAY_API UDACharacterSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The world's character subsystem on the server, or null (clients have none). */
	static UDACharacterSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Checks everything first and changes nothing unless it returns Success. */
	EDACharacterCreateResult CreateCharacter(APlayerState& Player, const FDACharacterRequest& Request);

	/**
	 * For the game mode's name changes. False = keep the current name: a player with a character is always known by
	 * it, and nobody can rename themselves to someone else's character. At login a borrowed name gets a number.
	 */
	bool FilterPlayerName(const APlayerState& Player, bool bIsRename, FString& InOutName) const;

	/** Frees the name of a player whose ID was only good for this session. */
	void HandlePlayerLeft(const APlayerState& Player, const FDACharacterProfile& Profile);

private:
	bool LoadPlayer(APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);

	FDACharacterNames Names;

	/** The saved name list could not be read. Nobody can create a character, so no name is given out twice. */
	bool bNamesUnreadable = false;
};
