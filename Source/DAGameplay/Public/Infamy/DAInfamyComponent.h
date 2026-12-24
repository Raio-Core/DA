// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Infamy/DAInfamyTypes.h"
#include "Infamy/DABountyBoard.h"
#include "Infamy/DABountyListing.h"
#include "DAInfamyComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnInfamyNameplateChanged, EDAInfamyTier, Tier, bool, bHasBounty);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnBountyBoard, const TArray<FDABountyListing>&, Listings);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnBountyPostResult, EDAPostBountyResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnCrimesReported, int32, Count);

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
