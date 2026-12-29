// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Items/DAItemTypes.h"
#include "DAHireRules.generated.h"

/** What a hireling was hired to do. */
UENUM(BlueprintType)
enum class EDAHireTask : uint8
{
	/** Fells and quarries for the employer: raw materials pile up each world day for the employer to collect. */
	Labour,
	/** Fights at the employer's side: counts for the employer's side in any battle they join (see DABattle). */
	Guard,
};

UENUM(BlueprintType)
enum class EDAHireResult : uint8
{
	Ok,
	UnknownNpc,
	NotAlive,
	/** Their calling does not do that task, or they are not a working NPC at all. */
	NotForHire,
	AlreadyHired,
	TooManyHirelings,
	/** They hold a grudge against the employer and will not work for them. */
	Refused,
	CannotAfford,
	OutOfRange,
	BadTerms,
	UnknownContract,
	NothingToCollect,
	NoRoom,
	TooFrequent,
	Disabled,
};

/** What one calling charges and can do. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAHireRoleTerms
{
	GENERATED_BODY()

	/** A role from DANpcArchetypePresets (Carpenter, Smith, Tanner, Cook, Soldier, Labourer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire")
	FName Role;

	/** Coin per world day before the wealth premium. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire", meta = (ClampMin = "1"))
	int64 DailyWage = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire")
	bool bCanLabour = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire")
	bool bCanGuard = false;

	/** Raw materials one world day of labour yields. Taken from the land like a gather node, never from an NPC stock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire")
	TArray<FDAItemAmount> LabourYieldPerDay;
};

/**
 * Hireling rules. A contract is wage x days, paid up front out of the employer's wallet into the NPC's own purse, so
 * wages are the main road player coin takes into the NPC economy. The NPC accepts at their asking wage unless they
 * hold a grudge against the employer (they remember the employer killing, beating or robbing someone).
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAHireRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire")
	TArray<FDAHireRoleTerms> Roles;

	/** A wealthy NPC asks more: this fraction extra per 100 coin they hold, up to MaxWealthPremium. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire", meta = (ClampMin = "0"))
	float WealthPremiumPer100Coins = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire", meta = (ClampMin = "0"))
	float MaxWealthPremium = 1.f;

	/**
	 * No longer used: every employer pays the same asking wage, so players can't team up to hire through whoever an NPC
	 * likes best. Kept so saved settings still load. Kindness still counts: a grudge refuses, and shops talk more freely.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire|Deprecated", meta = (ClampMin = "0", ClampMax = "0.9"))
	float HelpedDiscount = 0.f;

	/** Memories of harm by the employer at or above this confidence are a grudge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire", meta = (ClampMin = "0", ClampMax = "1"))
	float GrudgeMinConfidence = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire", meta = (ClampMin = "1"))
	int32 MinDays = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire", meta = (ClampMin = "1"))
	int32 MaxDays = 14;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire", meta = (ClampMin = "1"))
	int32 MaxHirelingsPerPlayer = 3;

	/** The employer must be this close (2D) to the NPC's home to strike the deal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire", meta = (ClampMin = "0", Units = "cm"))
	float HireRangeCm = 2500.f;

	/** Labour not collected stops piling up after this many days' worth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hire", meta = (ClampMin = "1"))
	int32 MaxStoredLabourDays = 3;

	const FDAHireRoleTerms* FindRole(FName Role) const;

	/** Labourer 8/day (5 logs, 5 stone), Cook 12, Tanner 14, Carpenter 14, Smith 20, Soldier 18 (guards, also labours). */
	static FDAHireRules MakeDefault();
};

/** One hireling's contract. Server only; clients see FDAHireView. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAHireContract
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	int64 ContractId = 0;

	/** Employer's stable player key (their online ID, as saving and the market use; see DALivelihoodKeys). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	FName EmployerKey;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	FDANpcId Npc;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	FName Role;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	EDAHireTask Task = EDAHireTask::Labour;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	int64 DailyWage = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	int32 Days = 0;

	/** Sim seconds (world time). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	double StartSimTime = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	double EndSimTime = 0.0;

	/** Labour has been counted up to here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	double LabourAccountedSimTime = 0.0;

	/** Labour waiting to be collected. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hire")
	TArray<FDAItemAmount> Owed;

	bool IsActive(double NowSimTime) const { return ContractId > 0 && NowSimTime < EndSimTime; }
	int32 CountOwed() const;
};

/** What the employer's client sees of a contract. Text only; carries no authority. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAHireView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Hire")
	int64 ContractId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Hire")
	FDANpcId Npc;

	UPROPERTY(BlueprintReadOnly, Category = "Hire")
	FText NpcTitle;

	UPROPERTY(BlueprintReadOnly, Category = "Hire")
	EDAHireTask Task = EDAHireTask::Labour;

	UPROPERTY(BlueprintReadOnly, Category = "Hire")
	int64 DailyWage = 0;

	/** World hours left on the contract. */
	UPROPERTY(BlueprintReadOnly, Category = "Hire")
	float HoursLeft = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Hire")
	int32 OwedItemCount = 0;
};

/** Pure hire rules, for the subsystem and tests. */
struct DALIVELIHOODS_API FDAHireLogic
{
	static constexpr double SimSecondsPerDay = 86400.0;

	/** True if the NPC remembers Employer killing, assaulting or robbing anyone, with at least MinConfidence. */
	static bool HoldsGrudge(const FDANpcRecord& Npc, const FDAPersonRef& Employer, float MinConfidence);

	/** True if the NPC remembers Employer helping someone. */
	static bool WasHelpedBy(const FDANpcRecord& Npc, const FDAPersonRef& Employer);

	/** Coin per day this NPC asks of this employer. */
	static int64 AskingDailyWage(const FDAHireRules& Rules, const FDAHireRoleTerms& Terms, int64 NpcCoins);

	/** Whether Npc will take Task for Employer at all. Does not look at money, range or existing contracts. */
	static EDAHireResult Judge(const FDAHireRules& Rules, const FDANpcRecord& Npc, FName Role, EDAHireTask Task, const FDAPersonRef& Employer);

	/** Counts whole world days worked since the last accrual into Contract.Owed, up to MaxStoredLabourDays of yield. Returns days added. */
	static int32 AccrueLabour(FDAHireContract& Contract, const FDAHireRoleTerms& Terms, double NowSimTime, int32 MaxStoredLabourDays);
};
