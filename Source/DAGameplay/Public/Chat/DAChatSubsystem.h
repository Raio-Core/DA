// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Chat/DAChatRouter.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAChatSubsystem.generated.h"

class ADAPlayerState;
class AGameModeBase;
class APlayerController;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnChatRoutedNative, const FDAPlayerKey& /*Sender*/, const FDAChatMessage& /*Message*/, int32 /*NumRecipients*/);

/**
 * In-game chat for one world, on the server only.
 *
 * UDAChatComponent forwards each request here. The sender is the connection's own player state; who hears a line
 * is worked out from the server's state at that moment: body positions for nearby chat, the market region the
 * player stands in for region chat, the guild component for guild chat and the party resolver for party chat.
 * FDAChatRouter holds the rules (cleaning, rate limit, repeats, mutes, ignore lists).
 *
 * Parties: UDAPartySubsystem sets the party resolver at begin play. Without it, everyone is in no party and /p is refused.
 * Saving: ignore lists are saved with the world checkpoint (DAChatPersistence) and sent back to each player when
 * they log in. Mutes live in memory here; the admin suite saves them and pushes them back when a muted player joins.
 *
 * Config (DefaultGame.ini), all optional:
 *   [/Script/DAGameplay.DAChatSubsystem]
 *   MaxMessageLength=200
 *   NearbyRadius=2500
 *   BurstSize=5
 *   RefillPerSecond=0.5
 *   RepeatWindowSeconds=10
 *   MaxIgnored=100
 */
UCLASS(Config = Game)
class DAGAMEPLAY_API UDAChatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The world's chat subsystem. Exists on clients too but does nothing there. */
	static UDAChatSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	// ---- Requests (server; UDAChatComponent calls these) ----

	void HandleSend(ADAPlayerState* Sender, EDAChatChannel Channel, const FString& Text, const FString& WhisperTarget);
	void HandleIgnore(ADAPlayerState* Owner, const FString& PlayerName, bool bIgnore);

	// ---- Server tools (admin suite, events, guild notices) ----

	/** Sends a system line to one player, or to everyone online when To is null. */
	void SendSystemMessage(ADAPlayerState* To, const FString& Text);

	/** Mutes a player for Seconds (0 or less unmutes). Their lines are refused with Muted until it runs out. */
	void MutePlayer(const FDAPlayerKey& Player, float Seconds);
	bool IsPlayerMuted(const FDAPlayerKey& Player) const;

	/**
	 * Hook for the party system: returns the party a player is in, or 0 for none. Party chat reaches everyone the
	 * resolver puts in the same party. Empty resets to "nobody is in a party".
	 */
	void SetPartyResolver(TFunction<int64(const FDAPlayerKey&)> InResolver) { PartyResolver = MoveTemp(InResolver); }

	/** Overrides how a player's region is found (default: the market region their market component is in). */
	void SetRegionResolver(TFunction<FName(const ADAPlayerState&)> InResolver) { RegionResolver = MoveTemp(InResolver); }

	/** The rules in use, for tests and admin tools. */
	const FDAChatRouter& GetRouter() const { return Router; }

	/** Every routed line, after delivery. Text is included; don't log it in shipping builds. */
	FDAOnChatRoutedNative OnChatRoutedNative;

protected:
	UPROPERTY(Config)
	int32 MaxMessageLength = 200;

	UPROPERTY(Config)
	float NearbyRadius = 2500.f;

	UPROPERTY(Config)
	float BurstSize = 5.f;

	UPROPERTY(Config)
	float RefillPerSecond = 0.5f;

	UPROPERTY(Config)
	float RepeatWindowSeconds = 10.f;

	UPROPERTY(Config)
	int32 MaxIgnored = 100;

private:
	bool IsServerWorld() const;
	/** Steady clock in seconds for rate limits and mutes (not paused or slowed by game time). */
	double Now() const;
	TArray<FDAChatParticipant> GatherOnline(TArray<ADAPlayerState*>& OutStates) const;
	FDAChatParticipant MakeParticipant(const ADAPlayerState& State) const;
	void RefreshIgnoreView(ADAPlayerState* Owner);
	/** Sends every online player their own ignore list again (after a save is loaded). */
	void RefreshAllIgnoreViews();
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	bool ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);

	FDAChatRouter Router;
	TFunction<int64(const FDAPlayerKey&)> PartyResolver;
	TFunction<FName(const ADAPlayerState&)> RegionResolver;
	double LastPruneTime = 0.0;
	FDelegateHandle PostLoginHandle;
};
