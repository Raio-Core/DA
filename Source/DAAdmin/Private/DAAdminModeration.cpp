// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Moderation: bans, mutes and the list of saved roles. Everything here is saved in Saved/DAAdmin/Moderation.json
// on the server by UDAAdminSubsystem, so it survives restarts. These commands stay in Shipping (locked by role).
//
// Players are named by their in-game name while online. For someone who is offline, type "id:<their net ID>"
// (shown by "da players", "da bans" and the audit log).

#include "DAAdmin.h"
#include "DAAdminCommands.h"
#include "DAAdminComponent.h"
#include "DAAdminSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

namespace DAAdminBuiltins
{
	namespace Moderation
	{
		static const FName CatModeration(TEXT("Moderation"));

		struct FTarget
		{
			FString Id;
			FString Name;
			APlayerController* Controller = nullptr;
		};

		static FString CallerName(const FDAAdminContext& Ctx)
		{
			return Ctx.Caller ? UDAAdminSubsystem::GetPlayerName(Ctx.Caller) : FString(TEXT("server console"));
		}

		/** An online player by exact or unique partial name, or "id:<net id>" for anyone (online or not). */
		static bool ResolveTarget(const FDAAdminContext& Ctx, const FString& Word, FTarget& Out, FString& OutError)
		{
			if (Word.IsEmpty())
			{
				OutError = TEXT("Name a player, or id:<net id> for someone offline.");
				return false;
			}
			if (Word.StartsWith(TEXT("id:"), ESearchCase::IgnoreCase))
			{
				Out.Id = Word.Mid(3);
				Out.Name = Out.Id;
				if (Out.Id.IsEmpty())
				{
					OutError = TEXT("id: needs the player's net ID after it.");
					return false;
				}
			}
			const AGameStateBase* GameState = Ctx.World ? Ctx.World->GetGameState() : nullptr;
			int32 PartialCount = 0;
			APlayerController* Partial = nullptr;
			if (GameState)
			{
				for (APlayerState* PS : GameState->PlayerArray)
				{
					APlayerController* PC = PS ? PS->GetPlayerController() : nullptr;
					if (!PC)
					{
						continue;
					}
					if (!Out.Id.IsEmpty())
					{
						if (UDAAdminSubsystem::GetPlayerId(PC) == Out.Id)
						{
							Out.Controller = PC;
							Out.Name = PS->GetPlayerName();
							return true;
						}
						continue;
					}
					if (PS->GetPlayerName().Equals(Word, ESearchCase::IgnoreCase))
					{
						Partial = PC;
						PartialCount = 1;
						break;
					}
					if (PS->GetPlayerName().Contains(Word, ESearchCase::IgnoreCase))
					{
						Partial = PC;
						++PartialCount;
					}
				}
			}
			if (!Out.Id.IsEmpty())
			{
				return true; // offline ID
			}
			if (PartialCount != 1)
			{
				OutError = PartialCount == 0
					? FString::Printf(TEXT("No player online called \"%s\". For someone offline use id:<net id>."), *Word)
					: FString::Printf(TEXT("\"%s\" matches %d players; type more of the name."), *Word, PartialCount);
				return false;
			}
			Out.Controller = Partial;
			Out.Id = UDAAdminSubsystem::GetPlayerId(Partial);
			Out.Name = UDAAdminSubsystem::GetPlayerName(Partial);
			return true;
		}

		/** Staff can only sanction online players below their own role (Owner and the server console can sanction anyone). */
		static bool CanSanction(const FDAAdminContext& Ctx, const FTarget& Target, FString& OutError)
		{
			if (Target.Controller && Target.Controller == Ctx.Caller)
			{
				OutError = TEXT("You cannot do that to yourself.");
				return false;
			}
			if (Ctx.Role == EDAAdminRole::Owner || !Target.Controller)
			{
				return true;
			}
			const UDAAdminComponent* Admin = UDAAdminComponent::FindFor(Target.Controller);
			const EDAAdminRole TargetRole = Admin ? Admin->GetRole() : EDAAdminRole::None;
			if (TargetRole >= Ctx.Role)
			{
				OutError = FString::Printf(TEXT("%s is %s; you cannot do that to them."), *Target.Name, *DAAdmin::RoleName(TargetRole));
				return false;
			}
			return true;
		}

		/** "perm"/"permanent"/"forever" = FDateTime(0); otherwise a duration like 30m, 2h, 7d. */
		static bool ParseUntil(const FString& Word, FDateTime& OutUntil, FString& OutText)
		{
			if (Word.Equals(TEXT("perm"), ESearchCase::IgnoreCase) || Word.Equals(TEXT("permanent"), ESearchCase::IgnoreCase)
				|| Word.Equals(TEXT("forever"), ESearchCase::IgnoreCase))
			{
				OutUntil = FDateTime(0);
				OutText = TEXT("permanently");
				return true;
			}
			double Seconds = 0.0;
			if (!DAAdmin::ParseDuration(Word, Seconds) || Seconds <= 0.0)
			{
				return false;
			}
			OutUntil = FDateTime::UtcNow() + FTimespan::FromSeconds(Seconds);
			OutText = TEXT("for ") + Word;
			return true;
		}

		static FDAAdminResult Sanction(FDAAdminContext& Ctx, bool bBan)
		{
			UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
			if (!Admin)
			{
				return FDAAdminResult::Fail(TEXT("Admin subsystem missing."));
			}
			FTarget Target;
			FString Error;
			if (!ResolveTarget(Ctx, Ctx.Args.Get(0), Target, Error) || !CanSanction(Ctx, Target, Error))
			{
				return FDAAdminResult::Fail(Error);
			}
			// Without a platform ID the record can't match them again: a ban would never stop them rejoining, and it
			// would kick everyone else who has no ID either.
			if (Target.Id.IsEmpty())
			{
				return FDAAdminResult::Fail(FString::Printf(TEXT("%s has no platform ID, so a %s can't be saved. Use da kick instead."),
					*Target.Name, bBan ? TEXT("ban") : TEXT("mute")));
			}
			FDateTime Until;
			FString UntilText;
			if (!ParseUntil(Ctx.Args.Get(1), Until, UntilText))
			{
				return FDAAdminResult::Fail(TEXT("Give a length like 30m, 2h, 7d, or perm."));
			}
			const FString Reason = Ctx.Args.Num() > 2 ? Ctx.Args.Rest(2) : FString();
			if (bBan)
			{
				Admin->Ban(Target.Id, Target.Name, Reason, CallerName(Ctx), Until);
			}
			else
			{
				Admin->Mute(Target.Id, Target.Name, Reason, CallerName(Ctx), Until);
			}
			return FDAAdminResult::Ok(FString::Printf(TEXT("%s %s %s%s%s"), bBan ? TEXT("Banned") : TEXT("Muted"), *Target.Name,
				*UntilText, Reason.IsEmpty() ? TEXT("") : TEXT(": "), *Reason));
		}

		static FDAAdminResult ListLines(const TArray<FString>& Lines, const TCHAR* Empty, const TCHAR* Header)
		{
			if (Lines.IsEmpty())
			{
				return FDAAdminResult::Ok(Empty);
			}
			return FDAAdminResult::Ok(FString::Printf(TEXT("%s (%d):\n%s"), Header, Lines.Num(), *FString::Join(Lines, TEXT("\n"))));
		}
	}

	void RegisterModeration(FDAAdminRegistry& R)
	{
		using namespace Moderation;

		R.Register({TEXT("ban"), {}, TEXT("<player|id:netid> <30m|2h|7d|perm> [reason]"),
			TEXT("Bans a player (kicks them if online). Saved across restarts. Offline players by id:<net id>."),
			CatModeration, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx) { return Sanction(Ctx, /*bBan*/ true); }});

		R.Register({TEXT("unban"), {}, TEXT("<name|netid>"),
			TEXT("Lifts a ban by the banned name or net ID."), CatModeration, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
				FString Word = Ctx.Args.Rest(0);
				Word.RemoveFromStart(TEXT("id:"));
				if (!Admin || Word.IsEmpty())
				{
					return FDAAdminResult::Fail(TEXT("Usage: da unban <name|netid>"));
				}
				return Admin->Unban(Word) ? FDAAdminResult::Ok(FString::Printf(TEXT("Unbanned %s."), *Word))
					: FDAAdminResult::Fail(FString::Printf(TEXT("No ban for %s. See da bans."), *Word));
			}});

		R.Register({TEXT("bans"), {}, TEXT(""), TEXT("Lists bans that have not run out."), CatModeration, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
				return Admin ? ListLines(Admin->DescribeSanctions(true), TEXT("No bans."), TEXT("Bans"))
					: FDAAdminResult::Fail(TEXT("Admin subsystem missing."));
			}});

		R.Register({TEXT("mute"), {}, TEXT("<player|id:netid> <30m|2h|7d|perm> [reason]"),
			TEXT("Mutes a player: their chat lines are refused until it runs out. Saved across restarts."),
			CatModeration, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx) { return Sanction(Ctx, /*bBan*/ false); }});

		R.Register({TEXT("unmute"), {}, TEXT("<name|netid>"),
			TEXT("Lifts a mute by name or net ID."), CatModeration, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
				FString Word = Ctx.Args.Rest(0);
				Word.RemoveFromStart(TEXT("id:"));
				if (!Admin || Word.IsEmpty())
				{
					return FDAAdminResult::Fail(TEXT("Usage: da unmute <name|netid>"));
				}
				return Admin->Unmute(Word) ? FDAAdminResult::Ok(FString::Printf(TEXT("Unmuted %s."), *Word))
					: FDAAdminResult::Fail(FString::Printf(TEXT("No mute for %s. See da mutes."), *Word));
			}});

		R.Register({TEXT("mutes"), {}, TEXT(""), TEXT("Lists mutes that have not run out."), CatModeration, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
				return Admin ? ListLines(Admin->DescribeSanctions(false), TEXT("No mutes."), TEXT("Mutes"))
					: FDAAdminResult::Fail(TEXT("Admin subsystem missing."));
			}});

		R.Register({TEXT("roles"), {}, TEXT(""), TEXT("Lists roles given in game with da role (saved across restarts)."),
			CatModeration, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
				return Admin ? ListLines(Admin->DescribeSavedRoles(), TEXT("No saved roles. Settings Grants are not listed here."), TEXT("Saved roles"))
					: FDAAdminResult::Fail(TEXT("Admin subsystem missing."));
			}});
	}
}
