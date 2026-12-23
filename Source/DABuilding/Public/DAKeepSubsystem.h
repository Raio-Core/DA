// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DABuildTypes.h"
#include "Engine/TimerHandle.h"
#include "Guilds/DAGuildTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAKeepSubsystem.generated.h"

class ADAPlayerState;
class UDAGuildSubsystem;
class UDAStructureSubsystem;
struct FDACombatHit;
struct FDAKeepRules;
struct FDAStructureRecord;

/** What the clock does to a Keep next. */
enum class EDAKeepStep : uint8
{
	None,
	/** The region belongs to another guild now, and the Keep goes with it. */
	HandOver,
	/** Unclaimed land, or a new ruin: from now on it has a deadline. */
	StartClock,
	/** The region is claimed: no deadline any more. */
	StopClock,
	/** Nobody claimed the region in time. An empty plot is cleared, a building falls in. */
	Fall,
	/** The ruin has stood long enough. */
	Clear,
};

/**
 * Guild Keeps, server only: which structure is the Keep of a region, who may stake, build and repair it, what siege hits do to
 * it, and who has it when the region changes hands. A Keep is an ordinary record in FDAStructureLedger with a guild as its
 * owner. Its health is the record's integrity (a share) of what its number of pieces is worth, and while it stands on
 * unclaimed land, or is a ruin, the record's UpkeepPaidUntil holds its deadline; so saving needed nothing new.
 * Regions and sieges stay with UDAGuildSubsystem. Rules: Project Settings > DarkAge Guilds > Keeps.
 */
UCLASS()
class DABUILDING_API UDAKeepSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null on clients. */
	static UDAKeepSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	static bool IsKeep(const FDAStructureView& View);
	static bool IsOwnedBy(const FDAStructureView& View, const FDAGuildId& Guild);
	static EDAKeepStep GetNextStep(const FDAStructureView& View, const FDAGuildId& LandOwner, int64 Now, const FDAKeepRules& Rules);

	/** The Keep of a region, standing or only staked. Null without one; ruins do not count. */
	const FDAStructureRecord* FindKeep(FName TerritoryId) const;

	/** Is this a Keep of the player's guild? */
	bool IsTheirs(const ADAPlayerState& Player, const FDAStructureView& View) const;

	/** May Player stake a Keep here for their guild? On Ok, fills in the request's owner and territory. */
	EDABuildResult CheckStake(const ADAPlayerState& Player, const FDAPlotKind& Kind, FDAStructureRequest& InOutRequest) const;

	/** May Player place or take down a piece of their guild's Keep now? */
	EDABuildResult CheckChange(const ADAPlayerState& Player, const FDAStructureRecord& Keep, bool bTakeDown) const;

	/** May Player give up their guild's empty plot? */
	EDABuildResult CheckGiveUp(const ADAPlayerState& Player) const;

	/** One round of repairs, paid from the player's bags. The caller has checked that it is a Keep of their guild. */
	EDABuildResult Repair(ADAPlayerState& Player, FDAStructureId Id);

	/** A weapon met the walls. Counts only in a running siege, from its attackers, when enough of them are there. */
	bool TakeHit(FDAStructureId Id, const AActor* Attacker, const FDACombatHit& Hit);

private:
	void Tick();
	/** Saved Keeps are not announced, so they are looked up once when the save is in. */
	void LoadKeeps();
	void Settle(const FDAStructureView& View, const FDAGuildId& LandOwner, int64 Now);
	void ShowHealth();
	/** Players who joined or left a guild see its Keep, or stop seeing it. */
	void WatchMembers();
	void HandleStructureChanged(const FDAStructureView& View, EDAStructureState OldState);
	/** Tells a guild's players that their Keep changed. Takes the owner as it is on the record. */
	void Announce(const FString& OwnerKey) const;
	bool IsUnderSiege(FName TerritoryId) const;

	TWeakObjectPtr<UDAStructureSubsystem> Structures;
	TWeakObjectPtr<UDAGuildSubsystem> Guilds;
	/** Every Keep and ruin of one. Kept in id order. */
	TArray<FDAStructureId> Keeps;
	TMap<FString, double> LastRepairs;
	TMap<TWeakObjectPtr<ADAPlayerState>, FDAGuildId> KnownGuilds;
	FTimerHandle ClockTimer;
	FDelegateHandle ChangedHandle;
	bool bLoaded = false;
};
