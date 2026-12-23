// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Discovery/DADiscoveryLogic.h"
#include "Interaction/DAServerInteraction.h"
#include "Subsystems/WorldSubsystem.h"
#include "DADiscoverySubsystem.generated.h"

class ADADiscoverySite;
class ADAPlayerState;
class AGameModeBase;
class APlayerController;
class APlayerState;
class UDADiscoveryComponent;

/**
 * The server's side of exploring. Watches where players are, marks places found, puts markers in the world as people
 * come near, and decides what studying a place gives. Everything is worked out from server state; clients only ever
 * say "I press E on this marker", through UDAInteractionComponent.
 */
UCLASS()
class DAEXPLORATION_API UDADiscoverySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null on clients. */
	static UDADiscoverySubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** The project's places, at the positions they really have in this level. */
	const FDADiscoveryCatalog& GetCatalog() const { return Catalog; }
	const TMap<FName, FString>& GetFirstFinders() const { return FirstFinders; }

	/** A marker is in the world. It decides where its place is, and replaces one this subsystem made. */
	void RegisterSite(ADADiscoverySite& Site);

	/** Player, already checked to be alive and beside the marker, studies the place. */
	EDAInteractResult ServerStudy(ADAPlayerState& Player, FName PlaceId);

	/** Marks places found as if the player had walked there. No finds are given. For admins and tests. */
	int32 ServerReveal(ADAPlayerState& Player, const TArray<FName>& PlaceIds);

	/** Puts the marker up now if it is not there, and says where it stands. False for an unknown place, or one not in this level. */
	bool WakeSite(FName PlaceId, FVector& OutLocation);

private:
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);
	UDADiscoveryComponent* EnsureComponent(APlayerState* PlayerState);
	void RegisterSaving();
	void Scan();
	void ScanPlayer(ADAPlayerState& Player, const FVector& Where);

	void MarkFound(ADAPlayerState& Player, UDADiscoveryComponent& Journal, const TArray<FName>& PlaceIds);
	void Push(UDADiscoveryComponent& Journal, const FDADiscoveryRecord& Record);
	bool HasDiggingTool(const ADAPlayerState& Player) const;
	bool FindGround(const FDADiscoveryPlace& Place, FVector& OutLocation) const;

	FDADiscoveryCatalog Catalog;
	/** Who found each place first, by the name they had then. Saved with the world. */
	TMap<FName, FString> FirstFinders;
	TMap<FName, TWeakObjectPtr<ADADiscoverySite>> Sites;
	/** Markers this subsystem spawned, as opposed to ones placed in the level. */
	TSet<FName> SpawnedSites;

	FTimerHandle ScanTimer;
	FDelegateHandle PostLoginHandle;
};
