// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAInfamyComponent.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Economy/DACoinPurse.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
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

// ---- Redemption ----

void UDAInfamyComponent::RequestRedemptionQuote()
{
	ServerRedemptionQuote();
}

void UDAInfamyComponent::RequestSettleInfamy(int64 MaxCoins)
{
	ServerSettleInfamy(MaxCoins);
}

void UDAInfamyComponent::ServerRedemptionQuote_Implementation()
{
	const ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	const UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !Subsystem || !PassRateLimit())
	{
		return;
	}
	FDARedemptionQuote Quote;
	const EDARedemptionPath Path = Subsystem->QuoteRedemption(Me, Quote);
	ClientRedemptionQuote(Path, Quote.CoinsToClearAll, Quote.JailSeconds, Quote.HinderedSeconds);
}

void UDAInfamyComponent::RequestServeSentence(EDASentenceKind Kind)
{
	ServerServeSentence(Kind);
}

void UDAInfamyComponent::ServerServeSentence_Implementation(EDASentenceKind Kind)
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !Subsystem || !PassRateLimit())
	{
		return;
	}
	// Intent only: locked up or hindered. A value outside the enum is refused; the subsystem checks the town and the
	// infamy, and the crimes decide whether locked up means jail or prison.
	if (Kind != EDASentenceKind::Jail && Kind != EDASentenceKind::Hindered && Kind != EDASentenceKind::Prison)
	{
		ClientSentenceResult(EDARedemptionResult::WrongPath, EDASentenceKind::Jail, 0.f);
		return;
	}
	float Seconds = 0.f;
	const EDARedemptionResult Result = Subsystem->StartSentence(Me, Kind, Seconds);
	const FDASentence* Started = Result == EDARedemptionResult::Success ? Subsystem->GetLedger().FindSentence(FDAPlayerKey::FromPlayerState(Me)) : nullptr;
	ClientSentenceResult(Result, Started ? Started->Kind : Kind, Seconds);
}

void UDAInfamyComponent::RequestSentenceActivity(FName ActivityId)
{
	ServerSentenceActivity(ActivityId);
}

void UDAInfamyComponent::ServerSentenceActivity_Implementation(FName ActivityId)
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !Subsystem || !PassRateLimit())
	{
		return;
	}
	// Intent only: an ID. The subsystem checks it against the rules and the sentence; the time is measured on the server.
	const EDASentenceActivityResult Result = Subsystem->SetSentenceActivity(Me, ActivityId);
	ClientSentenceActivityResult(Result, ActivityId);
}

void UDAInfamyComponent::ClientSentenceActivityResult_Implementation(EDASentenceActivityResult Result, FName ActivityId)
{
	OnSentenceActivityResult.Broadcast(Result, ActivityId);
}

void UDAInfamyComponent::RequestEscape(EDAEscapeMethod Method)
{
	ServerEscape(Method);
}

void UDAInfamyComponent::ServerEscape_Implementation(EDAEscapeMethod Method)
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !Subsystem || !PassRateLimit())
	{
		return;
	}
	// Intent only (which way out): the server checks the sentence and the place, judges the odds and rolls.
	ClientEscapeResult(Subsystem->AttemptEscape(Me, Method));
}

void UDAInfamyComponent::RequestSurrender()
{
	ServerSurrender();
}

void UDAInfamyComponent::ServerSurrender_Implementation()
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (Me && Subsystem && PassRateLimit())
	{
		ClientJusticeRequestResult(TEXT("Surrender"), Subsystem->Surrender(Me));
	}
}

void UDAInfamyComponent::RequestArrest(APlayerState* Target)
{
	ServerArrest(Target);
}

void UDAInfamyComponent::ServerArrest_Implementation(APlayerState* Target)
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	ADAPlayerState* Wanted = Cast<ADAPlayerState>(Target);
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !Wanted || !Subsystem || !PassRateLimit())
	{
		return;
	}
	// Intent only (who): the server measures the distance itself, then judges the odds.
	const APawn* MyPawn = Me->GetPawn();
	const APawn* TheirPawn = Wanted->GetPawn();
	const float Range = Subsystem->GetRules().Arrest.ArrestRange;
	const bool bClose = MyPawn && TheirPawn && FVector::DistSquared(MyPawn->GetActorLocation(), TheirPawn->GetActorLocation()) <= FMath::Square(Range);
	ClientJusticeRequestResult(TEXT("Arrest"), bClose && Subsystem->TryArrest(Me, Wanted));
}

void UDAInfamyComponent::RequestReclaimGear()
{
	ServerReclaimGear();
}

void UDAInfamyComponent::ServerReclaimGear_Implementation()
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (Me && Subsystem && PassRateLimit())
	{
		ClientJusticeRequestResult(TEXT("ReclaimGear"), Subsystem->ReclaimGear(Me));
	}
}

void UDAInfamyComponent::RequestBribeForGear(int64 Coins)
{
	ServerBribeForGear(Coins);
}

void UDAInfamyComponent::ServerBribeForGear_Implementation(int64 Coins)
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (Me && Subsystem && PassRateLimit())
	{
		ClientJusticeRequestResult(TEXT("BribeForGear"), Subsystem->BribeForGear(Me, Coins));
	}
}

void UDAInfamyComponent::ClientJusticeRequestResult_Implementation(FName What, bool bOk)
{
	OnJusticeRequestResult.Broadcast(What, bOk);
}

void UDAInfamyComponent::RequestWager(int64 Coins)
{
	ServerWager(Coins);
}

void UDAInfamyComponent::ServerWager_Implementation(int64 Coins)
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !Subsystem || !PassRateLimit())
	{
		return;
	}
	// Intent only: how much. The subsystem checks the limit, the activity, the place and the coins, and rolls.
	ClientWagerResult(Coins, Subsystem->PlaceWager(Me, Coins));
}

void UDAInfamyComponent::ClientEscapeResult_Implementation(EDAEscapeResult Result)
{
	OnEscapeResult.Broadcast(Result);
}

void UDAInfamyComponent::ClientWagerResult_Implementation(int64 Stake, int64 Payout)
{
	OnWagerResult.Broadcast(Stake, Payout);
}

void UDAInfamyComponent::ServerSettleInfamy_Implementation(int64 MaxCoins)
{
	ADAPlayerState* Me = Cast<ADAPlayerState>(GetOwner());
	UDAInfamySubsystem* Subsystem = UDAInfamySubsystem::Get(this);
	if (!Me || !Subsystem || !PassRateLimit())
	{
		return;
	}
	// Intent only: how much they are willing to pay. The subsystem checks the town, the path and the coins.
	if (MaxCoins <= 0 || MaxCoins > FDACoinPurse::MaxCoins)
	{
		ClientSettleResult(EDARedemptionResult::NotEnoughCoins, 0);
		return;
	}
	int64 Paid = 0;
	const EDARedemptionResult Result = Subsystem->SettleInfamy(Me, MaxCoins, Paid);
	ClientSettleResult(Result, Paid);
}

void UDAInfamyComponent::ClientRedemptionQuote_Implementation(EDARedemptionPath Path, int64 CoinsToClearAll, float JailSeconds, float HinderedSeconds)
{
	OnRedemptionQuote.Broadcast(Path, CoinsToClearAll, JailSeconds, HinderedSeconds);
}

void UDAInfamyComponent::ClientSentenceResult_Implementation(EDARedemptionResult Result, EDASentenceKind Kind, float Seconds)
{
	OnSentenceResult.Broadcast(Result, Kind, Seconds);
}

void UDAInfamyComponent::ClientSettleResult_Implementation(EDARedemptionResult Result, int64 CoinsPaid)
{
	OnSettleResult.Broadcast(Result, CoinsPaid);
}
