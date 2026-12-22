// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The "da" console command: type "da help" in the ~ console. On a client it sends the line to the server through the
// player's UDAAdminComponent; on a dedicated server's own console it runs directly with Owner rights.

#include "DAAdmin.h"
#include "DAAdminComponent.h"
#include "DAAdminSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace DAAdminConsole
{
	static void Run(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		// The console splits on spaces; rejoining keeps any quotes so FDAAdminArgs can group words again.
		FString Line = FString::Join(Args, TEXT(" ")).TrimStartAndEnd();
		if (Line.IsEmpty())
		{
			Line = TEXT("help");
		}

		if (!World)
		{
			Ar.Log(TEXT("da: no game world."));
			return;
		}

		if (World->GetNetMode() == NM_DedicatedServer)
		{
			if (UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(World))
			{
				const FDAAdminResult Result = Admin->RunCommand(nullptr, Line);
				Ar.Log(Result.Message);
			}
			return;
		}

		APlayerController* PC = GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr;
		UDAAdminComponent* Admin = UDAAdminComponent::FindFor(PC);
		if (!Admin)
		{
			Ar.Log(TEXT("da: not ready yet (still joining the server?)."));
			return;
		}
		Ar.Log(FString::Printf(TEXT("> da %s"), *Line));
		Admin->RunCommand(Line);
	}

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice DACommand(
		TEXT("da"),
		TEXT("DarkAge admin suite. \"da help\" lists the commands your role can use; \"da help <command>\" explains one."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&Run));
}
