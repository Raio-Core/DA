// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "Templates/SubclassOf.h"
#include "DADungeonGate.generated.h"

class ADADungeon;
class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Whether a party may go in. Anything but Ok moved nobody. */
UENUM(BlueprintType)
enum class EDADungeonEntryResult : uint8
{
	Ok,
	NotInParty,
	/** Only the party leader opens this gate. */
	NotLeader,
	/** Fewer party members at the gate than MinPartySize. */
	TooFewNearby,
	/** More than MaxPartySize would be inside. */
	TooMany,
	/** The party is already inside and this gate lets nobody follow. */
	AlreadyStarted,
	/** Another party is in the placed dungeon. */
	InUse,
	/** Someone who would go in killed the boss too recently. */
	LockedOut,
	/** The dungeon could not be built; the log says why. */
	Failed,
};

/** What the server knows about the party of the player who used the gate. */
struct FDADungeonEntryRequest
{
	bool bInParty = false;
	bool bLeader = false;
	/** The party has a dungeon open behind this gate. */
	bool bOpen = false;
	/** Party members who would go in: online, standing, within GatherRange and not inside yet. The player counts too. */
	int32 Nearby = 0;
	int32 Inside = 0;
};

/** Who may go through a dungeon gate. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonPartyRules
{
	GENERATED_BODY()

	/** Party members needed at the gate to open the dungeon. 1 also lets a player without a party in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1", ClampMax = "40"))
	int32 MinPartySize = 3;

	/** Most players inside one dungeon. Below MinPartySize it counts as MinPartySize. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1", ClampMax = "40"))
	int32 MaxPartySize = 5;

	/** Party members this close to the gate go in together. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "200", Units = "cm"))
	float GatherRange = 1500.f;

	/** Off = any member opens the gate for the party. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bOnlyLeaderOpens = false;

	/** Members may follow a party that is already inside, one by one: latecomers, and those who died and walked back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bMembersMayFollow = true;

	int32 GetMaxInside() const { return FMath::Max3(1, MinPartySize, MaxPartySize); }

	/** Every rule about who goes in. Pure. */
	EDADungeonEntryResult Check(const FDADungeonEntryRequest& Request) const;
};

/**
 * The way into a dungeon from the world. Place it at a barrow; its +X points out, towards the arriving players. Using it
 * takes the party members standing near it into a dungeon of their own (UDADungeonInstanceSubsystem). The server alone
 * decides who is in the party, how near they are and whether they are enough.
 */
UCLASS(Blueprintable)
class DAENCOUNTERS_API ADADungeonGate : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADADungeonGate();

	virtual void OnConstruction(const FTransform& Transform) override;

	// IDAInteractable (client prompt)
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return InteractionRange; }
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;
	virtual float GetServerInteractRange() const override { return InteractionRange + 100.f; }

	/** In front of the gate, for players whose own spot is gone. */
	FTransform GetFallbackReturn() const;

	/** Puts NewMesh on Component, or a slab the size of a kit doorway when there is none. Used by gates and exits. */
	static void ApplyMesh(UStaticMeshComponent& Component, UStaticMesh* NewMesh, const FTransform& MeshTransform);

	/** Shown in the prompt: "Enter {name}". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate")
	FText DungeonName;

	/**
	 * Boss lockouts count for every gate with the same Dungeon Id, so give each barrow its own if a party may do several in a
	 * row. Project Settings > DarkAge Dungeons > Lockout Overrides uses it too. Renaming it forgets who killed the boss.
	 * None = this gate has no lockout.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate")
	FName DungeonId = TEXT("Barrow");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate", meta = (ShowOnlyInnerProperties))
	FDADungeonPartyRules PartyRules;

	/**
	 * What each party gets its own copy of. Make a Blueprint of DADungeon to choose rules, dressing and meshes, or to build
	 * the rooms by hand with Auto Layout off. Ignored when PlacedDungeon is set.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate", meta = (EditCondition = "PlacedDungeon == nullptr"))
	TSubclassOf<ADADungeon> DungeonClass;

	/** Use this dungeon, standing in the level, instead of copies. It is left as it was built, and holds one party at a time. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Dungeon Gate")
	TObjectPtr<ADADungeon> PlacedDungeon;

	/** 0 = a new barrow each time the gate opens. Anything else = always that one. Hand-built and placed dungeons ignore it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate", meta = (EditCondition = "PlacedDungeon == nullptr"))
	int32 SeedOverride = 0;

	/**
	 * Where the party arrives: a component of the dungeon's Blueprint with this tag or, for a placed dungeon, also an actor
	 * inside it with this tag. Without one they arrive at the Entrance marker, or else in the first room.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate")
	FName EntranceTag = TEXT("DungeonEntrance");

	/**
	 * Where ways out stand, found like EntranceTag; +X points into the room. Doors that lead out of the dungeon always get
	 * one too. Without either, one stands against a wall of the arrival room.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate")
	FName ExitTag = TEXT("DungeonExit");

	/** The gate's own mesh. Empty = a plain slab. It needs collision that blocks Visibility, or no prompt appears. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate")
	TObjectPtr<UStaticMesh> GateMesh;

	/** Moves, turns or scales GateMesh on the gate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate")
	FTransform GateMeshTransform;

	/** The way out, seen from inside. Empty = the same as GateMesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate")
	TObjectPtr<UStaticMesh> ExitMesh;

	/** Moves, turns or scales ExitMesh. Not used while ExitMesh is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate")
	FTransform ExitMeshTransform;

	/** A dungeon with nobody in it closes after this long, with whatever was left inside. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate", meta = (ClampMin = "10", Units = "s"))
	float CloseWhenEmptySeconds = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon Gate", meta = (ClampMin = "100", Units = "cm"))
	float InteractionRange = 350.f;

private:
	UPROPERTY(VisibleAnywhere, Category = "Dungeon Gate")
	TObjectPtr<UStaticMeshComponent> Mesh;
};

/** The way back out. Spawned by the server inside an open dungeon; fills the doorway so nobody walks off the edge. */
UCLASS(NotPlaceable)
class DAENCOUNTERS_API ADADungeonExit : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADADungeonExit();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: +X of Transform points into the room. */
	static ADADungeonExit* Spawn(UWorld& World, const FTransform& Transform, const ADADungeonGate& Gate);

	// IDAInteractable (client prompt)
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return InteractionRange; }
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;
	virtual float GetServerInteractRange() const override { return InteractionRange + 100.f; }

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnRep_Mesh();

	UPROPERTY(VisibleAnywhere, Category = "Dungeon Gate")
	TObjectPtr<UBoxComponent> Blocker;

	UPROPERTY(VisibleAnywhere, Category = "Dungeon Gate")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(ReplicatedUsing = OnRep_Mesh)
	TObjectPtr<UStaticMesh> ShownMesh;

	UPROPERTY(ReplicatedUsing = OnRep_Mesh)
	FTransform ShownMeshTransform;

	UPROPERTY(Replicated)
	float InteractionRange = 350.f;
};
