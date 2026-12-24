// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DABuildTypes.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAPlayerBuildSubsystem.generated.h"

class ADAPlayerState;
class AGameModeBase;
class APlayerController;
class UDAPlayerBuildComponent;
class UDAStructureSubsystem;
struct FDAStructureRecord;

/**
 * Players building by hand, server only: staking a plot, placing and taking down pieces, and upkeep. Requests arrive through
 * UDAPlayerBuildComponent. Who may do what, reach, land, materials and coin are checked here; the pieces themselves by
 * FDAStructureLedger, which stays the only record. A guild's Keep is built the same way by its members; UDAKeepSubsystem says who may. Rules: Project Settings > DarkAge Building > Player building.
 */
UCLASS()
class DABUILDING_API UDAPlayerBuildSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null on clients. */
	static UDAPlayerBuildSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	EDABuildResult StakePlot(ADAPlayerState& Player, FName Purpose, const FVector& Location, double Yaw);
	EDABuildResult PlacePiece(ADAPlayerState& Player, FDAStructureId Id, uint32 PackedPart);
	EDABuildResult TakeDownPiece(ADAPlayerState& Player, FDAStructureId Id, uint32 PackedPart);
	EDABuildResult PayUpkeep(ADAPlayerState& Player, FDAStructureId Id);
	EDABuildResult GiveUpPlot(ADAPlayerState& Player, FDAStructureId Id);

	EDABuildResult RepairKeep(ADAPlayerState& Player, FDAStructureId Id);

	/** Sends one player, or everyone online in the guild that owns something, their plots as they are now. */
	void RefreshPlots(ADAPlayerState& Player);
	void RefreshGuildPlots(const FString& OwnerKey);

	/** Charges, boards up, ruins and clears by the upkeep rules. Runs on a timer. */
	void CheckUpkeep();

private:
	/** Building is on, and this player is alive, loaded and saved. */
	EDABuildResult CheckPlayer(const ADAPlayerState& Player) const;
	/** CheckPlayer, and the structure is a plot of theirs or their guild's Keep. */
	EDABuildResult FindOwn(const ADAPlayerState& Player, FDAStructureId Id, const FDAStructureRecord*& OutRecord) const;
	/** Ok for anything that is not a Keep. */
	EDABuildResult CheckKeepChange(const ADAPlayerState& Player, const FDAStructureRecord& Record, bool bTakeDown) const;
	EDABuildResult Pay(ADAPlayerState& Player, const FDAStructureView& View, int32 Weeks);

	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);
	void HandleStructureChanged(const FDAStructureView& View, EDAStructureState OldState);
	void EnsureComponent(APlayerController* Controller);
	ADAPlayerState* FindOnline(const FString& OwnerKey) const;
	void RefreshPlots(const FString& OwnerKey);
	/** Records is everything on the ledger, so that telling many players sorts it only once. */
	void RefreshPlots(ADAPlayerState& Player, const TArray<const FDAStructureRecord*>& Records);

	TWeakObjectPtr<UDAStructureSubsystem> Structures;
	FTimerHandle UpkeepTimer;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle ChangedHandle;
};
