// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectTypes.h"
#include "AbilitySystemGlobals.h"
#include "Combat/DADamageBreakdown.h"
#include "DAGameplayEffectContext.generated.h"

/** Effect context that also carries whether the hit was a critical. */
USTRUCT()
struct DAGAMEPLAY_API FDAGameplayEffectContext : public FGameplayEffectContext
{
	GENERATED_BODY()

public:
	bool IsCriticalHit() const { return bCriticalHit; }
	void SetIsCriticalHit(bool bInCriticalHit) { bCriticalHit = bInCriticalHit; }

	/** What the critical multiplied the damage by; 1 if it wasn't one. Server only: not sent with the context. */
	float GetCriticalMultiplier() const { return CriticalMultiplier; }
	void SetCriticalMultiplier(float InMultiplier) { CriticalMultiplier = InMultiplier; }
	/** How the damage was worked out. Server only: it is not replicated with the context. */
	const FDADamageBreakdown& GetBreakdown() const { return Breakdown; }
	void SetBreakdown(const FDADamageBreakdown& InBreakdown) { Breakdown = InBreakdown; }

	/** Returns the DA context inside Handle, or null if it is a different context type. */
	static FDAGameplayEffectContext* Get(const FGameplayEffectContextHandle& Handle);

	virtual UScriptStruct* GetScriptStruct() const override { return StaticStruct(); }
	virtual FDAGameplayEffectContext* Duplicate() const override;
	virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;

private:
	UPROPERTY()
	bool bCriticalHit = false;

	UPROPERTY()
	float CriticalMultiplier = 1.f;
	FDADamageBreakdown Breakdown;
};

template<>
struct TStructOpsTypeTraits<FDAGameplayEffectContext> : TStructOpsTypeTraitsBase2<FDAGameplayEffectContext>
{
	enum
	{
		WithNetSerializer = true,
		WithCopy = true
	};
};

/** Makes GAS allocate FDAGameplayEffectContext. Set in DefaultGame.ini (AbilitySystemGlobalsClassName). */
UCLASS()
class DAGAMEPLAY_API UDAAbilitySystemGlobals : public UAbilitySystemGlobals
{
	GENERATED_BODY()

	virtual FGameplayEffectContext* AllocGameplayEffectContext() const override;
};
