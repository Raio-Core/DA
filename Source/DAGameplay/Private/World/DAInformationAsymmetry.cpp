// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAInformationAsymmetry.h"
#include "World/DAInformationAsymmetrySubsystem.h"
#include "Dice/DADiceSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Math/RandomStream.h"

void FDAInformationAsymmetryLogic::EquipDisguise(FDADisguiseState& State, const FName FactionId)
{
	State.ApparentFactionId = FactionId;
	State.Suspicion = 0.f;
	State.bBlown = FactionId.IsNone();
}

void FDAInformationAsymmetryLogic::ClearDisguise(FDADisguiseState& State)
{
	State.ApparentFactionId = NAME_None;
	State.Suspicion = 0.f;
	State.bBlown = false;
}

bool FDAInformationAsymmetryLogic::AddSuspicion(FDADisguiseState& State, const float Delta)
{
	if (State.ApparentFactionId.IsNone() || State.bBlown || Delta <= 0.f)
	{
		return State.bBlown;
	}
	State.Suspicion = FMath::Clamp(State.Suspicion + Delta, 0.f, 1.0f);
	if (State.Suspicion >= 1.0f)
	{
		State.bBlown = true;
		State.ApparentFactionId = NAME_None;
	}
	return State.bBlown;
}

FName FDAInformationAsymmetryLogic::GetPerceivedFaction(const FDADisguiseState& State, const FName TrueFactionId)
{
	if (!State.bBlown && !State.ApparentFactionId.IsNone())
	{
		return State.ApparentFactionId;
	}
	return TrueFactionId;
}

bool FDAInformationAsymmetryLogic::InspectWrit(FDAForgedWrit& Writ, const int32 InspectorDC, FRandomStream& Stream)
{
	if (Writ.bConfiscated || Writ.UsesRemaining <= 0)
	{
		return false;
	}

	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(
		Writ.ForgeryQuality, FMath::Max(1, InspectorDC), EDADiceRollMode::Normal, TEXT("InspectWrit"), &Stream);
	if (Roll.bSuccess)
	{
		--Writ.UsesRemaining;
		return true;
	}

	Writ.bConfiscated = true;
	Writ.UsesRemaining = 0;
	return false;
}

void FDAInformationAsymmetryLogic::PruneExpiredRumours(TArray<FDAPlantedRumour>& Rumours, const double NowSimHours)
{
	Rumours.RemoveAll([NowSimHours](const FDAPlantedRumour& Entry)
	{
		return Entry.ExpiresAtSimHours > 0.0 && Entry.ExpiresAtSimHours <= NowSimHours;
	});
}

FDASmuggleAttemptResult FDAInformationAsymmetryLogic::EvaluateGateSmuggle(const int32 ConcealmentMod,
	const int32 GuardPerceptionDC, const int64 ContrabandValue, const int64 BaseTollCoin, FRandomStream& Stream)
{
	FDASmuggleAttemptResult Result;
	const int64 SafeToll = FMath::Max<int64>(0, BaseTollCoin);
	const int64 SafeContraband = FMath::Max<int64>(0, ContrabandValue);

	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(
		ConcealmentMod, FMath::Max(1, GuardPerceptionDC), EDADiceRollMode::Normal, TEXT("GateSmuggle"), &Stream);
	if (Roll.bSuccess)
	{
		Result.bPassed = true;
		Result.TollAvoided = SafeToll;
		Result.FineOwed = 0;
	}
	else
	{
		Result.bPassed = false;
		Result.TollAvoided = 0;
		Result.FineOwed = FMath::Max(SafeToll, SafeContraband / 2);
	}
	return Result;
}

UDAInformationAsymmetrySubsystem* UDAInformationAsymmetrySubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UDAInformationAsymmetrySubsystem>() : nullptr;
}

bool UDAInformationAsymmetrySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->GetNetMode() < NM_Client;
	}
	return false;
}

bool UDAInformationAsymmetrySubsystem::HasServerAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() < NM_Client;
}

void UDAInformationAsymmetrySubsystem::ServerSetDisguise(const APlayerState* Player, const FName ApparentFactionId)
{
	if (!HasServerAuthority() || !Player)
	{
		return;
	}
	FDADisguiseState& State = DisguisesByPlayer.FindOrAdd(Player);
	FDAInformationAsymmetryLogic::EquipDisguise(State, ApparentFactionId);
}

void UDAInformationAsymmetrySubsystem::ServerClearDisguise(const APlayerState* Player)
{
	if (!HasServerAuthority() || !Player)
	{
		return;
	}
	if (FDADisguiseState* State = DisguisesByPlayer.Find(Player))
	{
		FDAInformationAsymmetryLogic::ClearDisguise(*State);
	}
}

bool UDAInformationAsymmetrySubsystem::ServerAddSuspicion(const APlayerState* Player, const float Delta)
{
	if (!HasServerAuthority() || !Player)
	{
		return false;
	}
	if (FDADisguiseState* State = DisguisesByPlayer.Find(Player))
	{
		return FDAInformationAsymmetryLogic::AddSuspicion(*State, Delta);
	}
	return false;
}

FName UDAInformationAsymmetrySubsystem::GetPerceivedFaction(const APlayerState* Player, const FName TrueFactionId) const
{
	if (Player)
	{
		if (const FDADisguiseState* State = DisguisesByPlayer.Find(Player))
		{
			return FDAInformationAsymmetryLogic::GetPerceivedFaction(*State, TrueFactionId);
		}
	}
	return TrueFactionId;
}

bool UDAInformationAsymmetrySubsystem::ServerInspectWrit(FDAForgedWrit& Writ, const int32 InspectorDC)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	++RollCounter;
	FRandomStream Stream(static_cast<int32>(RollCounter * 0x9E3779B9u ^ GFrameCounter));
	return FDAInformationAsymmetryLogic::InspectWrit(Writ, InspectorDC, Stream);
}

void UDAInformationAsymmetrySubsystem::ServerPlantRumour(const FDAPlantedRumour& Rumour)
{
	if (!HasServerAuthority() || Rumour.RegionId.IsNone() || Rumour.RumourText.IsEmpty())
	{
		return;
	}
	ActiveRumours.Add(Rumour);
}

TArray<FDAPlantedRumour> UDAInformationAsymmetrySubsystem::GetActiveRumours(const FName RegionId, const double NowSimHours) const
{
	TArray<FDAPlantedRumour> Out;
	for (const FDAPlantedRumour& Entry : ActiveRumours)
	{
		if ((RegionId.IsNone() || Entry.RegionId == RegionId)
			&& (Entry.ExpiresAtSimHours <= 0.0 || Entry.ExpiresAtSimHours > NowSimHours))
		{
			Out.Add(Entry);
		}
	}
	return Out;
}

FDASmuggleAttemptResult UDAInformationAsymmetrySubsystem::ServerAttemptGateSmuggle(const int32 ConcealmentMod,
	const int32 GuardPerceptionDC, const int64 ContrabandValue, const int64 BaseTollCoin)
{
	if (!HasServerAuthority())
	{
		return FDASmuggleAttemptResult{};
	}
	++RollCounter;
	FRandomStream Stream(static_cast<int32>(RollCounter * 0x85EBCA6Bu ^ GFrameCounter));
	return FDAInformationAsymmetryLogic::EvaluateGateSmuggle(
		ConcealmentMod, GuardPerceptionDC, ContrabandValue, BaseTollCoin, Stream);
}
