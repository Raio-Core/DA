// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Battles/DAWarBanner.h"
#include "World/DAWorldNames.h"
#include "Battles/DABattleSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAPlayerState.h"
#include "Net/UnrealNetwork.h"

ADAWarBanner::ADAWarBanner()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	// Blocks the interaction trace (Visibility) so it works before any art is assigned; pawns walk through it.
	Collision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Collision"));
	Collision->InitCapsuleSize(60.f, 200.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RootComponent = Collision;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADAWarBanner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAWarBanner, BattleId);
	DOREPLIFETIME(ADAWarBanner, Side);
	DOREPLIFETIME(ADAWarBanner, FactionId);
	DOREPLIFETIME(ADAWarBanner, Phase);
	DOREPLIFETIME(ADAWarBanner, FriendlyCount);
	DOREPLIFETIME(ADAWarBanner, EnemyCount);
	DOREPLIFETIME(ADAWarBanner, Winner);
}

void ADAWarBanner::SetSide(int64 InBattleId, int32 InSide, FName InFactionId)
{
	BattleId = InBattleId;
	Side = InSide;
	FactionId = InFactionId;
}

void ADAWarBanner::SetStatus(EDABattlePhase InPhase, int32 InFriendly, int32 InEnemy, int32 InWinner)
{
	Phase = InPhase;
	FriendlyCount = InFriendly;
	EnemyCount = InEnemy;
	Winner = InWinner;
	OnStatusChanged(); // Server and listen host; clients get OnRep.
}

void ADAWarBanner::OnRep_Status()
{
	OnStatusChanged();
}

FText ADAWarBanner::GetInteractionPrompt(const APawn* Interactor) const
{
	// "the Hearthcrown" from World.json, never "Faction_EmberCrown".
	const FDAWorldNames& Names = FDAWorldNames::Get();
	const FText Faction = FText::FromString(Names.FactionName(FactionId));
	if (Phase == EDABattlePhase::Over)
	{
		const FText AtStart = FText::FromString(Names.FactionNameAtStart(FactionId));
		return Winner == Side
			? FText::Format(NSLOCTEXT("DALivelihoods", "BannerWon", "{0} held the field"), AtStart)
			: FText::Format(NSLOCTEXT("DALivelihoods", "BannerLost", "{0} were routed"), AtStart);
	}
	return FText::Format(NSLOCTEXT("DALivelihoods", "BannerJoin", "Fight for {0} ({1} against {2})"), Faction, FriendlyCount, EnemyCount);
}

void ADAWarBanner::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADAWarBanner::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	UDABattleSubsystem* Battles = UDABattleSubsystem::Get(this);
	if (!HasAuthority() || !Battles)
	{
		return EDAInteractResult::NotAvailable;
	}
	switch (Battles->JoinBattle(Player, Pawn, BattleId, Side))
	{
	case EDABattleJoinResult::Ok:
		return EDAInteractResult::Ok;
	case EDABattleJoinResult::OutOfRange:
		return EDAInteractResult::OutOfRange;
	case EDABattleJoinResult::Distrusted:
		return EDAInteractResult::MissingRequirement;
	default:
		return EDAInteractResult::NotAvailable;
	}
}
