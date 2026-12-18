// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Hire/DAHireComponent.h"
#include "DALivelihoodSettings.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Hire/DAHireSubsystem.h"
#include "Net/UnrealNetwork.h"

UDAHireComponent::UDAHireComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UDAHireComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDAHireComponent, Hirelings, COND_OwnerOnly);
}

void UDAHireComponent::RequestQuote(FDANpcId Npc, EDAHireTask Task) { Server_Quote(Npc, Task); }
void UDAHireComponent::RequestHire(FDANpcId Npc, EDAHireTask Task, int32 Days) { Server_Hire(Npc, Task, Days); }
void UDAHireComponent::RequestCollect(int64 ContractId) { Server_Collect(ContractId); }
void UDAHireComponent::RequestDismiss(int64 ContractId) { Server_Dismiss(ContractId); }

bool UDAHireComponent::PassRateLimit()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (Now - LastRequestTime < GetDefault<UDALivelihoodSettings>()->HireRequestInterval)
	{
		return false;
	}
	LastRequestTime = Now;
	return true;
}

void UDAHireComponent::Server_Quote_Implementation(FDANpcId Npc, EDAHireTask Task)
{
	int64 Wage = 0;
	EDAHireResult Result = EDAHireResult::TooFrequent;
	ADAPlayerState* Employer = Cast<ADAPlayerState>(GetOwner());
	UDAHireSubsystem* Hire = UDAHireSubsystem::Get(this);
	if (!Employer || !Hire)
	{
		Result = EDAHireResult::Disabled;
	}
	else if (PassRateLimit())
	{
		Result = Hire->Quote(*Employer, Npc, Task, Wage);
	}
	Client_Quote(Npc, Wage, Result);
}

void UDAHireComponent::Server_Hire_Implementation(FDANpcId Npc, EDAHireTask Task, int32 Days)
{
	int64 ContractId = 0;
	EDAHireResult Result = EDAHireResult::TooFrequent;
	ADAPlayerState* Employer = Cast<ADAPlayerState>(GetOwner());
	UDAHireSubsystem* Hire = UDAHireSubsystem::Get(this);
	if (!Employer || !Hire)
	{
		Result = EDAHireResult::Disabled;
	}
	else if (PassRateLimit())
	{
		Result = Hire->Hire(*Employer, Npc, Task, Days, ContractId);
	}
	Client_Result(ContractId, Result);
}

void UDAHireComponent::Server_Collect_Implementation(int64 ContractId)
{
	EDAHireResult Result = EDAHireResult::TooFrequent;
	ADAPlayerState* Employer = Cast<ADAPlayerState>(GetOwner());
	UDAHireSubsystem* Hire = UDAHireSubsystem::Get(this);
	if (!Employer || !Hire)
	{
		Result = EDAHireResult::Disabled;
	}
	else if (PassRateLimit())
	{
		Result = Hire->Collect(*Employer, ContractId);
	}
	Client_Result(ContractId, Result);
}

void UDAHireComponent::Server_Dismiss_Implementation(int64 ContractId)
{
	EDAHireResult Result = EDAHireResult::TooFrequent;
	ADAPlayerState* Employer = Cast<ADAPlayerState>(GetOwner());
	UDAHireSubsystem* Hire = UDAHireSubsystem::Get(this);
	if (!Employer || !Hire)
	{
		Result = EDAHireResult::Disabled;
	}
	else if (PassRateLimit())
	{
		Result = Hire->Dismiss(*Employer, ContractId);
	}
	Client_Result(ContractId, Result);
}

void UDAHireComponent::Client_Quote_Implementation(FDANpcId Npc, int64 DailyWage, EDAHireResult Result)
{
	OnQuoteReceived.Broadcast(Npc, DailyWage, Result);
}

void UDAHireComponent::Client_Result_Implementation(int64 ContractId, EDAHireResult Result)
{
	OnHireResult.Broadcast(ContractId, Result);
}

void UDAHireComponent::SetView(TArray<FDAHireView>&& NewView)
{
	Hirelings = MoveTemp(NewView);
	OnHirelingsChanged.Broadcast(); // Listen-server host; remote owners get OnRep.
}

void UDAHireComponent::OnRep_Hirelings()
{
	OnHirelingsChanged.Broadcast();
}
