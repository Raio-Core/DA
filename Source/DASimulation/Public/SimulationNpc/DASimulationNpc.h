// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "DANpcTypes.h"
#include "GameFramework/Character.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "SimulationNpc/DANpcBodyErrands.h"
#include "DASimulationNpc.generated.h"

class ADAPlayerState;
class APlayerState;
class UDAAbilitySystemComponent;
class UDAAttributeSet;
class UAnimSequenceBase;
class UDANpcArchetype;
class UDANpcAttentionComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
struct FDANpcActivity;

/** Fired on the server when a player talks to a stand-in actor. The quest system answers with dialogue. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FDAOnNpcTalkNative, ADAPlayerState& /*Player*/, FDANpcId /*Npc*/);

/** Fired on the server when a player kills a townsperson's body, after the record died and the witnesses remember it. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnNpcMurderedNative, const ADAPlayerState& /*Killer*/, FDANpcId /*Victim*/, const FVector& /*Location*/);

/**
 * A stand-in body for one simulated NPC near players. The FDANpcRecord in UDANpcSimulationSubsystem stays the truth:
 * this actor shows it, passes talk requests on, and reports being killed back to it. Spawned and removed by
 * UDASimulationNpcProxySubsystem; removing it changes nothing about the NPC.
 */
UCLASS(Blueprintable)
class DASIMULATION_API ADASimulationNpc : public ACharacter, public IAbilitySystemInterface, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADASimulationNpc();

	/** One hook for every world. Filter by the player's world. */
	static FDAOnNpcTalkNative OnTalkNative;

	/** One hook for every world. Filter by the killer's world. */
	static FDAOnNpcMurderedNative OnMurderedNative;

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server only, before FinishSpawning: which NPC this is. */
	void InitFromRecord(const FDANpcRecord& Record, const UDANpcArchetype* InArchetype, const FText& InTitle);

	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	FDANpcId GetNpcId() const { return NpcId; }

	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	FName GetHomeRegion() const { return HomeRegion; }

	/** Null on clients for code-preset archetypes, which are not assets and cannot be sent. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	const UDANpcArchetype* GetArchetype() const { return Archetype; }

	/** Health 0..1 for health bars. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	float GetHealthFraction() const;

	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	bool CanTalk() const { return bCanTalk; }

	/** "Edda Wainwright, Barrow tanner": set by the server, replicated, for nameplates. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	FText GetTitle() const { return Title; }

	/** Their trade ("Cook", "Soldier"), or the archetype's name for one not made from the code presets. Replicated. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	FName GetTradeRole() const { return LookRole; }

	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	bool IsDead() const { return bDead; }

	/** On every machine. Picks the look and the voice. */
	EDANpcSex GetLookSex() const { return LookSex; }

	/** On every machine: the trade (Smith, Soldier), or the archetype's ID when it is an asset. Picks the clothes. */
	FName GetLookRole() const { return LookRole; }

	/** Glancing at and greeting players passing by. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	UDANpcAttentionComponent* GetAttention() const { return Attention; }

	/** Where the body is headed or what it is doing there. Replicated, for animation and effects. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC|Errands")
	EDANpcBodyErrand GetErrand() const { return Errand; }

	/** True once the body has reached its errand's spot (and is working, resting or pausing there). Server only. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC|Errands")
	bool HasArrived() const { return bArrived; }

	/** True once the body stands at its errand's spot. Replicated: work loops and props follow it on every machine. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC|Errands")
	bool IsAtErrandSpot() const { return bAtSpot; }

	/** The prop in the body's hand while it works (null when hands are free). Client side only. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC|Errands")
	UStaticMeshComponent* GetWorkProp() const { return WorkProp; }

	/** Server only. */
	UFUNCTION(BlueprintCallable, Category = "Simulation NPC")
	void SetCanTalk(bool bInCanTalk) { bCanTalk = bInCanTalk; }

	/** True if this NPC keeps a shop: talking to them also opens it. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	bool KeepsShop() const { return bKeepsShop; }

	// ---- Escort (server only; the quest system leads the body) ----

	/**
	 * Server: Leader is now walking this NPC somewhere (an escort quest), or null when that ends. While escorted the body
	 * drops its errands and only moves when told to; when it ends the body goes back to whatever the simulation has it
	 * doing, from wherever it now stands.
	 */
	void SetEscortedBy(APlayerState* Leader);

	/** Server, while escorted: walk towards Target at Speed (cm/s), on the nav mesh where there is one, else straight. */
	void EscortWalkTo(const FVector& Target, float Speed);

	/** Server, while escorted: stand where you are. */
	void EscortStand();

	/** Server: errands wait this many real seconds (a visitor standing at the door they were walked to). */
	void HoldErrands(float Seconds);

	/** Server: the NPC moved house. Errands use the record's new home and region from now on. */
	void RefreshHome(const FDANpcRecord& Record);

	/** Who is escorting this NPC, for nameplates ("escorted by ..."). Null when nobody. Replicated. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC|Escort")
	APlayerState* GetEscortedBy() const { return EscortedBy; }

	/** Server: true while an escort leads this body. */
	bool IsEscorted() const { return bEscorted; }

	// IDAInteractable (client prompt)
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;
	/** Pick this villager's pocket (UDANpcSimulationSubsystem::TryPickpocket). */
	virtual EDAInteractResult ServerSteal(ADAPlayerState& Player, APawn& Pawn) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Every machine: the NPC died. Ragdoll, fade out, effects. The actor goes away DeathLingerSeconds later. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Simulation NPC")
	void OnDeathCosmetic();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC", meta = (ClampMin = "0.1", Units = "s"))
	float DeathLingerSeconds = 10.f;

	/** Every machine: the errand changed (went to work, went home...). Play a work loop, sit down, pick up a tool. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Simulation NPC|Errands")
	void OnErrandChanged(EDANpcBodyErrand NewErrand, EDANpcBodyErrand OldErrand);

	/** Every machine: the body started or stopped its work loop (reached its spot, or left it). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Simulation NPC|Errands")
	void OnActivityChanged(bool bDoingActivity);

	/**
	 * Loop the Activities clips from NpcLooks.json (work by trade, chatting at the market...) and hold their prop once
	 * the body reaches its errand's spot. Off = stand with the normal idles.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Errands")
	bool bPlayActivities = true;

	/** Walking pace. The template mannequin's walk cycle matches about 150-200; its run starts near 300. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Errands", meta = (ClampMin = "10.0", Units = "cm/s"))
	float WalkSpeed = 160.f;

	/** Seconds between checks of what the NPC is doing in the simulation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Errands", meta = (ClampMin = "0.1", Units = "s"))
	float ErrandCheckInterval = 1.f;

	/** Close enough to an errand's spot to count as there. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Errands", meta = (ClampMin = "10.0", Units = "cm"))
	float ArriveRadius = 100.f;

	/** Idle strollers pause this long (random in range) at each point before walking on. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Errands", meta = (ClampMin = "0.0", Units = "s"))
	float WanderPauseMin = 5.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Errands", meta = (ClampMin = "0.0", Units = "s"))
	float WanderPauseMax = 20.f;

	/** After the NPC trades on the market, its body spends this long at the market square. Real seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Errands", meta = (ClampMin = "0.0", Units = "s"))
	float MarketVisitSeconds = 90.f;

	/** Path around obstacles on the nav mesh when there is one; with none (or no path), walk straight. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Errands")
	bool bUseNavMesh = true;

	/** Times a stalled walk is re-issued before the body gives up and stays where it is until the next errand. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Errands", meta = (ClampMin = "0"))
	int32 MaxMoveRetries = 3;

	/** Below this speed a body with code-driven animation (a look with IdleAnim/WalkAnim, no AnimClass) stands. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Animation", meta = (ClampMin = "0.0", Units = "cm/s"))
	float IdleSpeedThreshold = 10.f;

	/** Walk and run clips are sped up or slowed to match the body's speed, within these limits. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Animation", meta = (ClampMin = "0.1"))
	float MinAnimPlayRate = 0.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Animation", meta = (ClampMin = "0.1"))
	float MaxAnimPlayRate = 1.6f;

	/** Seconds to fade between standing and walking. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float AnimBlendTime = 0.3f;

	/** How quickly the legs follow the body's real speed. Lower = smoother over choppy network updates. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Animation", meta = (ClampMin = "0.5"))
	float AnimSpeedSmoothing = 6.f;

	/** Seconds between checks of how far the nearest player is (for FarDistance tick throttling). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC|Performance", meta = (ClampMin = "0.1", Units = "s"))
	float DistanceCheckInterval = 1.f;

private:
	/** Ticks less often while no player is within FarDistance (BodyPerformance). */
	void UpdateTickRate();

	/** BodyPerformance settings on the body or one clothing piece. */
	void ApplyPerformance(USkeletalMeshComponent& Component, bool bOutfit) const;

	void HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken);

	/** Server: show the death and remove the body after a while. The record is already dead. */
	void BeginDeath();

	/** Server: picks the errand from the record and keeps the body walking to it. */
	void UpdateErrand(const FDANpcRecord& Record);

	/** Server: the spot for the current errand, on the ground. */
	FVector PickErrandSpot();

	/** Server: walk to ErrandSpot, through the nav mesh if allowed and possible, else straight. */
	void WalkToErrandSpot();

	void SetErrand(EDANpcBodyErrand NewErrand);

	/** Server: the body reached its spot (or left it). Replicates as bAtSpot. */
	void SetArrived(bool bInArrived);

	UFUNCTION()
	void OnRep_AtSpot();

	/**
	 * Every machine: the work loop and prop for the errand if the body is at its spot, else plain idles. bForce
	 * re-applies the same activity (after the body's mesh or animation was rebuilt).
	 */
	void UpdateActivity(bool bForce = false);

	UFUNCTION()
	void OnRep_Errand(EDANpcBodyErrand OldErrand);

	/** Mesh and animation from the archetype, if it has them. */
	void ApplyVisuals();

	UFUNCTION()
	void OnRep_Archetype();

	UFUNCTION()
	void OnRep_Dead();

	UPROPERTY(Replicated)
	FDANpcId NpcId;

	UPROPERTY(Replicated)
	FName HomeRegion;

	/** "Edda Wainwright, Wyrdkin tanner", built on the server. */
	UPROPERTY(Replicated)
	FText Title;

	UPROPERTY(ReplicatedUsing = OnRep_Archetype)
	TObjectPtr<const UDANpcArchetype> Archetype;

	/** What picks the look on every machine (see FDANpcLooks): faction, trade (or archetype name) and sex. */
	UPROPERTY(Replicated)
	FName LookFaction;

	UPROPERTY(Replicated)
	FName LookRole;

	UPROPERTY(Replicated)
	EDANpcSex LookSex = EDANpcSex::Female;

	/** Clothes worn over the body, following its animation. Made on each machine from the look. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> OutfitComponents;

	/** Clips the code-driven animation plays, held here so they stay loaded. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequenceBase>> LocomotionClips;

	/** Work loop clips, held here so they stay loaded. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequenceBase>> ActivityClips;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> WorkProp;

	/** The activity now playing (for change detection), or null. Points into FDANpcActivities' cached data. */
	const FDANpcActivity* CurrentActivity = nullptr;
	bool bActivityShown = false;

	/** This NPC's pace from its gait (and jitter): multiplies WalkSpeed. */
	float GaitSpeedScale = 1.f;
	float NearTickInterval = 0.1f;
	float SecondsSinceDistanceCheck = 0.f;
	bool bFar = false;

	UPROPERTY(Replicated)
	bool bCanTalk = true;

	UPROPERTY(ReplicatedUsing = OnRep_Errand)
	EDANpcBodyErrand Errand = EDANpcBodyErrand::None;

	UPROPERTY(ReplicatedUsing = OnRep_AtSpot)
	bool bAtSpot = false;

	// Server-only errand state.
	FVector HomeLocation = FVector::ZeroVector;
	FVector ErrandSpot = FVector::ZeroVector;
	/** What the body faces while gathered. */
	FVector GatherCentre = FVector::ZeroVector;
	bool bArrived = false;
	int32 MoveRetries = 0;
	int32 WanderCount = 0;
	double PauseUntil = 0.0;
	double MarketUntil = 0.0;
	double LastNextTradeSimTime = -1.0;
	float SecondsSinceErrandCheck = 0.f;

	UPROPERTY(Replicated)
	bool bKeepsShop = false;

	/** The player walking this NPC somewhere, if any. */
	UPROPERTY(Replicated)
	TObjectPtr<APlayerState> EscortedBy;

	// Server-only escort state. bEscorted is kept apart from EscortedBy, which empties by itself if the player leaves.
	bool bEscorted = false;
	/** Set when an escort ends: the next errand check sends the body back to its errand even if the errand is unchanged. */
	bool bResumeErrand = false;
	FVector EscortTarget = FVector::ZeroVector;
	/** World seconds until which errands wait (HoldErrands). */
	double ErrandsHeldUntil = 0.0;

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UDAAttributeSet> AttributeSet;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Simulation NPC", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDANpcAttentionComponent> Attention;
};
