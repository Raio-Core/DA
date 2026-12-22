// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Season/DASeasonTypes.h"
#include "Infamy/DAInfamyTypes.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DASeason"

// ---- UDASeasonDefinition ----

FDASeasonWindow UDASeasonDefinition::ToWindow() const
{
	return FDASeasonWindow(SeasonId, StartUtc.ToUnixTimestamp(), EndUtc.ToUnixTimestamp());
}

#if WITH_EDITOR
EDataValidationResult UDASeasonDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	TArray<FString> Errors;
	const FDASeasonWindow Window = ToWindow();
	FDASeasonSchedule::Validate(MakeArrayView(&Window, 1), Errors);
	FString RuleError;
	if (Rule && !FDASeasonRuleSet::FromAsset(Rule).Validate(RuleError))
	{
		Errors.Add(FString::Printf(TEXT("Rule %s: %s"), *GetNameSafe(Rule), *RuleError));
	}
	for (const FString& Error : Errors)
	{
		Context.AddError(FText::FromString(Error));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

// ---- UDASeasonCalendar ----

void UDASeasonCalendar::BuildWindows(TArray<FDASeasonWindow>& OutWindows) const
{
	OutWindows.Reset(Seasons.Num());
	for (const UDASeasonDefinition* Season : Seasons)
	{
		OutWindows.Add(Season ? Season->ToWindow() : FDASeasonWindow());
	}
}

#if WITH_EDITOR
EDataValidationResult UDASeasonCalendar::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	TArray<FString> Errors;
	for (int32 Index = 0; Index < Seasons.Num(); ++Index)
	{
		if (!Seasons[Index])
		{
			Errors.Add(FString::Printf(TEXT("Season entry %d is empty."), Index));
		}
	}
	TArray<FDASeasonWindow> Windows;
	BuildWindows(Windows);
	FDASeasonSchedule::Validate(Windows, Errors);

	FString RuleError;
	if (OffSeasonRule && !FDASeasonRuleSet::FromAsset(OffSeasonRule).Validate(RuleError))
	{
		Errors.Add(FString::Printf(TEXT("Off-season rule: %s"), *RuleError));
	}
	for (const FString& Error : Errors)
	{
		Context.AddError(FText::FromString(Error));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

// ---- FDASeasonSnapshot ----

bool FDASeasonSnapshot::IsSameAs(const FDASeasonSnapshot& Other) const
{
	return SeasonId == Other.SeasonId
		&& Rule.Infamy.SeasonId == Other.Rule.Infamy.SeasonId
		&& StartUnix == Other.StartUnix
		&& EndUnix == Other.EndUnix
		&& NextSeasonId == Other.NextSeasonId
		&& NextStartUnix == Other.NextStartUnix
		&& bForced == Other.bForced
		&& bOffSeason == Other.bOffSeason;
}

#undef LOCTEXT_NAMESPACE
