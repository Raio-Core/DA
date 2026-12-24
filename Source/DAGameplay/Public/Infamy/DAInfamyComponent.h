// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Infamy/DAInfamyTypes.h"
#include "Infamy/DABountyBoard.h"
#include "Infamy/DABountyListing.h"
#include "DAInfamyComponent.generated.h"

class APlayerState;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnInfamyNameplateChanged, EDAInfamyTier, Tier, bool, bHasBounty);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnBountyBoard, const TArray<FDABountyListing>&, Listings);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnBountyPostResult, EDAPostBountyResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnCrimesReported, int32, Count);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FDAOnRedemptionQuote, EDARedemptionPath, Path, int64, CoinsToClearAll, float, JailSeconds, float, HinderedSeconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDAOnSentenceResult, EDARedemptionResult, Result, EDASentenceKind, Kind, float, Seconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnSettleResult, EDARedemptionResult, Result, int64, CoinsPaid);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnSentenceActivityResult, EDASentenceActivityResult, Result, FName, ActivityId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnEscapeResult, EDAEscapeResult, Result);
/** What = Surrender, Arrest, ReclaimGear or BribeForGear; bOk = the server did it. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnJusticeRequestResult, FName, What, bool, bOk);
/** Payout is the coins paid back (0 = lost); -1 = refused (not at the tables, too much, or not enough coin). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnWagerResult, int64, Stake, int64, Payout);

/**
 * What other players may know about this player's infamy: the tier and whether a bounty is on them. On the player
 * state so it reaches everyone (nameplates, minimap). Raw infamy and funders stay on the server.
 * Only UDAInfamySubsystem writes the replicated state.
 *
 * Bounty board: the owning client can ask for the board (one row per online target with the total reward, your own included; funders are never named) and ask to
 * put coins on another player's head. Both are requests only: the server rate-limits them, re-checks everything in
 * UDAInfamySubsystem (minimum, per-funder cap, funds through the coin bank) and answers the owner alone. Bounties are
 * claimed by killing the target; there is nothing for a client to "take".
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAInfamyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAInfamyComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Infamy")
	EDAInfamyTier GetInfamyTier() const { return Tier; }

	UFUNCTION(BlueprintPure, Category = "Infamy")
	bool HasBounty() const { return bHasBounty; }

	/** Server only. Replicates only when something changed. */
	void SetServerState(EDAInfamyTier NewTier, bool bNewHasBounty);

	// ---- Client requests (sent to the server, validated there) ----

	/** Asks for the current board. The answer arrives through OnBountyBoard. */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestBountyBoard();

	/** Puts Coins of your own on Target's head. The coins are escrowed by the server; the answer arrives through OnBountyPostResult. */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestPostBounty(APlayerState* Target, int64 Coins);

	/**
	 * Tells the law about kills of you (or your party or guild) that nobody reported. Works only while you stand in a
	 * town of the region where it happened. The answer (how many were reported) arrives through OnCrimesReported.
	 */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestReportCrimes();

	/** The server's answer to RequestReportCrimes, on the owning client. 0 when there was nothing to report here. */
	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnCrimesReported OnCrimesReported;

	/**
	 * Asks how you could settle, where you stand, the infamy you earned in this town's faction's land: the path, the
	 * coins to clear it all, and how long each sentence would take. The answer arrives through OnRedemptionQuote.
	 */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestRedemptionQuote();

	/**
	 * Pays up to MaxCoins of your own to settle infamy in this town (a crown fine or blood-price, by its faction). The
	 * server checks the town, the path and your coins; the answer arrives through OnSettleResult.
	 */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestSettleInfamy(int64 MaxCoins);

	/**
	 * Instead of paying, serves a sentence for the infamy you earned in this town's faction's land: locked up (Jail or
	 * Prison; the server picks which from the crimes, jail for lesser ones and prison for serious ones) or Hindered (go
	 * anywhere with less stamina; refused for prison crimes by default). Only online time counts. The answer, with the
	 * kind it became, arrives through OnSentenceResult.
	 */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestServeSentence(EDASentenceKind Kind);

	/**
	 * While locked up: spend the time on an activity (an ID from the justice rules, such as Jail_Chores or
	 * Prison_Quarry), or None to stop. The server times it. The answer arrives through OnSentenceActivityResult.
	 */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestSentenceActivity(FName ActivityId);

	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnSentenceActivityResult OnSentenceActivityResult;

	/**
	 * While locked up and inside the walls: try to break out by Method. The server judges it from skills, gear, the
	 * guards and the yard, and rolls; the answer comes through OnEscapeResult.
	 */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestEscape(EDAEscapeMethod Method);

	/** While at a gambling activity: stake Coins. The server rolls it; the answer comes through OnWagerResult. */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestWager(int64 Coins);

	/** Give yourself up where the law can take you (a shorter sentence for it). */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestSurrender();

	/** As a hunter: take the worn-down (or surrendering) wanted player Target in. The server checks range and odds. */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestArrest(APlayerState* Target);

	/** Pay the keepers' fee and take your held gear back. */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestReclaimGear();

	/** Offer Coins to the keepers for your gear back now. */
	UFUNCTION(BlueprintCallable, Category = "Infamy|Requests")
	void RequestBribeForGear(int64 Coins);

	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnJusticeRequestResult OnJusticeRequestResult;

	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnEscapeResult OnEscapeResult;

	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnWagerResult OnWagerResult;

	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnRedemptionQuote OnRedemptionQuote;

	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnSentenceResult OnSentenceResult;

	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnSettleResult OnSettleResult;

	/** The board, on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnBountyBoard OnBountyBoard;

	/** The server's answer to RequestPostBounty, on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnBountyPostResult OnBountyPostResult;

	/** Fires on every machine when the tier or bounty flag changes. */
	UPROPERTY(BlueprintAssignable, Category = "Infamy")
	FDAOnInfamyNameplateChanged OnNameplateChanged;

private:
	UFUNCTION(Server, Reliable)
	void ServerRequestBountyBoard();

	UFUNCTION(Server, Reliable)
	void ServerPostBounty(APlayerState* Target, int64 Coins);

	UFUNCTION(Server, Reliable)
	void ServerReportCrimes();

	UFUNCTION(Server, Reliable)
	void ServerRedemptionQuote();

	UFUNCTION(Server, Reliable)
	void ServerSettleInfamy(int64 MaxCoins);

	UFUNCTION(Server, Reliable)
	void ServerServeSentence(EDASentenceKind Kind);

	UFUNCTION(Server, Reliable)
	void ServerSentenceActivity(FName ActivityId);

	UFUNCTION(Client, Reliable)
	void ClientSentenceActivityResult(EDASentenceActivityResult Result, FName ActivityId);

	UFUNCTION(Server, Reliable)
	void ServerEscape(EDAEscapeMethod Method);

	UFUNCTION(Server, Reliable)
	void ServerWager(int64 Coins);

	UFUNCTION(Server, Reliable)
	void ServerSurrender();

	UFUNCTION(Server, Reliable)
	void ServerArrest(APlayerState* Target);

	UFUNCTION(Server, Reliable)
	void ServerReclaimGear();

	UFUNCTION(Server, Reliable)
	void ServerBribeForGear(int64 Coins);

	UFUNCTION(Client, Reliable)
	void ClientJusticeRequestResult(FName What, bool bOk);

	UFUNCTION(Client, Reliable)
	void ClientEscapeResult(EDAEscapeResult Result);

	UFUNCTION(Client, Reliable)
	void ClientWagerResult(int64 Stake, int64 Payout);

	UFUNCTION(Client, Reliable)
	void ClientRedemptionQuote(EDARedemptionPath Path, int64 CoinsToClearAll, float JailSeconds, float HinderedSeconds);

	UFUNCTION(Client, Reliable)
	void ClientSentenceResult(EDARedemptionResult Result, EDASentenceKind Kind, float Seconds);

	UFUNCTION(Client, Reliable)
	void ClientSettleResult(EDARedemptionResult Result, int64 CoinsPaid);

	UFUNCTION(Client, Reliable)
	void ClientCrimesReported(int32 Count);

	UFUNCTION(Client, Reliable)
	void ClientBountyBoard(const TArray<FDABountyListing>& Listings);

	UFUNCTION(Client, Reliable)
	void ClientBountyPostResult(EDAPostBountyResult Result);

	/** Server: at most a few requests a second per player. */
	bool PassRateLimit();

	/** Server: builds the board for this player and sends it. */
	void SendBoard();

	double LastRequestTime = -1.0;

	UFUNCTION()
	void OnRep_Nameplate();

	UPROPERTY(ReplicatedUsing = OnRep_Nameplate)
	EDAInfamyTier Tier = EDAInfamyTier::Clean;

	UPROPERTY(ReplicatedUsing = OnRep_Nameplate)
	bool bHasBounty = false;
};
