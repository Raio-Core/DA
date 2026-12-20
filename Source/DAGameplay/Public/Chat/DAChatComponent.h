// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Chat/DAChatTypes.h"
#include "DAChatComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnChatMessage, const FDAChatMessage&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnChatResult, EDAChatChannel, Channel, EDAChatResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnChatIgnoreListChanged);

/**
 * A player's chat: sends their lines to the server and keeps the lines the server delivers. Lives on ADAPlayerState,
 * which the player's connection owns, so the Server and Client RPCs work.
 *
 * The RPCs carry intent only: a channel, some text and a whisper target name. UDAChatSubsystem works out who the
 * sender is from the connection and who hears the line from its own state; nothing a client says about itself or
 * its groups is trusted. Only the server writes the ignore list.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAChatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAChatComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---- Requests (owning client) ----

	/** Sends a line. WhisperTarget is only read for whispers. The answer comes back through OnChatResult on failure. */
	UFUNCTION(BlueprintCallable, Category = "Chat|Requests")
	void RequestSend(EDAChatChannel Channel, const FString& Text, const FString& WhisperTarget);

	/** Ignores an online player by name. */
	UFUNCTION(BlueprintCallable, Category = "Chat|Requests")
	void RequestIgnore(const FString& PlayerName);

	/** Stops ignoring a player by the name on the ignore list (works while they are offline). */
	UFUNCTION(BlueprintCallable, Category = "Chat|Requests")
	void RequestUnignore(const FString& PlayerName);

	// ---- What the owner sees ----

	/** Received lines, oldest first, up to MaxHistory. Owning client. */
	UFUNCTION(BlueprintPure, Category = "Chat")
	const TArray<FDAChatMessage>& GetHistory() const { return History; }

	/** Names on the ignore list. Owner only. */
	UFUNCTION(BlueprintPure, Category = "Chat")
	const TArray<FString>& GetIgnoredNames() const { return IgnoredNames; }

	/** Who last whispered this player, for /r. Owning client. */
	UFUNCTION(BlueprintPure, Category = "Chat")
	const FString& GetLastWhisperFrom() const { return LastWhisperFrom; }

	/** Adds a line only this client sees (help text, a local error). Never sent anywhere. */
	UFUNCTION(BlueprintCallable, Category = "Chat")
	void AddLocalNotice(const FString& Text);

	/** Lines kept for scrollback. */
	UPROPERTY(EditDefaultsOnly, Category = "Chat", meta = (ClampMin = "10", ClampMax = "2000"))
	int32 MaxHistory = 200;

	// ---- Events (owning client) ----

	UPROPERTY(BlueprintAssignable, Category = "Chat")
	FDAOnChatMessage OnChatMessage;

	/** The server refused a line or an ignore request. */
	UPROPERTY(BlueprintAssignable, Category = "Chat")
	FDAOnChatResult OnChatResult;

	UPROPERTY(BlueprintAssignable, Category = "Chat")
	FDAOnChatIgnoreListChanged OnIgnoreListChanged;

	// ---- Server ----

	/** Delivers a line to this player. Server only. */
	void DeliverToOwner(const FDAChatMessage& Message);

	/** Tells this player a request was refused. Server only. */
	void SendResultToOwner(EDAChatChannel Channel, EDAChatResult Result);

	/** Replaces the replicated ignore names. Server only (UDAChatSubsystem). */
	void SetIgnoredNames(const TArray<FString>& Names);

protected:
	UFUNCTION(Server, Reliable)
	void ServerSendChat(EDAChatChannel Channel, const FString& Text, const FString& WhisperTarget);

	UFUNCTION(Server, Reliable)
	void ServerSetIgnored(const FString& PlayerName, bool bIgnore);

	UFUNCTION(Client, Reliable)
	void ClientReceiveChat(const FDAChatMessage& Message);

	UFUNCTION(Client, Reliable)
	void ClientChatResult(EDAChatChannel Channel, EDAChatResult Result);

	UFUNCTION()
	void OnRep_IgnoredNames();

private:
	void AddToHistory(const FDAChatMessage& Message);

	UPROPERTY(ReplicatedUsing = OnRep_IgnoredNames)
	TArray<FString> IgnoredNames;

	TArray<FDAChatMessage> History;
	FString LastWhisperFrom;
};
