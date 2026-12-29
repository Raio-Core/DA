// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Tavern/DATavernDiceTable.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"

#include "Components/StaticMeshComponent.h"
#include "DALivelihoodSettings.h"
#include "DALivelihoods.h"
#include "DANpcArchetype.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Dice/DADndWorldInteractions.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Hire/DAHireRules.h"
#include "Math/RandomStream.h"
#include "Shops/DAShopLogic.h"
#include "UObject/ConstructorHelpers.h"

ADATavernDiceTable::ADATavernDiceTable()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(1.f);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// An engine shape until a real table is picked, so the prompt's sweep can find it.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
}

FText ADATavernDiceTable::GetInteractionPrompt(const APawn* Interactor) const
{
	return FText::Format(NSLOCTEXT("DarkAge", "TavernDicePrompt", "Roll 2d6 for {0} coin"), FText::AsNumber(WagerCoin));
}

void ADATavernDiceTable::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

FDANpcId ADATavernDiceTable::FindOpponent(const ADAPlayerState& Player) const
{
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning())
	{
		return FDANpcId();
	}
	const FVector Here = GetActorLocation();
	const FDAPersonRef Person = Sim->GetPlayerPerson(&Player);
	const float GrudgeConfidence = GetDefault<UDALivelihoodSettings>()->Hire.GrudgeMinConfidence;

	FDANpcId Best;
	bool bBestIsHost = false;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FDANpcId Id : Sim->GetAliveNpcsNear(Here, NeighbourhoodRadius))
	{
		const FDANpcRecord* Npc = Sim->GetSimulation().FindNpc(Id);
		const UDANpcArchetype* Archetype = Npc ? Sim->FindArchetype(Npc->ArchetypeId) : nullptr;
		if (!Archetype || FDAShopLogic::SpendableCoins(*Archetype, *Npc) < WagerCoin || FDAHireLogic::HoldsGrudge(*Npc, Person, GrudgeConfidence))
		{
			continue;
		}
		const bool bHost = HostRole.IsNone() || DANpcArchetypePresets::GetRole(Npc->ArchetypeId) == HostRole;
		if (!bHost && !bNeighboursPlay)
		{
			continue;
		}
		const double Distance = FVector::DistSquared(Here, Npc->HomeLocation);
		if ((bHost && !bBestIsHost) || (bHost == bBestIsHost && Distance < BestDistance))
		{
			Best = Id;
			bBestIsHost = bHost;
			BestDistance = Distance;
		}
	}
	return Best;
}

EDAInteractResult ADATavernDiceTable::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	const UWorld* World = GetWorld();
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!HasAuthority() || !World || !Wallet || !Sim)
	{
		return EDAInteractResult::InvalidTarget;
	}
	const double Now = World->GetTimeSeconds();
	if (const double* Last = LastPlayByPlayer.Find(&Player); Last && Now - *Last < PerPlayerCooldownSeconds)
	{
		return EDAInteractResult::TooFrequent;
	}
	if (!Wallet->CanAfford(WagerCoin))
	{
		return EDAInteractResult::MissingRequirement;
	}
	LastPlayByPlayer.Add(&Player, Now);

	UDAInteractionComponent* Interaction = Player.GetInteractionComponent();
	const FDANpcId OpponentId = FindOpponent(Player);
	FDANpcRecord* Opponent = Sim->GetMutableLivingNpc(OpponentId);
	const UDANpcArchetype* Archetype = Opponent ? Sim->FindArchetype(Opponent->ArchetypeId) : nullptr;
	if (!Archetype)
	{
		if (Interaction)
		{
			Interaction->ServerNotify(NSLOCTEXT("DarkAge", "TavernDiceNobody", "Nobody here will match that stake."), true);
		}
		return EDAInteractResult::NotAvailable;
	}

	++RoundCounter;
	const uint64 Seed = (static_cast<uint64>(GetTypeHash(GetFName())) << 32) ^ (RoundCounter * 0x9E3779B97F4A7C15ull) ^ static_cast<uint64>(GFrameCounter);
	FRandomStream Stream(static_cast<int32>(Seed ^ (Seed >> 32)));

	// Play on copies, then move the difference: the player's wallet first, as only it can refuse.
	FDACoinPurse PlayerPurse = Wallet->GetPurse();
	FDACoinPurse OpponentPurse(FDAShopLogic::SpendableCoins(*Archetype, *Opponent));
	const FDATavernDiceResult Round = FDADndWorldLogic::PlayTavernDiceRound(PlayerPurse, OpponentPurse, WagerCoin, WagerCoin, &Stream);
	if (!Round.bValid)
	{
		return EDAInteractResult::NotAvailable;
	}
	const int64 Delta = PlayerPurse.GetCoins() - Wallet->GetPurse().GetCoins();
	// Stakes go between the player and the NPC across the table, both sides in the journal.
	FDAEconomyReasonScope Why(DAEconomyReasons::Tavern);
	if ((Delta > 0 && !Wallet->AddCoins(Delta)) || (Delta < 0 && !Wallet->RemoveCoins(-Delta)))
	{
		return EDAInteractResult::NotAvailable;
	}
	Opponent->Coins -= Delta;
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->PostCoin(DAEconomyHolders::NpcPurses, -Delta);
	}

	if (Interaction)
	{
		const FText Outcome = Delta > 0 ? NSLOCTEXT("DarkAge", "TavernDiceWon", "You win {0} coin.")
			: Delta < 0 ? NSLOCTEXT("DarkAge", "TavernDiceLost", "You lose {0} coin.")
			: NSLOCTEXT("DarkAge", "TavernDiceTie", "A tie: you both take your stake back.");
		Interaction->ServerNotify(FText::Format(NSLOCTEXT("DarkAge", "TavernDiceRound", "You roll {0}, {1} rolls {2}. {3}"),
			FText::AsNumber(Round.PlayerRoll), FText::FromString(Opponent->DisplayName), FText::AsNumber(Round.OpponentRoll),
			FText::Format(Outcome, FText::AsNumber(FMath::Abs(Delta)))), Delta < 0);
	}
	Multicast_RoundPlayed(Round.PlayerRoll, Round.OpponentRoll, Delta);
	UE_LOG(LogDALivelihoods, Verbose, TEXT("%s: %s rolled %d against NPC %lld's %d for %lld"), *GetName(), *Player.GetPlayerName(),
		Round.PlayerRoll, OpponentId.Value, Round.OpponentRoll, Delta);
	return EDAInteractResult::Ok;
}

void ADATavernDiceTable::Multicast_RoundPlayed_Implementation(int32 PlayerRoll, int32 HouseRoll, int64 CoinDelta)
{
	OnDiceRoundPlayed(PlayerRoll, HouseRoll, CoinDelta);
}
