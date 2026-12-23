// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonLockout.h"
#include "Persistence/DASaveCodec.h"

#define LOCTEXT_NAMESPACE "DADungeonLockout"

namespace DADungeonLockoutPrivate
{
	/** What FDAPlayerKey::FromPlayerState gives a player without an online ID. The next session gives it to someone else. */
	bool IsSessionOnly(const FDAPlayerKey& Player)
	{
		return Player.Id.StartsWith(TEXT("Session:"), ESearchCase::CaseSensitive);
	}
}

double FDADungeonBossKill::SecondsLeft(const FDADungeonLockoutRules& Rules, const FDADungeonLockoutTime& Now) const
{
	if (!Rules.bLockout)
	{
		return 0.0;
	}
	// A clock that was set back must not make the wait longer than a whole lockout.
	const double RealLeft = FMath::Max(0.0, Rules.RealHours * 3600.0 - static_cast<double>(FMath::Max<int64>(0, Now.Real - Real)));
	if (Rules.Clock == EDADungeonLockoutClock::RealTime || World < 0 || Now.World < 0)
	{
		return RealLeft;
	}
	const double WorldLeft = FMath::Max(0.0, Rules.WorldDays * 86400.0 - static_cast<double>(FMath::Max<int64>(0, Now.World - World)));
	if (WorldLeft <= 0.0)
	{
		return 0.0;
	}
	if (Now.WorldPerReal <= 0.0)
	{
		// The world stands still, so nobody can say when. As if it ran at the speed of real time.
		return Rules.Clock == EDADungeonLockoutClock::WorldTime ? WorldLeft : RealLeft;
	}
	const double WorldLeftInReal = WorldLeft / Now.WorldPerReal;
	return Rules.Clock == EDADungeonLockoutClock::WorldTime ? WorldLeftInReal : FMath::Min(RealLeft, WorldLeftInReal);
}

void FDADungeonLockoutLedger::Add(const FDAPlayerKey& Player, FName DungeonId, const FDADungeonBossKill& Kill)
{
	if (!Player.IsValid() || DungeonId.IsNone())
	{
		return;
	}
	TMap<FName, FDADungeonBossKill>& Own = Kills.FindOrAdd(Player);
	const FDADungeonBossKill* Known = Own.Find(DungeonId);
	if (!Known || Known->Real < Kill.Real)
	{
		Own.Add(DungeonId, Kill);
	}
}

const FDADungeonBossKill* FDADungeonLockoutLedger::Find(const FDAPlayerKey& Player, FName DungeonId) const
{
	const TMap<FName, FDADungeonBossKill>* Own = Kills.Find(Player);
	return Own ? Own->Find(DungeonId) : nullptr;
}

int32 FDADungeonLockoutLedger::Clear(const FDAPlayerKey& Player, FName DungeonId)
{
	int32 Cleared = 0;
	for (auto It = Kills.CreateIterator(); It; ++It)
	{
		if (Player.IsValid() && It.Key() != Player)
		{
			continue;
		}
		if (DungeonId.IsNone())
		{
			Cleared += It.Value().Num();
			It.Value().Reset();
		}
		else
		{
			Cleared += It.Value().Remove(DungeonId);
		}
		if (It.Value().IsEmpty())
		{
			It.RemoveCurrent();
		}
	}
	return Cleared;
}

void FDADungeonLockoutLedger::Prune(const FDADungeonLockoutTime& Now, TFunctionRef<const FDADungeonLockoutRules&(FName)> RulesFor)
{
	for (auto Player = Kills.CreateIterator(); Player; ++Player)
	{
		for (auto Kill = Player.Value().CreateIterator(); Kill; ++Kill)
		{
			// Kept while lockouts are switched off, so switching them off for a moment loses nothing.
			const FDADungeonLockoutRules& Rules = RulesFor(Kill.Key());
			if (Rules.bLockout && Kill.Value().SecondsLeft(Rules, Now) <= 0.0)
			{
				Kill.RemoveCurrent();
			}
		}
		if (Player.Value().IsEmpty())
		{
			Player.RemoveCurrent();
		}
	}
}

void FDADungeonLockoutLedger::Write(TArray<uint8>& OutData) const
{
	int32 NumSaved = 0;
	for (const TPair<FDAPlayerKey, TMap<FName, FDADungeonBossKill>>& Player : Kills)
	{
		NumSaved += DADungeonLockoutPrivate::IsSessionOnly(Player.Key) ? 0 : 1;
	}
	FDASaveWriter Writer;
	Writer.WriteU32(static_cast<uint32>(NumSaved));
	for (const TPair<FDAPlayerKey, TMap<FName, FDADungeonBossKill>>& Player : Kills)
	{
		if (DADungeonLockoutPrivate::IsSessionOnly(Player.Key))
		{
			continue;
		}
		Writer.WriteString(Player.Key.Id);
		Writer.WriteU32(static_cast<uint32>(Player.Value.Num()));
		for (const TPair<FName, FDADungeonBossKill>& Kill : Player.Value)
		{
			Writer.WriteName(Kill.Key);
			Writer.WriteI64(Kill.Value.Real);
			Writer.WriteI64(Kill.Value.World);
		}
	}
	OutData = MoveTemp(Writer.GetBuffer());
}

bool FDADungeonLockoutLedger::Read(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	if (SavedVersion != SectionVersion)
	{
		OutError = FString::Printf(TEXT("dungeon lockouts: version %u is not %u"), SavedVersion, SectionVersion);
		return false;
	}
	FDASaveReader Reader(Data);
	TMap<FDAPlayerKey, TMap<FName, FDADungeonBossKill>> Loaded;
	int32 NumPlayers = 0;
	// A string or name is at least its 4-byte length.
	if (!Reader.ReadCount(NumPlayers, 4 + 4) || NumPlayers > MaxPlayers)
	{
		OutError = TEXT("dungeon lockouts: bad player count");
		return false;
	}
	for (int32 PlayerIndex = 0; PlayerIndex < NumPlayers; ++PlayerIndex)
	{
		FDAPlayerKey Player;
		int32 NumDungeons = 0;
		Reader.ReadString(Player.Id);
		if (!Reader.ReadCount(NumDungeons, 4 + 8 + 8) || NumDungeons > MaxDungeons || !Player.IsValid() || Loaded.Contains(Player))
		{
			OutError = FString::Printf(TEXT("dungeon lockouts: bad player %d"), PlayerIndex);
			return false;
		}
		TMap<FName, FDADungeonBossKill>& Own = Loaded.Add(Player);
		for (int32 Index = 0; Index < NumDungeons; ++Index)
		{
			FName DungeonId;
			FDADungeonBossKill Kill;
			Reader.ReadName(DungeonId);
			Reader.ReadI64(Kill.Real);
			Reader.ReadI64(Kill.World);
			if (Reader.HasFailed() || DungeonId.IsNone() || Kill.Real < 0 || Own.Contains(DungeonId))
			{
				OutError = FString::Printf(TEXT("dungeon lockouts: bad entry %d of player %d"), Index, PlayerIndex);
				return false;
			}
			Own.Add(DungeonId, Kill);
		}
	}
	if (!Reader.IsAtEnd())
	{
		OutError = TEXT("dungeon lockouts: trailing bytes");
		return false;
	}
	Kills = MoveTemp(Loaded);
	return true;
}

FText DADungeonLockout::DescribeTime(double Seconds)
{
	const int64 Minutes = FMath::Max<int64>(1, FMath::CeilToInt64(Seconds / 60.0));
	const int64 Hours = Minutes / 60;
	if (Hours >= 24)
	{
		return FText::Format(LOCTEXT("Days", "{0} d {1} h"), FText::AsNumber(Hours / 24), FText::AsNumber(Hours % 24));
	}
	return Hours > 0
		? FText::Format(LOCTEXT("Hours", "{0} h {1} min"), FText::AsNumber(Hours), FText::AsNumber(Minutes % 60))
		: FText::Format(LOCTEXT("Minutes", "{0} min"), FText::AsNumber(Minutes));
}

#undef LOCTEXT_NAMESPACE
