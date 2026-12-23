// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "Items/DAItemTypes.h"
#include "Skills/DASkillLogic.h"
#include "DASkillComponent.generated.h"

class AActor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnSkillsChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnSkillLevelChanged, FName, SkillId, int32, NewLevel);

/**
 * A player's skills. Lives on ADAPlayerState next to the ASC, inventory and gear, so it survives death and respawn.
 *
 * Authority: only the server changes skills, from uses it saw happen itself (a hit its own sweep found, a craft its
 * own timer finished, a gather its own node allowed). Clients never report a use. The one client request is the
 * lock setting (Raise, Lock, Lower) for a known skill, which cannot create anything.
 *
 * Replication: the owner gets the full list (levels, experience, locks) and reads it here for the skill screen and
 * to predict stamina costs. Nobody else sees another player's skills.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDASkillComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDASkillComponent();

	/** The skill component for an actor: a player state, or a pawn whose player state has one. */
	static UDASkillComponent* FindFor(const AActor* Actor);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- Reading (server and owning client) ----

	const FDASkillSet& GetSkillSet() const { return Skills; }

	UFUNCTION(BlueprintPure, Category = "Skills")
	int32 GetSkillLevel(FName SkillId) const { return Skills.GetLevel(SkillId); }

	/**
	 * The level to use in formulas that scale with a skill directly (mantle height, dice modifiers). Equals the level
	 * up to mastery, then flattens out like the skill's effects, so no uncapped level can run away with a formula.
	 */
	UFUNCTION(BlueprintPure, Category = "Skills")
	float GetEffectiveSkillLevel(FName SkillId) const;

	/**
	 * Whether Actor (a player state or its pawn) has SkillId at Level or above. No skill or a level of 1 or less always
	 * passes; an actor with no skill component counts as level 1. Server decides with it, the owning client previews.
	 */
	static bool MeetsRequirement(const AActor* Actor, FName SkillId, int32 Level);

	/** 0..1 through the current level. */
	UFUNCTION(BlueprintPure, Category = "Skills")
	float GetSkillProgress(FName SkillId) const;

	UFUNCTION(BlueprintPure, Category = "Skills")
	EDASkillLock GetSkillLock(FName SkillId) const;

	/** Every skill this player has touched (others are level 1, Raise). */
	UFUNCTION(BlueprintPure, Category = "Skills")
	const TArray<FDASkillProgress>& GetAllProgress() const { return Skills.Skills; }

	UFUNCTION(BlueprintPure, Category = "Skills")
	int32 GetTotalSkillPoints() const;

	/** 0 = no cap (the default). */
	UFUNCTION(BlueprintPure, Category = "Skills")
	int32 GetSkillPointCap() const;

	/** 1 + the effect for a use, never below 0.1 (damage, stamina, craft time). 1 if the catalog is missing. */
	float GetMultiplier(EDASkillEffect Effect, TConstArrayView<FName> Activities) const;

	/** The raw effect for a use (gather yield bonus). 0 if the catalog is missing. */
	float GetEffect(EDASkillEffect Effect, TConstArrayView<FName> Activities) const;

	// ---- Server ----

	/**
	 * Server only, C++ only. Records a use this server saw happen. Challenge < 0 lets each skill's activity decide
	 * (or counts as fair). SourceKey names what was used (a target, a node) for the repeat rule.
	 */
	TArray<FDASkillGain> ServerRecordUse(TConstArrayView<FName> Activities, float Challenge, float Weight, FName SourceKey);

	/** Server only. Replaces the skills, after sanitizing; used when a save loads. */
	void ServerSetSkillSet(const FDASkillSet& InSkills);

	// ---- Client requests ----

	/** Asks the server to change whether a skill gains from use (and gives way under a total cap, if one is set). */
	UFUNCTION(BlueprintCallable, Category = "Skills|Requests")
	void RequestSetSkillLock(FName SkillId, EDASkillLock Lock);

	/** Fires on the owning client (and the server) whenever the list changes. */
	UPROPERTY(BlueprintAssignable, Category = "Skills")
	FDAOnSkillsChanged OnSkillsChanged;

	/** Fires on the owning client (and the server) when a skill gains or loses a level. */
	UPROPERTY(BlueprintAssignable, Category = "Skills")
	FDAOnSkillLevelChanged OnSkillLevelChanged;

private:
	UFUNCTION(Server, Reliable)
	void ServerSetSkillLock(FName SkillId, EDASkillLock Lock);

	UFUNCTION(Client, Reliable)
	void ClientSkillLevelChanged(FName SkillId, int32 NewLevel);

	UFUNCTION()
	void OnRep_Skills();

	/** Bound on the server to the owner's inventory, to learn from finished crafts. */
	UFUNCTION()
	void HandleCraftFinished(FName RecipeId, EDAInventoryResult Result);

	const FDASkillCatalog* GetCatalog() const;
	bool HasServerAuthority() const;
	void NotifyLevelChanges(const TArray<FDASkillGain>& Gains);
	void NotifyLevel(FName SkillId);

	/** Server: rusts unused skills up to now. Runs on load, before each use, and on a timer for idle skills. */
	void ServerApplyRust();

	/** Owner only. The server's copy is the truth; the client's is what it last received. */
	UPROPERTY(ReplicatedUsing = OnRep_Skills)
	FDASkillSet Skills;

	FTimerHandle RustTimerHandle;

	/** Anti-farming memory. Server only; never saved or replicated. */
	FDASkillGainTracker Tracker;

	/** Lock requests this minute, for rate limiting. */
	int32 LockRequestsThisWindow = 0;
	double LockWindowStart = 0.0;
};
