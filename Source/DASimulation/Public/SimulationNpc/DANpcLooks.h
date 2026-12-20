// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Animation/DALocomotionAnimInstance.h"
#include "DASimulationSettings.h"
#include "DANpcLooks.generated.h"

/** A body as written in NpcLooks.json: mesh, animation and placement. Paths are plain strings so "{Body}" can be filled in per sex. */
USTRUCT()
struct DASIMULATION_API FDANpcLookBodyJson
{
	GENERATED_BODY()

	UPROPERTY() FString Mesh;
	UPROPERTY() FString AnimClass;
	UPROPERTY() FString IdleAnim;
	UPROPERTY() FString WalkAnim;
	UPROPERTY() FString RunAnim;
	UPROPERTY() float WalkAnimSpeed = 150.f;
	UPROPERTY() float RunAnimSpeed = 350.f;
	UPROPERTY() bool SetMeshPlacement = false;
	UPROPERTY() float MeshHeight = -96.f;
	UPROPERTY() float MeshYaw = -90.f;
};

/** One look as written in NpcLooks.json. A look with no Mesh takes the file's Body (mesh, animation and placement). */
USTRUCT()
struct DASIMULATION_API FDANpcLookJson : public FDANpcLookBodyJson
{
	GENERATED_BODY()

	UPROPERTY() int32 Weight = 1;
	/** "Any", "Female" or "Male". */
	UPROPERTY() FString Sex = TEXT("Any");
	UPROPERTY() TArray<FString> Outfit;
};

USTRUCT()
struct DASIMULATION_API FDANpcLookRuleJson
{
	GENERATED_BODY()

	UPROPERTY() FString Faction;
	UPROPERTY() FString Role;
	UPROPERTY() TArray<FDANpcLookJson> Looks;
};

/** A bone rotation in a gait's posture, degrees in the bone's own space. */
USTRUCT()
struct DASIMULATION_API FDANpcPostureJson
{
	GENERATED_BODY()

	UPROPERTY() FString Bone;
	UPROPERTY() float Pitch = 0.f;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Roll = 0.f;
};

/**
 * A way of walking: pace, cadence, posture, and optionally its own clips (e.g. a premade walk from another pack). Clips
 * that cannot play on the NPC's body (another skeleton not marked compatible) are skipped and the body's own are used.
 */
USTRUCT()
struct DASIMULATION_API FDANpcGaitJson
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() int32 Weight = 1;
	/** "Any", "Female" or "Male". */
	UPROPERTY() FString Sex = TEXT("Any");
	/** Multiplies the body's walking speed. 0.8 = an unhurried amble, 1.15 = brisk. */
	UPROPERTY() float SpeedScale = 1.f;
	/** Steps quicker (>1) or slower (<1) at the same speed: shorter or longer strides. */
	UPROPERTY() float CadenceScale = 1.f;
	UPROPERTY() TArray<FDANpcPostureJson> Posture;
	UPROPERTY() TArray<FString> IdleAnims;
	UPROPERTY() FString WalkAnim;
	UPROPERTY() FString RunAnim;
	UPROPERTY() float WalkAnimSpeed = 0.f;
	UPROPERTY() float RunAnimSpeed = 0.f;
};

/** A gait with paths resolved. */
struct DASIMULATION_API FDANpcGait
{
	FName Name;
	int32 Weight = 1;
	EDANpcLookSex Sex = EDANpcLookSex::Any;
	float SpeedScale = 1.f;
	float CadenceScale = 1.f;
	TArray<FDABoneOffset> Posture;
	TArray<TSoftObjectPtr<UAnimSequenceBase>> IdleAnims;
	TSoftObjectPtr<UAnimSequenceBase> WalkAnim;
	TSoftObjectPtr<UAnimSequenceBase> RunAnim;
	/** 0 = the body's own clip speed. */
	float WalkAnimSpeed = 0.f;
	float RunAnimSpeed = 0.f;
};

/**
 * Content/DarkAge/Data/NpcLooks.json. A look with Sex "Any" whose paths contain "{Body}" becomes two looks, one per
 * sex, with {Body} replaced by FemaleBody or MaleBody: packs that ship the same clothes for two bodies need one entry.
 */
USTRUCT()
struct DASIMULATION_API FDANpcLookFileJson
{
	GENERATED_BODY()

	UPROPERTY() FString FemaleBody = TEXT("Quinn");
	UPROPERTY() FString MaleBody = TEXT("Manny");
	/** The body every look without its own Mesh wears. No Mesh here either = the default bodies in Project Settings. */
	UPROPERTY() FDANpcLookBodyJson Body;
	UPROPERTY() TArray<FDANpcLookRuleJson> Rules;
	/** Ways of walking, picked per NPC (a separate roll from its clothes). */
	UPROPERTY() TArray<FDANpcGaitJson> Gaits;
	/** Every NPC's pace also varies by up to this fraction either way, so no two walk exactly alike. */
	UPROPERTY() float GaitSpeedJitter = 0.08f;
};

/** All gaits from the file, plus the per-NPC pace jitter. */
struct DASIMULATION_API FDANpcGaitSet
{
	TArray<FDANpcGait> Gaits;
	float SpeedJitter = 0.08f;
};

/** One NPC's gait after the pick: the gait (or none) and its own pace multiplier with jitter applied. */
struct DASIMULATION_API FDANpcResolvedGait
{
	const FDANpcGait* Gait = nullptr;
	float SpeedScale = 1.f;
	float CadenceScale = 1.f;
};

/** What a body ends up wearing. */
struct DASIMULATION_API FDANpcResolvedLook
{
	TSoftObjectPtr<USkeletalMesh> Mesh;
	TSoftClassPtr<UAnimInstance> AnimClass;
	TSoftObjectPtr<UAnimSequenceBase> IdleAnim;
	TSoftObjectPtr<UAnimSequenceBase> WalkAnim;
	TSoftObjectPtr<UAnimSequenceBase> RunAnim;
	float WalkAnimSpeed = 150.f;
	float RunAnimSpeed = 350.f;
	bool bSetMeshPlacement = false;
	float MeshHeight = -96.f;
	float MeshYaw = -90.f;
	TArray<TSoftObjectPtr<USkeletalMesh>> Outfit;

	/** Mesh, animation and placement from Look (not its clothes). */
	void TakeBody(const FDANpcBodyLook& Look);
};

/** Per-faction, per-trade NPC looks: the data file plus Project Settings, and the pure rules that pick one. */
struct DASIMULATION_API FDANpcLooks
{
	/** Parses NpcLooks.json text into rules. False (and OutError) if it is not the expected shape. */
	static bool ParseJson(const FString& Json, TArray<FDANpcLookRule>& OutRules, FString& OutError);

	/** Rules from Project Settings first, then the data file (read once and cached). */
	static const TArray<FDANpcLookRule>& GetRules();

	/** Drops the cached file so the next GetRules reads it again (tests, hot reload). */
	static void ResetCache();

	/**
	 * The look for one NPC: the most specific rule matching Faction and Role (faction+trade, trade, faction), then a
	 * look among its looks that fits Sex, weighted, picked from NpcId so it is the same on every machine. A look with no
	 * Mesh wears its clothes over the default body for that sex. No matching rule = a default body, no clothes.
	 */
	static FDANpcResolvedLook Resolve(const TArray<FDANpcLookRule>& Rules, const TArray<FDANpcBodyLook>& DefaultBodies,
		int64 NpcId, FName Faction, FName Role, EDANpcSex Sex);

	/** A default body (no clothes) for this NPC's sex, picked from its ID. Used when no rule fits or a look's mesh is missing. */
	static FDANpcResolvedLook DefaultBody(const TArray<FDANpcBodyLook>& DefaultBodies, int64 NpcId, EDANpcSex Sex);

	/** Reads the Gaits section of NpcLooks.json text. False (and OutError) if it is not the expected shape. */
	static bool ParseGaits(const FString& Json, FDANpcGaitSet& Out, FString& OutError);

	/** Gaits from the data file (read once and cached with the rules). */
	static const FDANpcGaitSet& GetGaits();

	/**
	 * This NPC's gait: a weighted pick among gaits that fit its sex (from its ID, a different roll than its clothes),
	 * and a pace multiplier = the gait's SpeedScale times a jitter within +-SpeedJitter. Same on every machine.
	 */
	static FDANpcResolvedGait ResolveGait(const FDANpcGaitSet& Set, int64 NpcId, EDANpcSex Sex);

	/** "Faction_Wyrdkin" and "Wyrdkin" are the same faction. */
	static FName NormalizeFaction(FName Faction);
};
