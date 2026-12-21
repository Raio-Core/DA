// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DABuriedBell.h"
#include "Components/StaticMeshComponent.h"
#include "DAPlayerState.h"
#include "Dice/DADiceSubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

bool FDABuriedBellLogic::EvaluateExcavation(const int32 ExcavationDC, const int32 Modifier, FRandomStream& Stream)
{
	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(
		Modifier, FMath::Max(1, ExcavationDC), EDADiceRollMode::Normal, TEXT("ExcavateParishBell"), &Stream);
	return Roll.bSuccess;
}

ADABuriedBell::ADABuriedBell()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(1.f);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

void ADABuriedBell::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADABuriedBell, bExcavated);
}

FText ADABuriedBell::GetInteractionPrompt(const APawn* Interactor) const
{
	if (bExcavated)
	{
		return FText::GetEmpty();
	}
	return FText::Format(
		NSLOCTEXT("DarkAge", "ExcavateBellPrompt", "Excavate {0} (DC {1})"),
		BellName, FText::AsNumber(ExcavationDC));
}

void ADABuriedBell::OnInteractLocal(APawn* Interactor)
{
	if (bExcavated)
	{
		return;
	}
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADABuriedBell::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	if (!HasAuthority())
	{
		return EDAInteractResult::InvalidTarget;
	}
	if (bExcavated)
	{
		return EDAInteractResult::NotAvailable;
	}

	const UWorld* World = GetWorld();
	const double NowSeconds = World ? World->GetTimeSeconds() : 0.0;
	if (const double* LastAttempt = LastAttemptByPlayer.Find(&Player))
	{
		if (NowSeconds - *LastAttempt < PerPlayerCooldownSeconds)
		{
			return EDAInteractResult::TooFrequent;
		}
	}
	LastAttemptByPlayer.Add(&Player, NowSeconds);

	++AttemptCounter;
	const uint64 Seed = (static_cast<uint64>(GetTypeHash(GetFName())) << 32)
		^ (static_cast<uint64>(AttemptCounter) * 0x9E3779B97F4A7C15ull)
		^ static_cast<uint64>(GFrameCounter);
	FRandomStream Stream(static_cast<int32>(Seed ^ (Seed >> 32)));

	if (!FDABuriedBellLogic::EvaluateExcavation(ExcavationDC, 0, Stream))
	{
		return EDAInteractResult::MissingRequirement;
	}

	if (CoinReward > 0)
	{
		if (UDAWalletComponent* Wallet = Player.GetWalletComponent())
		{
			Wallet->AddCoins(CoinReward);
		}
	}

	bExcavated = true;
	OnRep_Excavated();

	if (RespawnSeconds > 0.f && World)
	{
		World->GetTimerManager().SetTimer(RespawnTimer, this, &ADABuriedBell::ResetBell, RespawnSeconds, false);
	}
	return EDAInteractResult::Ok;
}

void ADABuriedBell::OnRep_Excavated()
{
	OnBellStateChanged(bExcavated);
}

void ADABuriedBell::ResetBell()
{
	if (!HasAuthority())
	{
		return;
	}
	bExcavated = false;
	LastAttemptByPlayer.Reset();
	OnRep_Excavated();
}
