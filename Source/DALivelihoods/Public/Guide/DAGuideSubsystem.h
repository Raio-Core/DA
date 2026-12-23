// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Interaction/DAServerInteraction.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAGuideSubsystem.generated.h"

class ADAPlayerState;
class AGameModeBase;
class APawn;
class APlayerController;
class APlayerState;
class UDAGuideComponent;
struct FDAEnemyKillEvent;
struct FDAMarketFill;
enum class EDAGuideStep : uint8;

/**
 * Server side of the first-hour guide. Watches each player who has not finished it for the few things it asks (talk to
 * a shopkeeper, gather, craft, take a job), and works out where the nearest place to do the next one is. Progress is
 * saved with the player (section DAGuide). Words and the on-screen tracker are the client's (UDAUIGuideSubsystem).
 */
UCLASS()
class DALIVELIHOODS_API UDAGuideSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	UDAGuideComponent* EnsureComponent(APlayerState* PlayerState);
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);
	void HandleNpcTalk(ADAPlayerState& Player, FDANpcId Npc);
	void HandleInteracted(ADAPlayerState& Player, AActor& Target, EDAInteractResult Result);
	void HandleSold(ADAPlayerState& Player);
	void HandleMarketTrade(FName RegionId, const FDAMarketFill& Fill);
	void HandleEnemyKilled(const FDAEnemyKillEvent& Kill);

	/** On a timer: looks at every guided player. */
	void CheckPlayers();
	void CheckPlayer(ADAPlayerState& Player, UDAGuideComponent& Guide) const;

	/** Looks for the first-time events nothing announces: in town, a new weapon in hand, an enemy or a dungeon in sight. */
	void CheckEvents(const ADAPlayerState& Player, const APawn& Pawn, UDAGuideComponent& Guide) const;

	/** The nearest place Step can be done by Player, or unset. */
	TOptional<FVector> FindPlaceFor(EDAGuideStep Step, const ADAPlayerState& Player, const APawn& Pawn) const;

	FTimerHandle CheckTimer;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle TalkHandle;
	FDelegateHandle InteractHandle;
	FDelegateHandle SoldHandle;
	FDelegateHandle MarketHandle;
	FDelegateHandle KilledHandle;
};
