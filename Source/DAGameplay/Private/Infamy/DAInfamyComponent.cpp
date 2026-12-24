// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAInfamyComponent.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Economy/DACoinPurse.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Net/UnrealNetwork.h"

UDAInfamyComponent::UDAInfamyComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAInfamyComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Everyone sees the tier and the bounty flag; that is all clients ever get.
	DOREPLIFETIME(UDAInfamyComponent, Tier);
	DOREPLIFETIME(UDAInfamyComponent, bHasBounty);
}

void UDAInfamyComponent::SetServerState(EDAInfamyTier NewTier, bool bNewHasBounty)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	if (Tier == NewTier && bHasBounty == bNewHasBounty)
	{
		return;
	}
	Tier = NewTier;
	bHasBounty = bNewHasBounty;
	// Listen servers and the dedicated server's own listeners get no OnRep.
	OnNameplateChanged.Broadcast(Tier, bHasBounty);
}

void UDAInfamyComponent::OnRep_Nameplate()
{
	OnNameplateChanged.Broadcast(Tier, bHasBounty);
}

// ---- Bounty board requests ----

namespace
{
	/** Fewest seconds between bounty requests from one player. */
	constexpr double MinSecondsBetweenRequests = 0.5;
}

bool UDAInfamyComponent::PassRateLimit()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (LastRequestTime >= 0.0 && Now - LastRequestTime < MinSecondsBetweenRequests)
	{
		return false;
	}
	LastRequestTime = Now;
	return true;
}

void UDAInfamyComponent::RequestBountyBoard()
{
	ServerRequestBountyBoard();
}

void UDAInfamyComponent::RequestPostBounty(APlayerState* Target, int64 Coins)
{
	ServerPostBounty(Target, Coins);
}

void UDAInfamyComponent::ServerRequestBountyBoard_Implementation()
{
	if (!PassRateLimit())
	{
		return;
	}
	SendBoard();
}

void UDAInfamyComponent::SendBoard()
{
	const ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	const UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !GameState || !Subsystem)
	{
		return;
	}

	// Online players by key, so rows can name the target without ever sending a key to a client.
	TMap<FDAPlayerKey, TObjectPtr<APlayerState>> Online;
	for (APlayerState* Other : GameState->PlayerArray)
	{
		if (Cast<ADAPlayerState>(Other))
		{
			Online.Add(FDAPlayerKey::FromPlayerState(Other), Other);
		}
	}

	const FDAPlayerKey Viewer = FDAPlayerKey::FromPlayerState(Me);
	const TArray<FDABountyTargetSummary> Rows = DABountyListing::Summarize(Subsystem->GetLedger().Board, Viewer,
		[&Online](const FDAPlayerKey& Key) { return Online.Contains(Key); });

	TArray<FDABountyListing> Listings;
	Listings.Reserve(Rows.Num());
	for (const FDABountyTargetSummary& Row : Rows)
	{
		FDABountyListing& Listing = Listings.AddDefaulted_GetRef();
		Listing.Target = Online.FindRef(Row.Target);
		Listing.TotalReward = Row.TotalReward;
		Listing.BountyCount = Row.BountyCount;
		Listing.bIsViewer = Row.bIsViewer;
		Listing.bFundedByViewer = Row.bFundedByViewer;
	}
	ClientBountyBoard(Listings);
}

void UDAInfamyComponent::ServerPostBounty_Implementation(APlayerState* Target, int64 Coins)
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !Subsystem)
	{
		return;
	}
	if (!PassRateLimit())
	{
		// Unreliable-style refusal: no result for a spammer beyond the log.
		UE_LOG(LogDAGameplay, Verbose, TEXT("%s: bounty request rate limited"), *GetNameSafe(Me));
		return;
	}
	// Intent only: who and how much. The subsystem checks the minimum, the per-funder cap and the funds.
	if (!Cast<ADAPlayerState>(Target) || Coins <= 0 || Coins > FDACoinPurse::MaxCoins)
	{
		ClientBountyPostResult(EDAPostBountyResult::InvalidPlayer);
		return;
	}
	const EDAPostBountyResult Result = Subsystem->PostPlayerBounty(Me, FDAPlayerKey::FromPlayerState(Target), Coins);
	ClientBountyPostResult(Result);
	if (Result == EDAPostBountyResult::Success)
	{
		SendBoard();
	}
}

void UDAInfamyComponent::ClientBountyBoard_Implementation(const TArray<FDABountyListing>& Listings)
{
	OnBountyBoard.Broadcast(Listings);
}

void UDAInfamyComponent::ClientBountyPostResult_Implementation(EDAPostBountyResult Result)
{
	OnBountyPostResult.Broadcast(Result);
}

// ---- Crime reports ----

void UDAInfamyComponent::RequestReportCrimes()
{
	ServerReportCrimes();
}

void UDAInfamyComponent::ServerReportCrimes_Implementation()
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !Subsystem || !PassRateLimit())
	{
		return;
	}
	// Intent only: the server finds the crimes, checks the town and the region, and decides.
	ClientCrimesReported(Subsystem->ReportCrimesAsVictim(Me));
}

void UDAInfamyComponent::ClientCrimesReported_Implementation(int32 Count)
{
	OnCrimesReported.Broadcast(Count);
}
