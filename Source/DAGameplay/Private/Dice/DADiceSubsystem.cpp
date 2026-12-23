// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dice/DADiceSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarDADnDRolls(
	TEXT("da.DnDRolls"),
	1,
	TEXT("Enable (1) or disable (0) D&D-style d20 randomness rolls throughout DarkAge."),
	ECVF_Default);

FString FDADiceRollResult::FormatSummary() const
{
	FString DieText;
	if (RollMode == EDADiceRollMode::Advantage)
	{
		DieText = FString::Printf(TEXT("2d20kh1(%d,%d)"), RawD20, SecondD20);
	}
	else if (RollMode == EDADiceRollMode::Disadvantage)
	{
		DieText = FString::Printf(TEXT("2d20kl1(%d,%d)"), RawD20, SecondD20);
	}
	else
	{
		DieText = FString::Printf(TEXT("1d20(%d)"), RawD20);
	}

	const FString ModText = Modifier >= 0
		? FString::Printf(TEXT("+%d"), Modifier)
		: FString::Printf(TEXT("%d"), Modifier);

	const TCHAR* Outcome = bCriticalSuccess
		? TEXT("NAT 20 CRIT!")
		: (bCriticalFailure ? TEXT("NAT 1 FUMBLE!") : (bSuccess ? TEXT("SUCCESS") : TEXT("FAIL")));

	const FString Prefix = ContextLabel.IsEmpty() ? TEXT("Roll") : ContextLabel;
	return FString::Printf(TEXT("[%s] %s%s = %d vs DC %d -> %s"),
		*Prefix, *DieText, *ModText, Total, DifficultyClass, Outcome);
}

UDADiceSubsystem* UDADiceSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UDADiceSubsystem>() : nullptr;
}

void UDADiceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CVarDADnDRolls->Set(bDnDRollsEnabled ? 1 : 0, ECVF_SetByCode);
}

void UDADiceSubsystem::SetDnDRollsEnabled(bool bEnabled)
{
	if (bDnDRollsEnabled == bEnabled)
	{
		return;
	}
	bDnDRollsEnabled = bEnabled;
	CVarDADnDRolls->Set(bEnabled ? 1 : 0, ECVF_SetByCode);
	SaveConfig();
	OnDnDModeChanged.Broadcast(bDnDRollsEnabled);
}

bool UDADiceSubsystem::ToggleDnDRolls()
{
	SetDnDRollsEnabled(!bDnDRollsEnabled);
	return bDnDRollsEnabled;
}

namespace
{
	int32 RollSingleDie(int32 Sides, FRandomStream* OptionalStream)
	{
		const int32 ClampedSides = FMath::Max(1, Sides);
		return OptionalStream ? OptionalStream->RandRange(1, ClampedSides) : FMath::RandRange(1, ClampedSides);
	}
}

FDADiceRollResult UDADiceSubsystem::RollD20(int32 Modifier, int32 DifficultyClass,
	EDADiceRollMode Mode, const FString& ContextLabel, FRandomStream* OptionalStream)
{
	FDADiceRollResult Result;
	Result.Modifier = Modifier;
	Result.DifficultyClass = DifficultyClass;
	Result.RollMode = Mode;
	Result.ContextLabel = ContextLabel;

	const int32 First = RollSingleDie(20, OptionalStream);
	if (Mode == EDADiceRollMode::Normal)
	{
		Result.RawD20 = First;
		Result.SecondD20 = 0;
	}
	else
	{
		const int32 Second = RollSingleDie(20, OptionalStream);
		if (Mode == EDADiceRollMode::Advantage)
		{
			Result.RawD20 = FMath::Max(First, Second);
			Result.SecondD20 = FMath::Min(First, Second);
		}
		else
		{
			Result.RawD20 = FMath::Min(First, Second);
			Result.SecondD20 = FMath::Max(First, Second);
		}
	}

	Result.Total = Result.RawD20 + Modifier;
	Result.bCriticalSuccess = (Result.RawD20 == 20);
	Result.bCriticalFailure = (Result.RawD20 == 1);
	Result.bSuccess = Result.bCriticalSuccess || (!Result.bCriticalFailure && Result.Total >= DifficultyClass);
	return Result;
}

int32 UDADiceSubsystem::RollDice(int32 Count, int32 Sides, int32 Modifier, FRandomStream* OptionalStream)
{
	const int32 ClampedCount = FMath::Clamp(Count, 1, 100);
	int32 Total = Modifier;
	for (int32 Index = 0; Index < ClampedCount; ++Index)
	{
		Total += RollSingleDie(Sides, OptionalStream);
	}
	return Total;
}

bool UDADiceSubsystem::TryParseAndRoll(const FString& Expression, FString& OutFormatted, int32& OutTotal,
	FRandomStream* OptionalStream)
{
	FString Clean = Expression.TrimStartAndEnd().ToLower();
	Clean.ReplaceInline(TEXT(" "), TEXT(""));
	if (Clean.IsEmpty())
	{
		return false;
	}

	int32 DIndex = INDEX_NONE;
	if (!Clean.FindChar(TEXT('d'), DIndex))
	{
		return false;
	}

	const FString CountStr = Clean.Left(DIndex);
	const int32 Count = CountStr.IsEmpty() ? 1 : FCString::Atoi(*CountStr);
	if (Count <= 0 || Count > 100)
	{
		return false;
	}

	FString Rest = Clean.Mid(DIndex + 1);
	int32 Modifier = 0;
	int32 ModIndex = INDEX_NONE;
	if (Rest.FindChar(TEXT('+'), ModIndex))
	{
		Modifier = FCString::Atoi(*Rest.Mid(ModIndex + 1));
		Rest = Rest.Left(ModIndex);
	}
	else if (Rest.FindChar(TEXT('-'), ModIndex))
	{
		Modifier = -FCString::Atoi(*Rest.Mid(ModIndex + 1));
		Rest = Rest.Left(ModIndex);
	}

	const int32 Sides = FCString::Atoi(*Rest);
	if (Sides <= 1 || Sides > 1000)
	{
		return false;
	}

	TArray<int32> Rolls;
	Rolls.Reserve(Count);
	int32 Sum = Modifier;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 Die = RollSingleDie(Sides, OptionalStream);
		Rolls.Add(Die);
		Sum += Die;
	}

	TArray<FString> RollStrings;
	for (int32 R : Rolls)
	{
		RollStrings.Add(FString::FromInt(R));
	}

	const FString ModStr = Modifier > 0
		? FString::Printf(TEXT("+%d"), Modifier)
		: (Modifier < 0 ? FString::Printf(TEXT("%d"), Modifier) : TEXT(""));
	OutTotal = Sum;
	OutFormatted = FString::Printf(TEXT("%dd%d%s [%s] = %d"),
		Count, Sides, *ModStr, *FString::Join(RollStrings, TEXT(",")), Sum);
	return true;
}

FDADiceRollResult UDADiceSubsystem::PerformSkillCheck(const FString& ContextLabel, int32 Modifier, int32 DifficultyClass,
	EDADiceRollMode Mode)
{
	if (!bDnDRollsEnabled)
	{
		FDADiceRollResult Bypass;
		Bypass.RawD20 = 10;
		Bypass.Modifier = Modifier;
		Bypass.Total = 10 + Modifier;
		Bypass.DifficultyClass = DifficultyClass;
		Bypass.ContextLabel = ContextLabel;
		Bypass.bSuccess = true;
		return Bypass;
	}

	const FDADiceRollResult Result = RollD20(Modifier, DifficultyClass, Mode, ContextLabel);
	OnDiceRoll.Broadcast(Result);
	return Result;
}

FString FDAFineRollResult::FormatSummary() const
{
	FString DieText;
	if (RollMode == EDADiceRollMode::Advantage)
	{
		DieText = FString::Printf(TEXT("2x3d88kh1(%d,%d)"), Raw264, Second264);
	}
	else if (RollMode == EDADiceRollMode::Disadvantage)
	{
		DieText = FString::Printf(TEXT("2x3d88kl1(%d,%d)"), Raw264, Second264);
	}
	else
	{
		DieText = FString::Printf(TEXT("3d88(%d)"), Raw264);
	}

	const FString ModText = Modifier >= 0
		? FString::Printf(TEXT("+%d"), Modifier)
		: FString::Printf(TEXT("%d"), Modifier);

	const TCHAR* Outcome = bCriticalSuccess
		? TEXT("BREAKTHROUGH!")
		: (bCriticalFailure ? TEXT("BOTCH!") : (bSuccess ? TEXT("SUCCESS") : TEXT("FAIL")));

	const FString Prefix = ContextLabel.IsEmpty() ? TEXT("FineRoll") : ContextLabel;
	return FString::Printf(TEXT("[%s] %s%s = %d vs DC %d (Margin %+d) -> %s"),
		*Prefix, *DieText, *ModText, Total, DifficultyClass, Margin, Outcome);
}

FDAFineRollResult UDADiceSubsystem::RollCurvedMulti(const int32 DieCount, const int32 DieSides,
	const int32 CritThreshold, const int32 FumbleThreshold, const int32 Modifier, const int32 DifficultyClass,
	const EDADiceRollMode Mode, const FString& ContextLabel, FRandomStream* OptionalStream)
{
	FDAFineRollResult Result;
	Result.Modifier = Modifier;
	Result.DifficultyClass = FMath::Max(1, DifficultyClass);
	Result.RollMode = Mode;
	Result.ContextLabel = ContextLabel;

	const int32 SafeCount = FMath::Max(1, DieCount);
	const int32 SafeSides = FMath::Max(2, DieSides);
	const int32 RollA = RollDice(SafeCount, SafeSides, 0, OptionalStream);
	if (Mode == EDADiceRollMode::Advantage || Mode == EDADiceRollMode::Disadvantage)
	{
		const int32 RollB = RollDice(SafeCount, SafeSides, 0, OptionalStream);
		Result.Raw264 = (Mode == EDADiceRollMode::Advantage) ? FMath::Max(RollA, RollB) : FMath::Min(RollA, RollB);
		Result.Second264 = (Mode == EDADiceRollMode::Advantage) ? FMath::Min(RollA, RollB) : FMath::Max(RollA, RollB);
	}
	else
	{
		Result.Raw264 = RollA;
		Result.Second264 = 0;
	}

	Result.Total = Result.Raw264 + Modifier;
	Result.Margin = Result.Total - Result.DifficultyClass;
	Result.bCriticalSuccess = Result.Raw264 >= CritThreshold;
	Result.bCriticalFailure = Result.Raw264 <= FumbleThreshold;
	Result.bSuccess = !Result.bCriticalFailure && (Result.bCriticalSuccess || Result.Total >= Result.DifficultyClass);
	return Result;
}

FDAFineRollResult UDADiceSubsystem::RollCurved264(const int32 Modifier, const int32 DifficultyClass,
	const EDADiceRollMode Mode, const FString& ContextLabel, FRandomStream* OptionalStream)
{
	return RollCurvedMulti(3, 88, 252, 15, Modifier, DifficultyClass, Mode, ContextLabel, OptionalStream);
}

FDAFineRollResult UDADiceSubsystem::RollCurved1000(const int32 Modifier, const int32 DifficultyClass,
	const EDADiceRollMode Mode, const FString& ContextLabel, FRandomStream* OptionalStream)
{
	return RollCurvedMulti(4, 250, 960, 40, Modifier, DifficultyClass, Mode, ContextLabel, OptionalStream);
}

FDAFineRollResult UDADiceSubsystem::RollPrecision10000(const int32 Modifier, const int32 DifficultyClass,
	const EDADiceRollMode Mode, const FString& ContextLabel, FRandomStream* OptionalStream)
{
	return RollCurvedMulti(5, 2000, 9600, 400, Modifier, DifficultyClass, Mode, ContextLabel, OptionalStream);
}

int32 UDADiceSubsystem::ConvertD20ToDC264(const int32 D20DC)
{
	return FMath::Clamp(D20DC * 13, 10, 264);
}

int32 UDADiceSubsystem::ConvertD20ToDC1000(const int32 D20DC)
{
	return FMath::Clamp(D20DC * 50, 25, 1000);
}

FDAFineRollResult UDADiceSubsystem::PerformFineSkillCheck(const FString& ContextLabel, const int32 Modifier,
	const int32 DifficultyClass, const EDADiceRollMode Mode)
{
	if (!bDnDRollsEnabled)
	{
		FDAFineRollResult Bypass;
		Bypass.Raw264 = 133;
		Bypass.Modifier = Modifier;
		Bypass.Total = 133 + Modifier;
		Bypass.DifficultyClass = FMath::Max(1, DifficultyClass);
		Bypass.Margin = Bypass.Total - Bypass.DifficultyClass;
		Bypass.ContextLabel = ContextLabel;
		Bypass.bSuccess = true;
		return Bypass;
	}

	const FDAFineRollResult Result = RollCurved264(Modifier, DifficultyClass, Mode, ContextLabel);
	OnFineDiceRoll.Broadcast(Result);
	return Result;
}
