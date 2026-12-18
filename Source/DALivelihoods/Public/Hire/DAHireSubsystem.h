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
 * Saved in the world checkpoint (section DAHireContracts) for employers with a stable online ID.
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

	/** Living hirelings on a guard contract for EmployerKey right now: battles count them on the employer's side. */
	TArray<FDANpcId> GetActiveGuards(FName EmployerKey) const;

	bool IsHired(FDANpcId Npc) const;
	const TArray<FDAHireContract>& GetContracts() const { return Contracts; }

	/** One pass: deaths, labour, expiry, views. Runs on a timer; public for tests and debug. */
	void Tick();

private:
	/** The employer as NPC memory knows them (their lasting person number). */
	FDAPersonRef EmployerRef(const ADAPlayerState& Employer) const;
	FDAHireContract* FindContract(FName EmployerKey, int64 ContractId);
	void RefreshView(FName EmployerKey);
	bool ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);
	UDAHireComponent* EnsureComponent(APlayerController* Controller);
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);

	TArray<FDAHireContract> Contracts;
	int64 NextContractId = 1;
	FTimerHandle TickTimer;
	FDelegateHandle PostLoginHandle;
};
