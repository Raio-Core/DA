// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Skills/DASkillDefinition.h"
#include "Skills/DASkillLogic.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DASkillDefinition"

const FPrimaryAssetType UDASkillDefinition::SkillAssetType(TEXT("DASkill"));

FPrimaryAssetId UDASkillDefinition::GetPrimaryAssetId() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return Super::GetPrimaryAssetId();
	}
	return FPrimaryAssetId(SkillAssetType, GetFName());
}

FDASkillSpec UDASkillDefinition::MakeSpec() const
{
	FDASkillSpec Out = Spec;
	Out.SkillId = GetFName();
	return Out;
}

#if WITH_EDITOR
EDataValidationResult UDASkillDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}
	const FString Problem = FDASkillLogic::Validate(MakeSpec());
	if (!Problem.IsEmpty())
	{
		Context.AddError(FText::FromString(Problem));
		Result = EDataValidationResult::Invalid;
	}
	if (Spec.Activities.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("NoActivities", "Nothing trains this skill: add at least one activity."));
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
