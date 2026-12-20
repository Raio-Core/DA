// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminCommands.h"

namespace
{
	/** Matches FDACoinPurse::MaxCoins without depending on DAGameplay from a public header. */
	constexpr int64 AdminMaxCoins = 1000000000000000LL;
}

// ---- FDAAdminArgs ----

FDAAdminArgs FDAAdminArgs::Parse(const FString& Line)
{
	FDAAdminArgs Out;
	FString Current;
	bool bInQuotes = false;
	bool bHasToken = false;

	for (const TCHAR Ch : Line)
	{
		if (Ch == TEXT('"'))
		{
			bInQuotes = !bInQuotes;
			bHasToken = true; // "" is an empty word on purpose
			continue;
		}
		if (!bInQuotes && FChar::IsWhitespace(Ch))
		{
			if (bHasToken)
			{
				Out.Tokens.Add(MoveTemp(Current));
				Current.Reset();
				bHasToken = false;
			}
			continue;
		}
		Current.AppendChar(Ch);
		bHasToken = true;
	}
	if (bHasToken)
	{
		Out.Tokens.Add(MoveTemp(Current));
	}
	return Out;
}

FString FDAAdminArgs::Rest(int32 Index) const
{
	FString Out;
	for (int32 i = FMath::Max(0, Index); i < Tokens.Num(); ++i)
	{
		if (!Out.IsEmpty())
		{
			Out.AppendChar(TEXT(' '));
		}
		Out += Tokens[i];
	}
	return Out;
}

FDAAdminArgs FDAAdminArgs::WithoutFirst() const
{
	FDAAdminArgs Out;
	if (Tokens.Num() > 1)
	{
		Out.Tokens.Append(&Tokens[1], Tokens.Num() - 1);
	}
	return Out;
}

bool FDAAdminArgs::GetInt(int32 Index, int64& Out) const
{
	if (!Tokens.IsValidIndex(Index) || Tokens[Index].IsEmpty())
	{
		return false;
	}
	const FString& Word = Tokens[Index];
	int32 Start = (Word[0] == TEXT('-') || Word[0] == TEXT('+')) ? 1 : 0;
	if (Start >= Word.Len() || Word.Len() - Start > 18)
	{
		return false;
	}
	for (int32 i = Start; i < Word.Len(); ++i)
	{
		if (!FChar::IsDigit(Word[i]))
		{
			return false;
		}
	}
	Out = FCString::Atoi64(*Word);
	return true;
}

bool FDAAdminArgs::GetFloat(int32 Index, double& Out) const
{
	if (!Tokens.IsValidIndex(Index) || !Tokens[Index].IsNumeric())
	{
		return false;
	}
	Out = FCString::Atod(*Tokens[Index]);
	return FMath::IsFinite(Out);
}

bool FDAAdminArgs::GetBool(int32 Index, bool& Out) const
{
	if (!Tokens.IsValidIndex(Index))
	{
		return false;
	}
	const FString Word = Tokens[Index].ToLower();
	if (Word == TEXT("on") || Word == TEXT("true") || Word == TEXT("1") || Word == TEXT("yes"))
	{
		Out = true;
		return true;
	}
	if (Word == TEXT("off") || Word == TEXT("false") || Word == TEXT("0") || Word == TEXT("no"))
	{
		Out = false;
		return true;
	}
	return false;
}

// ---- FDAAdminRegistry ----

FDAAdminRegistry& FDAAdminRegistry::Get()
{
	static FDAAdminRegistry Registry;
	return Registry;
}

void FDAAdminRegistry::Register(FDAAdminCommand Command)
{
	check(!Command.Name.IsNone());
	check(Command.Handler);
	for (FDAAdminCommand& Existing : Commands)
	{
		if (Existing.Name == Command.Name)
		{
			Existing = MoveTemp(Command);
			return;
		}
	}
	Commands.Add(MoveTemp(Command));
}

void FDAAdminRegistry::Unregister(FName Name)
{
	Commands.RemoveAll([Name](const FDAAdminCommand& C) { return C.Name == Name; });
}

void FDAAdminRegistry::Reset()
{
	Commands.Reset();
}

const FDAAdminCommand* FDAAdminRegistry::Find(FName NameOrAlias) const
{
	if (NameOrAlias.IsNone())
	{
		return nullptr;
	}
	// FName comparison is case-insensitive.
	for (const FDAAdminCommand& C : Commands)
	{
		if (C.Name == NameOrAlias || C.Aliases.Contains(NameOrAlias))
		{
			return &C;
		}
	}
	return nullptr;
}

TArray<const FDAAdminCommand*> FDAAdminRegistry::GetAll() const
{
	TArray<const FDAAdminCommand*> Out;
	Out.Reserve(Commands.Num());
	for (const FDAAdminCommand& C : Commands)
	{
		Out.Add(&C);
	}
	Out.Sort([](const FDAAdminCommand& A, const FDAAdminCommand& B)
	{
		if (A.Category != B.Category)
		{
			return A.Category.LexicalLess(B.Category);
		}
		return A.Name.LexicalLess(B.Name);
	});
	return Out;
}

EDAAdminRole FDAAdminRegistry::ResolveMinRole(const FDAAdminCommand& Command, TConstArrayView<FDAAdminCommandRule> Rules, bool& bOutDisabled)
{
	bOutDisabled = false;
	EDAAdminRole MinRole = Command.DefaultMinRole;
	for (const FDAAdminCommandRule& Rule : Rules)
	{
		if (Rule.Command == Command.Name)
		{
			MinRole = Rule.MinRole;
			bOutDisabled = Rule.bDisabled;
		}
	}
	return MinRole;
}

bool FDAAdminRegistry::IsAllowed(const FDAAdminCommand& Command, EDAAdminRole Role, TConstArrayView<FDAAdminCommandRule> Rules)
{
	bool bDisabled = false;
	const EDAAdminRole MinRole = ResolveMinRole(Command, Rules, bDisabled);
	return !bDisabled && Role >= MinRole;
}

FDAAdminResult FDAAdminRegistry::Execute(const FString& Line, FDAAdminContext& Context, TConstArrayView<FDAAdminCommandRule> Rules) const
{
	const FDAAdminArgs All = FDAAdminArgs::Parse(Line);
	if (All.Num() == 0)
	{
		return FDAAdminResult::Fail(TEXT("Type \"da help\" for the list of commands."));
	}

	const FString& Name = All.Tokens[0];
	const FDAAdminCommand* Command = Find(FName(*Name));
	const bool bStaff = Context.Role >= EDAAdminRole::Moderator;

	if (!Command)
	{
		return FDAAdminResult::Fail(FString::Printf(TEXT("Unknown command \"%s\". Type \"da help\"."), *Name));
	}

	bool bDisabled = false;
	const EDAAdminRole MinRole = ResolveMinRole(*Command, Rules, bDisabled);
	if (bDisabled || Context.Role < MinRole)
	{
		if (!bStaff)
		{
			// Same wording as an unknown command, so ordinary players learn nothing.
			return FDAAdminResult::Fail(FString::Printf(TEXT("Unknown command \"%s\". Type \"da help\"."), *Name));
		}
		return bDisabled
			? FDAAdminResult::Fail(FString::Printf(TEXT("\"%s\" is switched off in Project Settings > DarkAge Admin."), *Command->Name.ToString()))
			: FDAAdminResult::Fail(FString::Printf(TEXT("\"%s\" needs %s or higher (you are %s)."),
				*Command->Name.ToString(), *DAAdmin::RoleName(MinRole), *DAAdmin::RoleName(Context.Role)));
	}

	if (Command->bNeedsCaller && !Context.Caller)
	{
		return FDAAdminResult::Fail(FString::Printf(TEXT("\"%s\" needs a player; it cannot run from the server console."), *Command->Name.ToString()));
	}

	Context.Args = All.WithoutFirst();
	Context.Line = Line;
	return Command->Handler(Context);
}

// ---- Helpers ----

FString DAAdmin::RoleName(EDAAdminRole Role)
{
	switch (Role)
	{
	case EDAAdminRole::None:       return TEXT("Player");
	case EDAAdminRole::Moderator:  return TEXT("Moderator");
	case EDAAdminRole::GameMaster: return TEXT("Game Master");
	case EDAAdminRole::Developer:  return TEXT("Developer");
	case EDAAdminRole::Owner:      return TEXT("Owner");
	}
	return TEXT("Unknown");
}

bool DAAdmin::ParseRole(const FString& Text, EDAAdminRole& OutRole)
{
	const FString T = Text.ToLower();
	if (T == TEXT("none") || T == TEXT("player") || T == TEXT("0")) { OutRole = EDAAdminRole::None; return true; }
	if (T == TEXT("mod") || T == TEXT("moderator") || T == TEXT("1")) { OutRole = EDAAdminRole::Moderator; return true; }
	if (T == TEXT("gm") || T == TEXT("gamemaster") || T == TEXT("2")) { OutRole = EDAAdminRole::GameMaster; return true; }
	if (T == TEXT("dev") || T == TEXT("developer") || T == TEXT("3")) { OutRole = EDAAdminRole::Developer; return true; }
	if (T == TEXT("owner") || T == TEXT("4")) { OutRole = EDAAdminRole::Owner; return true; }
	return false;
}

bool DAAdmin::ParseCoins(const FString& Text, int64& OutPence)
{
	FString T = Text.TrimStartAndEnd().ToLower();
	if (T.IsEmpty())
	{
		return false;
	}

	// A lone number is pence.
	bool bAllDigits = true;
	for (const TCHAR Ch : T)
	{
		bAllDigits &= FChar::IsDigit(Ch);
	}
	if (bAllDigits)
	{
		if (T.Len() > 16)
		{
			return false;
		}
		const int64 Value = FCString::Atoi64(*T);
		if (Value > AdminMaxCoins)
		{
			return false;
		}
		OutPence = Value;
		return true;
	}

	// Otherwise number+unit pairs, spaces optional: "3l 4s 2d", "3l4s", "5s".
	int64 Total = 0;
	int32 i = 0;
	bool bAny = false;
	while (i < T.Len())
	{
		if (FChar::IsWhitespace(T[i]))
		{
			++i;
			continue;
		}
		const int32 NumStart = i;
		while (i < T.Len() && FChar::IsDigit(T[i]))
		{
			++i;
		}
		const int32 NumLen = i - NumStart;
		if (NumLen == 0 || NumLen > 16 || i >= T.Len())
		{
			return false;
		}
		const int64 Value = FCString::Atoi64(*T.Mid(NumStart, NumLen));
		int64 PerUnit = 0;
		switch (T[i])
		{
		case TEXT('l'): PerUnit = 240; break;
		case TEXT('s'): PerUnit = 12; break;
		case TEXT('d'):
		case TEXT('p'): PerUnit = 1; break;
		default: return false;
		}
		++i;
		if (Value > AdminMaxCoins / PerUnit)
		{
			return false;
		}
		Total += Value * PerUnit;
		if (Total > AdminMaxCoins)
		{
			return false;
		}
		bAny = true;
	}
	if (!bAny)
	{
		return false;
	}
	OutPence = Total;
	return true;
}

bool DAAdmin::ParseDuration(const FString& Text, double& OutSeconds)
{
	const FString T = Text.TrimStartAndEnd().ToLower();
	if (T.IsEmpty())
	{
		return false;
	}
	if (T.IsNumeric())
	{
		const double Hours = FCString::Atod(*T);
		if (!FMath::IsFinite(Hours) || Hours <= 0.0)
		{
			return false;
		}
		OutSeconds = Hours * 3600.0;
		return true;
	}

	double Total = 0.0;
	int32 i = 0;
	bool bAny = false;
	while (i < T.Len())
	{
		if (FChar::IsWhitespace(T[i]))
		{
			++i;
			continue;
		}
		const int32 NumStart = i;
		while (i < T.Len() && (FChar::IsDigit(T[i]) || T[i] == TEXT('.')))
		{
			++i;
		}
		if (i == NumStart || i >= T.Len())
		{
			return false;
		}
		const double Value = FCString::Atod(*T.Mid(NumStart, i - NumStart));
		double PerUnit = 0.0;
		switch (T[i])
		{
		case TEXT('s'): PerUnit = 1.0; break;
		case TEXT('m'): PerUnit = 60.0; break;
		case TEXT('h'): PerUnit = 3600.0; break;
		case TEXT('d'): PerUnit = 86400.0; break;
		default: return false;
		}
		++i;
		Total += Value * PerUnit;
		bAny = true;
	}
	// Ten world years is plenty for testing; anything bigger is a typo.
	if (!bAny || !FMath::IsFinite(Total) || Total <= 0.0 || Total > 86400.0 * 3650.0)
	{
		return false;
	}
	OutSeconds = Total;
	return true;
}

bool DAAdmin::ParseHour(const FString& Text, double& OutHour)
{
	const FString T = Text.TrimStartAndEnd();
	FString HourPart = T;
	FString MinutePart;
	double Hour = 0.0;
	if (T.Split(TEXT(":"), &HourPart, &MinutePart))
	{
		if (!HourPart.IsNumeric() || !MinutePart.IsNumeric() || HourPart.Contains(TEXT(".")) || MinutePart.Contains(TEXT(".")))
		{
			return false;
		}
		const double Minutes = FCString::Atod(*MinutePart);
		if (Minutes < 0.0 || Minutes >= 60.0)
		{
			return false;
		}
		Hour = FCString::Atod(*HourPart) + Minutes / 60.0;
	}
	else
	{
		if (!T.IsNumeric())
		{
			return false;
		}
		Hour = FCString::Atod(*T);
	}
	if (!FMath::IsFinite(Hour) || Hour < 0.0 || Hour >= 24.0)
	{
		return false;
	}
	OutHour = Hour;
	return true;
}

FString DAAdmin::SanitizeName(const FString& Text)
{
	FString Out;
	for (const TCHAR Ch : Text)
	{
		if (FChar::IsAlnum(Ch) || Ch == TEXT('-') || Ch == TEXT('_'))
		{
			Out.AppendChar(Ch);
		}
		if (Out.Len() >= 48)
		{
			break;
		}
	}
	return Out;
}

FVector DAAdmin::SnapToGrid(const FVector& Location, double Grid)
{
	if (Grid <= 0.0)
	{
		return Location;
	}
	return FVector(FMath::RoundToDouble(Location.X / Grid) * Grid, FMath::RoundToDouble(Location.Y / Grid) * Grid,
		FMath::RoundToDouble(Location.Z / Grid) * Grid);
}

double DAAdmin::SnapAngle(double Degrees, double Step)
{
	double Out = Step > 0.0 ? FMath::RoundToDouble(Degrees / Step) * Step : Degrees;
	Out = FMath::Fmod(Out, 360.0);
	if (Out > 180.0)
	{
		Out -= 360.0;
	}
	else if (Out <= -180.0)
	{
		Out += 360.0;
	}
	return Out;
}
