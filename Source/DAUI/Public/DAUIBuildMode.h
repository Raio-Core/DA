// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DABuildTypes.h"
#include "UObject/Object.h"
#include "DAUIBuildMode.generated.h"

class ADABuildPreview;
class ADAPlayerState;
class ADAStructureActor;
class APlayerController;
class UDAPlayerBuildComponent;
class UDAUIBuildPanel;
class UInputMappingContext;

/**
 * Build mode for the local player: choose a piece, see where it would go, place it or take one down. With no plot of their
 * own nearby they stake one instead. Everything here is a proposal: the outline uses the same checks as the server to warn
 * early, and the server decides. Owned by UDAUISubsystem. Keys: Project Settings > DarkAge UI > Building.
 */
UCLASS()
class DAUI_API UDAUIBuildMode : public UObject
{
	GENERATED_BODY()

public:
	void Start(APlayerController* Controller);
	void Stop();
	bool IsOn() const { return bOn; }

	/** bActive is false while a window is open: the outline hides and no keys are read. */
	void Tick(float DeltaTime, bool bActive);

private:
	void ReadKeys();
	/** Works out what is aimed at, and what is wrong with it. */
	void Aim();
	void AimPlot(const APawn& Pawn, const FVector& Look, bool bHit);
	void AimPiece(const APawn& Pawn, const FVector& Start, const FVector& End, bool bHit);
	void Place();
	void TakeDown();
	void ShowPanel();
	void HidePreview();

	void BlockGameKeys(bool bBlock);
	void BindAnswers();
	ADAPlayerState* GetPlayer() const;
	const FDAPlotKind* GetPlotKind() const;
	/** The player's plot they stand on or near. */
	const FDAPlotView* FindPlotNear(const FVector& Location) const;
	ADAStructureActor* FindStructure(const FDAPlotView& Plot) const;
	/** "4 Planks (12)" for each item, and whether the bags hold it all. */
	bool DescribeCost(const TArray<FDAItemAmount>& Items, FText& OutText) const;

	UFUNCTION()
	void HandleAnswer(EDABuildResult Result);

	UPROPERTY(Transient)
	TObjectPtr<ADABuildPreview> Preview;

	UPROPERTY(Transient)
	TObjectPtr<UDAUIBuildPanel> Panel;

	/** Takes the build keys away from fighting and the camera while building. */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> KeyBlock;

	TWeakObjectPtr<APlayerController> Builder;
	TWeakObjectPtr<UDAPlayerBuildComponent> Requests;
	TWeakObjectPtr<ADAStructureActor> Structure;

	bool bOn = false;
	float SecondsSinceAim = 0.f;

	// The choice. Kept when build mode is left and entered again.
	int32 PaletteIndex = 0;
	int32 PlotIndex = 0;
	int32 Turns = 0;
	double PlotYaw = 0.0;

	// What was aimed at last.
	bool bHaveAim = false;
	/** Of the plot being built on; not set while staking a new one. */
	FDAPlotView Plot;
	FVector StakeAt = FVector::ZeroVector;
	FDAStructurePart Piece;
	EDABuildResult Problem = EDABuildResult::Ok;
	/** Packed, for taking down. */
	uint32 AimedPiece = 0;
	bool bHasAimedPiece = false;
	/** Set when the player's only plot is somewhere else. */
	FText FarPlot;

	/** The server's last refusal, shown for a few seconds. */
	FText Answer;
	double AnswerUntil = 0.0;
	/** Giving up a plot needs the key twice. */
	double GiveUpUntil = 0.0;
};
