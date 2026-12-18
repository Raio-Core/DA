// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Hire/DAHireRules.h"
#include "DAHireComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnHirelingsChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDAOnHireQuote, FDANpcId, Npc, int64, DailyWage, EDAHireResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnHireResult, int64, ContractId, EDAHireResult, Result);

/**
 * A player's hirelings. Created on each player state by UDAHireSubsystem at login. Requests carry an NPC or contract
 * ID, a task and a number of days; the server sets the price from the NPC's own state and moves the coin and items.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DALIVELIHOODS_API UDAHireComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAHireComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Ask what Npc would charge for Task. Answer through OnQuoteReceived. */
	UFUNCTION(BlueprintCallable, Category = "Hire")
	void RequestQuote(FDANpcId Npc, EDAHireTask Task);

	/** Hire Npc for Task for Days world days at their asking wage, paid now. Answer through OnHireResult. */
	UFUNCTION(BlueprintCallable, Category = "Hire")
	void RequestHire(FDANpcId Npc, EDAHireTask Task, int32 Days);

	/** Take the labour a hireling has piled up. */
	UFUNCTION(BlueprintCallable, Category = "Hire")
	void RequestCollect(int64 ContractId);

	/** Let a hireling go early. Wages are not refunded; uncollected labour is lost. */
	UFUNCTION(BlueprintCallable, Category = "Hire")
	void RequestDismiss(int64 ContractId);

	UFUNCTION(BlueprintPure, Category = "Hire")
	const TArray<FDAHireView>& GetHirelings() const { return Hirelings; }

	UPROPERTY(BlueprintAssignable, Category = "Hire")
	FDAOnHirelingsChanged OnHirelingsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hire")
	FDAOnHireQuote OnQuoteReceived;

	UPROPERTY(BlueprintAssignable, Category = "Hire")
	FDAOnHireResult OnHireResult;

	// ---- Server only ----
	void SetView(TArray<FDAHireView>&& NewView);
	void SendQuote(FDANpcId Npc, int64 DailyWage, EDAHireResult Result) { Client_Quote(Npc, DailyWage, Result); }
	void SendResult(int64 ContractId, EDAHireResult Result) { Client_Result(ContractId, Result); }

private:
	bool PassRateLimit();

	UFUNCTION(Server, Reliable)
	void Server_Quote(FDANpcId Npc, EDAHireTask Task);

	UFUNCTION(Server, Reliable)
	void Server_Hire(FDANpcId Npc, EDAHireTask Task, int32 Days);

	UFUNCTION(Server, Reliable)
	void Server_Collect(int64 ContractId);

	UFUNCTION(Server, Reliable)
	void Server_Dismiss(int64 ContractId);

	UFUNCTION(Client, Reliable)
	void Client_Quote(FDANpcId Npc, int64 DailyWage, EDAHireResult Result);

	UFUNCTION(Client, Reliable)
	void Client_Result(int64 ContractId, EDAHireResult Result);

	UFUNCTION()
	void OnRep_Hirelings();

	UPROPERTY(ReplicatedUsing = OnRep_Hirelings)
	TArray<FDAHireView> Hirelings;

	double LastRequestTime = -1000.0;
};
