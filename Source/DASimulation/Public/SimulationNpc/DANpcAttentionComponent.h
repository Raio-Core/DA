// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SimulationNpc/DANpcGlance.h"
#include "SimulationNpc/DANpcGreeting.h"
#include "DANpcAttentionComponent.generated.h"

class ADASimulationNpc;
class APawn;
class APlayerState;
class UDALocomotionAnimInstance;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDANpcGreetedSignature, EDANpcGreeting, Greeting, APlayerState*, Player, const FText&, Line);

/**
 * On each machine that shows NPCs, just before a greeting is spoken: a listener may change the words (which are empty for
 * a nod). Player is who was greeted, or null. One hook for every world: filter by the NPC's world.
 */
DECLARE_MULTICAST_DELEGATE_FourParams(FDANpcChooseWordsNative, const ADASimulationNpc& /*Npc*/, EDANpcGreeting /*Greeting*/, const APlayerState* /*Player*/, FText& /*Words*/);

/**
 * Lets an NPC body notice players: it glances at them as they pass and sometimes greets them.
 *
 * Glancing is client side (each machine picks who its bodies look at; nothing is sent). C++ animated bodies
 * (UDALocomotionAnimInstance) turn their head and eyes themselves; an Animation Blueprint body can read GetLookTarget and
 * GetLookAngles for a Look At node.
 *
 * Greeting is chosen on the server from the NPC's record (needs, grief, what it believes the player has done) and the
 * player's infamy tier, then sent once to nearby clients as an unreliable multicast of two bytes and the player. Clients
 * show the words over the NPC (nameplates read GetActiveBark), play the gesture clip if one is set, and fire OnGreeted.
 * Tuning: Project Settings > Game > DarkAge Simulation > NPC Bodies > Glance and Greetings.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DASIMULATION_API UDANpcAttentionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDANpcAttentionComponent();

	static FDANpcChooseWordsNative OnChooseWordsNative;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Who this body is looking at now (client), or null. */
	UFUNCTION(BlueprintPure, Category = "NPC Attention")
	AActor* GetLookTarget() const { return LookTarget.Get(); }

	/**
	 * Head and eye angles toward the look target, relative to where the body faces, clamped to the glance limits
	 * (yaw + = right, pitch + = up). False and zeros with no target. For Animation Blueprints.
	 */
	UFUNCTION(BlueprintPure, Category = "NPC Attention")
	bool GetLookAngles(float& HeadYaw, float& HeadPitch, float& EyeYaw, float& EyePitch) const;

	/** The greeting words showing over this NPC now, or empty. */
	UFUNCTION(BlueprintPure, Category = "NPC Attention")
	FText GetActiveBark() const;

	/** Every machine but a dedicated server, when this NPC greets someone. The gesture hook: play an animation, a sound. */
	UPROPERTY(BlueprintAssignable, Category = "NPC Attention")
	FDANpcGreetedSignature OnGreeted;

protected:
	virtual void BeginPlay() override;

private:
	/** Client: pick who to look at and hand it to the animation. */
	void ThinkGlance(double Now);

	/** Server: greet someone nearby if the rules allow. */
	void ThinkGreet(double Now);

	/** Server: the nearest player in greeting range and in front, not on cooldown. */
	APlayerState* FindGreetTarget(double Now, int64& OutPersonKey) const;

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastGreet(EDANpcGreeting Greeting, uint8 Line, APlayerState* Player);

	void ApplyLookTarget(AActor* Target);
	UDALocomotionAnimInstance* GetLocomotion() const;

	ADASimulationNpc* GetNpc() const;

	FDANpcGlanceState Glance;
	FDANpcGreetCooldowns Cooldowns;

	TWeakObjectPtr<AActor> LookTarget;
	TWeakObjectPtr<UDALocomotionAnimInstance> LimitsSentTo;

	FText Bark;
	double BarkUntil = 0.0;

	double NextGlanceTime = 0.0;
	double NextGreetTime = 0.0;
	int32 GreetCount = 0;
	bool bCosmetic = false;
};
