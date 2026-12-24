// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DABellLogic.generated.h"

/** What sets a bell ringing. */
UENUM(BlueprintType)
enum class EDABellTrigger : uint8
{
	/** Once a day at Hour. */
	AtHour,
	/** On every hour from FirstHour to LastHour. */
	EveryHour,
	/** When the sun climbs past SunDegrees. */
	SunRises,
	/** When the sun sinks past SunDegrees. */
	SunSets,
	/** When a player comes within ArrivalRadius who has not heard this bell from there yet. */
	PlayerArrives,
};

/** One reason a bell rings, and what happens in the town when it does. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDABellToll
{
	GENERATED_BODY()

	/** Names the toll for RingToll and the DA.Bell.Ring console command. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toll")
	FName TollId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toll")
	bool bEnabled = true;

	// ---- When ----

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When")
	EDABellTrigger Trigger = EDABellTrigger::AtHour;

	/** World hour, 0-24. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When", meta = (ClampMin = "0.0", ClampMax = "24.0", Units = "Hours", EditCondition = "Trigger == EDABellTrigger::AtHour", EditConditionHides))
	float Hour = 12.f;

	/** The first hour that rings. After LastHour = through the night. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When", meta = (ClampMin = "0", ClampMax = "23", EditCondition = "Trigger == EDABellTrigger::EveryHour", EditConditionHides))
	int32 FirstHour = 7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When", meta = (ClampMin = "0", ClampMax = "23", EditCondition = "Trigger == EDABellTrigger::EveryHour", EditConditionHides))
	int32 LastHour = 20;

	/** Height of the sun: 0 = on the horizon, -6 = first light. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When", meta = (ClampMin = "-18.0", ClampMax = "30.0", Units = "deg", EditCondition = "Trigger == EDABellTrigger::SunRises || Trigger == EDABellTrigger::SunSets", EditConditionHides))
	float SunDegrees = 0.f;

	/** 1 = every day, 7 = one day in seven. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When", meta = (ClampMin = "1", EditCondition = "Trigger != EDABellTrigger::PlayerArrives", EditConditionHides))
	int32 EveryDays = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "Trigger == EDABellTrigger::PlayerArrives", EditConditionHides))
	float ArrivalRadius = 4500.f;

	/** Only for players still on the first-hour guide. Off = for everyone, once per visit to the server. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When", meta = (EditCondition = "Trigger == EDABellTrigger::PlayerArrives", EditConditionHides))
	bool bNewPlayersOnly = true;

	/** Real seconds before another arrival can ring it, so a busy town is not one long peal. Those who wait get theirs after. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When", meta = (ClampMin = "0.0", Units = "s", EditCondition = "Trigger == EDABellTrigger::PlayerArrives", EditConditionHides))
	float ArrivalCooldownSeconds = 300.f;

	/** Rings only while at least this many living townsfolk are free to answer (or simply live here, with bGather off). 0 = always. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "When", meta = (ClampMin = "0"))
	int32 MinTownsfolk = 1;

	// ---- The peal ----

	/** Strike the hour, 1 to 12, instead of Strikes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Peal")
	bool bStrikeTheHour = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Peal", meta = (ClampMin = "1", ClampMax = "50", EditCondition = "!bStrikeTheHour"))
	int32 Strikes = 3;

	/** Real seconds from strike to strike. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Peal", meta = (ClampMin = "0.5", Units = "s"))
	float StrikeInterval = 4.f;

	// ---- The town ----

	/** People walk to the bell and stand around it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town")
	bool bGather = true;

	/** Real seconds from the first strike until people go back to what they were doing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (ClampMin = "0.0", Units = "s", EditCondition = "bGather"))
	float GatherSeconds = 90.f;

	/** The share of those free to come who do. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bGather"))
	float GatherShare = 1.f;

	/** People at work leave it to come. Their work goes on in the simulation either way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (EditCondition = "bGather"))
	bool bCallFromWork = false;

	/** People resting at home get up to come. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (EditCondition = "bGather"))
	bool bCallFromHome = false;

	/** Real seconds the incense burns, from the first strike. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (ClampMin = "0.0", Units = "s"))
	float IncenseSeconds = 0.f;

	/** A line on the screen of players within NoticeRadius. Empty = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town")
	FText Notice;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (ClampMin = "0.0", Units = "cm"))
	float NoticeRadius = 6000.f;
};

/** The sky's clock at one look. */
struct DALIVELIHOODS_API FDABellMoment
{
	/** World hours since the calendar's first midnight. */
	double Hours = 0.0;
	float SunDegrees = 0.f;
};

/** When bells ring and how they swing. Pure, for tests. */
struct DALIVELIHOODS_API FDABellLogic
{
	/**
	 * True when Toll's hour or sun height was passed between two looks. If the clock jumped (an admin skipping time) and
	 * the moment is more than MaxLateHours past, it is missed rather than rung late. PlayerArrives is never due here.
	 */
	static bool IsDue(const FDABellToll& Toll, const FDABellMoment& Before, const FDABellMoment& Now, double MaxLateHours);

	/** Strikes for a toll rung at Hours. */
	static int32 CountStrikes(const FDABellToll& Toll, double Hours);

	/** How many strikes have sounded Elapsed seconds into a peal. The first comes at the top of the first swing. */
	static int32 StrikesBy(double Elapsed, int32 Strikes, float Interval);

	/** Seconds from the start until the last strike has sounded. */
	static double RingSeconds(int32 Strikes, float Interval);

	/** The bell's angle, -MaxDegrees..MaxDegrees: at the top of a swing on every strike, then settling over SettleSeconds. */
	static float SwingDegrees(double Elapsed, int32 Strikes, float Interval, float MaxDegrees, float SettleSeconds);
};
