// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAUIChatSubsystem.generated.h"

class APlayerController;
class UDAUIChatBox;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnUnhandledSlashCommand, const FString&, Command, const FString&, Args);

/**
 * Shows the chat box for the local player and opens it: Enter opens it empty, / opens it with a slash typed.
 * Kept apart from UDAUISubsystem so the chat box can be swapped or turned off on its own.
 *
 * Slash commands chat doesn't know (anything but its own /s /rg /g /p /w /r /ignore /unignore /help) come here:
 * native handlers registered with RegisterSlashCommand run first; if none takes it and OnUnhandledSlashCommand has a
 * Blueprint listener, the listener gets it; otherwise the box says the command is unknown. Handlers run on the client only, so anything that
 * changes the game must still go through a server-checked request.
 *
 * Runs only where there is a local player, never on a dedicated server.
 *
 * Config (DefaultGame.ini), optional:
 *   [/Script/DAUI.DAUIChatSubsystem]
 *   ChatBoxClass=/Game/DarkAge/UI/WBP_ChatBox.WBP_ChatBox_C
 *   bEnabled=True
 */
UCLASS(Config = Game)
class DAUI_API UDAUIChatSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Opens the chat box's input line with Prefill typed. */
	void OpenChat(const FString& Prefill);

	UDAUIChatBox* GetChatBox() const { return ChatBox; }

	/**
	 * Registers a client-side handler for /Command (lower case, no slash). The handler gets the rest of the line
	 * and returns true when it dealt with it. A later registration for the same command replaces the earlier one.
	 */
	void RegisterSlashCommand(const FString& Command, TFunction<bool(const FString& Args)> Handler);
	void UnregisterSlashCommand(const FString& Command);

	/** Runs the handler for Command, then any Blueprint listener. False when nothing took it. */
	bool TryHandleSlashCommand(const FString& Command, const FString& Args);

	UPROPERTY(BlueprintAssignable, Category = "DA|Chat")
	FDAOnUnhandledSlashCommand OnUnhandledSlashCommand;

protected:
	/** The chat box class; set a Blueprint subclass here to restyle it. */
	UPROPERTY(Config)
	TSoftClassPtr<UDAUIChatBox> ChatBoxClass;

	UPROPERTY(Config)
	bool bEnabled = true;

private:
	void TryCreate(APlayerController* PC);
	void BindKeys(APlayerController* PC);
	void OpenEmpty() { OpenChat(FString()); }
	void OpenWithSlash() { OpenChat(TEXT("/")); }
	void CloseChat();

	UPROPERTY(Transient)
	TObjectPtr<UDAUIChatBox> ChatBox;

	TMap<FString, TFunction<bool(const FString&)>> SlashHandlers;
	TWeakObjectPtr<APlayerController> BoundController;
	bool bKeysBound = false;
};
