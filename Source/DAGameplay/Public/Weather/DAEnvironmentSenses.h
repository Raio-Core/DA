// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/Function.h"
#include "DAEnvironmentSenses.generated.h"

/**
 * What the weather at one place does to seeing, hearing and missiles. Every value multiplies a distance or a speed,
 * and 1 means no change. Clear, calm weather is always exactly 1 everywhere.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEnvironmentSenses
{
	GENERATED_BODY()

	/** For anything that relies on seeing: nameplate draw distance, an NPC catching someone's eye. Fog, snow and rain lower it. */
	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	float Sight = 1.f;

	/** For anything that relies on hearing. Rain and strong wind lower it. */
	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	float Hearing = 1.f;

	/** Sight and hearing blended, for "does this enemy notice a player" checks (aggro radius). */
	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	float Notice = 1.f;

	/** For thrown and shot missiles (bows, when they exist). Rain and strong wind lower it. */
	UPROPERTY(BlueprintReadOnly, Category = "Environment")
	float ProjectileSpeed = 1.f;
};

/**
 * Where low-level code (enemies, UI, NPC bodies) asks how the weather changes senses at a location, without knowing
 * about the weather itself. The weather effects code in DALivelihoods registers a provider per world; with no provider
 * every answer is 1, so nothing changes. Works on the server and on clients (clients read their replicated weather).
 */
UCLASS()
class DAGAMEPLAY_API UDAEnvironmentSensesSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	using FProvider = TFunction<FDAEnvironmentSenses(const FVector& /*Location*/)>;

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;

	/** Senses at Location in WorldContextObject's world. All 1 when there is no world or no provider. */
	static FDAEnvironmentSenses GetSenses(const UObject* WorldContextObject, const FVector& Location);

	/** Replaces this world's provider. Owner is only used so Unregister can tell whose provider it is removing. */
	void RegisterProvider(const UObject* Owner, FProvider InProvider);

	/** Removes the provider if Owner registered it. */
	void UnregisterProvider(const UObject* Owner);

	bool HasProvider() const { return static_cast<bool>(Provider); }

	/** Keeps every value in a sane range (0.05..1), so a bad provider cannot make enemies blind or arrows stop. */
	static FDAEnvironmentSenses Sanitize(const FDAEnvironmentSenses& In);

private:
	FProvider Provider;
	TWeakObjectPtr<const UObject> ProviderOwner;
};
