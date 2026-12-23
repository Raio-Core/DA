// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Extra admin commands ported from the admin-extras branch onto the admin suite's registry, roles and console:
// read-only views (zone, market, guilds, items), item removal (take) and, in development builds, killing a
// simulated NPC by ID (npckill). Each runs on the server after FDAAdminRegistry has checked the caller's role and
// changes state only through the same server APIs gameplay uses.

#include "DAAdminExtraViews.h"

#include "DAAdminCommands.h"
#include "DAAdminComponent.h"
#include "DAAdminSubsystem.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Economy/DAEconomyLedger.h"
#include "Economy/DAEconomySubsystem.h"
#include "Guilds/DAGuildRoster.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemTypes.h"
#include "Market/DAMarketSubsystem.h"
#include "Market/DAMarketTypes.h"
#include "Market/DARegionalMarket.h"
#include "Territory/DATerritoryMap.h"
#include "Territory/DATerritoryTypes.h"
#include "Zones/DAZoneRiskSubsystem.h"
#include "Zones/DAZoneRiskTypes.h"

// ---- Pure helpers (unit-tested in DAAdminExtraViewsTests.cpp) ----

TArray<FString> DAAdminExtraViews::FilterIds(const TArray<FName>& Ids, const FString& Filter)
{
	TArray<FString> MatchingIds;
	for (const FName Id : Ids)
	{
		const FString IdText = Id.ToString();
		if (Filter.IsEmpty() || IdText.Contains(Filter, ESearchCase::IgnoreCase))
		{
			MatchingIds.Add(IdText);
		}
	}
	return MatchingIds;
}

TArray<FString> DAAdminExtraViews::PackRows(const TArray<FString>& Names, int32 PerRow, int32 MaxNames)
{
	TArray<FString> Rows;
	const int32 Shown = FMath::Min(Names.Num(), FMath::Max(MaxNames, 0));
	const int32 Width = FMath::Max(PerRow, 1);
	for (int32 Start = 0; Start < Shown; Start += Width)
	{
		TArray<FString> Row;
		for (int32 NameIndex = Start; NameIndex < Start + Width && NameIndex < Shown; ++NameIndex)
		{
			Row.Add(Names[NameIndex]);
		}
		Rows.Add(FString::Join(Row, TEXT(", ")));
	}
	return Rows;
}

FString DAAdminExtraViews::JoinCapped(const TArray<FString>& Lines, int32 MaxLines)
{
	if (MaxLines < 0 || Lines.Num() <= MaxLines)
	{
		return FString::Join(Lines, TEXT("\n"));
	}
	TArray<FString> Kept;
	for (int32 LineIndex = 0; LineIndex < MaxLines; ++LineIndex)
	{
		Kept.Add(Lines[LineIndex]);
	}
	Kept.Add(TEXT("(more lines cut)"));
	return FString::Join(Kept, TEXT("\n"));
}

bool DAAdminExtraViews::ParseCount(const FString& Text, int64 Max, int64& OutCount)
{
	const FString Trimmed = Text.TrimStartAndEnd();
	if (Trimmed.IsEmpty() || Trimmed.Len() > 18)
	{
		return false;
	}
	for (int32 CharIndex = 0; CharIndex < Trimmed.Len(); ++CharIndex)
	{
		if (!FChar::IsDigit(Trimmed[CharIndex]))
		{
			return false;
		}
	}
	const int64 Value = FCString::Atoi64(*Trimmed);
	if (Value < 1 || Value > Max)
	{
		return false;
	}
	OutCount = Value;
	return true;
}

// ---- Command handlers ----

namespace DAAdminExtraViews
{
	static const FName ExtraCatInspect(TEXT("Inspect"));
	static const FName ExtraCatItems(TEXT("Items"));
	static const FName ExtraCatSpawning(TEXT("Spawning"));

	static FString ExtraLoc(const FVector& V)
	{
		return FString::Printf(TEXT("%.0f %.0f %.0f"), V.X, V.Y, V.Z);
	}

	static FDAAdminResult OkLines(const TArray<FString>& Lines)
	{
		return FDAAdminResult::Ok(JoinCapped(Lines));
	}

	/** "me", "self" or nothing is the caller; otherwise an exact name (any case), then a unique partial match. */
	static APlayerController* ExtraResolvePlayer(const FDAAdminContext& Ctx, const FString& Word, FString& OutError)
	{
		if (Word.IsEmpty() || Word.Equals(TEXT("me"), ESearchCase::IgnoreCase) || Word.Equals(TEXT("self"), ESearchCase::IgnoreCase))
		{
			if (!Ctx.Caller)
			{
				OutError = TEXT("Name a player; the server console has no body.");
			}
			return Ctx.Caller;
		}
		const AGameStateBase* GameState = Ctx.World ? Ctx.World->GetGameState() : nullptr;
		if (!GameState)
		{
			OutError = TEXT("No game state yet.");
			return nullptr;
		}
		APlayerController* Partial = nullptr;
		int32 PartialCount = 0;
		for (APlayerState* EachState : GameState->PlayerArray)
		{
			APlayerController* EachController = EachState ? EachState->GetPlayerController() : nullptr;
			if (!EachController)
			{
				continue;
			}
			const FString EachName = EachState->GetPlayerName();
			if (EachName.Equals(Word, ESearchCase::IgnoreCase))
			{
				return EachController;
			}
			if (EachName.Contains(Word, ESearchCase::IgnoreCase))
			{
				Partial = EachController;
				++PartialCount;
			}
		}
		if (PartialCount == 1)
		{
			return Partial;
		}
		OutError = PartialCount == 0
			? FString::Printf(TEXT("No player called \"%s\"."), *Word)
			: FString::Printf(TEXT("\"%s\" matches %d players; type more of the name."), *Word, PartialCount);
		return nullptr;
	}

	/** Staff may act on themselves and on anyone of a lower role, never on an equal or higher one (as takecoin). */
	static bool ExtraCanActOn(const FDAAdminContext& Ctx, const APlayerController* Target, FString& OutError)
	{
		if (!Target || Target == Ctx.Caller || Ctx.Role == EDAAdminRole::Owner)
		{
			return true;
		}
		const UDAAdminComponent* TargetAdmin = UDAAdminComponent::FindFor(Target);
		const EDAAdminRole TargetRole = TargetAdmin ? TargetAdmin->GetRole() : EDAAdminRole::None;
		if (TargetRole >= Ctx.Role)
		{
			OutError = FString::Printf(TEXT("%s is %s; you cannot do that to them."),
				*UDAAdminSubsystem::GetPlayerName(Target), *DAAdmin::RoleName(TargetRole));
			return false;
		}
		return true;
	}

	static FDAAdminResult ShowZone(FDAAdminContext& Ctx)
	{
		FString Error;
		APlayerController* Target = ExtraResolvePlayer(Ctx, Ctx.Args.Get(0), Error);
		const APawn* TargetPawn = Target ? Target->GetPawn() : nullptr;
		const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(Ctx.World);
		if (!TargetPawn || !Zones)
		{
			return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("No body, or no zone system in this world.") : Error);
		}
		const FVector Where = TargetPawn->GetActorLocation();
		const FDAZoneRiskInfo Info = Zones->GetZoneAt(Where);
		TArray<FString> Lines;
		Lines.Add(FString::Printf(TEXT("Zone at %s: %s%s, tier %s"), *ExtraLoc(Where),
			Info.DisplayName.IsEmpty() ? TEXT("(unnamed)") : *Info.DisplayName.ToString(),
			Info.bIsDefault ? TEXT(" (world default)") : TEXT(""),
			*UEnum::GetDisplayValueAsText(Info.Tier).ToString()));
		Lines.Add(FString::Printf(TEXT("Drops: %.0f%% of carried items, %.0f%% of worn gear; remains last %.0f s, killer-only for %.0f s"),
			Info.Rules.InventoryDropShare * 100.f, Info.Rules.EquipmentDropShare * 100.f,
			Info.Rules.ContainerLifetimeSeconds, Info.Rules.ExclusiveLootSeconds));
		return OkLines(Lines);
	}

	static FDAAdminResult ShowMarket(FDAAdminContext& Ctx)
	{
		const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(Ctx.World);
		if (!Markets)
		{
			return FDAAdminResult::Fail(TEXT("Markets are not running."));
		}
		TArray<FString> Lines;
		if (Ctx.Args.Num() == 0)
		{
			const TArray<FName> Regions = Markets->GetRegionIds();
			Lines.Add(FString::Printf(TEXT("%d market regions:"), Regions.Num()));
			for (const FName Region : Regions)
			{
				const FDARegionalMarket* Book = Markets->FindMarket(Region);
				Lines.Add(FString::Printf(TEXT("  %s  %s  %d open orders  %lld coins escrowed  fees %lld  tax %lld"), *Region.ToString(),
					Markets->IsRegionOpen(Region) ? TEXT("open") : TEXT("CLOSED"), Book ? Book->NumOpenOrders() : 0,
					Book ? Book->GetEscrowedCoins() : 0, Book ? Book->GetListingFeesCollected() : 0,
					Book ? Book->GetSalesTaxCollected() : 0));
			}
			return OkLines(Lines);
		}
		const FString RegionText = Ctx.Args.Get(0);
		const FDARegionalMarket* Book = Markets->FindMarket(FName(*RegionText));
		if (!Book)
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No market region \"%s\". Try: da market"), *RegionText));
		}
		if (Ctx.Args.Num() == 1)
		{
			const TArray<FDAMarketListing> Listings = Book->GetListings(0, 40);
			Lines.Add(FString::Printf(TEXT("%s: %d open orders, first %d items:"), *RegionText, Book->NumOpenOrders(), Listings.Num()));
			for (const FDAMarketListing& Listing : Listings)
			{
				Lines.Add(FString::Printf(TEXT("  %s  bid %lld  ask %lld  last %lld"), *Listing.ItemId.ToString(),
					Listing.BestBid, Listing.BestAsk, Listing.LastTradePrice));
			}
			return OkLines(Lines);
		}
		const FString ItemText = Ctx.Args.Get(1);
		const FName ItemId(*ItemText);
		const FDAMarketItemSummary Summary = Book->GetItemSummary(ItemId, 10);
		Lines.Add(FString::Printf(TEXT("%s in %s: last trade %lld, %lld traded, %lld held in escrow"), *ItemText, *RegionText,
			Summary.LastTradePrice, Summary.TradedQuantity, Book->GetEscrowedItems(ItemId)));
		for (const FDAMarketPriceLevel& Level : Summary.Asks)
		{
			Lines.Add(FString::Printf(TEXT("  ask %lld x %lld (%d orders)"), Level.UnitPrice, Level.Quantity, Level.OrderCount));
		}
		for (const FDAMarketPriceLevel& Level : Summary.Bids)
		{
			Lines.Add(FString::Printf(TEXT("  bid %lld x %lld (%d orders)"), Level.UnitPrice, Level.Quantity, Level.OrderCount));
		}
		if (Summary.Asks.IsEmpty() && Summary.Bids.IsEmpty())
		{
			Lines.Add(TEXT("  no open orders for that item"));
		}
		return OkLines(Lines);
	}

	static FDAAdminResult ShowGuilds(FDAAdminContext& Ctx)
	{
		const UDAGuildSubsystem* GuildSystem = UDAGuildSubsystem::Get(Ctx.World);
		if (!GuildSystem)
		{
			return FDAAdminResult::Fail(TEXT("Guilds are not running."));
		}
		const FDAGuildRoster& Roster = GuildSystem->GetRoster();
		const FDATerritoryMap& TerritoryMap = GuildSystem->GetTerritoryMap();
		const int64 Now = GuildSystem->GetNow();
		TArray<FString> Lines;
		Lines.Add(FString::Printf(TEXT("Guild clock %lld (hour of week %d): %d guilds, %d territories, %d sieges"), Now,
			FDATerritoryMap::HourOfWeek(Now), Roster.Guilds.Num(), TerritoryMap.Territories.Num(), TerritoryMap.Sieges.Num()));
		for (const auto& GuildPair : Roster.Guilds)
		{
			Lines.Add(FString::Printf(TEXT("  [%s] %s  %s  %d members  %lld coins"), *GuildPair.Value.Tag, *GuildPair.Value.Name,
				*GuildPair.Key.ToString(), GuildPair.Value.NumMembers(), GuildPair.Value.Treasury));
		}
		for (const auto& TerritoryPair : TerritoryMap.Territories)
		{
			const FDAGuild* OwnerGuild = Roster.FindGuild(TerritoryPair.Value.Owner);
			const FString OwnerText = OwnerGuild ? FString::Printf(TEXT("[%s]"), *OwnerGuild->Tag) : FString(TEXT("unowned"));
			const FString SiegeText = TerritoryPair.Value.SiegeId != 0 ? FString::Printf(TEXT(", siege %lld"), TerritoryPair.Value.SiegeId) : FString();
			Lines.Add(FString::Printf(TEXT("  territory %s: %s, window hour %d%s"), *TerritoryPair.Key.ToString(), *OwnerText,
				TerritoryPair.Value.WindowHourOfWeek, *SiegeText));
		}
		for (const auto& SiegePair : TerritoryMap.Sieges)
		{
			const FDASiege& Siege = SiegePair.Value;
			Lines.Add(FString::Printf(TEXT("  siege %lld at %s: %s vs %s, %s, starts in %lld s, ends in %lld s"), SiegePair.Key,
				*Siege.TerritoryId.ToString(), *Siege.Attacker.ToString(), *Siege.Defender.ToString(),
				*UEnum::GetDisplayValueAsText(Siege.Phase).ToString(), Siege.StartsAt - Now, Siege.EndsAt - Now));
		}
		return OkLines(Lines);
	}

	static FDAAdminResult ShowItems(FDAAdminContext& Ctx)
	{
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(Ctx.World);
		if (!Catalog)
		{
			return FDAAdminResult::Fail(TEXT("The item catalog is not loaded."));
		}
		const FString Filter = Ctx.Args.Get(0);
		const TArray<FString> MatchingIds = FilterIds(Catalog->GetItemIds(), Filter);
		TArray<FString> Lines;
		Lines.Add(FString::Printf(TEXT("%d of %d items%s:"), MatchingIds.Num(), Catalog->NumItems(),
			Filter.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" matching \"%s\""), *Filter)));
		Lines.Append(PackRows(MatchingIds, 8, 240));
		if (MatchingIds.Num() > 240)
		{
			Lines.Add(TEXT("(more items; add a filter)"));
		}
		return OkLines(Lines);
	}

	static FDAAdminResult TakeItems(FDAAdminContext& Ctx)
	{
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(Ctx.World);
		if (!Catalog)
		{
			return FDAAdminResult::Fail(TEXT("The item catalog is not loaded."));
		}
		const FString ItemText = Ctx.Args.Get(0);
		const FName ItemId(*ItemText);
		if (ItemId.IsNone() || !Catalog->FindItemDefinition(ItemId))
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No item with ID \"%s\". Try: da items"), *ItemText));
		}
		// Like give: an optional count, then an optional player.
		int64 Count = 1;
		int32 PlayerArg = 1;
		if (Ctx.Args.IsValidIndex(1) && Ctx.Args.Get(1).IsNumeric())
		{
			if (!ParseCount(Ctx.Args.Get(1), 100000, Count))
			{
				return FDAAdminResult::Fail(TEXT("Count must be 1 to 100000."));
			}
			PlayerArg = 2;
		}
		FString Error;
		APlayerController* Target = ExtraResolvePlayer(Ctx, Ctx.Args.Get(PlayerArg), Error);
		ADAPlayerState* TargetState = Target ? Target->GetPlayerState<ADAPlayerState>() : nullptr;
		UDAInventoryComponent* Inventory = TargetState ? TargetState->GetInventoryComponent() : nullptr;
		if (!Inventory)
		{
			return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("That player has no bag.") : Error);
		}
		if (!ExtraCanActOn(Ctx, Target, Error))
		{
			return FDAAdminResult::Fail(Error);
		}
		const EDAInventoryResult Result = Inventory->RemoveItem(ItemId, static_cast<int32>(Count));
		if (Result != EDAInventoryResult::Success)
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("Could not take %lld %s: %s."), Count, *ItemId.ToString(),
				*UEnum::GetDisplayValueAsText(Result).ToString()));
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("Took %lld %s from %s (%d left)."), Count, *ItemId.ToString(),
			*UDAAdminSubsystem::GetPlayerName(Target), Inventory->CountItem(ItemId)));
	}

#if DA_WITH_DEV_CHEATS
	static FDAAdminResult KillSimNpc(FDAAdminContext& Ctx)
	{
		UDANpcSimulationSubsystem* Simulation = UDANpcSimulationSubsystem::Get(Ctx.World);
		if (!Simulation || !Simulation->IsSimulationRunning())
		{
			return FDAAdminResult::Fail(TEXT("The NPC simulation is not running."));
		}
		int64 NpcNumber = 0;
		if (!Ctx.Args.GetInt(0, NpcNumber) || NpcNumber <= 0)
		{
			return FDAAdminResult::Fail(TEXT("Usage: da npckill <npc id>  (IDs: da sim, da inspect npc <id>)"));
		}
		if (!Simulation->KillNpc(FDANpcId(NpcNumber)))
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No living NPC %lld."), NpcNumber));
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("NPC %lld is dead (permanent)."), NpcNumber));
	}
#endif

	static FDAAdminResult ShowEconomy(FDAAdminContext& Ctx)
	{
		UDAEconomySubsystem* Econ = UDAEconomySubsystem::Get(Ctx.World);
		if (!Econ)
		{
			return FDAAdminResult::Fail(TEXT("Economy dashboard is not running in this world."));
		}
		const FString Sub = Ctx.Args.Get(0);
		if (Sub.Equals(TEXT("flush"), ESearchCase::IgnoreCase))
		{
			const FDAEconomySnapshot Flushed = Econ->FlushHourlyLog();
			return FDAAdminResult::Ok(FString::Printf(TEXT("Flushed hourly window:\n%s"), *Flushed.FormatSummary()));
		}
		if (Sub.Equals(TEXT("history"), ESearchCase::IgnoreCase))
		{
			const TArray<FDAEconomySnapshot>& History = Econ->GetHourlyHistory();
			if (History.IsEmpty())
			{
				return FDAAdminResult::Ok(TEXT("No hourly economy snapshots logged yet. Current:\n") + Econ->CaptureSnapshot().FormatSummary());
			}
			TArray<FString> Lines;
			const int32 Start = FMath::Max(0, History.Num() - 10);
			for (int32 Index = Start; Index < History.Num(); ++Index)
			{
				Lines.Add(FString::Printf(TEXT("[%s] %s"), *History[Index].SampledAtUtc.ToString(TEXT("%H:%M")), *History[Index].FormatSummary(3)));
			}
			return FDAAdminResult::Ok(FString::Join(Lines, TEXT("\n")));
		}
		const FDAEconomySnapshot Now = Econ->CaptureSnapshot();
		return FDAAdminResult::Ok(FString::Printf(TEXT("Economy (logged snapshots: %d):\n%s"),
			Econ->GetHourlyHistory().Num(), *Now.FormatSummary()));
	}
}

namespace DAAdminBuiltins
{
	void RegisterExtraViews(FDAAdminRegistry& Registry)
	{
		using namespace DAAdminExtraViews;

		Registry.Register({TEXT("zone"), {TEXT("zoneinfo")}, TEXT("[player]"),
			TEXT("Read-only: the zone tier and death-drop rules where a player (default you) stands."),
			ExtraCatInspect, EDAAdminRole::Moderator, false, &ShowZone});

		Registry.Register({TEXT("market"), {TEXT("markets")}, TEXT("[region] [item id]"),
			TEXT("Read-only: market regions, one region's listings, or one item's order book."),
			ExtraCatInspect, EDAAdminRole::Moderator, false, &ShowMarket});

		Registry.Register({TEXT("guilds"), {TEXT("territories")}, TEXT(""),
			TEXT("Read-only: guilds, territories and sieges, with the guild clock."),
			ExtraCatInspect, EDAAdminRole::Moderator, false, &ShowGuilds});

		Registry.Register({TEXT("items"), {TEXT("itemids")}, TEXT("[filter]"),
			TEXT("Read-only: item IDs in the catalog, optionally only those containing the filter."),
			ExtraCatItems, EDAAdminRole::Moderator, false, &ShowItems});

		Registry.Register({TEXT("economy"), {TEXT("econ")}, TEXT("[history|flush]"),
			TEXT("Economy dashboard: live coin supply, faucets, sinks, wages, and hourly snapshots."),
			ExtraCatInspect, EDAAdminRole::Moderator, false, &ShowEconomy});

		Registry.Register({TEXT("take"), {TEXT("takeitem")}, TEXT("<item id> [count] [player]"),
			TEXT("Removes items from a bag (refunds, exploit clean-up)."),
			ExtraCatItems, EDAAdminRole::GameMaster, false, &TakeItems});

#if DA_WITH_DEV_CHEATS
		Registry.Register({TEXT("npckill"), {TEXT("killnpc")}, TEXT("<npc id>"),
			TEXT("Kills a simulated NPC by ID, for good. Developer builds only."),
			ExtraCatSpawning, EDAAdminRole::Developer, false, &KillSimNpc});
#endif
	}
}
