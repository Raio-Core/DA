// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Dungeon commands: who is locked out of a dungeon's boss (lockouts), and lifting that (clearlockout).

#include "DAAdminCommands.h"
#include "DAAdminExtraViews.h"
#include "Dungeon/DADungeonLockoutSubsystem.h"
#include "Dungeon/DADungeonSettings.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

namespace DAAdminDungeonsPrivate
{
	const FName CatDungeons(TEXT("World"));

	/** "me", an online player by exact or unique partial name, or "id:<net id>" for anyone. */
	bool FindKey(const FDAAdminContext& Ctx, const FString& Word, FDAPlayerKey& OutKey, FString& OutError)
	{
		if (Word.StartsWith(TEXT("id:"), ESearchCase::IgnoreCase))
		{
			OutKey = FDAPlayerKey(Word.Mid(3));
			OutError = TEXT("id: needs the player's net ID after it.");
			return OutKey.IsValid();
		}
		if (Word.Equals(TEXT("me"), ESearchCase::IgnoreCase))
		{
			OutKey = Ctx.Caller ? FDAPlayerKey::FromPlayerState(Ctx.Caller->PlayerState) : FDAPlayerKey();
			OutError = TEXT("Name a player; the server console is nobody.");
			return OutKey.IsValid();
		}
		const APlayerState* Partial = nullptr;
		int32 Matches = 0;
		if (const AGameStateBase* GameState = Ctx.World ? Ctx.World->GetGameState() : nullptr)
		{
			for (const APlayerState* Player : GameState->PlayerArray)
			{
				if (Player && Player->GetPlayerName().Equals(Word, ESearchCase::IgnoreCase))
				{
					OutKey = FDAPlayerKey::FromPlayerState(Player);
					return OutKey.IsValid();
				}
				if (Player && !Word.IsEmpty() && Player->GetPlayerName().Contains(Word, ESearchCase::IgnoreCase))
				{
					Partial = Player;
					++Matches;
				}
			}
		}
		if (Matches != 1)
		{
			OutError = Matches == 0
				? FString::Printf(TEXT("No player online called \"%s\". For someone offline use id:<net id>."), *Word)
				: FString::Printf(TEXT("\"%s\" matches %d players; type more of the name."), *Word, Matches);
			return false;
		}
		OutKey = FDAPlayerKey::FromPlayerState(Partial);
		return OutKey.IsValid();
	}

	FString NameOf(const UWorld* World, const FDAPlayerKey& Key)
	{
		if (const AGameStateBase* GameState = World ? World->GetGameState() : nullptr)
		{
			for (const APlayerState* Player : GameState->PlayerArray)
			{
				if (Player && FDAPlayerKey::FromPlayerState(Player) == Key)
				{
					return FString::Printf(TEXT("%s (id:%s)"), *Player->GetPlayerName(), *Key.Id);
				}
			}
		}
		return FString::Printf(TEXT("id:%s"), *Key.Id);
	}

	FDAAdminResult List(FDAAdminContext& Ctx)
	{
		const UDADungeonLockoutSubsystem* Lockouts = UDADungeonLockoutSubsystem::Get(Ctx.World);
		if (!Lockouts)
		{
			return FDAAdminResult::Fail(TEXT("Dungeons are not running here."));
		}
		FDAPlayerKey Only;
		FString Error;
		if (Ctx.Args.Num() > 0 && !FindKey(Ctx, Ctx.Args.Get(0), Only, Error))
		{
			return FDAAdminResult::Fail(Error);
		}
		TArray<FString> Lines;
		for (const TPair<FDAPlayerKey, TMap<FName, FDADungeonBossKill>>& Player : Lockouts->GetLedger().GetAll())
		{
			if (Only.IsValid() && Player.Key != Only)
			{
				continue;
			}
			for (const TPair<FName, FDADungeonBossKill>& Kill : Player.Value)
			{
				const double Left = Lockouts->GetSecondsLeft(Player.Key, Kill.Key);
				if (Left > 0.0)
				{
					Lines.Add(FString::Printf(TEXT("%s: %s, %s left"), *NameOf(Ctx.World, Player.Key), *Kill.Key.ToString(), *DADungeonLockout::DescribeTime(Left).ToString()));
				}
			}
		}
		return FDAAdminResult::Ok(Lines.IsEmpty() ? FString(TEXT("Nobody is locked out.")) : DAAdminExtraViews::JoinCapped(Lines));
	}

	FDAAdminResult Lift(FDAAdminContext& Ctx)
	{
		UDADungeonLockoutSubsystem* Lockouts = UDADungeonLockoutSubsystem::Get(Ctx.World);
		if (!Lockouts)
		{
			return FDAAdminResult::Fail(TEXT("Dungeons are not running here."));
		}
		if (!GetDefault<UDADungeonSettings>()->bAdminsMayClearLockouts)
		{
			return FDAAdminResult::Fail(TEXT("Switched off in Project Settings > DarkAge Dungeons > Admins May Clear Lockouts."));
		}
		const FString Who = Ctx.Args.Get(0);
		if (Who.IsEmpty())
		{
			return FDAAdminResult::Fail(TEXT("Usage: da clearlockout <me | player | id:netid | all> [dungeon id]"));
		}
		// An empty key means everyone, so only the word "all" may leave it empty.
		FDAPlayerKey Player;
		FString Error;
		if (!Who.Equals(TEXT("all"), ESearchCase::IgnoreCase) && !FindKey(Ctx, Who, Player, Error))
		{
			return FDAAdminResult::Fail(Error.IsEmpty() ? FString(TEXT("That player has no ID.")) : Error);
		}
		const FString Dungeon = Ctx.Args.Get(1);
		const int32 Lifted = Lockouts->Clear(Player, Dungeon.IsEmpty() ? FName() : FName(*Dungeon));
		return Lifted > 0 ? FDAAdminResult::Ok(FString::Printf(TEXT("%d lockout(s) lifted."), Lifted))
			: FDAAdminResult::Fail(TEXT("No such lockout. \"da lockouts\" lists them."));
	}
}

namespace DAAdminBuiltins
{
	void RegisterDungeons(FDAAdminRegistry& R)
	{
		using namespace DAAdminDungeonsPrivate;
		R.Register({TEXT("lockouts"), {}, TEXT("[me | player | id:netid]"),
			TEXT("Who is locked out of which dungeon's boss, and for how long."),
			CatDungeons, EDAAdminRole::Moderator, false, &List});
		R.Register({TEXT("clearlockout"), {TEXT("clearlockouts")}, TEXT("<me | player | id:netid | all> [dungeon id]"),
			TEXT("Lifts boss lockouts, for one dungeon or all of them."),
			CatDungeons, EDAAdminRole::GameMaster, false, &Lift});
	}
}
