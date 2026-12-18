// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAAdminCore.h"
#include "DAAdminSubsystem.generated.h"

class AGameModeBase;
class APlayerController;
class APlayerState;
class UDAAdminComponent;
class ADAAdminBlock;

/**
 * The server side of the admin suite, one per game world, never created in Shipping or on clients.
 * Adds a UDAAdminComponent to every player controller, decides each player's role, runs their commands through
 * the registry (which checks the role before any handler runs), rate-limits them and keeps the audit log.
 */
UCLASS()
class DAADMIN_API UDAAdminSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The server's admin subsystem, or null (clients, Shipping, editor preview worlds). */
	static UDAAdminSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Runs one command line for Caller's controller. Rate limit, role, parsing and audit all happen here. */
	void RunCommand(UDAAdminComponent& Caller, const FString& CommandLine, bool bFromWatch = false);

	/** Works out a player's role from settings, the command line and session grants, and stores it on the component. */
	EDAAdminRole RefreshRole(UDAAdminComponent& Component) const;

	const FDAAdminCommandRegistry& GetRegistry() const { return Registry; }
	const FDAAdminAuditLog& GetAuditLog() const { return AuditLog; }
	void Audit(const FString& Entry);

	/** Admin building blocks alive on this server, oldest first. */
	void RegisterBlock(AActor* Block);
	int32 ClearBlocks();
	int32 NumBlocks() const;
	TArray<TWeakObjectPtr<AActor>>& GetBlocks() { return Blocks; }

	/** Stable text ID for a player: the unique net ID, or "Session:<n>" when there is none. */
	static FString GetPlayerIdText(const APlayerState* PlayerState);

	/** Short "Name (#n, id)" label for logs and replies. */
	static FString DescribePlayer(const APlayerController* Controller);

private:
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	void AttachTo(APlayerController* Controller);
	FDAAdminRolePolicy BuildPolicy() const;
	void BuildRegistry();

	FDAAdminCommandRegistry Registry;
	FDAAdminAuditLog AuditLog{256};
	TArray<TWeakObjectPtr<AActor>> Blocks;
	TArray<FString> CommandLineIds;
	bool bDisabledByCommandLine = false;
	FDelegateHandle PostLoginHandle;
};
