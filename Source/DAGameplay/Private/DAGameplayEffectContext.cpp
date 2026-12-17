// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAGameplayEffectContext.h"

FDAGameplayEffectContext* FDAGameplayEffectContext::Get(const FGameplayEffectContextHandle& Handle)
{
	FGameplayEffectContext* Context = const_cast<FGameplayEffectContextHandle&>(Handle).Get();
	if (Context && Context->GetScriptStruct()->IsChildOf(StaticStruct()))
	{
		return static_cast<FDAGameplayEffectContext*>(Context);
	}
	return nullptr;
}

FDAGameplayEffectContext* FDAGameplayEffectContext::Duplicate() const
{
	FDAGameplayEffectContext* NewContext = new FDAGameplayEffectContext();
	*NewContext = *this;
	if (GetHitResult())
	{
		// Deep copy the hit result.
		NewContext->AddHitResult(*GetHitResult(), true);
	}
	return NewContext;
}

bool FDAGameplayEffectContext::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	// Base class handles instigator, causer, ability, source object, actors, hit result and origin.
	bool bBaseOk = true;
	Super::NetSerialize(Ar, Map, bBaseOk);

	uint8 Flags = bCriticalHit ? 1 : 0;
	Ar.SerializeBits(&Flags, 1);
	if (Ar.IsLoading())
	{
		bCriticalHit = (Flags & 1) != 0;
	}

	bOutSuccess = bBaseOk;
	return true;
}

FGameplayEffectContext* UDAAbilitySystemGlobals::AllocGameplayEffectContext() const
{
	return new FDAGameplayEffectContext();
}
