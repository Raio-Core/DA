// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DADuelsRansomAndRelics.h"
#include "World/DADuelAndRelicSubsystem.h"
#include "Engine/World.h"

bool FDADuelsRansomAndRelicsLogic::AcceptDuel(FDAChampionDuel& Duel, const FString& AccepterName)
{
	if (Duel.bAccepted || Duel.bResolved || !Duel.DefenderName.Equals(AccepterName, ESearchCase::IgnoreCase))
	{
		return false;
	}
	Duel.bAccepted = true;
	return true;
}

bool FDADuelsRansomAndRelicsLogic::ResolveDuel(FDAChampionDuel& Duel, const FString& WinnerName, int64& OutPotCoin)
{
	OutPotCoin = 0;
	if (!Duel.bAccepted || Duel.bResolved)
	{
		return false;
	}
	const bool bIsParticipant = WinnerName.Equals(Duel.ChallengerName, ESearchCase::IgnoreCase)
		|| WinnerName.Equals(Duel.DefenderName, ESearchCase::IgnoreCase);
	if (!bIsParticipant)
	{
		return false;
	}
	Duel.bResolved = true;
	Duel.WinnerName = WinnerName;
	OutPotCoin = FMath::Max<int64>(0, Duel.StakeCoin) * 2;
	return true;
}

bool FDADuelsRansomAndRelicsLogic::PayRansom(FDACaptiveRecord& Record, const int64 PayerCoin)
{
	if (Record.bReleased || PayerCoin < Record.RansomCoin)
	{
		return false;
	}
	Record.bReleased = true;
	return true;
}

bool FDADuelsRansomAndRelicsLogic::CheckEscapeOrExpiry(FDACaptiveRecord& Record, const double NowSimHours)
{
	if (Record.bReleased || NowSimHours < Record.ExpiresAtSimHours)
	{
		return false;
	}
	Record.bReleased = true;
	return true;
}

void FDADuelsRansomAndRelicsLogic::StepRelicCapture(FDAContestedRelicSite& Site, const FName AttackerFactionId,
	const float DeltaProgress)
{
	if (AttackerFactionId.IsNone() || DeltaProgress <= 0.f)
	{
		return;
	}

	if (Site.ControllingFactionId.IsNone() || Site.ControllingFactionId == AttackerFactionId)
	{
		Site.ControllingFactionId = AttackerFactionId;
		Site.CaptureProgress = FMath::Clamp(Site.CaptureProgress + DeltaProgress, 0.f, 1.0f);
		return;
	}

	// Opposing faction must first neutralize existing control down to 0 before claiming.
	const float Remaining = Site.CaptureProgress - DeltaProgress;
	if (Remaining > 0.f)
	{
		Site.CaptureProgress = Remaining;
	}
	else if (FMath::IsNearlyZero(Remaining))
	{
		Site.CaptureProgress = 0.f;
		Site.ControllingFactionId = NAME_None;
	}
	else
	{
		Site.ControllingFactionId = AttackerFactionId;
		Site.CaptureProgress = FMath::Clamp(-Remaining, 0.f, 1.0f);
	}
}

UDADuelAndRelicSubsystem* UDADuelAndRelicSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UDADuelAndRelicSubsystem>() : nullptr;
}

bool UDADuelAndRelicSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->GetNetMode() < NM_Client;
	}
	return false;
}

bool UDADuelAndRelicSubsystem::HasServerAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() < NM_Client;
}

int64 UDADuelAndRelicSubsystem::ServerIssueDuel(const FString& ChallengerName, const FString& DefenderName,
	const int64 StakeCoin)
{
	if (!HasServerAuthority() || ChallengerName.IsEmpty() || DefenderName.IsEmpty()
		|| ChallengerName.Equals(DefenderName, ESearchCase::IgnoreCase) || StakeCoin < 0)
	{
		return 0;
	}
	FDAChampionDuel& Duel = Duels.AddDefaulted_GetRef();
	Duel.DuelId = NextDuelId++;
	Duel.ChallengerName = ChallengerName;
	Duel.DefenderName = DefenderName;
	Duel.StakeCoin = StakeCoin;
	return Duel.DuelId;
}

bool UDADuelAndRelicSubsystem::ServerAcceptDuel(const int64 DuelId, const FString& AccepterName)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	for (FDAChampionDuel& Duel : Duels)
	{
		if (Duel.DuelId == DuelId)
		{
			return FDADuelsRansomAndRelicsLogic::AcceptDuel(Duel, AccepterName);
		}
	}
	return false;
}

bool UDADuelAndRelicSubsystem::ServerResolveDuel(const int64 DuelId, const FString& WinnerName, int64& OutPotCoin)
{
	OutPotCoin = 0;
	if (!HasServerAuthority())
	{
		return false;
	}
	for (FDAChampionDuel& Duel : Duels)
	{
		if (Duel.DuelId == DuelId)
		{
			return FDADuelsRansomAndRelicsLogic::ResolveDuel(Duel, WinnerName, OutPotCoin);
		}
	}
	return false;
}

int64 UDADuelAndRelicSubsystem::ServerCapturePrisoner(const FString& CaptorName, const FString& PrisonerName,
	const int64 RansomCoin, const double NowSimHours, const double MaxDurationHours)
{
	if (!HasServerAuthority() || CaptorName.IsEmpty() || PrisonerName.IsEmpty()
		|| CaptorName.Equals(PrisonerName, ESearchCase::IgnoreCase) || RansomCoin < 0)
	{
		return 0;
	}
	FDACaptiveRecord& Record = Captives.AddDefaulted_GetRef();
	Record.CaptiveId = NextCaptiveId++;
	Record.CaptorName = CaptorName;
	Record.PrisonerName = PrisonerName;
	Record.RansomCoin = RansomCoin;
	Record.ExpiresAtSimHours = NowSimHours + FMath::Max(0.25, MaxDurationHours);
	return Record.CaptiveId;
}

bool UDADuelAndRelicSubsystem::ServerPayRansom(const int64 CaptiveId, const int64 PayerCoin)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	for (FDACaptiveRecord& Record : Captives)
	{
		if (Record.CaptiveId == CaptiveId)
		{
			return FDADuelsRansomAndRelicsLogic::PayRansom(Record, PayerCoin);
		}
	}
	return false;
}

int32 UDADuelAndRelicSubsystem::ServerTickCaptives(const double NowSimHours)
{
	if (!HasServerAuthority())
	{
		return 0;
	}
	int32 ReleasedCount = 0;
	for (FDACaptiveRecord& Record : Captives)
	{
		if (FDADuelsRansomAndRelicsLogic::CheckEscapeOrExpiry(Record, NowSimHours))
		{
			++ReleasedCount;
		}
	}
	return ReleasedCount;
}

void UDADuelAndRelicSubsystem::ServerStepRelicSite(const FName SiteId, const FName AttackerFactionId,
	const float DeltaProgress)
{
	if (!HasServerAuthority() || SiteId.IsNone())
	{
		return;
	}
	FDAContestedRelicSite& Site = RelicSites.FindOrAdd(SiteId);
	Site.SiteId = SiteId;
	FDADuelsRansomAndRelicsLogic::StepRelicCapture(Site, AttackerFactionId, DeltaProgress);
}

FDAContestedRelicSite UDADuelAndRelicSubsystem::GetRelicSite(const FName SiteId) const
{
	if (const FDAContestedRelicSite* Found = RelicSites.Find(SiteId))
	{
		return *Found;
	}
	FDAContestedRelicSite Empty;
	Empty.SiteId = SiteId;
	return Empty;
}
