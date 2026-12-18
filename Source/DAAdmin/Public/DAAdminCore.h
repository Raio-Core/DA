// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAdminTypes.h"
#include "Templates/Function.h"

class APlayerController;
class UWorld;

/**
 * The plain-C++ heart of the admin suite: who may do what, how a command line is read, rate limiting, the audit
 * trail and the command registry. No world, actor or UObject is needed here, so all of it is covered by automation
 * tests (DA.Admin.*). The UObject side (UDAAdminSubsystem, UDAAdminComponent) only feeds it inputs.
 */
namespace DAAdminLimits
{
	/** Longest command line the server will read. Longer lines are refused before parsing. */
	constexpr int32 MaxCommandLineLength = 512;
	/** Most words (command name included) in one command line. */
	constexpr int32 MaxTokens = 16;
	/** Most lines one reply sends to a client, and the longest line. Keeps a debug view from flooding the RPC. */
	constexpr int32 MaxReplyLines = 200;
	constexpr int32 MaxReplyLineLength = 300;
}

/** Everything the server knows about a player when deciding their role. */
struct DAADMIN_API FDAAdminRoleInputs
{
	/** Unique net ID as text. Empty when the player has none (never matches a grant). */
	FString PlayerId;
	/** This controller is the local player of a standalone game or of the listen server itself. */
	bool bIsLocalHost = false;
	/** The world is a Play In Editor world. */
	bool bIsEditorWorld = false;
	/** Role another admin granted this player for the current session only. */
	EDAAdminRole SessionGrant = EDAAdminRole::None;
};

/** The server's rules for handing out roles, read from UDAAdminSettings and the command line. */
struct DAADMIN_API FDAAdminRolePolicy
{
	/** False turns every role into None. False in Shipping whatever the settings say. */
	bool bAdminAllowed = true;
	TArray<FDAAdminGrant> Grants;
	/** IDs passed with -DAAdminIds=a,b on the server's command line. Each gets Developer. */
	TArray<FString> CommandLineIds;
	bool bGrantLocalHost = true;
	EDAAdminRole LocalHostRole = EDAAdminRole::Developer;
	bool bGrantEveryoneInEditor = true;
	EDAAdminRole EditorRole = EDAAdminRole::Developer;
};

struct DAADMIN_API FDAAdminPermissions
{
	/** True when Have is enough for something that needs Need. Need None means anyone. */
	static bool HasAtLeast(EDAAdminRole Have, EDAAdminRole Need) { return static_cast<uint8>(Have) >= static_cast<uint8>(Need); }

	/** The highest role any rule gives this player, or None when admin is not allowed. */
	static EDAAdminRole ResolveRole(const FDAAdminRoleInputs& Inputs, const FDAAdminRolePolicy& Policy);

	/**
	 * Whether Granter may set a session role. Never on yourself; only game masters and up grant; the target must be
	 * below the granter now, and the new role may not be above the granter's own.
	 */
	static bool CanGrant(EDAAdminRole Granter, EDAAdminRole TargetCurrent, EDAAdminRole NewRole, bool bTargetIsSelf);

	/**
	 * The role a command needs once a config override is applied. A command that changes the game never drops
	 * below Moderator and nothing drops below Observer, whatever the override says; an override of None keeps
	 * the default.
	 */
	static EDAAdminRole ApplyOverride(EDAAdminRole Default, EDAAdminRole Override, bool bMutates);

	static const TCHAR* RoleName(EDAAdminRole Role);
	static bool ParseRole(const FString& Text, EDAAdminRole& OutRole);
};

/** Reading command lines and their arguments. Strict: anything odd is refused rather than guessed at. */
struct DAADMIN_API FDAAdminCommandLine
{
	/**
	 * Splits a line into words. Spaces and tabs separate words; "double quotes" keep spaces inside one word.
	 * Refuses (returns false with a reason) an empty line, a line over the length limit, control characters,
	 * an unclosed quote and more than MaxTokens words. The first word is lower-cased (command names are not
	 * case-sensitive); the rest are kept as typed.
	 */
	static bool Tokenize(const FString& Line, TArray<FString>& OutTokens, FString& OutError);

	/** Whole number with an optional sign. No spaces, no exponent, no overflow. */
	static bool ParseInt64(const FString& Text, int64& OutValue);

	/** Decimal number with an optional sign and fraction. No exponent, nothing non-finite. */
	static bool ParseDouble(const FString& Text, double& OutValue);

	/** on/off/true/false/1/0/toggle. Empty or toggle flips Current. */
	static bool ParseToggle(const FString& Text, bool bCurrent, bool& bOutValue);

	/** ASCII lower case, for command names. */
	static FString ToLowerAscii(const FString& Text);

	/** Cuts a reply line to MaxReplyLineLength. */
	static FString ClampLine(const FString& Line);
};

/** Token bucket: Burst commands at once, refilled at PerSecond. One per player, on the server. */
struct DAADMIN_API FDAAdminRateLimiter
{
	/** True and uses one token when there is one. Now is any monotonic clock in seconds. */
	bool TryConsume(double Now, double PerSecond, double Burst);

	double Tokens = -1.0;
	double LastTime = 0.0;
};

/** The server's last few admin actions, newest last. Also written to the log by the subsystem. */
struct DAADMIN_API FDAAdminAuditLog
{
	explicit FDAAdminAuditLog(int32 InCapacity = 256) : Capacity(InCapacity > 0 ? InCapacity : 1) {}

	void Add(const FString& Entry);
	/** Up to Count newest entries, oldest of them first. */
	TArray<FString> GetLatest(int32 Count) const;
	int32 Num() const { return Entries.Num(); }

private:
	int32 Capacity;
	/** Ring buffer: Next is where the next entry goes once it is full. */
	TArray<FString> Entries;
	int32 Next = 0;
};

/** One command the server knows: its name, who may run it and how it is used. */
struct DAADMIN_API FDAAdminCommandSpec
{
	/** Lower case, no spaces. Typed after DA.Admin, or as DA.Admin.<Name> in the console. */
	FString Name;
	EDAAdminRole RequiredRole = EDAAdminRole::Developer;
	int32 MinArgs = 0;
	int32 MaxArgs = 0;
	FString Usage;
	FString Help;
	/** Changes the game (items, coin, positions, rules). Written to the audit log and never below Moderator. */
	bool bMutates = true;
	/** Read-only view that the watch command may repeat every second. */
	bool bWatchable = false;
};

enum class EDAAdminDispatchResult : uint8
{
	Ok,
	/** The command ran and said it could not do it (unknown item, no such player...). */
	Failed,
	BadLine,
	UnknownCommand,
	NotPermitted,
	BadArguments,
	RateLimited,
	/** Known command with no server handler bound (should not happen outside tests). */
	NotBound,
};

/** Who is running a command. Pointers are null in tests. */
struct DAADMIN_API FDAAdminInvocation
{
	APlayerController* Caller = nullptr;
	UWorld* World = nullptr;
	EDAAdminRole Role = EDAAdminRole::None;
	/** For the audit log: name and ID of the caller. */
	FString CallerLabel;
};

struct DAADMIN_API FDAAdminReply
{
	EDAAdminDispatchResult Result = EDAAdminDispatchResult::Ok;
	/** Name of the command that ran, lower case; empty when the line was refused before lookup. */
	FString Command;
	TArray<FString> Lines;

	bool Succeeded() const { return Result == EDAAdminDispatchResult::Ok; }
	void Add(const FString& Line);
};

/**
 * Command names, their rules and their server handlers. Dispatch does every check before a handler runs: the line
 * is well formed, the command exists, the caller's role is enough and the argument count fits. Handlers only ever
 * see a caller who passed those checks.
 */
class DAADMIN_API FDAAdminCommandRegistry
{
public:
	/** Return false (with a line saying why) when the command could not do what was asked. */
	using FHandler = TFunction<bool(const FDAAdminInvocation& Invocation, const TArray<FString>& Args, FDAAdminReply& Reply)>;

	/** Adds or replaces a command's rules. The name is lower-cased. */
	void AddSpec(const FDAAdminCommandSpec& Spec);

	/** Binds the server handler for a command added with AddSpec. False when no such command. */
	bool Bind(const FString& Name, FHandler Handler);

	const FDAAdminCommandSpec* Find(const FString& Name) const;
	bool IsBound(const FString& Name) const;

	/** Every command Role may run, sorted by name. */
	TArray<const FDAAdminCommandSpec*> ListFor(EDAAdminRole Role) const;

	FDAAdminReply Dispatch(const FDAAdminInvocation& Invocation, const FString& Line) const;

private:
	struct FEntry
	{
		FDAAdminCommandSpec Spec;
		FHandler Handler;
	};
	TArray<FEntry> Entries;

	const FEntry* FindEntry(const FString& LowerName) const;
};

/** Grid snapping for the building-block helpers. */
struct DAADMIN_API FDAAdminBuildMath
{
	/** Value rounded to the nearest multiple of Grid. Grid of 0 or less returns Value unchanged. */
	static double Snap(double Value, double Grid);

	/** Yaw in degrees rounded to the nearest Step, then wrapped to [0, 360). */
	static double SnapYaw(double YawDegrees, double StepDegrees);

	/** Block scale clamped so a typo cannot fill the level: each axis 0.1 to MaxScale. */
	static double ClampScale(double Scale, double MaxScale = 50.0);
};
