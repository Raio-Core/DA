// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/DACharacterTypes.h"
#include "DACharacterBodyComponent.generated.h"

class APlayerState;
class UDACharacterComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
struct FStreamableHandle;

/**
 * Puts a character's look on an ACharacter: body mesh, height and clothes. Visual only, and does nothing on a
 * dedicated server. Clothes are extra meshes that follow the body's pose, as on NPCs.
 *
 * The animation class is never replaced, because swings and jumps play through it. A body is therefore only used if
 * its skeleton is the animation's own or marked compatible with it in the editor (Compatible Skeletons on the
 * skeleton asset); otherwise the next body in the data file is tried, and the plain mannequin always works.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDACharacterBodyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDACharacterBodyComponent();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Shows this player's character, now and whenever it changes. Safe to call again with the same player. */
	void WatchPlayer(const APlayerState* PlayerState);

	/** Loads and shows a look. Also for previews: it only changes this machine's picture. */
	UFUNCTION(BlueprintCallable, Category = "Character")
	void ShowLook(const FDACharacterLook& Look);

private:
	UFUNCTION()
	void HandleCharacterChanged();

	void HandleBodiesLoaded();
	void HandlePiecesLoaded();

	USkeletalMeshComponent* GetBody() const;
	void CancelLoads();
	void RemovePieces();

	TWeakObjectPtr<UDACharacterComponent> Watched;

	FDACharacterLook CurrentLook;

	/** The body picked for CurrentLook; null keeps the mesh the pawn's Blueprint set. */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> ChosenBody;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Pieces;

	/** Meshes to wear once PieceLoad finishes. */
	TArray<FSoftObjectPath> PiecePaths;

	/** Two handles, because the second load starts inside the first one's callback. */
	TSharedPtr<FStreamableHandle> BodyLoad;
	TSharedPtr<FStreamableHandle> PieceLoad;

	/** The mesh scale the Blueprint set, before any height. */
	FVector DefaultScale = FVector::OneVector;
	bool bHasDefaultScale = false;
};
