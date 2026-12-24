// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "Items/DAWeaponTypes.h"
#include "DACombatCues.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;
enum class EDACombatHitOutcome : uint8;
struct FDACombatHit;
struct FHitResult;

/** What a blow lands on, as far as the ear is concerned. */
UENUM(BlueprintType)
enum class EDAImpactMaterial : uint8
{
	Flesh,
	Metal,
	Wood,
	Stone,
	/** Grass, soil, snow: a dull thud. */
	Earth,
};

UENUM(BlueprintType)
enum class EDACombatCueKind : uint8
{
	/** A swing or a shot started. It lands (or the string is loosed) Delay seconds later. */
	Swing,
	/** A dodge roll started. */
	Dodge,
	/** A blow landed on this character, or was caught by it. */
	Impact,
	/** This character's blow or arrow met the world instead of a body. The listener works out what it is made of. */
	WorldImpact,
};

/** Something worth hearing (or seeing) in a fight. Cosmetic: nothing in the rules reads it. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACombatCue
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	EDACombatCueKind Kind = EDACombatCueKind::Swing;

	/** Swing: the item in hand. None = bare hands. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	FName WeaponItem;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	EDAWeaponKind Weapon = EDAWeaponKind::Unarmed;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	bool bHeavy = false;

	/** Impact: the guard took it (blocked or parried). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	bool bGuarded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	bool bParried = false;

	/** Impact only. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	EDAImpactMaterial Material = EDAImpactMaterial::Flesh;

	/** Swing: seconds until it lands. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	float Delay = 0.f;

	/** Impacts: where. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	FVector_NetQuantize Location = FVector::ZeroVector;

	/** WorldImpact: the way the surface faces. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat Cue")
	FVector_NetQuantizeNormal Normal = FVector::UpVector;
};

/** Which sound a blow makes, as pure functions. */
struct DAGAMEPLAY_API FDACombatCueRules
{
	/** Mail and plate ring; anything softer is a body. */
	static EDAImpactMaterial ForBody(EDAArmourClass Armour);
	/** What a guard is made of. A shield (its armour class, None = no shield) comes before the weapon. */
	static EDAImpactMaterial ForGuard(EDAArmourClass Shield, EDAWeaponKind Weapon);
	/** Misses, dodges and executions make no impact sound of their own. */
	static bool IsHeard(EDACombatHitOutcome Outcome);
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FDACombatCueNative, AActor& /*Character*/, const FDACombatCue&);

/**
 * Tells everyone near a character about its swings, rolls and the blows it takes. It sits on the pawn, not on the
 * player state with the ability system, so only players who can see the pawn are sent anything.
 *
 * The player who swings or rolls hears it at once (predicted); the server tells the rest. Unreliable on purpose: a lost
 * sound is better than a late one.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDACombatCueComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDACombatCueComponent();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Every machine that draws. One hook for every world: filter by the character's world. */
	static FDACombatCueNative OnCueNative;

	/** Follows the swings and rolls of the ability system this pawn uses. Safe to call again on a new possession. */
	void BindAbilities(UAbilitySystemComponent* AbilitySystem);

	/** Server: tells everyone near this character. */
	void ServerCue(const FDACombatCue& Cue);

	/** Server: the sound of a blow that has just been resolved against TargetASC. Does nothing if it can't be heard. */
	static void ServerReportHit(const UAbilitySystemComponent& TargetASC, EDACombatHitOutcome Outcome, const FDACombatHit& Hit);

	/** Server: Attacker's blow met the world. */
	static void ServerReportWorldHit(const AActor* Attacker, const FHitResult& Hit, bool bHeavy);

	/** Server: what this body sounds like when struck, whatever armour class it counts as (a bear's hide is not mail). */
	void SetBodyMaterial(TOptional<EDAImpactMaterial> InMaterial) { BodyMaterial = InMaterial; }

private:
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastCue(const FDACombatCue& Cue);

	void OnAbilityCommitted(UGameplayAbility* Ability);
	void Unbind();
	bool IsLocalPlayer() const;
	void Broadcast(const FDACombatCue& Cue) const;

	TWeakObjectPtr<UAbilitySystemComponent> BoundAbilities;
	FDelegateHandle CommitHandle;
	TOptional<EDAImpactMaterial> BodyMaterial;
};
