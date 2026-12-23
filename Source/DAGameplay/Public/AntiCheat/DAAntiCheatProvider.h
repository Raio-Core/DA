// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Features/IModularFeature.h"

class UWorld;
struct FDACheatReport;

/**
 * The slot for a commercial anti-cheat (Easy Anti-Cheat, BattlEye). A plugin implements this and registers it with
 * IModularFeatures when its module starts; no game code changes, and with no plugin nothing here runs.
 *
 * The plugin brings its own client handshake and message channel, and can follow players through the engine's
 * FGameModeEvents. It hands its findings to UDAAntiCheatSubsystem::SubmitReport as EDACheatCheck::ThirdParty.
 * Every call is on the server's game thread.
 */
class IDAAntiCheatProvider : public IModularFeature
{
public:
	virtual ~IDAAntiCheatProvider() = default;

	static FName GetFeatureName()
	{
		static const FName Name(TEXT("DAAntiCheatProvider"));
		return Name;
	}

	virtual void ServerBegin(UWorld& World) = 0;
	virtual void ServerEnd(UWorld& World) = 0;

	/** One of the game's own checks reported something. Not called for the provider's own reports. */
	virtual void OnReport(const FDACheatReport& Report) {}
};
