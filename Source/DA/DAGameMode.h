// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DAGameMode.generated.h"

/**
 *  Simple GameMode for a third person game
 */
UCLASS(abstract)
class ADAGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	
	/** Constructor */
	ADAGameMode();

	/** Players with a character are always known by its name, and nobody can take someone else's. */
	virtual void ChangeName(AController* Controller, const FString& NewName, bool bNameChange) override;
};




