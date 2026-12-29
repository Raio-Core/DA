// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAEconomyAudit.generated.h"

class FDAEconomyJournal;

/** What an economy check found. */
UENUM(BlueprintType)
enum class EDAEconomyFindingKind : uint8
{
	/** A reason's postings of one asset did not sum to zero: something was made or lost with no other side. */
	UnbalancedReason,
	/** Coin or goods moved under a reason nobody registered (Unspecified, or a typo). */
	UnnamedFlow,
	/** A reason registered as a transfer made or destroyed something. */
	TransferTouchedWorld,
	/** A faucet destroyed something. */
	WrongWayFaucet,
	/** A sink made something. */
	WrongWaySink,
	/** What a holder really holds moved differently from what the journal says moved into and out of it. */
	HolderMismatch,
	/** A market's own books, index and escrow disagree (FDARegionalMarket::CheckInvariants). */
	MarketInvariant,
	/** Two traders keep trading at prices well off the market, one way. */
	OffMarketPair,
	/** Two traders trade the same goods back and forth with little real change. */
	WashTrading,
	/** One trader keeps receiving value from new or low-play accounts or from many givers. */
	Funnelling,
	/** One trader's trades are a large share of a market and keep pushing its price one way. */
	PriceManipulation,
};

DAGAMEPLAY_API const TCHAR* LexToString(EDAEconomyFindingKind Kind);

/** How the auditor weighs what it finds. Every check is a smooth curve, not a fixed line. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEconomyAuditRules
{
	GENERATED_BODY()

	/** A hole of this many coins counts as about 63% certain to matter, before the volume term. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Journal", meta = (ClampMin = "1.0"))
	float HoleScaleCoins = 25.f;

	/** The same for items, per item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Journal", meta = (ClampMin = "1.0"))
	float HoleScaleItems = 5.f;

	/** The hole scale also grows with how much moved under the reason: this share of its gross volume. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Journal", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HoleScaleOfVolume = 0.005f;

	/** How much an unnamed flow that still balances matters next to a real hole. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Journal", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float UnnamedWeight = 0.5f;

	/** A holder mismatch of this many coins counts as about 63% certain, before the holdings term. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Reconcile", meta = (ClampMin = "1.0"))
	float MismatchScaleCoins = 100.f;

	/** The mismatch scale also grows with what the holder holds: this share of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Reconcile", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MismatchScaleOfHoldings = 0.001f;

	/** How fast a flag's score follows what each audit finds (0..1). Lower = steadier, slower to open and to close. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Flags", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float Smoothing = 0.4f;

	/** A flag opens for review when its score reaches this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Flags", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpenLevel = 0.65f;

	/** An open flag closes when its score falls below this (lower than OpenLevel, so a flag does not flicker). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Flags", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CloseLevel = 0.3f;

	/** Most flags kept. The quietest closed ones go first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audit|Flags", meta = (ClampMin = "16"))
	int32 MaxFlags = 512;
};

/** One thing one check found this round. Severity is 0..1. */
struct DAGAMEPLAY_API FDAEconomyFinding
{
	EDAEconomyFindingKind Kind = EDAEconomyFindingKind::UnbalancedReason;
	/** The reason, holder, region or trader it is about. */
	FName Subject;
	/** A second party (the other trader of a pair), if any. */
	FName Other;
	/** The item, or NAME_None for coin. */
	FName Asset;
	int64 Amount = 0;
	float Severity = 0.f;
	FString Detail;
};

/** A lasting record of something that keeps turning up, for admins to review. Nothing acts on it automatically. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEconomyFlag
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	EDAEconomyFindingKind Kind = EDAEconomyFindingKind::UnbalancedReason;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	FName Subject;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	FName Other;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	FName Asset;

	/** Smoothed 0..1. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	float Score = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	int32 Hits = 0;

	/** Server time (seconds since the economy started counting, which survives restarts). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	double FirstSeen = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	double LastSeen = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	bool bOpen = false;

	/** An admin has looked at it. It stays, and reopens on its own if it closes and comes back. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	bool bAcknowledged = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	int64 LastAmount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	FString LastDetail;

	FString Describe() const;
};

/**
 * The economy checking itself and its parts checking each other, as plain data.
 *
 *  - AuditJournal: every reason must balance, only faucets and sinks may touch World, and every flow must be named.
 *  - Reconcile: for every holder the server can measure in full (market books, stall books, town and guild
 *    treasuries), what it holds now minus what it held at the last rebase must equal what the journal says moved.
 *    The journal checks the vaults and the vaults check the journal: a bug on either side shows as a mismatch.
 *  - Absorb: findings from these checks, the market invariant checks and the trade watch (FDATradeWatch) all feed one
 *    set of flags. Each flag's score is smoothed over audits, opens at OpenLevel and closes below CloseLevel, so a
 *    single odd moment never raises an alarm and a lasting problem always does.
 *
 * Flags are for people: they are logged and shown in the admin tools. Nothing here bans, blocks or reverses anything.
 */
class DAGAMEPLAY_API FDAEconomyAuditor
{
public:
	/** 1 - e^(-Magnitude / Scale): 0 for nothing, about 0.63 at Scale, near 1 well past it. */
	static float Severity(double Magnitude, double Scale);

	/** Checks the journal's current window. */
	static void AuditJournal(const FDAEconomyJournal& Journal, const FDAEconomyAuditRules& Rules, TArray<FDAEconomyFinding>& OutFindings);

	/**
	 * Checks each holder in MeasuredNow against the journal: (MeasuredNow - Baseline) must equal the journal's balance
	 * for that holder. Holders with no baseline are skipped (they start being checked after the next rebase).
	 */
	void Reconcile(const TMap<FName, int64>& MeasuredNow, const FDAEconomyJournal& Journal, const FDAEconomyAuditRules& Rules,
		TArray<FDAEconomyFinding>& OutFindings) const;

	/** Takes MeasuredNow as the new baseline. Call together with FDAEconomyJournal::Rebase. */
	void SetBaseline(const TMap<FName, int64>& MeasuredNow) { Baseline = MeasuredNow; }
	const TMap<FName, int64>& GetBaseline() const { return Baseline; }

	/** Folds one round of findings into the flags at time Now. Returns the flags that opened this round. */
	TArray<FDAEconomyFlag> Absorb(const TArray<FDAEconomyFinding>& Findings, double Now, const FDAEconomyAuditRules& Rules);

	const TMap<FString, FDAEconomyFlag>& GetFlags() const { return Flags; }
	int32 NumOpenFlags() const;

	/** Marks a flag as seen by an admin. False if no flag has that key. */
	bool Acknowledge(const FString& Key);

	static FString MakeKey(EDAEconomyFindingKind Kind, FName Subject, FName Other, FName Asset);

	/** Restores saved state (Persistence/DAEconomyWatchPersistence.h). */
	void Restore(const TMap<FName, int64>& InBaseline, const TArray<FDAEconomyFlag>& InFlags);

private:
	TMap<FName, int64> Baseline;
	TMap<FString, FDAEconomyFlag> Flags;
};
