// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminCore.h"
#include "Algo/Sort.h"

namespace DAAdminCorePrivate
{
	bool IsSpace(TCHAR C) { return C == TEXT(' ') || C == TEXT('\t'); }
	bool IsDigit(TCHAR C) { return C >= TEXT('0') && C <= TEXT('9'); }
	TCHAR LowerAscii(TCHAR C) { return (C >= TEXT('A') && C <= TEXT('Z')) ? static_cast<TCHAR>(C - TEXT('A') + TEXT('a')) : C; }

	bool EqualsIgnoreCaseAscii(const FString& A, const FString& B)
	{
		if (A.Len() != B.Len())
		{
			return false;
		}
		for (int32 Index = 0; Index < A.Len(); ++Index)
		{
			if (LowerAscii(A[Index]) != LowerAscii(B[Index]))
			{
				return false;
			}
		}
		return true;
	}
}

// ---- Permissions ----

EDAAdminRole FDAAdminPermissions::ResolveRole(const FDAAdminRoleInputs& Inputs, const FDAAdminRolePolicy& Policy)
{
	if (!Policy.bAdminAllowed)
	{
		return EDAAdminRole::None;
	}
	EDAAdminRole Best = EDAAdminRole::None;
	auto Raise = [&Best](EDAAdminRole Candidate)
	{
		if (static_cast<uint8>(Candidate) > static_cast<uint8>(Best))
		{
			Best = Candidate;
		}
	};

	// An empty ID never matches anything: a player without a net ID cannot borrow an empty config entry.
	if (!Inputs.PlayerId.IsEmpty())
	{
		for (const FDAAdminGrant& Grant : Policy.Grants)
		{
			if (!Grant.PlayerId.IsEmpty() && Grant.PlayerId == Inputs.PlayerId)
			{
				Raise(Grant.Role);
			}
		}
		for (const FString& Id : Policy.CommandLineIds)
		{
			if (!Id.IsEmpty() && Id == Inputs.PlayerId)
			{
				Raise(EDAAdminRole::Developer);
			}
		}
	}
	if (Inputs.bIsLocalHost && Policy.bGrantLocalHost)
	{
		Raise(Policy.LocalHostRole);
	}
	if (Inputs.bIsEditorWorld && Policy.bGrantEveryoneInEditor)
	{
		Raise(Policy.EditorRole);
	}
	Raise(Inputs.SessionGrant);
	return Best;
}

bool FDAAdminPermissions::CanGrant(EDAAdminRole Granter, EDAAdminRole TargetCurrent, EDAAdminRole NewRole, bool bTargetIsSelf)
{
	if (bTargetIsSelf || !HasAtLeast(Granter, EDAAdminRole::GameMaster))
	{
		return false;
	}
	// Peers and seniors are out of reach, and nobody hands out more than they have.
	return static_cast<uint8>(TargetCurrent) < static_cast<uint8>(Granter) && HasAtLeast(Granter, NewRole);
}

EDAAdminRole FDAAdminPermissions::ApplyOverride(EDAAdminRole Default, EDAAdminRole Override, bool bMutates)
{
	if (Override == EDAAdminRole::None)
	{
		return Default;
	}
	const EDAAdminRole Floor = bMutates ? EDAAdminRole::Moderator : EDAAdminRole::Observer;
	return HasAtLeast(Override, Floor) ? Override : Floor;
}

const TCHAR* FDAAdminPermissions::RoleName(EDAAdminRole Role)
{
	switch (Role)
	{
	case EDAAdminRole::None: return TEXT("none");
	case EDAAdminRole::Observer: return TEXT("observer");
	case EDAAdminRole::Moderator: return TEXT("moderator");
	case EDAAdminRole::GameMaster: return TEXT("gamemaster");
	case EDAAdminRole::Developer: return TEXT("developer");
	}
	return TEXT("none");
}

bool FDAAdminPermissions::ParseRole(const FString& Text, EDAAdminRole& OutRole)
{
	const EDAAdminRole All[] = { EDAAdminRole::None, EDAAdminRole::Observer, EDAAdminRole::Moderator, EDAAdminRole::GameMaster, EDAAdminRole::Developer };
	for (const EDAAdminRole Role : All)
	{
		if (DAAdminCorePrivate::EqualsIgnoreCaseAscii(Text, FString(RoleName(Role))))
		{
			OutRole = Role;
			return true;
		}
	}
	if (DAAdminCorePrivate::EqualsIgnoreCaseAscii(Text, FString(TEXT("gm"))))
	{
		OutRole = EDAAdminRole::GameMaster;
		return true;
	}
	if (DAAdminCorePrivate::EqualsIgnoreCaseAscii(Text, FString(TEXT("dev"))))
	{
		OutRole = EDAAdminRole::Developer;
		return true;
	}
	return false;
}

// ---- Command lines ----

bool FDAAdminCommandLine::Tokenize(const FString& Line, TArray<FString>& OutTokens, FString& OutError)
{
	using namespace DAAdminCorePrivate;
	OutTokens.Reset();
	if (Line.Len() > DAAdminLimits::MaxCommandLineLength)
	{
		OutError = FString::Printf(TEXT("Command line is longer than %d characters."), DAAdminLimits::MaxCommandLineLength);
		return false;
	}

	FString Current;
	bool bInWord = false;
	bool bInQuotes = false;
	for (int32 Index = 0; Index < Line.Len(); ++Index)
	{
		const TCHAR C = Line[Index];
		if ((static_cast<uint32>(C) < 32u && C != TEXT('\t')) || static_cast<uint32>(C) == 127u)
		{
			OutError = TEXT("Command line has a control character.");
			OutTokens.Reset();
			return false;
		}
		if (C == TEXT('"'))
		{
			bInQuotes = !bInQuotes;
			bInWord = true;
			continue;
		}
		if (IsSpace(C) && !bInQuotes)
		{
			if (bInWord)
			{
				OutTokens.Add(Current);
				Current = FString();
				bInWord = false;
			}
			continue;
		}
		Current.AppendChar(C);
		bInWord = true;
	}
	if (bInQuotes)
	{
		OutError = TEXT("Command line has an unclosed quote.");
		OutTokens.Reset();
		return false;
	}
	if (bInWord)
	{
		OutTokens.Add(Current);
	}
	if (OutTokens.Num() == 0)
	{
		OutError = TEXT("Empty command.");
		return false;
	}
	if (OutTokens.Num() > DAAdminLimits::MaxTokens)
	{
		OutError = FString::Printf(TEXT("Too many words (most is %d)."), DAAdminLimits::MaxTokens);
		OutTokens.Reset();
		return false;
	}
	OutTokens[0] = ToLowerAscii(OutTokens[0]);
	return true;
}

bool FDAAdminCommandLine::ParseInt64(const FString& Text, int64& OutValue)
{
	using namespace DAAdminCorePrivate;
	if (Text.IsEmpty() || Text.Len() > 20)
	{
		return false;
	}
	int32 Index = 0;
	bool bNegative = false;
	if (Text[0] == TEXT('-') || Text[0] == TEXT('+'))
	{
		bNegative = Text[0] == TEXT('-');
		Index = 1;
	}
	if (Index >= Text.Len())
	{
		return false;
	}
	// Accumulate as a negative number: its range is one larger, so the most negative int64 still parses.
	constexpr int64 MinValue = (-9223372036854775807LL - 1);
	int64 Value = 0;
	for (; Index < Text.Len(); ++Index)
	{
		const TCHAR C = Text[Index];
		if (!IsDigit(C))
		{
			return false;
		}
		const int64 Digit = static_cast<int64>(C - TEXT('0'));
		if (Value < (MinValue + Digit) / 10)
		{
			return false;
		}
		Value = Value * 10 - Digit;
	}
	if (!bNegative)
	{
		if (Value == MinValue)
		{
			return false;
		}
		Value = -Value;
	}
	OutValue = Value;
	return true;
}

bool FDAAdminCommandLine::ParseDouble(const FString& Text, double& OutValue)
{
	using namespace DAAdminCorePrivate;
	if (Text.IsEmpty() || Text.Len() > 32)
	{
		return false;
	}
	int32 Index = 0;
	double Sign = 1.0;
	if (Text[0] == TEXT('-') || Text[0] == TEXT('+'))
	{
		Sign = Text[0] == TEXT('-') ? -1.0 : 1.0;
		Index = 1;
	}
	double Whole = 0.0;
	double Fraction = 0.0;
	double Scale = 1.0;
	int32 Digits = 0;
	bool bSeenPoint = false;
	for (; Index < Text.Len(); ++Index)
	{
		const TCHAR C = Text[Index];
		if (C == TEXT('.'))
		{
			if (bSeenPoint)
			{
				return false;
			}
			bSeenPoint = true;
			continue;
		}
		if (!IsDigit(C))
		{
			return false;
		}
		++Digits;
		const double Digit = static_cast<double>(C - TEXT('0'));
		if (bSeenPoint)
		{
			Scale /= 10.0;
			Fraction += Digit * Scale;
		}
		else
		{
			Whole = Whole * 10.0 + Digit;
		}
	}
	if (Digits == 0 || Whole > 1.0e15)
	{
		return false;
	}
	OutValue = Sign * (Whole + Fraction);
	return true;
}

bool FDAAdminCommandLine::ParseToggle(const FString& Text, bool bCurrent, bool& bOutValue)
{
	using namespace DAAdminCorePrivate;
	if (Text.IsEmpty() || EqualsIgnoreCaseAscii(Text, FString(TEXT("toggle"))))
	{
		bOutValue = !bCurrent;
		return true;
	}
	if (EqualsIgnoreCaseAscii(Text, FString(TEXT("on"))) || EqualsIgnoreCaseAscii(Text, FString(TEXT("true"))) || Text == FString(TEXT("1")))
	{
		bOutValue = true;
		return true;
	}
	if (EqualsIgnoreCaseAscii(Text, FString(TEXT("off"))) || EqualsIgnoreCaseAscii(Text, FString(TEXT("false"))) || Text == FString(TEXT("0")))
	{
		bOutValue = false;
		return true;
	}
	return false;
}

FString FDAAdminCommandLine::ToLowerAscii(const FString& Text)
{
	FString Out;
	for (int32 Index = 0; Index < Text.Len(); ++Index)
	{
		Out.AppendChar(DAAdminCorePrivate::LowerAscii(Text[Index]));
	}
	return Out;
}

FString FDAAdminCommandLine::ClampLine(const FString& Line)
{
	if (Line.Len() <= DAAdminLimits::MaxReplyLineLength)
	{
		return Line;
	}
	return Line.Left(DAAdminLimits::MaxReplyLineLength - 3) + FString(TEXT("..."));
}

// ---- Rate limit ----

bool FDAAdminRateLimiter::TryConsume(double Now, double PerSecond, double Burst)
{
	const double Cap = Burst > 1.0 ? Burst : 1.0;
	if (Tokens < 0.0)
	{
		Tokens = Cap;
		LastTime = Now;
	}
	const double Elapsed = Now > LastTime ? Now - LastTime : 0.0;
	LastTime = Now > LastTime ? Now : LastTime;
	Tokens = Tokens + Elapsed * (PerSecond > 0.0 ? PerSecond : 0.0);
	if (Tokens > Cap)
	{
		Tokens = Cap;
	}
	if (Tokens < 1.0)
	{
		return false;
	}
	Tokens -= 1.0;
	return true;
}

// ---- Audit ----

void FDAAdminAuditLog::Add(const FString& Entry)
{
	if (Entries.Num() < Capacity)
	{
		Entries.Add(Entry);
		return;
	}
	Entries[Next] = Entry;
	Next = (Next + 1) % Capacity;
}

TArray<FString> FDAAdminAuditLog::GetLatest(int32 Count) const
{
	TArray<FString> Out;
	const int32 Total = Entries.Num();
	const int32 Wanted = Count < Total ? (Count > 0 ? Count : 0) : Total;
	// Oldest entry sits at Next once the buffer is full, at 0 before.
	const int32 Oldest = Total < Capacity ? 0 : Next;
	for (int32 Step = Total - Wanted; Step < Total; ++Step)
	{
		Out.Add(Entries[(Oldest + Step) % Total]);
	}
	return Out;
}

// ---- Registry ----

void FDAAdminReply::Add(const FString& Line)
{
	if (Lines.Num() < DAAdminLimits::MaxReplyLines)
	{
		Lines.Add(FDAAdminCommandLine::ClampLine(Line));
	}
	else if (Lines.Num() == DAAdminLimits::MaxReplyLines)
	{
		Lines.Add(FString(TEXT("(more lines cut)")));
	}
}

void FDAAdminCommandRegistry::AddSpec(const FDAAdminCommandSpec& Spec)
{
	FDAAdminCommandSpec Stored = Spec;
	Stored.Name = FDAAdminCommandLine::ToLowerAscii(Spec.Name);
	for (FEntry& Entry : Entries)
	{
		if (Entry.Spec.Name == Stored.Name)
		{
			Entry.Spec = Stored;
			return;
		}
	}
	FEntry Entry;
	Entry.Spec = Stored;
	Entries.Add(Entry);
}

bool FDAAdminCommandRegistry::Bind(const FString& Name, FHandler Handler)
{
	const FString Lower = FDAAdminCommandLine::ToLowerAscii(Name);
	for (FEntry& Entry : Entries)
	{
		if (Entry.Spec.Name == Lower)
		{
			Entry.Handler = MoveTemp(Handler);
			return true;
		}
	}
	return false;
}

const FDAAdminCommandRegistry::FEntry* FDAAdminCommandRegistry::FindEntry(const FString& LowerName) const
{
	for (const FEntry& Entry : Entries)
	{
		if (Entry.Spec.Name == LowerName)
		{
			return &Entry;
		}
	}
	return nullptr;
}

const FDAAdminCommandSpec* FDAAdminCommandRegistry::Find(const FString& Name) const
{
	const FEntry* Entry = FindEntry(FDAAdminCommandLine::ToLowerAscii(Name));
	return Entry ? &Entry->Spec : nullptr;
}

bool FDAAdminCommandRegistry::IsBound(const FString& Name) const
{
	const FEntry* Entry = FindEntry(FDAAdminCommandLine::ToLowerAscii(Name));
	return Entry && static_cast<bool>(Entry->Handler);
}

TArray<const FDAAdminCommandSpec*> FDAAdminCommandRegistry::ListFor(EDAAdminRole Role) const
{
	TArray<const FDAAdminCommandSpec*> Out;
	for (const FEntry& Entry : Entries)
	{
		if (FDAAdminPermissions::HasAtLeast(Role, Entry.Spec.RequiredRole))
		{
			Out.Add(&Entry.Spec);
		}
	}
	Algo::Sort(Out, [](const FDAAdminCommandSpec* A, const FDAAdminCommandSpec* B) { return A->Name < B->Name; });
	return Out;
}

FDAAdminReply FDAAdminCommandRegistry::Dispatch(const FDAAdminInvocation& Invocation, const FString& Line) const
{
	FDAAdminReply Reply;
	TArray<FString> Tokens;
	FString Error;
	if (!FDAAdminCommandLine::Tokenize(Line, Tokens, Error))
	{
		Reply.Result = EDAAdminDispatchResult::BadLine;
		Reply.Add(Error);
		return Reply;
	}

	const FEntry* Entry = FindEntry(Tokens[0]);
	if (!Entry)
	{
		Reply.Result = EDAAdminDispatchResult::UnknownCommand;
		Reply.Add(FString::Printf(TEXT("Unknown command '%s'. Try: help"), *Tokens[0]));
		return Reply;
	}
	Reply.Command = Entry->Spec.Name;

	// The role check comes before anything else about the command, so a player without the role learns nothing
	// from argument errors.
	if (!FDAAdminPermissions::HasAtLeast(Invocation.Role, Entry->Spec.RequiredRole))
	{
		Reply.Result = EDAAdminDispatchResult::NotPermitted;
		Reply.Add(FString::Printf(TEXT("'%s' needs the %s role."), *Entry->Spec.Name, FDAAdminPermissions::RoleName(Entry->Spec.RequiredRole)));
		return Reply;
	}

	TArray<FString> Args;
	for (int32 Index = 1; Index < Tokens.Num(); ++Index)
	{
		Args.Add(Tokens[Index]);
	}
	if (Args.Num() < Entry->Spec.MinArgs || Args.Num() > Entry->Spec.MaxArgs)
	{
		Reply.Result = EDAAdminDispatchResult::BadArguments;
		Reply.Add(FString::Printf(TEXT("Usage: %s"), *Entry->Spec.Usage));
		return Reply;
	}
	if (!Entry->Handler)
	{
		Reply.Result = EDAAdminDispatchResult::NotBound;
		Reply.Add(FString::Printf(TEXT("'%s' is not available on this server."), *Entry->Spec.Name));
		return Reply;
	}

	Reply.Result = Entry->Handler(Invocation, Args, Reply) ? EDAAdminDispatchResult::Ok : EDAAdminDispatchResult::Failed;
	return Reply;
}

// ---- Building ----

double FDAAdminBuildMath::Snap(double Value, double Grid)
{
	if (!(Grid > 0.0))
	{
		return Value;
	}
	const double Steps = Value / Grid;
	// Round half away from zero without std:: so the result matches on every platform.
	const double Rounded = Steps >= 0.0 ? static_cast<double>(static_cast<int64>(Steps + 0.5)) : -static_cast<double>(static_cast<int64>(-Steps + 0.5));
	return Rounded * Grid;
}

double FDAAdminBuildMath::SnapYaw(double YawDegrees, double StepDegrees)
{
	double Snapped = StepDegrees > 0.0 ? Snap(YawDegrees, StepDegrees) : YawDegrees;
	const double Turns = static_cast<double>(static_cast<int64>(Snapped / 360.0));
	Snapped -= Turns * 360.0;
	if (Snapped < 0.0)
	{
		Snapped += 360.0;
	}
	if (Snapped >= 360.0)
	{
		Snapped -= 360.0;
	}
	return Snapped;
}

double FDAAdminBuildMath::ClampScale(double Scale, double MaxScale)
{
	const double Max = MaxScale > 0.1 ? MaxScale : 0.1;
	if (!(Scale >= 0.1))
	{
		return 0.1;
	}
	return Scale > Max ? Max : Scale;
}
