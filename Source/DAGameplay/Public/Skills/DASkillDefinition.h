// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Skills/DASkillTypes.h"
#include "DASkillDefinition.generated.h"

/**
 * One skill as a data asset (primary asset type "DASkill", scanned under /Game/DarkAge). The skill ID is the asset
 * name, the same rule as items. An asset replaces the code preset with the same name (DASkillPresets), so a designer
 * can start from Skill_Swords by making an asset called Skill_Swords.
 *
 * What a skill is trained by and what it improves both live here; the server reports activities and reads effects.
 */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDASkillDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType SkillAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UFUNCTION(BlueprintPure, Category = "Skill")
	FName GetSkillId() const { return GetFName(); }

	/** The spec with SkillId set from the asset name. */
	FDASkillSpec MakeSpec() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** SkillId is ignored here; the asset name is the ID. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill", meta = (ShowOnlyInnerProperties))
	FDASkillSpec Spec;
};
