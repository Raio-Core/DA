// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "DAAttributeSet.generated.h"

#define DA_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/** Fired on the server when Health reaches zero. Instigator may be null. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FDAOnOutOfHealth, AActor* /*Instigator*/, float /*DamageTaken*/);

/** Fired on the server for every hit that dealt damage, on any attribute set. Victim is the ASC owner; Instigator may be null. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnAnyDamageTaken, AActor* /*Victim*/, AActor* /*Instigator*/, float /*Damage*/);

/** Fired on the server when Posture reaches zero. Instigator may be null. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnPostureBroken, AActor* /*Instigator*/);

/**
 * Core combat attributes. Ported from the earlier DarkAge project, with fixes:
 *  - CritDamage OnRep now notifies CritDamage (was CritChance).
 *  - Damage reduction applies whether or not a shield is up (done in UDAExecCalc_Damage).
 *  - Shield absorption and overflow into Health are computed explicitly.
 */
UCLASS()
class DAGAMEPLAY_API UDAAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UDAAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	mutable FDAOnOutOfHealth OnOutOfHealth;
	mutable FDAOnPostureBroken OnPostureBroken;

	/** Server: drops Shield and Health to zero and fires OnOutOfHealth once, as a killing blow would. For admin and scripted deaths. */
	void ForceOutOfHealth(AActor* Instigator);

	/** One hook for every damage hit in every world (infamy uses it to see who started a fight). Filter by world. */
	static FDAOnAnyDamageTaken OnAnyDamageTakenNative;

	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_Health)
	FGameplayAttributeData Health;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_Shield)
	FGameplayAttributeData Shield;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, Shield)

	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_MaxShield)
	FGameplayAttributeData MaxShield;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, MaxShield)

	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_Stamina)
	FGameplayAttributeData Stamina;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, Stamina)

	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_MaxStamina)
	FGameplayAttributeData MaxStamina;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, MaxStamina)

	/** Stamina regained per second once regen is running (server-side, see UDAAbilitySystemComponent). Gear and skills modify it. */
	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_StaminaRegenRate)
	FGameplayAttributeData StaminaRegenRate;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, StaminaRegenRate)

	/** Seconds after any stamina is spent before regen starts again. */
	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_StaminaRegenDelay)
	FGameplayAttributeData StaminaRegenDelay;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, StaminaRegenDelay)

	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_Mana)
	FGameplayAttributeData Mana;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, Mana)

	UPROPERTY(BlueprintReadOnly, Category = "Vital", ReplicatedUsing = OnRep_MaxMana)
	FGameplayAttributeData MaxMana;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, MaxMana)

	/** Posture (stagger resistance). Drops when blocking hits or getting parried; breaking posture stuns the actor. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat", ReplicatedUsing = OnRep_Posture)
	FGameplayAttributeData Posture;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, Posture)

	UPROPERTY(BlueprintReadOnly, Category = "Combat", ReplicatedUsing = OnRep_MaxPosture)
	FGameplayAttributeData MaxPosture;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, MaxPosture)

	/** Multiplies walking and sprinting speed, 1 = normal. An attribute so the owning client predicts with the server's number. */
	UPROPERTY(BlueprintReadOnly, Category = "Movement", ReplicatedUsing = OnRep_MoveSpeedScale)
	FGameplayAttributeData MoveSpeedScale;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, MoveSpeedScale)

	/** Percent (0-100) of incoming damage removed. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat", ReplicatedUsing = OnRep_DamageReduction)
	FGameplayAttributeData DamageReduction;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, DamageReduction)

	/** Percent (0-100) chance for a hit to crit. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat", ReplicatedUsing = OnRep_CritChance)
	FGameplayAttributeData CritChance;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, CritChance)

	/** Percent bonus damage on a crit (50 = x1.5). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat", ReplicatedUsing = OnRep_CritDamage)
	FGameplayAttributeData CritDamage;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, CritDamage)

	/** Meta attribute: server-only, consumed in PostGameplayEffectExecute. */
	UPROPERTY(BlueprintReadOnly, Category = "Meta")
	FGameplayAttributeData IncomingDamage;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, IncomingDamage)

	/** Meta attribute: server-only posture damage consumed in PostGameplayEffectExecute. */
	UPROPERTY(BlueprintReadOnly, Category = "Meta")
	FGameplayAttributeData IncomingPostureDamage;
	DA_ATTRIBUTE_ACCESSORS(UDAAttributeSet, IncomingPostureDamage)

protected:
	void HandleIncomingDamage(const FGameplayEffectModCallbackData& Data);
	void HandleIncomingPostureDamage(const FGameplayEffectModCallbackData& Data);

	/** Server: pulls Current down to NewMax when a max value drops below it (gear removed, debuff applied). */
	void ClampCurrentToMax(const FGameplayAttribute& Current, float NewMax);

	UFUNCTION() void OnRep_Health(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_MaxHealth(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_Shield(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_MaxShield(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_Stamina(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_MaxStamina(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_StaminaRegenRate(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_StaminaRegenDelay(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_Mana(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_MaxMana(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_MoveSpeedScale(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_DamageReduction(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_CritChance(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_CritDamage(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_Posture(const FGameplayAttributeData& OldValue) const;
	UFUNCTION() void OnRep_MaxPosture(const FGameplayAttributeData& OldValue) const;

private:
	bool bOutOfHealth = false;
	bool bPostureBroken = false;
};
