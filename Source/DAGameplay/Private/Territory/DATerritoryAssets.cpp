// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Editor validation for the territory data assets. The rules themselves live in DATerritoryMap.cpp (plain C++).

#include "Territory/DATerritoryTypes.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDATerritoryRulesAsset::IsDataValid(FDataValidationContext& Context) const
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

EDataValidationResult UDATerritoryDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&Context, &Result](const TCHAR* Message)
	{
		Context.AddError(FText::FromString(Message));
		Result = EDataValidationResult::Invalid;
	};
	if (Data.TerritoryId.IsNone())
	{
		Fail(TEXT("TerritoryId must be set"));
	}
	if (Data.NumObjectives < 1 || Data.NumObjectives > 8)
	{
		Fail(TEXT("NumObjectives must be 1 to 8"));
	}
	if (Data.DefaultWindowHourOfWeek < 0 || Data.DefaultWindowHourOfWeek > 167)
	{
		Fail(TEXT("DefaultWindowHourOfWeek must be 0 to 167"));
	}
	if (Data.ClaimCost < 0 || Data.UpkeepCost < 0 || Data.DeclarationCost < 0)
	{
		Fail(TEXT("Costs can't be negative"));
	}
	return Result;
}
#endif
