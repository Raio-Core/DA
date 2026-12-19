// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAAdminBuildSubsystem.generated.h"

class APlayerController;

/**
 * Server-side bookkeeping for the admin building helpers: every block or prefab admins placed (capped by
 * UDAAdminBuildSettings::MaxBlocks), each admin's undo list and grid. Nothing here is saved; blocks go when the
 * server stops. The commands that use it are compiled out of Shipping.
 */
UCLASS()
class DAADMIN_API UDAAdminBuildSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAAdminBuildSubsystem* Get(const UObject* WorldContextObject);

	struct FAdminState
	{
		float GridSize = 50.f;
		float YawStep = 15.f;
		/** One entry per block or prefab placed, newest last. */
		TArray<TArray<TWeakObjectPtr<AActor>>> Placements;
	};

	/** The building state of Admin's controller, created with the default grid on first use. */
	FAdminState& GetState(const APlayerController* Admin);

	/** Records one placement (a block, or every part of a prefab) for Admin's undo and the server cap. */
	void RecordPlacement(const APlayerController* Admin, const TArray<AActor*>& Actors);

	/** Destroys Admin's most recent placement that still exists. Returns how many actors went. */
	int32 UndoLast(const APlayerController* Admin);

	/** Destroys every admin block and prefab on this server. Returns how many went. */
	int32 ClearAll();

	int32 NumPlaced() const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TMap<TWeakObjectPtr<const APlayerController>, FAdminState> States;
	/** Every placed actor, oldest first, for the server-wide cap. */
	TArray<TWeakObjectPtr<AActor>> AllPlaced;
};
