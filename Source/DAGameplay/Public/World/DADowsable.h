// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "DADowsable.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UDADowsable : public UInterface
{
	GENERATED_BODY()
};

/** Something under the ground a dowsing rod can find: a buried bell, a vein of ore. Read on the server only. */
class DAGAMEPLAY_API IDADowsable
{
	GENERATED_BODY()

public:
	/** False once it has been dug up or worked out, so the rod stops pointing at an empty hole. */
	virtual bool CanBeDowsed() const { return false; }
};
