// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DAAdminDisconnectNotice.generated.h"

class UNetDriver;

/**
 * Tells a player why the server dropped them. A ban, a kick or a refused login arrives as a network failure carrying
 * the server's reason; Unreal on its own only shows "connection lost". This keeps the reason and shows it in a message
 * box once the client has loaded its own map again. Client only (DAAdminUI never loads on a dedicated server).
 */
UCLASS()
class DAADMINUI_API UDAAdminDisconnectNotice : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The reason worth showing for a network failure, or empty. Pure; public for tests. */
	static FString ReasonToShow(ENetworkFailure::Type FailureType, const FString& ErrorString);

private:
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleMapLoaded(UWorld* World);

	FString Pending;
	FDelegateHandle FailureHandle;
	FDelegateHandle MapHandle;
};
