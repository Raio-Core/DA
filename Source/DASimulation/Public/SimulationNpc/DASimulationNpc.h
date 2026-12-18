// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "DANpcTypes.h"
#include "GameFramework/Character.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DASimulationNpc.generated.h"

class ADAPlayerState;
class APlayerState;
class UDAAbilitySystemComponent;
class UDAAttributeSet;
class UDANpcArchetype;

/** Fired on the server when a player talks to a stand-in actor. The quest system answers with dialogue. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FDAOnNpcTalkNative, ADAPlayerState& /*Player*/, FDANpcId /*Npc*/);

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

	/** Server only. */
	UFUNCTION(BlueprintCallable, Category = "Simulation NPC")
	void SetCanTalk(bool bInCanTalk) { bCanTalk = bInCanTalk; }

	/** True if this NPC keeps a shop: talking to them also opens it. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	bool KeepsShop() const { return bKeepsShop; }

	// ---- Walking (server only; used by escorts) ----

	/**
	 * Walk towards Target at Speed (cm/s) and stop within AcceptRadius. Straight-line steering: callers keep the target
	 * close (escorts feed it the escorting player's own trail, so it follows the way they came round walls).
	 */
	void SetMoveTarget(const FVector& Target, float Speed, float AcceptRadius);

	/** Stand still. */
	void ClearMoveTarget();

	/** True while walking towards a target. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	bool IsWalking() const { return bHasMoveTarget; }

	/** True once the body is dying or dead. */
	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	bool IsDead() const { return bDead; }

	/** Server only: who is escorting this NPC (for nameplates: "Edda, escorted by you"). Null when nobody. */
	void SetEscortedBy(APlayerState* InEscort) { EscortedBy = InEscort; }

	UFUNCTION(BlueprintPure, Category = "Simulation NPC")
	APlayerState* GetEscortedBy() const { return EscortedBy; }

	// IDAInteractable (client prompt)
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Every machine: the NPC died. Ragdoll, fade out, effects. The actor goes away DeathLingerSeconds later. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Simulation NPC")
	void OnDeathCosmetic();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Simulation NPC", meta = (ClampMin = "0.1", Units = "s"))
	float DeathLingerSeconds = 10.f;

private:
	void HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken);

	/** Server: show the death and remove the body after a while. The record is already dead. */
	void BeginDeath();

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

	UPROPERTY(Replicated)
	bool bCanTalk = true;

	UPROPERTY(Replicated)
	bool bKeepsShop = false;

	UPROPERTY(Replicated)
	TObjectPtr<APlayerState> EscortedBy;

	/** Server only: where the body is walking. */
	FVector MoveTarget = FVector::ZeroVector;
	float MoveSpeed = 0.f;
	float MoveAcceptRadius = 50.f;
	bool bHasMoveTarget = false;

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UDAAttributeSet> AttributeSet;
};
