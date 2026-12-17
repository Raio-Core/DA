// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Boss/DABossCharacter.h"
#include "Animation/AnimMontage.h"
#include "Boss/DABossDefinition.h"
#include "Net/UnrealNetwork.h"

void ADABossCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADABossCharacter, Phase);
}

const UDABossDefinition* ADABossCharacter::GetBossDefinition() const
{
	return Cast<UDABossDefinition>(GetDefinition());
}

const FDABossPhase* ADABossCharacter::GetCurrentPhase() const
{
	const UDABossDefinition* Boss = GetBossDefinition();
	return Boss && Boss->Phases.IsValidIndex(Phase) ? &Boss->Phases[Phase] : nullptr;
}

void ADABossCharacter::GetAllowedAttackIndices(TArray<int32>& OutIndices) const
{
	if (const FDABossPhase* Current = GetCurrentPhase())
	{
		OutIndices = Current->AttackIndices;
	}
}

float ADABossCharacter::GetDamageMultiplier() const
{
	const FDABossPhase* Current = GetCurrentPhase();
	return Current ? Current->DamageMultiplier : 1.f;
}

float ADABossCharacter::GetCooldownMultiplier() const
{
	const FDABossPhase* Current = GetCurrentPhase();
	return Current ? Current->CooldownMultiplier : 1.f;
}

float ADABossCharacter::GetSpeedMultiplier() const
{
	const FDABossPhase* Current = GetCurrentPhase();
	return Current ? Current->SpeedMultiplier : 1.f;
}

bool ADABossCharacter::IsBusy() const
{
	return GetServerNow() < BusyUntil;
}

void ADABossCharacter::OnThink()
{
	const UDABossDefinition* Boss = GetBossDefinition();
	if (!Boss)
	{
		return;
	}
	const float Health = GetHealthFraction();

	// After a leash reset the boss is whole again, so the fight starts over from the first phase.
	if (Phase > 0 && GetBrain().GetState() == EDAEnemyBrainState::Idle && Health >= 0.999f)
	{
		Phase = 0;
		return;
	}

	// Forward only: healing never takes a boss back a phase mid-fight.
	const int32 Wanted = FDABossPhaseRules::PhaseForHealth(Boss->Phases, Health);
	if (Wanted > Phase)
	{
		Phase = Wanted;
		BusyUntil = GetServerNow() + Boss->PhaseTransitionSeconds;
		if (GetNetMode() != NM_DedicatedServer)
		{
			EnterPhaseCosmetics(); // A listen server host is a client too.
		}
	}
}

void ADABossCharacter::OnRep_Phase(int32 OldPhase)
{
	if (Phase > OldPhase)
	{
		EnterPhaseCosmetics();
	}
}

void ADABossCharacter::EnterPhaseCosmetics()
{
	if (const UDABossDefinition* Boss = GetBossDefinition())
	{
		if (UAnimMontage* Roar = Boss->PhaseTransitionMontage.LoadSynchronous())
		{
			PlayAnimMontage(Roar);
		}
	}
	OnPhaseStarted(Phase);
}
