// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Handlers for the extra admin commands (see DAAdminExtras.h for which ship and which are development-only).
// Like the core commands, each runs on the server after FDAAdminRegistry has checked the caller's role, validates
// its own arguments against server data, and changes state only through the same server APIs gameplay uses.

#include "DAAdminExtras.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DAAdmin.h"
#include "DAAdminBlock.h"
#include "DAAdminBuildPresets.h"
#include "DAAdminBuildSettings.h"
#include "DAAdminBuildSubsystem.h"
#include "DAAdminCommands.h"
#include "DAAdminComponent.h"
#include "DAAdminPrefabSet.h"
#include "DAAdminSubsystem.h"
#include "DAAttributeSet.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Market/DAMarketSubsystem.h"
#include "Market/DARegionalMarket.h"
#include "Materials/MaterialInterface.h"
#include "Territory/DATerritoryMap.h"
#include "World/DAWorldEnvironment.h"
#include "World/DAWorldTime.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAAdminExtrasPrivate
{
	/** Collects reply lines; the result is one message with a line per entry. */
	struct FLines
	{
		TArray<FString> Lines;
		void Add(const FString& Line) { if (Lines.Num() < 120) { Lines.Add(Line); } else if (Lines.Num() == 120) { Lines.Add(TEXT("(more lines cut)")); } }
		FDAAdminResult Ok() const { return FDAAdminResult::Ok(FString::Join(Lines, TEXT("\n"))); }
	};

	FString Loc(const FVector& V) { return FString::Printf(TEXT("%.0f %.0f %.0f"), V.X, V.Y, V.Z); }

	/** "me" or nothing is the caller; otherwise an exact name (any case) or a name fragment only one player has. */
	APlayerController* ResolvePlayer(const FDAAdminContext& Ctx, const FString& Word, FString& OutError)
	{
		if (Word.IsEmpty() || Word.Equals(TEXT("me"), ESearchCase::IgnoreCase))
		{
			if (!Ctx.Caller)
			{
				OutError = TEXT("Name a player; the server console has no body.");
			}
			return Ctx.Caller;
		}
		const AGameStateBase* GameState = Ctx.World ? Ctx.World->GetGameState() : nullptr;
		APlayerController* Partial = nullptr;
		int32 PartialCount = 0;
		if (GameState)
		{
			for (APlayerState* PlayerState : GameState->PlayerArray)
			{
				APlayerController* Controller = PlayerState ? PlayerState->GetPlayerController() : nullptr;
				if (!Controller)
				{
					continue;
				}
				if (PlayerState->GetPlayerName().Equals(Word, ESearchCase::IgnoreCase))
				{
					return Controller;
				}
				if (PlayerState->GetPlayerName().Contains(Word, ESearchCase::IgnoreCase))
				{
					Partial = Controller;
					++PartialCount;
				}
			}
		}
		if (PartialCount == 1)
		{
			return Partial;
		}
		OutError = PartialCount == 0 ? FString::Printf(TEXT("No player called \"%s\"."), *Word)
			: FString::Printf(TEXT("\"%s\" matches %d players; type more of the name."), *Word, PartialCount);
		return nullptr;
	}

	FString NameOf(const APlayerController* Controller)
	{
		return UDAAdminSubsystem::GetPlayerName(Controller);
	}

	bool ParseNumber(const FDAAdminArgs& Args, int32 Index, double Min, double Max, double& Out, FString& OutError)
	{
		double Value = 0.0;
		if (!Args.GetFloat(Index, Value) || !FMath::IsFinite(Value) || Value < Min || Value > Max)
		{
			OutError = FString::Printf(TEXT("\"%s\" is not a number from %g to %g."), *Args.Get(Index), Min, Max);
			return false;
		}
		Out = Value;
		return true;
	}

	bool ParseCount(const FDAAdminArgs& Args, int32 Index, int64 Max, int64& Out, FString& OutError)
	{
		int64 Value = 0;
		if (!Args.GetInt(Index, Value) || Value < 1 || Value > Max)
		{
			OutError = FString::Printf(TEXT("\"%s\" is not a count from 1 to %lld."), *Args.Get(Index), Max);
			return false;
		}
		Out = Value;
		return true;
	}

	UDANpcSimulationSubsystem* RunningSim(UWorld* World)
	{
		UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(World);
		return Sim && Sim->IsSimulationRunning() ? Sim : nullptr;
	}

	FString DescribePerson(const FDAPersonRef& Person, bool bKnown)
	{
		if (!bKnown || !Person.IsValid())
		{
			return TEXT("someone");
		}
		return FString::Printf(TEXT("%s %lld"), Person.IsNpc() ? TEXT("npc") : TEXT("player"), Person.Id);
	}

	// ---- Views (ship, staff only) ----

	FDAAdminResult Stats(FDAAdminContext& Ctx)
	{
		FString Error;
		APlayerController* Target = ResolvePlayer(Ctx, Ctx.Args.Get(0), Error);
		ADAPlayerState* PlayerState = Target ? Target->GetPlayerState<ADAPlayerState>() : nullptr;
		if (!PlayerState)
		{
			return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("That player has no player state yet.") : Error);
		}
		FLines Out;
		Out.Add(FString::Printf(TEXT("%s  (%s)"), *NameOf(Target), *UDAAdminSubsystem::GetPlayerId(Target)));

		const APawn* Pawn = Target->GetPawn();
		if (const ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			const UCharacterMovementComponent* Moves = Character->GetCharacterMovement();
			Out.Add(FString::Printf(TEXT("At %s, speed %.0f, mode %s"), *Loc(Pawn->GetActorLocation()), Pawn->GetVelocity().Size(),
				Moves ? *Moves->GetMovementName() : TEXT("?")));
		}
		else
		{
			Out.Add(TEXT("No body (dead or spectating)."));
		}

		if (const UAbilitySystemComponent* ASC = PlayerState->GetAbilitySystemComponent())
		{
			TArray<FString> Row;
			for (TFieldIterator<FProperty> It(UDAAttributeSet::StaticClass()); It; ++It)
			{
				if (!FGameplayAttribute::IsGameplayAttributeDataProperty(*It))
				{
					continue;
				}
				const FGameplayAttribute Attribute(*It);
				if (Attribute == UDAAttributeSet::GetIncomingDamageAttribute())
				{
					continue;
				}
				const float Current = ASC->GetNumericAttribute(Attribute);
				const float Base = ASC->GetNumericAttributeBase(Attribute);
				Row.Add(FMath::IsNearlyEqual(Current, Base) ? FString::Printf(TEXT("%s %.1f"), *It->GetName(), Current)
					: FString::Printf(TEXT("%s %.1f (base %.1f)"), *It->GetName(), Current, Base));
				if (Row.Num() == 4)
				{
					Out.Add(FString::Join(Row, TEXT("   ")));
					Row.Reset();
				}
			}
			if (Row.Num() > 0)
			{
				Out.Add(FString::Join(Row, TEXT("   ")));
			}
			Out.Add(FString::Printf(TEXT("Tags: %s"), *ASC->GetOwnedGameplayTags().ToStringSimple()));
		}

		const UDAWalletComponent* Wallet = PlayerState->GetWalletComponent();
		const UDAInventoryComponent* Inventory = PlayerState->GetInventoryComponent();
		int32 UsedSlots = 0;
		if (Inventory)
		{
			for (const FDAInventorySlot& Slot : Inventory->GetInventory().Slots)
			{
				UsedSlots += Slot.IsEmpty() ? 0 : 1;
			}
		}
		Out.Add(FString::Printf(TEXT("Coin %lld   bag %d/%d slots, weight %.1f"), Wallet ? Wallet->GetCoins() : 0, UsedSlots,
			Inventory ? Inventory->GetInventory().Slots.Num() : 0, Inventory ? Inventory->GetTotalWeight() : 0.f));

		if (const UDAInfamySubsystem* InfamySystem = UDAInfamySubsystem::Get(Ctx.World))
		{
			Out.Add(FString::Printf(TEXT("Infamy %.1f (%s), %d bounties on them"), InfamySystem->GetInfamy(PlayerState),
				*UEnum::GetDisplayValueAsText(InfamySystem->GetInfamyTier(PlayerState)).ToString(), InfamySystem->GetBountiesOn(PlayerState).Num()));
		}
		if (const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(Ctx.World); Zones && Pawn)
		{
			Out.Add(FString::Printf(TEXT("Zone tier %s"), *UEnum::GetDisplayValueAsText(Zones->GetTierAt(Pawn->GetActorLocation())).ToString()));
		}
		if (const UDAGuildSubsystem* GuildSystem = UDAGuildSubsystem::Get(Ctx.World))
		{
			const FDAGuild* Guild = GuildSystem->GetRoster().FindGuildOf(FDAPlayerKey::FromPlayerState(PlayerState));
			Out.Add(Guild ? FString::Printf(TEXT("Guild [%s] %s"), *Guild->Tag, *Guild->Name) : FString(TEXT("No guild")));
		}
		if (const UDAAdminComponent* Admin = UDAAdminComponent::FindFor(Target))
		{
			Out.Add(FString::Printf(TEXT("Admin: %s, god %s, movement %s x%.2f"), *DAAdmin::RoleName(Admin->GetRole()), Admin->IsGodMode() ? TEXT("on") : TEXT("off"),
				*UEnum::GetDisplayValueAsText(Admin->GetMoveMode()).ToString(), Admin->GetSpeedMultiplier()));
		}
		return Out.Ok();
	}

	FDAAdminResult Zone(FDAAdminContext& Ctx)
	{
		FString Error;
		APlayerController* Target = ResolvePlayer(Ctx, Ctx.Args.Get(0), Error);
		const APawn* Pawn = Target ? Target->GetPawn() : nullptr;
		const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(Ctx.World);
		if (!Pawn || !Zones)
		{
			return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("No body, or no zone system in this world.") : Error);
		}
		const FDAZoneRiskInfo Info = Zones->GetZoneAt(Pawn->GetActorLocation());
		FLines Out;
		Out.Add(FString::Printf(TEXT("Zone at %s: %s%s, tier %s"), *Loc(Pawn->GetActorLocation()),
			Info.DisplayName.IsEmpty() ? TEXT("(unnamed)") : *Info.DisplayName.ToString(), Info.bIsDefault ? TEXT(" (world default)") : TEXT(""),
			*UEnum::GetDisplayValueAsText(Info.Tier).ToString()));
		Out.Add(FString::Printf(TEXT("Drops: %.0f%% of carried items, %.0f%% of worn gear; remains last %.0f s, killer-only for %.0f s"),
			Info.Rules.InventoryDropShare * 100.f, Info.Rules.EquipmentDropShare * 100.f, Info.Rules.ContainerLifetimeSeconds, Info.Rules.ExclusiveLootSeconds));
#if !UE_BUILD_SHIPPING
		EDAZoneRiskTier Forced = EDAZoneRiskTier::Safe;
		if (Zones->DevGetTierOverride(Forced))
		{
			Out.Add(FString::Printf(TEXT("Admin override on: every death uses %s. \"da zonetier off\" undoes it."), *UEnum::GetDisplayValueAsText(Forced).ToString()));
		}
#endif
		return Out.Ok();
	}

	FDAAdminResult Npc(FDAAdminContext& Ctx)
	{
		const UDANpcSimulationSubsystem* Simulation = RunningSim(Ctx.World);
		int64 Id = 0;
		FDANpcRecord Record;
		if (!Simulation || !Ctx.Args.GetInt(0, Id) || !Simulation->GetNpc(FDANpcId(Id), Record))
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No NPC \"%s\". Try: da npcs"), *Ctx.Args.Get(0)));
		}
		FLines Out;
		Out.Add(FString::Printf(TEXT("#%lld %s [%s] %s, %s, faction %s, home %s at %s"), Record.Id.Value, *Record.DisplayName, *Record.ArchetypeId.ToString(),
			Record.bAlive ? TEXT("alive") : TEXT("DEAD"), *UEnum::GetDisplayValueAsText(Record.Standing).ToString(), *Record.FactionId.ToString(),
			*Record.HomeRegion.ToString(), *Loc(Record.HomeLocation)));
		Out.Add(FString::Printf(TEXT("Needs: hunger %.2f  rest %.2f  safety %.2f   action %s %s (%.0f s left)  starving %.0f s"),
			Record.Needs.Hunger, Record.Needs.Rest, Record.Needs.Safety, *UEnum::GetDisplayValueAsText(Record.Action).ToString(), *Record.CurrentRecipeId.ToString(),
			Record.ActionRemainingSeconds, Record.StarvingSeconds));
		TArray<FString> Carried;
		for (const FDAInventorySlot& Slot : Record.Inventory.Slots)
		{
			if (!Slot.IsEmpty())
			{
				Carried.Add(FString::Printf(TEXT("%d %s"), Slot.Count, *Slot.ItemId.ToString()));
			}
		}
		Out.Add(FString::Printf(TEXT("Coin %lld; carries: %s"), Record.Coins, Carried.IsEmpty() ? TEXT("nothing") : *FString::Join(Carried, TEXT(", "))));
		TArray<FString> Family;
		for (const FDANpcId Relative : Simulation->GetRelatives(Record.Id))
		{
			Family.Add(FString::Printf(TEXT("%lld (%s)"), Relative.Value, *UEnum::GetDisplayValueAsText(Simulation->GetKinship(Record.Id, Relative)).ToString()));
		}
		Out.Add(FString::Printf(TEXT("Family: %s"), Family.IsEmpty() ? TEXT("none") : *FString::Join(Family, TEXT(", "))));
		Out.Add(FString::Printf(TEXT("Memories: %d"), Record.Memories.Num()));
		int32 Shown = 0;
		for (const FDANpcMemory& Memory : Record.Memories)
		{
			if (++Shown > 25)
			{
				Out.Add(TEXT("  ..."));
				break;
			}
			Out.Add(FString::Printf(TEXT("  %s: %s -> %s in %s, severity %.2f, %s hops %d, confidence %.2f%s"),
				*UEnum::GetDisplayValueAsText(Memory.Fact.Kind).ToString(), *DescribePerson(Memory.Fact.Actor, Memory.bKnowsActor),
				*DescribePerson(Memory.Fact.Target, Memory.bKnowsTarget), Memory.bKnowsRegion ? *Memory.Fact.Region.ToString() : TEXT("?"),
				Memory.Fact.Severity, *UEnum::GetDisplayValueAsText(Memory.Source).ToString(), Memory.Hops, Memory.Confidence,
				Memory.bDistorted ? TEXT(" [distorted]") : TEXT("")));
		}
		return Out.Ok();
	}

	FDAAdminResult Npcs(FDAAdminContext& Ctx)
	{
		const UDANpcSimulationSubsystem* Simulation = RunningSim(Ctx.World);
		const APawn* Pawn = Ctx.Caller ? Ctx.Caller->GetPawn() : nullptr;
		double RadiusMetres = 50.0;
		FString Error;
		if (Ctx.Args.Num() > 0 && !ParseNumber(Ctx.Args, 0, 1.0, 5000.0, RadiusMetres, Error))
		{
			return FDAAdminResult::Fail(Error);
		}
		if (!Simulation || !Pawn)
		{
			return FDAAdminResult::Fail(TEXT("No NPC simulation running, or you have no body."));
		}
		const FVector Origin = Pawn->GetActorLocation();
		const TArray<FDANpcId> Ids = Simulation->GetAliveNpcsNear(Origin, static_cast<float>(RadiusMetres * 100.0));
		FLines Out;
		Out.Add(FString::Printf(TEXT("%d living NPCs within %.0f m:"), Ids.Num(), RadiusMetres));
		int32 Shown = 0;
		for (const FDANpcId Id : Ids)
		{
			FDANpcRecord Record;
			if (!Simulation->GetNpc(Id, Record))
			{
				continue;
			}
			if (++Shown > 60)
			{
				Out.Add(TEXT("  ..."));
				break;
			}
			Out.Add(FString::Printf(TEXT("  #%lld %s [%s] %s  hunger %.2f rest %.2f safety %.2f  home %.0f m"), Id.Value, *Record.DisplayName,
				*Record.ArchetypeId.ToString(), *UEnum::GetDisplayValueAsText(Record.Action).ToString(), Record.Needs.Hunger, Record.Needs.Rest, Record.Needs.Safety,
				FVector::Dist(Origin, Record.HomeLocation) / 100.0));
		}
		return Out.Ok();
	}

	FDAAdminResult Market(FDAAdminContext& Ctx)
	{
		const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(Ctx.World);
		if (!Markets)
		{
			return FDAAdminResult::Fail(TEXT("Markets are not running."));
		}
		FLines Out;
		if (Ctx.Args.Num() == 0)
		{
			const TArray<FName> Regions = Markets->GetRegionIds();
			Out.Add(FString::Printf(TEXT("%d market regions:"), Regions.Num()));
			for (const FName Region : Regions)
			{
				const FDARegionalMarket* RegionMarket = Markets->FindMarket(Region);
				Out.Add(FString::Printf(TEXT("  %s  %s  %d open orders  %lld coins escrowed  fees %lld  tax %lld"), *Region.ToString(),
					Markets->IsRegionOpen(Region) ? TEXT("open") : TEXT("CLOSED"), RegionMarket ? RegionMarket->NumOpenOrders() : 0,
					RegionMarket ? RegionMarket->GetEscrowedCoins() : 0, RegionMarket ? RegionMarket->GetListingFeesCollected() : 0,
					RegionMarket ? RegionMarket->GetSalesTaxCollected() : 0));
			}
			return Out.Ok();
		}
		const FDARegionalMarket* RegionMarket = Markets->FindMarket(FName(*Ctx.Args.Get(0)));
		if (!RegionMarket)
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No market region \"%s\". Try: da market"), *Ctx.Args.Get(0)));
		}
		if (Ctx.Args.Num() == 1)
		{
			const TArray<FDAMarketListing> Listings = RegionMarket->GetListings(0, 40);
			Out.Add(FString::Printf(TEXT("%s: %d open orders, first %d items:"), *Ctx.Args.Get(0), RegionMarket->NumOpenOrders(), Listings.Num()));
			for (const FDAMarketListing& Listing : Listings)
			{
				Out.Add(FString::Printf(TEXT("  %s  bid %lld  ask %lld  last %lld"), *Listing.ItemId.ToString(), Listing.BestBid, Listing.BestAsk, Listing.LastTradePrice));
			}
			return Out.Ok();
		}
		const FName ItemId(*Ctx.Args.Get(1));
		const FDAMarketItemSummary Summary = RegionMarket->GetItemSummary(ItemId, 10);
		Out.Add(FString::Printf(TEXT("%s in %s: last trade %lld, %lld traded, %lld held in escrow"), *Ctx.Args.Get(1), *Ctx.Args.Get(0),
			Summary.LastTradePrice, Summary.TradedQuantity, RegionMarket->GetEscrowedItems(ItemId)));
		for (const FDAMarketPriceLevel& Level : Summary.Asks)
		{
			Out.Add(FString::Printf(TEXT("  ask %lld x %lld (%d orders)"), Level.UnitPrice, Level.Quantity, Level.OrderCount));
		}
		for (const FDAMarketPriceLevel& Level : Summary.Bids)
		{
			Out.Add(FString::Printf(TEXT("  bid %lld x %lld (%d orders)"), Level.UnitPrice, Level.Quantity, Level.OrderCount));
		}
		if (Summary.Asks.IsEmpty() && Summary.Bids.IsEmpty())
		{
			Out.Add(TEXT("  no open orders for that item"));
		}
		return Out.Ok();
	}

	FDAAdminResult Guilds(FDAAdminContext& Ctx)
	{
		const UDAGuildSubsystem* GuildSystem = UDAGuildSubsystem::Get(Ctx.World);
		if (!GuildSystem)
		{
			return FDAAdminResult::Fail(TEXT("Guilds are not running."));
		}
		const FDAGuildRoster& Roster = GuildSystem->GetRoster();
		const FDATerritoryMap& Map = GuildSystem->GetTerritoryMap();
		const int64 Now = GuildSystem->GetNow();
		FLines Out;
		Out.Add(FString::Printf(TEXT("Guild clock %lld (hour of week %d): %d guilds, %d territories, %d sieges"), Now, FDATerritoryMap::HourOfWeek(Now),
			Roster.Guilds.Num(), Map.Territories.Num(), Map.Sieges.Num()));
		for (const auto& Pair : Roster.Guilds)
		{
			Out.Add(FString::Printf(TEXT("  [%s] %s  %s  %d members  %lld coins"), *Pair.Value.Tag, *Pair.Value.Name, *Pair.Key.ToString(),
				Pair.Value.NumMembers(), Pair.Value.Treasury));
		}
		for (const auto& Pair : Map.Territories)
		{
			const FDAGuild* Owner = Roster.FindGuild(Pair.Value.Owner);
			Out.Add(FString::Printf(TEXT("  territory %s: %s, window hour %d%s"), *Pair.Key.ToString(),
				Owner ? *FString::Printf(TEXT("[%s]"), *Owner->Tag) : TEXT("unowned"), Pair.Value.WindowHourOfWeek,
				Pair.Value.SiegeId != 0 ? *FString::Printf(TEXT(", siege %lld"), Pair.Value.SiegeId) : TEXT("")));
		}
		for (const auto& Pair : Map.Sieges)
		{
			const FDASiege& Siege = Pair.Value;
			Out.Add(FString::Printf(TEXT("  siege %lld at %s: %s vs %s, %s, starts in %lld s, ends in %lld s"), Pair.Key, *Siege.TerritoryId.ToString(),
				*Siege.Attacker.ToString(), *Siege.Defender.ToString(), *UEnum::GetDisplayValueAsText(Siege.Phase).ToString(), Siege.StartsAt - Now, Siege.EndsAt - Now));
		}
		return Out.Ok();
	}

	FDAAdminResult Sim(FDAAdminContext& Ctx)
	{
		FLines Out;
		if (const UDANpcSimulationSubsystem* Simulation = RunningSim(Ctx.World))
		{
			const FDASimClock& Clock = Simulation->GetClock();
			Out.Add(FString::Printf(TEXT("NPC sim: %s, sim time %.0f s, ratio %.2f, step %.0f s, %d NPCs (%d alive), dropped %.0f sim s"),
				Simulation->IsDevPaused() ? TEXT("PAUSED") : TEXT("running"), Simulation->GetSimTimeSeconds(), Clock.GetTimeRatio(), Clock.GetStepSimSeconds(),
				Simulation->NumNpcs(), Simulation->NumAliveNpcs(), Clock.GetDroppedSimSeconds()));
		}
		else
		{
			Out.Add(TEXT("NPC sim: not running."));
		}
		const UDAWorldEnvironmentSubsystem* EnvSystem = UDAWorldEnvironmentSubsystem::Get(Ctx.World);
		const ADAWorldEnvironment* Environment = EnvSystem ? EnvSystem->GetEnvironment() : nullptr;
		if (Environment)
		{
			const FDASkyState Sky = Environment->GetSkyState();
			Out.Add(FString::Printf(TEXT("World: second %.0f, day %d (%s), world hour %.2f, sky hour %.2f, daylight %.2f, ratio %.2f"),
				Environment->GetWorldSeconds(), Sky.DayNumber, *UEnum::GetDisplayValueAsText(Sky.Season).ToString(), Sky.WorldHour, Sky.Hour,
				Sky.Daylight, Environment->GetTimeRatio()));
		}
		else
		{
			Out.Add(TEXT("World: no environment actor."));
		}
		return Out.Ok();
	}

	FDAAdminResult Items(FDAAdminContext& Ctx)
	{
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(Ctx.World);
		if (!Catalog)
		{
			return FDAAdminResult::Fail(TEXT("The item catalog is not loaded."));
		}
		const FString Filter = Ctx.Args.Get(0);
		TArray<FString> Matches;
		for (const FName Id : Catalog->GetItemIds())
		{
			const FString Text = Id.ToString();
			if (Filter.IsEmpty() || Text.Contains(Filter, ESearchCase::IgnoreCase))
			{
				Matches.Add(Text);
			}
		}
		FLines Out;
		Out.Add(FString::Printf(TEXT("%d of %d items%s:"), Matches.Num(), Catalog->NumItems(),
			Filter.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" matching \"%s\""), *Filter)));
		for (int32 Start = 0; Start < Matches.Num() && Start < 240; Start += 8)
		{
			TArray<FString> Row;
			for (int32 Index = Start; Index < Start + 8 && Index < Matches.Num(); ++Index)
			{
				Row.Add(Matches[Index]);
			}
			Out.Add(FString::Join(Row, TEXT(", ")));
		}
		return Out.Ok();
	}

	// ---- Moderation that ships ----

	FDAAdminResult Take(FDAAdminContext& Ctx)
	{
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(Ctx.World);
		if (!Catalog)
		{
			return FDAAdminResult::Fail(TEXT("The item catalog is not loaded."));
		}
		const FName ItemId(*Ctx.Args.Get(0));
		if (!Catalog->FindItemDefinition(ItemId))
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No item \"%s\" in the catalog. Try: da items"), *Ctx.Args.Get(0)));
		}
		FString Error;
		int64 Count = 1;
		if (Ctx.Args.Num() > 1 && !ParseCount(Ctx.Args, 1, 10000, Count, Error))
		{
			return FDAAdminResult::Fail(Error);
		}
		APlayerController* Target = ResolvePlayer(Ctx, Ctx.Args.Get(2), Error);
		ADAPlayerState* PlayerState = Target ? Target->GetPlayerState<ADAPlayerState>() : nullptr;
		UDAInventoryComponent* Inventory = PlayerState ? PlayerState->GetInventoryComponent() : nullptr;
		if (!Inventory)
		{
			return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("That player has no bag.") : Error);
		}
		const EDAInventoryResult Result = Inventory->RemoveItem(ItemId, static_cast<int32>(Count));
		if (Result != EDAInventoryResult::Success)
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("Could not take %lld %s: %s."), Count, *ItemId.ToString(),
				*UEnum::GetDisplayValueAsText(Result).ToString()));
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("Took %lld %s from %s (%d left)."), Count, *ItemId.ToString(), *NameOf(Target), Inventory->CountItem(ItemId)));
	}

#if DA_WITH_DEV_CHEATS
	// ---- World, rules and economy (development builds only) ----

	FDAAdminResult SetAttr(FDAAdminContext& Ctx)
	{
		FGameplayAttribute Attribute;
		for (TFieldIterator<FProperty> It(UDAAttributeSet::StaticClass()); It; ++It)
		{
			if (FGameplayAttribute::IsGameplayAttributeDataProperty(*It) && It->GetName().Equals(Ctx.Args.Get(0), ESearchCase::IgnoreCase))
			{
				Attribute = FGameplayAttribute(*It);
			}
		}
		if (!Attribute.IsValid() || Attribute == UDAAttributeSet::GetIncomingDamageAttribute())
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No attribute \"%s\". Try: da stats"), *Ctx.Args.Get(0)));
		}
		double Value = 0.0;
		FString Error;
		if (!ParseNumber(Ctx.Args, 1, -1.0e6, 1.0e6, Value, Error))
		{
			return FDAAdminResult::Fail(Error);
		}
		APlayerController* Target = ResolvePlayer(Ctx, Ctx.Args.Get(2), Error);
		UAbilitySystemComponent* ASC = Target ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target->PlayerState) : nullptr;
		if (!ASC || !ASC->GetSet<UDAAttributeSet>())
		{
			return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("That player has no ability system yet.") : Error);
		}
		ASC->SetNumericAttributeBase(Attribute, static_cast<float>(Value));
		return FDAAdminResult::Ok(FString::Printf(TEXT("%s base %s = %.2f (now %.2f after effects and clamps)."), *NameOf(Target), *Attribute.GetName(),
			Value, ASC->GetNumericAttribute(Attribute)));
	}

	FDAAdminResult Infamy(FDAAdminContext& Ctx)
	{
		double Value = 0.0;
		FString Error;
		if (!ParseNumber(Ctx.Args, 0, 0.0, 1000000.0, Value, Error))
		{
			return FDAAdminResult::Fail(Error);
		}
		APlayerController* Target = ResolvePlayer(Ctx, Ctx.Args.Get(1), Error);
		UDAInfamySubsystem* InfamySystem = UDAInfamySubsystem::Get(Ctx.World);
		if (!Target)
		{
			return FDAAdminResult::Fail(Error);
		}
		if (!InfamySystem || !InfamySystem->DevSetInfamy(Target->PlayerState, static_cast<float>(Value)))
		{
			return FDAAdminResult::Fail(TEXT("Infamy is not running on this server, or the player has no ID."));
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("%s infamy %.1f (%s)."), *NameOf(Target), InfamySystem->GetInfamy(Target->PlayerState),
			*UEnum::GetDisplayValueAsText(InfamySystem->GetInfamyTier(Target->PlayerState)).ToString()));
	}

	FDAAdminResult ZoneTier(FDAAdminContext& Ctx)
	{
		UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(Ctx.World);
		if (!Zones)
		{
			return FDAAdminResult::Fail(TEXT("Zone risk is not running."));
		}
		const FString Choice = Ctx.Args.Get(0).ToLower();
		if (Choice == TEXT("off"))
		{
			Zones->DevSetTierOverride(false, EDAZoneRiskTier::Safe);
			return FDAAdminResult::Ok(TEXT("Zone override off; zones apply again."));
		}
		EDAZoneRiskTier Tier = EDAZoneRiskTier::Safe;
		if (Choice == TEXT("safe")) { Tier = EDAZoneRiskTier::Safe; }
		else if (Choice == TEXT("partial")) { Tier = EDAZoneRiskTier::Partial; }
		else if (Choice == TEXT("full")) { Tier = EDAZoneRiskTier::Full; }
		else
		{
			return FDAAdminResult::Fail(TEXT("Use safe, partial, full or off."));
		}
		Zones->DevSetTierOverride(true, Tier);
		return FDAAdminResult::Ok(FString::Printf(TEXT("Every death on this server now uses the %s tier. \"da zonetier off\" undoes it."), *Choice));
	}

	FDAAdminResult GuildCoins(FDAAdminContext& Ctx)
	{
		UDAGuildSubsystem* GuildSystem = UDAGuildSubsystem::Get(Ctx.World);
		int64 Coins = 0;
		FString Error;
		if (!GuildSystem || !ParseCount(Ctx.Args, 1, 1000000000LL, Coins, Error))
		{
			return FDAAdminResult::Fail(GuildSystem ? Error : FString(TEXT("Guilds are not running.")));
		}
		if (!GuildSystem->DevGrantTreasury(Ctx.Args.Get(0), Coins))
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No guild with tag %s."), *Ctx.Args.Get(0)));
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("Added %lld coins to [%s]."), Coins, *Ctx.Args.Get(0)));
	}

	FDAAdminResult Siege(FDAAdminContext& Ctx)
	{
		UDAGuildSubsystem* GuildSystem = UDAGuildSubsystem::Get(Ctx.World);
		const FString Which = Ctx.Args.Get(0).ToLower();
		const bool bStart = Which == TEXT("start");
		int64 SiegeId = 0;
		if (!GuildSystem || (!bStart && Which != TEXT("end")) || !Ctx.Args.GetInt(1, SiegeId))
		{
			return FDAAdminResult::Fail(TEXT("Usage: da siege <start|end> <siege id>  (IDs: da guilds)"));
		}
		const FDASiege* Found = GuildSystem->GetTerritoryMap().FindSiege(SiegeId);
		if (!Found || !Found->IsOpen())
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No open siege %lld. Try: da guilds"), SiegeId));
		}
		// Moving the guild clock lets the territory rules run the siege exactly as they would at that time.
		const int64 Delta = (bStart ? Found->StartsAt : Found->EndsAt) - GuildSystem->GetNow() + 1;
		if (Delta <= 0)
		{
			return FDAAdminResult::Ok(TEXT("That moment has already passed; the next guild tick handles it."));
		}
		if (Delta > 30 * 24 * 3600)
		{
			return FDAAdminResult::Fail(TEXT("That is more than 30 days ahead; use da guildclock in steps."));
		}
		GuildSystem->DevAdvanceClock(Delta);
		const FDASiege* After = GuildSystem->GetTerritoryMap().FindSiege(SiegeId);
		return FDAAdminResult::Ok(FString::Printf(TEXT("Guild clock moved %lld s. Siege %lld is now %s."), Delta, SiegeId,
			After ? *UEnum::GetDisplayValueAsText(After->Phase).ToString() : TEXT("gone")));
	}

	FDAAdminResult GuildClock(FDAAdminContext& Ctx)
	{
		UDAGuildSubsystem* GuildSystem = UDAGuildSubsystem::Get(Ctx.World);
		int64 Seconds = 0;
		FString Error;
		if (!GuildSystem || !ParseCount(Ctx.Args, 0, 30 * 24 * 3600, Seconds, Error))
		{
			return FDAAdminResult::Fail(GuildSystem ? Error : FString(TEXT("Guilds are not running.")));
		}
		GuildSystem->DevAdvanceClock(Seconds);
		return FDAAdminResult::Ok(FString::Printf(TEXT("Guild clock moved %lld s forward."), Seconds));
	}

	FDAAdminResult Time(FDAAdminContext& Ctx)
	{
		double Hour = 0.0;
		FString Error;
		if (!ParseNumber(Ctx.Args, 0, 0.0, 24.0, Hour, Error))
		{
			return FDAAdminResult::Fail(Error);
		}
		const UDAWorldEnvironmentSubsystem* EnvSystem = UDAWorldEnvironmentSubsystem::Get(Ctx.World);
		ADAWorldEnvironment* Environment = EnvSystem ? EnvSystem->GetEnvironment() : nullptr;
		if (!Environment || !Environment->DevSetHour(static_cast<float>(Hour)))
		{
			return FDAAdminResult::Fail(TEXT("No world environment in this level."));
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("Sky moved to %.1f h."), Hour));
	}

	FDAAdminResult SimPause(FDAAdminContext& Ctx)
	{
		UDANpcSimulationSubsystem* Simulation = RunningSim(Ctx.World);
		if (!Simulation)
		{
			return FDAAdminResult::Fail(TEXT("The NPC simulation is not running."));
		}
		bool bPause = !Simulation->IsDevPaused();
		if (Ctx.Args.Num() > 0 && !Ctx.Args.GetBool(0, bPause))
		{
			return FDAAdminResult::Fail(TEXT("Use on, off or nothing to toggle."));
		}
		Simulation->DevSetPaused(bPause);
		return FDAAdminResult::Ok(bPause ? TEXT("NPC simulation paused.") : TEXT("NPC simulation running."));
	}

	FDAAdminResult SimRatio(FDAAdminContext& Ctx)
	{
		UDANpcSimulationSubsystem* Simulation = RunningSim(Ctx.World);
		double Ratio = 4.0;
		FString Error;
		if (!Simulation || !ParseNumber(Ctx.Args, 0, 0.0, 1000.0, Ratio, Error))
		{
			return FDAAdminResult::Fail(Simulation ? Error : FString(TEXT("The NPC simulation is not running.")));
		}
		Simulation->DevSetTimeRatio(static_cast<float>(Ratio));
		return FDAAdminResult::Ok(FString::Printf(TEXT("Sim runs %.2f sim seconds per real second."), Ratio));
	}

	FDAAdminResult SimStep(FDAAdminContext& Ctx)
	{
		UDANpcSimulationSubsystem* Simulation = RunningSim(Ctx.World);
		double Minutes = 0.0;
		FString Error;
		if (!Simulation || !ParseNumber(Ctx.Args, 0, 1.0, 1440.0, Minutes, Error))
		{
			return FDAAdminResult::Fail(Simulation ? Error : FString(TEXT("The NPC simulation is not running.")));
		}
		const int32 Steps = Simulation->DevRunSimSeconds(Minutes * 60.0);
		return Steps > 0 ? FDAAdminResult::Ok(FString::Printf(TEXT("Ran %d simulation steps; sim time is now %.0f s."), Steps, Simulation->GetSimTimeSeconds()))
			: FDAAdminResult::Fail(TEXT("No steps ran (item catalog not loaded?)."));
	}

	FDAAdminResult NpcAdd(FDAAdminContext& Ctx)
	{
		UDANpcSimulationSubsystem* Simulation = RunningSim(Ctx.World);
		int64 Count = 1;
		FString Error;
		if (!Simulation)
		{
			return FDAAdminResult::Fail(TEXT("The NPC simulation is not running."));
		}
		if (Ctx.Args.Num() > 1 && !ParseCount(Ctx.Args, 1, 100, Count, Error))
		{
			return FDAAdminResult::Fail(Error);
		}
		const FName ArchetypeId(*Ctx.Args.Get(0));
		if (!Simulation->FindArchetype(ArchetypeId))
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No NPC archetype \"%s\"."), *Ctx.Args.Get(0)));
		}
		const APawn* Pawn = Ctx.Caller ? Ctx.Caller->GetPawn() : nullptr;
		FDANpcSpawnParams Params;
		Params.ArchetypeId = ArchetypeId;
		Params.HomeLocation = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
		TArray<FString> Ids;
		for (int64 Index = 0; Index < Count; ++Index)
		{
			const FDANpcId Id = Simulation->AddNpc(Params);
			if (Id.IsValid())
			{
				Ids.Add(FString::Printf(TEXT("%lld"), Id.Value));
			}
		}
		return Ids.Num() > 0 ? FDAAdminResult::Ok(FString::Printf(TEXT("Added %d %s: %s"), Ids.Num(), *Ctx.Args.Get(0), *FString::Join(Ids, TEXT(", "))))
			: FDAAdminResult::Fail(TEXT("The simulation refused to add them."));
	}

	FDAAdminResult NpcKill(FDAAdminContext& Ctx)
	{
		UDANpcSimulationSubsystem* Simulation = RunningSim(Ctx.World);
		int64 Id = 0;
		if (!Simulation || !Ctx.Args.GetInt(0, Id))
		{
			return FDAAdminResult::Fail(TEXT("Usage: da npckill <npc id>  (IDs: da npcs)"));
		}
		if (!Simulation->KillNpc(FDANpcId(Id)))
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No living NPC %lld."), Id));
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("NPC %lld is dead (permanent)."), Id));
	}

	// ---- Building (development builds only) ----

	/** Where to build: the surface the caller looks at (50 m), else 5 m ahead; snapped to their grid and yaw step. */
	bool BuildSpot(const FDAAdminContext& Ctx, const UDAAdminBuildSubsystem::FAdminState& State, FVector& OutOrigin, FRotator& OutRotation)
	{
		APlayerController* Controller = Ctx.Caller;
		if (!Controller || !Controller->GetPawn() || !Ctx.World)
		{
			return false;
		}
		FVector Eye;
		FRotator Aim;
		Controller->GetPlayerViewPoint(Eye, Aim);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminBuild), false, Controller->GetPawn());
		const FVector Point = Ctx.World->LineTraceSingleByChannel(Hit, Eye, Eye + Aim.Vector() * 5000.0, ECC_Visibility, Params)
			? Hit.ImpactPoint : Eye + Aim.Vector() * 500.0;
		OutOrigin = FVector(FDAAdminBuildMath::Snap(Point.X, State.GridSize), FDAAdminBuildMath::Snap(Point.Y, State.GridSize), Point.Z);
		OutRotation = FRotator(0.0, FDAAdminBuildMath::SnapYaw(Controller->GetControlRotation().Yaw, State.YawStep), 0.0);
		return true;
	}

	ADAAdminBlock* SpawnBlock(UWorld* World, const FTransform& Transform, EDAAdminShape Shape, UStaticMesh* MeshOverride, UMaterialInterface* Material)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADAAdminBlock* Block = World->SpawnActor<ADAAdminBlock>(ADAAdminBlock::StaticClass(), Transform, Params);
		if (Block)
		{
			Block->ServerSetLook(MeshOverride ? MeshOverride : Block->GetShapeMesh(static_cast<uint8>(Shape)), Material);
		}
		return Block;
	}

	FDAAdminResult Block(FDAAdminContext& Ctx)
	{
		UDAAdminBuildSubsystem* Build = UDAAdminBuildSubsystem::Get(Ctx.World);
		if (!Build)
		{
			return FDAAdminResult::Fail(TEXT("Building is not available in this world."));
		}
		int32 Next = 0;
		EDAAdminShape Shape = EDAAdminShape::Cube;
		if (Ctx.Args.Num() > 0 && DAAdminBuildPresets::ParseShape(Ctx.Args.Get(0), Shape))
		{
			Next = 1;
		}
		double Scale[3] = { 1.0, 1.0, 1.0 };
		const int32 Numbers = Ctx.Args.Num() - Next;
		if (Numbers != 0 && Numbers != 1 && Numbers != 3)
		{
			return FDAAdminResult::Fail(TEXT("Usage: da block [cube|cylinder|sphere|cone|plane] [scale] | [sx sy sz]"));
		}
		FString Error;
		for (int32 Axis = 0; Axis < Numbers; ++Axis)
		{
			if (!ParseNumber(Ctx.Args, Next + Axis, 0.1, 50.0, Scale[Axis], Error))
			{
				return FDAAdminResult::Fail(Error);
			}
		}
		if (Numbers == 1)
		{
			Scale[1] = Scale[2] = Scale[0];
		}
		FVector Origin;
		FRotator Rotation;
		if (!BuildSpot(Ctx, Build->GetState(Ctx.Caller), Origin, Rotation))
		{
			return FDAAdminResult::Fail(TEXT("You need a body to build."));
		}
		const FVector Size(FDAAdminBuildMath::ClampScale(Scale[0]), FDAAdminBuildMath::ClampScale(Scale[1]), FDAAdminBuildMath::ClampScale(Scale[2]));
		// Engine shapes are 1 m across with their pivot in the middle (the plane is flat): lift so it sits on the surface.
		const FVector Location = Origin + FVector(0.0, 0.0, Shape == EDAAdminShape::Plane ? 1.0 : Size.Z * 50.0);
		ADAAdminBlock* Placed = SpawnBlock(Ctx.World, FTransform(Rotation, Location, Size), Shape, nullptr, nullptr);
		if (!Placed)
		{
			return FDAAdminResult::Fail(TEXT("Could not spawn the block."));
		}
		Build->RecordPlacement(Ctx.Caller, { Placed });
		return FDAAdminResult::Ok(FString::Printf(TEXT("Placed a %s at %s (%d admin blocks)."), DAAdminBuildPresets::ShapeName(Shape), *Loc(Location), Build->NumPlaced()));
	}

	FDAAdminResult Prefab(FDAAdminContext& Ctx)
	{
		UDAAdminBuildSubsystem* Build = UDAAdminBuildSubsystem::Get(Ctx.World);
		FVector Origin;
		FRotator Rotation;
		if (!Build || !BuildSpot(Ctx, Build->GetState(Ctx.Caller), Origin, Rotation))
		{
			return FDAAdminResult::Fail(TEXT("You need a body to build."));
		}
		const FTransform Base(Rotation, Origin);
		TArray<AActor*> Placed;

		const UDAAdminPrefabSet* Set = GetDefault<UDAAdminBuildSettings>()->PrefabSet.LoadSynchronous();
		const FDAAdminPrefab* Custom = Set ? Set->FindPrefab(FName(*Ctx.Args.Get(0))) : nullptr;
		if (Custom)
		{
			if (UClass* ActorClass = Custom->ActorClass.LoadSynchronous())
			{
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
				Placed.Add(Ctx.World->SpawnActor<AActor>(ActorClass, Base, Params));
			}
			else
			{
				for (const FDAAdminPrefabPart& Part : Custom->Parts)
				{
					if (UStaticMesh* Mesh = Part.Mesh.LoadSynchronous())
					{
						Placed.Add(SpawnBlock(Ctx.World, Part.RelativeTransform * Base, EDAAdminShape::Cube, Mesh, Part.Material.LoadSynchronous()));
					}
				}
			}
		}
		else
		{
			TArray<FDAAdminPresetPart> Parts;
			if (!DAAdminBuildPresets::Build(Ctx.Args.Get(0), Parts))
			{
				return FDAAdminResult::Fail(FString::Printf(TEXT("No prefab \"%s\". Built in: %s"), *Ctx.Args.Get(0),
					*FString::Join(DAAdminBuildPresets::GetPresetNames(), TEXT(", "))));
			}
			for (const FDAAdminPresetPart& Part : Parts)
			{
				const FTransform Local(FRotator(Part.Pitch, Part.Yaw, Part.Roll), FVector(Part.X, Part.Y, Part.Z), FVector(Part.SizeX, Part.SizeY, Part.SizeZ) / 100.0);
				Placed.Add(SpawnBlock(Ctx.World, Local * Base, Part.Shape, nullptr, nullptr));
			}
		}
		Placed.Remove(nullptr);
		if (Placed.Num() == 0)
		{
			return FDAAdminResult::Fail(TEXT("The prefab placed nothing (missing meshes or class?)."));
		}
		Build->RecordPlacement(Ctx.Caller, Placed);
		return FDAAdminResult::Ok(FString::Printf(TEXT("Placed prefab %s (%d parts) at %s. \"da blocks undo\" removes it."), *Ctx.Args.Get(0), Placed.Num(), *Loc(Origin)));
	}

	FDAAdminResult Blocks(FDAAdminContext& Ctx)
	{
		UDAAdminBuildSubsystem* Build = UDAAdminBuildSubsystem::Get(Ctx.World);
		const FString Which = Ctx.Args.Get(0).ToLower();
		if (!Build)
		{
			return FDAAdminResult::Fail(TEXT("Building is not available in this world."));
		}
		if (Which == TEXT("undo"))
		{
			const int32 Removed = Build->UndoLast(Ctx.Caller);
			return Removed > 0 ? FDAAdminResult::Ok(FString::Printf(TEXT("Removed your last placement (%d parts)."), Removed))
				: FDAAdminResult::Fail(TEXT("Nothing of yours to undo."));
		}
		if (Which == TEXT("clear"))
		{
			return FDAAdminResult::Ok(FString::Printf(TEXT("Removed %d admin blocks and prefabs."), Build->ClearAll()));
		}
		if (Which == TEXT("count"))
		{
			return FDAAdminResult::Ok(FString::Printf(TEXT("%d admin blocks and prefabs (limit %d)."), Build->NumPlaced(), GetDefault<UDAAdminBuildSettings>()->MaxBlocks));
		}
		return FDAAdminResult::Fail(TEXT("Usage: da blocks <undo|clear|count>"));
	}

	FDAAdminResult Grid(FDAAdminContext& Ctx)
	{
		UDAAdminBuildSubsystem* Build = UDAAdminBuildSubsystem::Get(Ctx.World);
		if (!Build)
		{
			return FDAAdminResult::Fail(TEXT("Building is not available in this world."));
		}
		UDAAdminBuildSubsystem::FAdminState& State = Build->GetState(Ctx.Caller);
		double Size = 0.0;
		double Yaw = State.YawStep;
		FString Error;
		if (!ParseNumber(Ctx.Args, 0, 0.0, 10000.0, Size, Error) || (Ctx.Args.Num() > 1 && !ParseNumber(Ctx.Args, 1, 0.0, 180.0, Yaw, Error)))
		{
			return FDAAdminResult::Fail(Error);
		}
		State.GridSize = static_cast<float>(Size);
		State.YawStep = static_cast<float>(Yaw);
		return FDAAdminResult::Ok(FString::Printf(TEXT("Grid %.0f cm, yaw step %.0f degrees%s."), Size, Yaw, Size <= 0.0 ? TEXT(" (snapping off)") : TEXT("")));
	}
#endif // DA_WITH_DEV_CHEATS

	FDAAdminHandler HandlerFor(const FString& Name)
	{
		struct FEntry { const TCHAR* Name; FDAAdminResult (*Fn)(FDAAdminContext&); };
		static const FEntry Entries[] = {
			{ TEXT("stats"), &Stats }, { TEXT("zone"), &Zone }, { TEXT("npc"), &Npc }, { TEXT("npcs"), &Npcs },
			{ TEXT("market"), &Market }, { TEXT("guilds"), &Guilds }, { TEXT("sim"), &Sim }, { TEXT("items"), &Items },
			{ TEXT("take"), &Take },
#if DA_WITH_DEV_CHEATS
			{ TEXT("setattr"), &SetAttr }, { TEXT("infamy"), &Infamy }, { TEXT("zonetier"), &ZoneTier },
			{ TEXT("guildcoins"), &GuildCoins }, { TEXT("siege"), &Siege }, { TEXT("guildclock"), &GuildClock },
			{ TEXT("time"), &Time }, { TEXT("simpause"), &SimPause }, { TEXT("simratio"), &SimRatio }, { TEXT("simstep"), &SimStep },
			{ TEXT("npcadd"), &NpcAdd }, { TEXT("npckill"), &NpcKill },
			{ TEXT("block"), &Block }, { TEXT("prefab"), &Prefab }, { TEXT("blocks"), &Blocks }, { TEXT("grid"), &Grid },
#endif
		};
		for (const FEntry& Entry : Entries)
		{
			if (Name.Equals(Entry.Name, ESearchCase::IgnoreCase))
			{
				return FDAAdminHandler(Entry.Fn);
			}
		}
		return FDAAdminHandler();
	}
}

void DAAdminExtras::RegisterAll(FDAAdminRegistry& Registry)
{
	for (const FDAAdminExtraSpec& Spec : GetSpecs())
	{
		if (Spec.bDevOnly && !DA_WITH_DEV_CHEATS)
		{
			continue;
		}
		FDAAdminHandler Handler = DAAdminExtrasPrivate::HandlerFor(Spec.Name);
		if (!Handler)
		{
			UE_LOG(LogDAAdmin, Warning, TEXT("Admin command '%s' has no handler in this build; not registered."), Spec.Name);
			continue;
		}
		FDAAdminCommand Command;
		Command.Name = FName(Spec.Name);
		Command.Usage = Spec.Usage;
		Command.Help = Spec.Help;
		Command.Category = FName(Spec.Category);
		Command.DefaultMinRole = Spec.MinRole;
		Command.bNeedsCaller = Spec.bNeedsCaller;
		Command.Handler = MoveTemp(Handler);
		Registry.Register(MoveTemp(Command));
	}
}
