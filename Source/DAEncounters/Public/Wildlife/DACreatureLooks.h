// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DACreatureLooks.generated.h"

class UAnimSequenceBase;
class UMaterialInterface;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMesh;
struct FDALocomotionSet;

/** Something held or grown on a body: a sword in a hand, a shield, a dead root through a back. A static mesh. */
USTRUCT()
struct DAENCOUNTERS_API FDACreaturePropJson
{
	GENERATED_BODY()

	UPROPERTY() FString Mesh;
	/** Bone or socket it hangs from (hand_r, hand_l, spine_03...). Empty = the body itself. */
	UPROPERTY() FString Socket;
	/**
	 * The point of the prop that sits on the socket, as fractions of its box: [0.5, 0.5, 0.1] is a tenth of the way up
	 * a standing sword. Works whatever pivot the pack gave the mesh. Empty = the middle.
	 */
	UPROPERTY() TArray<float> Grip;
	/** Offset from the socket in cm (socket space): the palm is a little way along the hand from the wrist. */
	UPROPERTY() TArray<float> Location;
	/** Pitch, yaw, roll in degrees, turned about the grip. */
	UPROPERTY() TArray<float> Rotation;
	UPROPERTY() float Scale = 1.f;
};

/**
 * One look an animal or a person can have, as written in Content/DarkAge/Data/CreatureLooks.json. Clips are played straight from
 * C++ (no Animation Blueprint): idles while still, walk and run matched to speed, an attack clip when an attack's
 * telegraph starts, a death clip instead of a ragdoll.
 */
USTRUCT()
struct DAENCOUNTERS_API FDACreatureLookJson
{
	GENERATED_BODY()

	/** Higher = picked more often among the creature's looks (stag and doe, grey and dark wolf). 0 = never. */
	UPROPERTY() int32 Weight = 1;
	/** The skeletal body. May be empty when Props make up the whole body (the moving roots): then nothing animates. */
	UPROPERTY() FString Mesh;
	/** Clothes and armour on the same skeleton as Mesh, following its pose. */
	UPROPERTY() TArray<FString> Outfit;
	UPROPERTY() TArray<FDACreaturePropJson> Props;
	/** Material per slot; an empty entry keeps the mesh's own. For colour variants of one mesh. */
	UPROPERTY() TArray<FString> Materials;
	/** The mesh's own material would look wrong (a horse borrowing the zebra's body): with any of Materials missing, the look is not worn. */
	UPROPERTY() bool bNeedsMaterials = false;
	/** Played standing still; a new one is picked each time one ends (breathe, look around, graze...). */
	UPROPERTY() TArray<FString> IdleAnims;
	UPROPERTY() FString WalkAnim;
	UPROPERTY() FString RunAnim;
	/** How fast the feet move in WalkAnim and RunAnim at normal play rate. Tune until they stop sliding. */
	UPROPERTY() float WalkAnimSpeed = 150.f;
	UPROPERTY() float RunAnimSpeed = 600.f;
	/** Attack name (from the enemy definition, e.g. "Bite") -> clip. "*" = any attack without its own. */
	UPROPERTY() TMap<FString, FString> AttackAnims;
	/** Played once when it dies, holding the last frame. Empty = ragdoll. */
	UPROPERTY() FString DeathAnim;
	/** Mesh placement in the capsule: height of its feet (usually minus the capsule half height) and yaw. */
	UPROPERTY() float MeshHeight = -60.f;
	UPROPERTY() float MeshYaw = -90.f;
	UPROPERTY() float Scale = 1.f;
	/** Capsule to fit the animal. 0 = keep the character's. */
	UPROPERTY() float CapsuleRadius = 0.f;
	UPROPERTY() float CapsuleHalfHeight = 0.f;
	/** How quickly it gets up to speed and stops (cm/s per second), and turns (degrees per second). Lower = heavier, smoother. */
	UPROPERTY() float Acceleration = 500.f;
	UPROPERTY() float Braking = 600.f;
	UPROPERTY() float TurnRate = 240.f;
};

USTRUCT()
struct DAENCOUNTERS_API FDACreatureEntryJson
{
	GENERATED_BODY()

	/** Enemy definition ID (Animal_Deer, Enemy_Wolf...), or the CreatureId of an ADAStandingAnimal (Stand_Horse...). */
	UPROPERTY() FString Id;
	UPROPERTY() TArray<FDACreatureLookJson> Looks;
};

/** An ambient bird kind (crow...). */
USTRUCT()
struct DAENCOUNTERS_API FDABirdLookJson
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() int32 Weight = 1;
	UPROPERTY() FString Mesh;
	/** Played on the ground between strolls (look around, peck, preen...). */
	UPROPERTY() TArray<FString> IdleAnims;
	UPROPERTY() FString WalkAnim;
	UPROPERTY() FString TakeOffAnim;
	UPROPERTY() FString FlyAnim;
	UPROPERTY() FString GlideAnim;
	UPROPERTY() FString LandAnim;
	UPROPERTY() float MeshYaw = -90.f;
	UPROPERTY() float Scale = 1.f;
};

USTRUCT()
struct DAENCOUNTERS_API FDACreatureLooksFileJson
{
	GENERATED_BODY()

	UPROPERTY() TArray<FDACreatureEntryJson> Creatures;
	UPROPERTY() TArray<FDABirdLookJson> Birds;
};

/** A prop with its path resolved. */
struct DAENCOUNTERS_API FDACreatureProp
{
	TSoftObjectPtr<UStaticMesh> Mesh;
	FName Socket;
	FVector Grip = FVector(0.5);
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float Scale = 1.f;

	/** Where the mesh goes relative to the socket so that its Grip point lands on Location. MeshBounds = its own box. */
	FTransform GetRelativeTransform(const FBox& MeshBounds) const;
};

/** A creature look with its paths resolved. Loaded on demand by whoever wears it. */
struct DAENCOUNTERS_API FDACreatureLook
{
	int32 Weight = 1;
	TSoftObjectPtr<USkeletalMesh> Mesh;
	TArray<TSoftObjectPtr<USkeletalMesh>> Outfit;
	TArray<FDACreatureProp> Props;
	TArray<TSoftObjectPtr<UMaterialInterface>> Materials;
	bool bNeedsMaterials = false;
	TArray<TSoftObjectPtr<UAnimSequenceBase>> IdleAnims;
	TSoftObjectPtr<UAnimSequenceBase> WalkAnim;
	TSoftObjectPtr<UAnimSequenceBase> RunAnim;
	float WalkAnimSpeed = 150.f;
	float RunAnimSpeed = 600.f;
	TMap<FName, TSoftObjectPtr<UAnimSequenceBase>> AttackAnims;
	TSoftObjectPtr<UAnimSequenceBase> DeathAnim;
	float MeshHeight = -60.f;
	float MeshYaw = -90.f;
	float Scale = 1.f;
	float CapsuleRadius = 0.f;
	float CapsuleHalfHeight = 0.f;
	float Acceleration = 500.f;
	float Braking = 600.f;
	float TurnRate = 240.f;

	/** The clip for an attack by name, else the "*" clip, else none. */
	TSoftObjectPtr<UAnimSequenceBase> FindAttackAnim(FName AttackName) const;

	/** Loads the mesh and materials and puts them on Body, placed and scaled. False (Body untouched) if they can't all be worn. */
	bool Dress(USkeletalMeshComponent& Body) const;

	/** Loads the idle, walk and run clips. Clips that don't load are left out. */
	FDALocomotionSet LoadLocomotion() const;
};

struct DAENCOUNTERS_API FDABirdLook
{
	FName Id;
	int32 Weight = 1;
	TSoftObjectPtr<USkeletalMesh> Mesh;
	TArray<TSoftObjectPtr<UAnimSequenceBase>> IdleAnims;
	TSoftObjectPtr<UAnimSequenceBase> WalkAnim;
	TSoftObjectPtr<UAnimSequenceBase> TakeOffAnim;
	TSoftObjectPtr<UAnimSequenceBase> FlyAnim;
	TSoftObjectPtr<UAnimSequenceBase> GlideAnim;
	TSoftObjectPtr<UAnimSequenceBase> LandAnim;
	float MeshYaw = -90.f;
	float Scale = 1.f;
};

struct DAENCOUNTERS_API FDACreatureLookSet
{
	TMap<FName, TArray<FDACreatureLook>> Creatures;
	TArray<FDABirdLook> Birds;
};

/** CreatureLooks.json: reading it, and the pure rules that pick a look. */
struct DAENCOUNTERS_API FDACreatureLooks
{
	/** Parses the file's text. False (and OutError) if it is not the expected shape. */
	static bool ParseJson(const FString& Json, FDACreatureLookSet& Out, FString& OutError);

	/** The data file, read once and cached. Empty if missing. */
	static const FDACreatureLookSet& Get();

	/** Drops the cache so the next Get reads the file again (tests, hot reload). */
	static void ResetCache();

	/** A weighted pick from Seed: the same seed gives the same look on every machine. Null if none (or all weight 0). */
	static const FDACreatureLook* Pick(const FDACreatureLookSet& Set, FName CreatureId, uint32 Seed);

	static const FDABirdLook* PickBird(const FDACreatureLookSet& Set, uint32 Seed);
};
