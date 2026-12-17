// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Hire/DAHireRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAHireSubsystem.generated.h"

class ADAPlayerState;
class AGameModeBase;
class APlayerController;
class UDAHireComponent;

/**
 * Server-side hireling contracts. Pays wages from the employer's wallet into the NPC's purse, piles up labour each
 * world day, ends contracts when they run out or the hireling dies, and keeps each employer's view current.
 *
 * Not saved yet: contracts end with the server (see Docs/TDD/12-Livelihoods.md).
 */
UCLASS()
class DALIVELIHOODS_API UDAHireSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAHireSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	EDAHireResult Quote(ADAPlayerState& Employer, FDANpcId Npc, EDAHireTask Task, int64& OutDailyWage) const;
	EDAHireResult Hire(ADAPlayerState& Employer, FDANpcId Npc, EDAHireTask Task, int32 Days, int64& OutContractId);
	EDAHireResult Collect(ADAPlayerState& Employer, int64 ContractId);
	EDAHireResult Dismiss(ADAPlayerState& Employer, int64 ContractId);

	/** Living hirelings on a guard contract for EmployerId right now: battles count them on the employer's side. */
	TArray<FDANpcId> GetActiveGuards(int64 EmployerId) const;

	bool IsHired(FDANpcId Npc) const;
	const TArray<FDAHireContract>& GetContracts() const { return Contracts; }

	/** One pass: deaths, labour, expiry, views. Runs on a timer; public for tests and debug. */
	void Tick();

private:
	static FDAPersonRef EmployerRef(const ADAPlayerState& Employer);
	FDAHireContract* FindContract(int64 EmployerId, int64 ContractId);
	void RefreshView(int64 EmployerId);
	UDAHireComponent* EnsureComponent(APlayerController* Controller);
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);

	TArray<FDAHireContract> Contracts;
	int64 NextContractId = 1;
	FTimerHandle TickTimer;
	FDelegateHandle PostLoginHandle;
};
