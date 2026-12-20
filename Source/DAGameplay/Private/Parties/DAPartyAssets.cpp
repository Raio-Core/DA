// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Editor validation for the party rules asset. The rules themselves live in DAPartyRoster.cpp (plain C++).

#include "Parties/DAPartyTypes.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDAPartyRulesAsset::IsDataValid(FDataValidationContext& Context) const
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
