// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAInfamyTypes.h"
#include "Templates/Function.h"
#include "DADungeonLockout.generated.h"

/** What a boss lockout is measured in. */
UENUM(BlueprintType)
enum class EDADungeonLockoutClock : uint8
{
	/** Over as soon as RealHours or WorldDays have passed. */
	WhicheverFirst,
	/** RealHours only. Also runs while the server is down. */
	RealTime,
	/** WorldDays only. Stands still while the world clock does. */
	WorldTime,
};

/** What happens when a party with a locked-out member opens a dungeon. */
UENUM(BlueprintType)
enum class EDADungeonLockoutEffect : uint8
{
	/** They may go in, but the boss and its retinue are not there. */
	BossStaysAway,
	/** The gate does not open for them. */
	GateStaysShut,
};

/** How long a party waits before it can fight a dungeon's boss again. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonLockoutRules
{
	GENERATED_BODY()

	/** Off = the boss can be fought again as soon as the party comes back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lockout")
	bool bLockout = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lockout", meta = (EditCondition = "bLockout"))
	EDADungeonLockoutClock Clock = EDADungeonLockoutClock::WhicheverFirst;

	/** Real hours since the boss died. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lockout", meta = (EditCondition = "bLockout && Clock != EDADungeonLockoutClock::WorldTime", ClampMin = "0", Units = "h"))
	float RealHours = 20.f;

	/** In-game days since the boss died. 7 = one in-game week. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lockout", meta = (EditCondition = "bLockout && Clock != EDADungeonLockoutClock::RealTime", ClampMin = "0", Units = "days"))
	float WorldDays = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lockout", meta = (EditCondition = "bLockout"))
	EDADungeonLockoutEffect Effect = EDADungeonLockoutEffect::BossStaysAway;

	/**
	 * On = everyone who went in with the party is locked out, even if they had left or lay dead outside when the boss fell.
	 * Off = only those inside at that moment, and anyone who comes in afterwards.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lockout", meta = (EditCondition = "bLockout"))
	bool bLockThoseWhoLeft = true;
};

/** Other lockout rules for some dungeons. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonLockoutOverride
{
	GENERATED_BODY()

	/** The Dungeon Id of the gates this is for. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lockout")
	FName DungeonId;

	/** Used whole: nothing is taken from the usual rules. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lockout", meta = (ShowOnlyInnerProperties))
	FDADungeonLockoutRules Rules;
};

/** Now, on both clocks. */
struct DAENCOUNTERS_API FDADungeonLockoutTime
{
	/** Unix time, UTC. */
	int64 Real = 0;
	/** World seconds since the world began; negative when there is no world clock. */
	int64 World = -1;
	/** World seconds per real second. 0 = the world stands still. */
	double WorldPerReal = 0.0;
};

/** When a player's party killed a dungeon's boss. The rules are applied when it is read, so changing them counts at once. */
struct DAENCOUNTERS_API FDADungeonBossKill
{
	int64 Real = 0;
	int64 World = -1;

	/** Real seconds until the boss is back under these rules, 0 when it is. Without a world clock only real time counts. Pure. */
	double SecondsLeft(const FDADungeonLockoutRules& Rules, const FDADungeonLockoutTime& Now) const;
};

/**
 * Who has killed which boss and when. Kept per player rather than per party: parties are not saved and can be formed anew in a
 * moment, so a party is locked out while any member who comes along is.
 */
struct DAENCOUNTERS_API FDADungeonLockoutLedger
{
	static constexpr uint32 SectionVersion = 1;
	/** More than this in one list is damaged data. */
	static constexpr int32 MaxPlayers = 1000000;
	static constexpr int32 MaxDungeons = 4096;

	/** Remembers the later of this kill and one already known. */
	void Add(const FDAPlayerKey& Player, FName DungeonId, const FDADungeonBossKill& Kill);

	const FDADungeonBossKill* Find(const FDAPlayerKey& Player, FName DungeonId) const;

	/** An empty Player = everyone, None = every dungeon. Returns how many kills were forgotten. */
	int32 Clear(const FDAPlayerKey& Player, FName DungeonId);

	/** Forgets kills that no longer lock anyone out. */
	void Prune(const FDADungeonLockoutTime& Now, TFunctionRef<const FDADungeonLockoutRules&(FName)> RulesFor);

	const TMap<FDAPlayerKey, TMap<FName, FDADungeonBossKill>>& GetAll() const { return Kills; }

	/** Version 1: u32 players, then per player: string key, u32 dungeons, then per dungeon: name id, i64 real, i64 world. */
	void Write(TArray<uint8>& OutData) const;
	/** False (with a reason, and nothing changed) for another version or damaged data. */
	bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);

private:
	TMap<FDAPlayerKey, TMap<FName, FDADungeonBossKill>> Kills;
};

namespace DADungeonLockout
{
	/** "2 d 4 h", "3 h 20 min", "5 min". Rounded up to the minute. */
	DAENCOUNTERS_API FText DescribeTime(double Seconds);
}
