// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Who holds coin or goods, as the economy journal counts it. A holder is a class of account, not one account: every
 * player's wallet is "PlayerWallets". World is the outside of the economy: coin or goods posted from World were made,
 * coin or goods posted to World were destroyed.
 */
namespace DAEconomyHolders
{
	inline const FName World(TEXT("World"));
	inline const FName PlayerWallets(TEXT("PlayerWallets"));
	inline const FName PlayerBanks(TEXT("PlayerBanks"));
	/** Goods in players' bags. */
	inline const FName PlayerBags(TEXT("PlayerBags"));
	/** Goods NPCs hold. */
	inline const FName NpcStores(TEXT("NpcStores"));
	inline const FName NpcPurses(TEXT("NpcPurses"));
	inline const FName MarketBooks(TEXT("MarketBooks"));
	inline const FName StallBooks(TEXT("StallBooks"));
	inline const FName TownTreasuries(TEXT("TownTreasuries"));
	inline const FName GuildTreasuries(TEXT("GuildTreasuries"));
	inline const FName BountyPots(TEXT("BountyPots"));
	inline const FName PublicWorks(TEXT("PublicWorks"));
	inline const FName Caravans(TEXT("Caravans"));
	/** Quest rewards a giver has set aside until the quest is turned in. */
	inline const FName QuestEscrow(TEXT("QuestEscrow"));
}

/** Why coin or goods moved. Every posting names one, and the journal knows what each one is allowed to do. */
namespace DAEconomyReasons
{
	inline const FName Unspecified(TEXT("Unspecified"));
	inline const FName ShopTrade(TEXT("ShopTrade"));
	inline const FName MerchantTrade(TEXT("MerchantTrade"));
	inline const FName HireWage(TEXT("HireWage"));
	inline const FName Bank(TEXT("Bank"));
	inline const FName Market(TEXT("Market"));
	/** Market listing fees and sales tax leaving the economy. */
	inline const FName MarketFees(TEXT("MarketFees"));
	/** Stall listing fees and sales tax that leave the economy (the part a town treasury had no room for). */
	inline const FName StallFees(TEXT("StallFees"));
	inline const FName Stall(TEXT("Stall"));
	inline const FName Guild(TEXT("Guild"));
	/** Territory claim, siege and upkeep costs leaving guild treasuries, and refunds of them. */
	inline const FName Territory(TEXT("Territory"));
	/** Taxes from a territory's towns to the guild that holds it. */
	inline const FName TerritoryTax(TEXT("TerritoryTax"));
	/** A giver setting a reward aside, or getting it back. */
	inline const FName QuestEscrow(TEXT("QuestEscrow"));
	/** A set-aside reward paid to the player who did the quest. */
	inline const FName QuestReward(TEXT("QuestReward"));
	/** A set-aside reward lost because its giver died. */
	inline const FName QuestForfeit(TEXT("QuestForfeit"));
	inline const FName QuestPenalty(TEXT("QuestPenalty"));
	inline const FName PublicWorks(TEXT("PublicWorks"));
	inline const FName Sabotage(TEXT("Sabotage"));
	inline const FName Tavern(TEXT("Tavern"));
	inline const FName RenownAmends(TEXT("RenownAmends"));
	inline const FName PlotClaim(TEXT("PlotClaim"));
	inline const FName PlotUpkeep(TEXT("PlotUpkeep"));
	inline const FName LoopReward(TEXT("LoopReward"));
	inline const FName CreatureLoot(TEXT("CreatureLoot"));
	inline const FName Theft(TEXT("Theft"));
	inline const FName Admin(TEXT("Admin"));
	inline const FName BountyEscrow(TEXT("BountyEscrow"));
	inline const FName BountyMinted(TEXT("BountyMinted"));
	inline const FName BountyForfeit(TEXT("BountyForfeit"));
	inline const FName JusticeSink(TEXT("JusticeSink"));
	inline const FName PrisonWinnings(TEXT("PrisonWinnings"));
	inline const FName CaravanSeed(TEXT("CaravanSeed"));
	inline const FName Caravan(TEXT("Caravan"));
}

/** What a reason may do. */
enum class EDAEconomyReasonKind : uint8
{
	/** Moves coin or goods between holders. Must sum to zero, and may never touch World. */
	Transfer,
	/** Makes coin or goods: may post out of World (World goes negative), never into it. */
	Faucet,
	/** Destroys coin or goods: may post into World, never out of it. */
	Sink,
	/** May make or destroy (a gambling house, an admin's hand). Still must sum to zero once World is counted. */
	FaucetOrSink,
};

DAGAMEPLAY_API const TCHAR* LexToString(EDAEconomyReasonKind Kind);

/**
 * Names why coin is moving for everything on this thread until it goes out of scope. Wallets post their changes under
 * the innermost scope (Unspecified when there is none), so a system names its flow with one line where it starts:
 *
 *     FDAEconomyReasonScope Why(DAEconomyReasons::ShopTrade);
 *
 * Scopes nest and restore the outer reason when they end. Server game thread only, like everything that moves coin.
 */
class DAGAMEPLAY_API FDAEconomyReasonScope
{
public:
	explicit FDAEconomyReasonScope(FName Reason);
	~FDAEconomyReasonScope();
	FDAEconomyReasonScope(const FDAEconomyReasonScope&) = delete;
	FDAEconomyReasonScope& operator=(const FDAEconomyReasonScope&) = delete;

	/** The innermost reason in force, or Unspecified. */
	static FName Current();

private:
	FName Previous;
};

/**
 * Double-entry bookkeeping for the whole server economy, as plain data.
 *
 * Every coin or item that moves is posted at least twice: once where it left and once where it arrived, under the
 * same reason. Making or destroying something posts its other side to World. So for every reason, the postings of
 * one asset in one window always sum to zero, and only reasons that are faucets or sinks ever touch World. Any
 * reason that does not sum to zero, any reason nobody registered, and any transfer that touches World is a hole in
 * the economy that the auditor reports (FDAEconomyAuditor::AuditJournal).
 *
 * The journal also keeps a running balance per holder and asset since the last rebase, which the auditor compares
 * with what the holders really hold (FDAEconomyAuditor::Reconcile): the books checking the vaults, and the vaults
 * checking the books.
 *
 * No world or UObject. UDAEconomySubsystem owns one on the server.
 */
class DAGAMEPLAY_API FDAEconomyJournal
{
public:
	/** One holder's side of one reason in the current window. Coin is the asset NAME_None. */
	using FHolderDeltas = TMap<FName, int64>;
	/** Asset -> holder -> net delta. */
	using FAssetDeltas = TMap<FName, FHolderDeltas>;

	FDAEconomyJournal();

	/** Registers (or re-registers) what a reason may do. The constructor registers the reasons in DAEconomyReasons. */
	void RegisterReason(FName Reason, EDAEconomyReasonKind Kind);

	/** Sets bOutKnown and returns the reason's kind (Transfer when unknown). */
	EDAEconomyReasonKind GetKind(FName Reason, bool& bOutKnown) const;

	/** Posts a change in coin held by Holder. Zero deltas are ignored. A reason of NAME_None posts as Unspecified. */
	void PostCoin(FName Reason, FName Holder, int64 Delta);

	/** Posts a change in Count of ItemId held by Holder. */
	void PostItem(FName Reason, FName Holder, FName ItemId, int64 Delta);

	/** Posts both sides of a coin transfer at once: Amount leaves From and arrives at To. */
	void PostCoinTransfer(FName Reason, FName From, FName To, int64 Amount);

	/** Reason -> asset -> holder -> net delta, since the last ResetWindow. */
	const TMap<FName, FAssetDeltas>& GetWindow() const { return Window; }

	/** Gross volume (sum of absolute postings) per reason and asset in the window, for scaling how much a hole matters. */
	int64 GetWindowVolume(FName Reason, FName Asset) const;

	/** Running balance of Asset at Holder since the last Rebase. */
	int64 GetBalance(FName Holder, FName Asset = NAME_None) const;
	const TMap<FName, FHolderDeltas>& GetBalances() const { return Balances; }

	int64 GetWindowPostings() const { return WindowPostings; }
	int64 GetLifetimePostings() const { return LifetimePostings; }

	/** Starts a new audit window. Balances carry on. */
	void ResetWindow();

	/** Zeroes the running balances, after the auditor has taken a fresh measure of the holders. */
	void Rebase();

	/** Restores saved balances and counters (Persistence/DAEconomyWatchPersistence.h). */
	void RestoreBalances(const TMap<FName, FHolderDeltas>& InBalances, int64 InLifetimePostings);

private:
	void Post(FName Reason, FName Holder, FName Asset, int64 Delta);

	TMap<FName, EDAEconomyReasonKind> Kinds;
	TMap<FName, FAssetDeltas> Window;
	/** Reason -> asset -> gross volume. */
	TMap<FName, TMap<FName, int64>> Volume;
	/** Asset -> holder -> balance. Held as asset first so the auditor can walk one asset across holders. */
	TMap<FName, FHolderDeltas> Balances;
	int64 WindowPostings = 0;
	int64 LifetimePostings = 0;
};
