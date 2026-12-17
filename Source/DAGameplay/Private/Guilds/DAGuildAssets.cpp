// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Editor validation for the guild data assets. The rules themselves live in DAGuildRoster.cpp (plain C++).

#include "Guilds/DAGuildTypes.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDAGuildRulesAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	FString Error;
	if (!Rules.Validate(Error))
	{
		Context.AddError(FText::FromString(Error));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif
