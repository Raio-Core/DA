// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DABuildTypes.h"
#include "DAPlayerBuildComponent.generated.h"

class ADAPlayerState;
class UDAPlayerBuildSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnBuildAnswer, EDABuildResult, Result);

/**
 * A player's one channel for building. Created on each player state by UDAPlayerBuildSubsystem at login. The client says what
 * it wants and where; the server decides everything from its own state, and answers each request through OnAnswer.
 */
UCLASS(ClassGroup = (DA))
class DABUILDING_API UDAPlayerBuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAPlayerBuildComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Stake a plot with its middle here. The server finds the ground height itself. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void RequestStakePlot(FName Purpose, FVector Location, float Yaw) { Server_StakePlot(Purpose, Location, Yaw); }

	/** PackedPart is FDAPartList::Pack of the piece. */
	void RequestPlacePiece(FDAStructureId Structure, uint32 PackedPart) { Server_PlacePiece(Structure, PackedPart); }
	void RequestTakeDownPiece(FDAStructureId Structure, uint32 PackedPart) { Server_TakeDownPiece(Structure, PackedPart); }

	/** Pays what is owed, or a week ahead when nothing is. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void RequestPayUpkeep(FDAStructureId Structure) { Server_PayUpkeep(Structure); }

	/** Gives up a plot with nothing on it, or a ruin. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void RequestGiveUpPlot(FDAStructureId Structure) { Server_GiveUpPlot(Structure); }

	/** One round of repairs on the guild's Keep, paid in materials. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void RequestRepairKeep(FDAStructureId Structure) { Server_RepairKeep(Structure); }

	/** This player's own plots and their guild's Keeps. Owner and server only. */
	UFUNCTION(BlueprintPure, Category = "Building")
	const TArray<FDAPlotView>& GetPlots() const { return Plots; }

	/** Fires on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Building")
	FDAOnBuildAnswer OnAnswer;

	/** Server only. */
	void SetPlots(TArray<FDAPlotView>&& NewPlots) { Plots = MoveTemp(NewPlots); }

private:
	/** Rate limit and lookups, then the request, then the answer. */
	void Serve(TFunctionRef<EDABuildResult(UDAPlayerBuildSubsystem&, ADAPlayerState&)> Request);

	UFUNCTION(Server, Reliable)
	void Server_StakePlot(FName Purpose, FVector Location, float Yaw);

	UFUNCTION(Server, Reliable)
	void Server_PlacePiece(FDAStructureId Structure, uint32 PackedPart);

	UFUNCTION(Server, Reliable)
	void Server_TakeDownPiece(FDAStructureId Structure, uint32 PackedPart);

	UFUNCTION(Server, Reliable)
	void Server_PayUpkeep(FDAStructureId Structure);

	UFUNCTION(Server, Reliable)
	void Server_GiveUpPlot(FDAStructureId Structure);

	UFUNCTION(Server, Reliable)
	void Server_RepairKeep(FDAStructureId Structure);

	/** Unreliable, so a client spamming requests cannot fill its own reliable buffer from our side. */
	UFUNCTION(Client, Unreliable)
	void Client_Answer(EDABuildResult Result);

	UPROPERTY(Replicated)
	TArray<FDAPlotView> Plots;

	double LastRequestTime = -1.0e9;
};
