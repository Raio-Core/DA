// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Skills/DASkillLogic.h"
#include "DASkillCatalogSubsystem.generated.h"

class UDASkillDefinition;

/**
 * Every known skill: DASkill assets first, then code presets for any ID no asset claimed. One per game instance, on
 * the server and on clients (clients read display names and predict stamina costs from the same specs).
 */
UCLASS()
class DAGAMEPLAY_API UDASkillCatalogSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** The catalog for WorldContextObject's game instance, or null if there is none yet. */
	static const UDASkillCatalogSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FDASkillCatalog& GetCatalog() const { return Catalog; }

	/** Display data for UI. False if the skill is unknown. */
	UFUNCTION(BlueprintCallable, Category = "DA|Skills")
	bool GetSkillSpec(FName SkillId, FDASkillSpec& OutSpec) const;

	/** The skill's display name for prompts, or its ID when the skill is unknown. */
	static FText GetSkillName(const UObject* WorldContextObject, FName SkillId);

	/** Every skill ID, sorted. */
	UFUNCTION(BlueprintPure, Category = "DA|Skills")
	TArray<FName> GetAllSkillIds() const;

private:
	void LoadAll();

	FDASkillCatalog Catalog;

	/** Keeps loaded assets alive. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDASkillDefinition>> LoadedAssets;
};
