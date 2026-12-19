// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAdminTypes.h"

class APlayerController;
class UDAAdminComponent;
class UWorld;

/**
 * The words of one typed command line. Double quotes group words ("give iron_ingot 5 \"Old Tom\"").
 * Parsing is pure so it can be unit-tested without a world.
 */
struct DAADMIN_API FDAAdminArgs
{
	TArray<FString> Tokens;

	/** Splits a line into words. Quotes are removed; an unclosed quote runs to the end of the line. */
	static FDAAdminArgs Parse(const FString& Line);

	int32 Num() const { return Tokens.Num(); }
	bool IsValidIndex(int32 Index) const { return Tokens.IsValidIndex(Index); }

	/** The word at Index, or empty if there is none. */
	FString Get(int32 Index) const { return Tokens.IsValidIndex(Index) ? Tokens[Index] : FString(); }

	/** Every word from Index on, joined with single spaces (for free-text reasons). */
	FString Rest(int32 Index) const;

	/** Words after the first (the command name). */
	FDAAdminArgs WithoutFirst() const;

	bool GetInt(int32 Index, int64& Out) const;
	bool GetFloat(int32 Index, double& Out) const;

	/** "on/off", "true/false", "1/0", "yes/no". False (and Out unchanged) when the word is missing or not one of these. */
	bool GetBool(int32 Index, bool& Out) const;
};

/** What a command reports back to the person who typed it. */
struct DAADMIN_API FDAAdminResult
{
	bool bOk = true;
	FString Message;

	static FDAAdminResult Ok(FString InMessage) { return FDAAdminResult{true, MoveTemp(InMessage)}; }
	static FDAAdminResult Fail(FString InMessage) { return FDAAdminResult{false, MoveTemp(InMessage)}; }
};

/** Everything a command handler may use. Built on the server for each command. */
struct DAADMIN_API FDAAdminContext
{
	UWorld* World = nullptr;

	/** The admin's controller. Null when the line came from the dedicated server's own console. */
	APlayerController* Caller = nullptr;

	/** The caller's admin component. Null with Caller. */
	UDAAdminComponent* CallerAdmin = nullptr;

	/** The caller's role at the moment the command runs. The server console counts as Owner. */
	EDAAdminRole Role = EDAAdminRole::None;

	/** Arguments after the command name. */
	FDAAdminArgs Args;

	/** The whole line as typed, for the audit log. */
	FString Line;
};

using FDAAdminHandler = TFunction<FDAAdminResult(FDAAdminContext&)>;

/** One command. Other modules can register their own (quests, simulation, encounters) through FDAAdminRegistry. */
struct DAADMIN_API FDAAdminCommand
{
	/** Main name, lower case, as typed after "da" ("tp"). */
	FName Name;

	/** Other names that run the same command ("teleport"). */
	TArray<FName> Aliases;

	/** Argument summary shown by help ("<x> <y> <z> | <player>"). */
	FString Usage;

	/** One line on what it does. */
	FString Help;

	/** Group for help listings and, later, panel tabs ("Movement", "Players", "Items"). */
	FName Category;

	/** Lowest role allowed by default. Project Settings > DarkAge Admin > Command Rules can change it. */
	EDAAdminRole DefaultMinRole = EDAAdminRole::Developer;

	/** Needs the caller to have a player (not the server console). */
	bool bNeedsCaller = false;

	FDAAdminHandler Handler;
};

/**
 * All known admin commands, and the permission check that every command goes through.
 * The registry itself never touches the world, so permissions can be unit-tested.
 */
class DAADMIN_API FDAAdminRegistry
{
public:
	static FDAAdminRegistry& Get();

	/** Adds or replaces a command (matched by Name). */
	void Register(FDAAdminCommand Command);
	void Unregister(FName Name);
	void Reset();

	/** By main name or alias, case-insensitive. */
	const FDAAdminCommand* Find(FName NameOrAlias) const;

	/** Every command, sorted by category then name. */
	TArray<const FDAAdminCommand*> GetAll() const;

	/** The lowest role for Command once designer rules are applied. bOutDisabled is set when a rule switches it off. */
	static EDAAdminRole ResolveMinRole(const FDAAdminCommand& Command, TConstArrayView<FDAAdminCommandRule> Rules, bool& bOutDisabled);

	/** Whether Role may run Command under Rules. */
	static bool IsAllowed(const FDAAdminCommand& Command, EDAAdminRole Role, TConstArrayView<FDAAdminCommandRule> Rules);

	/**
	 * Parses Line, finds the command, checks the role and runs it. Context.Args and Context.Line are filled here.
	 * Unknown commands and refused commands are reported the same way to callers below Moderator, so ordinary
	 * players cannot probe which commands exist.
	 */
	FDAAdminResult Execute(const FString& Line, FDAAdminContext& Context, TConstArrayView<FDAAdminCommandRule> Rules) const;

private:
	TArray<FDAAdminCommand> Commands;
};

namespace DAAdmin
{
	DAADMIN_API FString RoleName(EDAAdminRole Role);

	/** "mod", "moderator", "gm", "dev", "owner", "none", or a number 0-4. */
	DAADMIN_API bool ParseRole(const FString& Text, EDAAdminRole& OutRole);

	/**
	 * Coin typed by an admin: a lone number is pence; otherwise parts like "3l 4s 2d" or "5s" (l/pound, s/shilling,
	 * d or p/pence; 12d = 1s, 20s = 1l). False on junk, negative or overflow past the purse cap.
	 */
	DAADMIN_API bool ParseCoins(const FString& Text, int64& OutPence);

	/** A length of world time: "90m", "6h", "2d", or a plain number of hours. Spaces allowed between parts ("1d 6h"). */
	DAADMIN_API bool ParseDuration(const FString& Text, double& OutSeconds);

	/** Time of day: "18", "6.5" or "18:30". 0 <= hour < 24. */
	DAADMIN_API bool ParseHour(const FString& Text, double& OutHour);

	/** A name safe to use as a file name and bookmark key: letters, digits, - and _ only, at most 48 characters. Empty if nothing is left. */
	DAADMIN_API FString SanitizeName(const FString& Text);

	/** Rounds each axis to the nearest multiple of Grid (no change when Grid <= 0). */
	DAADMIN_API FVector SnapToGrid(const FVector& Location, double Grid);

	/** Rounds an angle to the nearest multiple of Step and wraps it into (-180, 180] (no snapping when Step <= 0). */
	DAADMIN_API double SnapAngle(double Degrees, double Step);
}
