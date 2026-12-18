// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Read-only admin views: they read server state and describe it, and change nothing. Each can be repeated
// every second with "watch <view>". Server only, like every admin command.

#include "DAAdminCommandsInternal.h"

#if WITH_DA_ADMIN

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DAAdminComponent.h"
#include "DAAdminSubsystem.h"
#include "DAAttributeSet.h"
#include "DANpcMemory.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Market/DAMarketSubsystem.h"
#include "Market/DARegionalMarket.h"
#include "Territory/DATerritoryMap.h"
#include "World/DAWorldEnvironment.h"
#include "World/DAWorldTime.h"
#include "World/DAWorldEnvironmentSettings.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAAdminDebugViewsPrivate
{
	using FArgs = TArray<FString>;

	/** Same player lookup as the commands, kept local so the views stay independent. */
	APlayerController* FindPlayer(const FDAAdminInvocation& Invocation, const FArgs& Args, int32 Index, FDAAdminReply& Reply)
	{
		if (!Args.IsValidIndex(Index))
		{
			return Invocation.Caller;
		}
		const FString& Query = Args[Index];
		const FString Number = Query.StartsWith(TEXT("#")) ? Query.Mid(1) : Query;
		int64 PlayerNumber = 0;
		const bool bIsNumber = FDAAdminCommandLine::ParseInt64(Number, PlayerNumber);
		APlayerController* Partial = nullptr;
		int32 PartialCount = 0;
		for (FConstPlayerControllerIterator It = Invocation.World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* Controller = It->Get();
			const APlayerState* PlayerState = Controller ? Controller->PlayerState.Get() : nullptr;
			if (!PlayerState)
			{
				continue;
			}
			if ((bIsNumber && PlayerState->GetPlayerId() == PlayerNumber) || PlayerState->GetPlayerName().Equals(Query, ESearchCase::IgnoreCase)
				|| UDAAdminSubsystem::GetPlayerIdText(PlayerState) == Query)
			{
				return Controller;
			}
			if (PlayerState->GetPlayerName().Contains(Query, ESearchCase::IgnoreCase))
			{
				Partial = Controller;
				++PartialCount;
			}
		}
		if (PartialCount == 1)
		{
			return Partial;
		}
		Reply.Add(PartialCount > 1 ? FString::Printf(TEXT("'%s' matches %d players. Use #number."), *Query, PartialCount)
			: FString::Printf(TEXT("No player matches '%s'."), *Query));
		return nullptr;
	}

	FString Loc(const FVector& V) { return FString::Printf(TEXT("%.0f %.0f %.0f"), V.X, V.Y, V.Z); }

	bool Players(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		int32 Count = 0;
		for (FConstPlayerControllerIterator It = Invocation.World->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* Controller = It->Get();
			const APlayerState* PlayerState = Controller ? Controller->PlayerState.Get() : nullptr;
			if (!PlayerState)
			{
				continue;
			}
			const UDAAdminComponent* Admin = UDAAdminComponent::FindFor(Controller);
			const APawn* Pawn = Controller->GetPawn();
			Reply.Add(FString::Printf(TEXT("#%d %s  id %s  role %s  %s%s"), PlayerState->GetPlayerId(), *PlayerState->GetPlayerName(),
				*UDAAdminSubsystem::GetPlayerIdText(PlayerState), FDAAdminPermissions::RoleName(Admin ? Admin->GetRole() : EDAAdminRole::None),
				Pawn ? *Loc(Pawn->GetActorLocation()) : TEXT("(no body)"), Controller->IsLocalController() ? TEXT("  [host]") : TEXT("")));
			++Count;
		}
		Reply.Add(FString::Printf(TEXT("%d players."), Count));
		return true;
	}

	bool Items(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(Invocation.World);
		if (!Catalog)
		{
			Reply.Add(TEXT("The item catalog is not loaded."));
			return false;
		}
		const FString Filter = Args.Num() > 0 ? Args[0] : FString();
		TArray<FString> Matches;
		for (const FName Id : Catalog->GetItemIds())
		{
			const FString Text = Id.ToString();
			if (Filter.IsEmpty() || Text.Contains(Filter, ESearchCase::IgnoreCase))
			{
				Matches.Add(Text);
			}
		}
		Reply.Add(FString::Printf(TEXT("%d of %d items%s:"), Matches.Num(), Catalog->NumItems(), Filter.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" matching '%s'"), *Filter)));
		for (int32 Start = 0; Start < Matches.Num() && Start < 240; Start += 8)
		{
			TArray<FString> Row;
			for (int32 Index = Start; Index < Start + 8 && Index < Matches.Num(); ++Index)
			{
				Row.Add(Matches[Index]);
			}
			Reply.Add(FString::Join(Row, TEXT(", ")));
		}
		return true;
	}

	bool Zone(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		APlayerController* Target = FindPlayer(Invocation, Args, 0, Reply);
		const APawn* Pawn = Target ? Target->GetPawn() : nullptr;
		const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(Invocation.World);
		if (!Pawn || !Zones)
		{
			Reply.Add(TEXT("No body or no zone system."));
			return false;
		}
		const FDAZoneRiskInfo Info = Zones->GetZoneAt(Pawn->GetActorLocation());
		Reply.Add(FString::Printf(TEXT("Zone at %s: %s%s, tier %s"), *Loc(Pawn->GetActorLocation()),
			Info.DisplayName.IsEmpty() ? TEXT("(unnamed)") : *Info.DisplayName.ToString(), Info.bIsDefault ? TEXT(" (world default)") : TEXT(""),
			*UEnum::GetDisplayValueAsText(Info.Tier).ToString()));
		Reply.Add(FString::Printf(TEXT("Drops: %.0f%% of carried items, %.0f%% of worn gear; remains last %.0f s, killer-only for %.0f s"),
			Info.Rules.InventoryDropShare * 100.f, Info.Rules.EquipmentDropShare * 100.f, Info.Rules.ContainerLifetimeSeconds, Info.Rules.ExclusiveLootSeconds));
		EDAZoneRiskTier Forced = EDAZoneRiskTier::Safe;
		if (Zones->DevGetTierOverride(Forced))
		{
			Reply.Add(FString::Printf(TEXT("Admin override on: every death uses %s. zonetier off undoes it."), *UEnum::GetDisplayValueAsText(Forced).ToString()));
		}
		return true;
	}

	bool Guilds(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Invocation.World);
		if (!Guilds)
		{
			Reply.Add(TEXT("Guilds are not running."));
			return false;
		}
		const FDAGuildRoster& Roster = Guilds->GetRoster();
		const FDATerritoryMap& Map = Guilds->GetTerritoryMap();
		const int64 Now = Guilds->GetNow();
		Reply.Add(FString::Printf(TEXT("Guild clock %lld (hour of week %d): %d guilds, %d territories, %d sieges"), Now, FDATerritoryMap::HourOfWeek(Now),
			Roster.Guilds.Num(), Map.Territories.Num(), Map.Sieges.Num()));
		for (const auto& Pair : Roster.Guilds)
		{
			Reply.Add(FString::Printf(TEXT("  [%s] %s  %s  %d members  %lld coins"), *Pair.Value.Tag, *Pair.Value.Name, *Pair.Key.ToString(),
				Pair.Value.NumMembers(), Pair.Value.Treasury));
		}
		for (const auto& Pair : Map.Territories)
		{
			const FDAGuild* Owner = Roster.FindGuild(Pair.Value.Owner);
			Reply.Add(FString::Printf(TEXT("  territory %s: %s, window hour %d%s"), *Pair.Key.ToString(), Owner ? *FString::Printf(TEXT("[%s]"), *Owner->Tag) : TEXT("unowned"),
				Pair.Value.WindowHourOfWeek, Pair.Value.SiegeId ? *FString::Printf(TEXT(", siege %lld"), Pair.Value.SiegeId) : TEXT("")));
		}
		for (const auto& Pair : Map.Sieges)
		{
			const FDASiege& Siege = Pair.Value;
			Reply.Add(FString::Printf(TEXT("  siege %lld at %s: %s vs %s, %s, starts in %lld s, ends in %lld s"), Pair.Key, *Siege.TerritoryId.ToString(),
				*Siege.Attacker.ToString(), *Siege.Defender.ToString(), *UEnum::GetDisplayValueAsText(Siege.Phase).ToString(), Siege.StartsAt - Now, Siege.EndsAt - Now));
		}
		return true;
	}

	bool Sim(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		const UDANpcSimulationSubsystem* Simulation = UDANpcSimulationSubsystem::Get(Invocation.World);
		if (Simulation && Simulation->IsSimulationRunning())
		{
			const FDASimClock& Clock = Simulation->GetClock();
			Reply.Add(FString::Printf(TEXT("NPC sim: %s, sim time %.0f s, ratio %.2f, step %.0f s, %d NPCs (%d alive), dropped %.0f sim s"),
				Simulation->IsDevPaused() ? TEXT("PAUSED") : TEXT("running"), Simulation->GetSimTimeSeconds(), Clock.GetTimeRatio(), Clock.GetStepSimSeconds(),
				Simulation->NumNpcs(), Simulation->NumAliveNpcs(), Clock.GetDroppedSimSeconds()));
		}
		else
		{
			Reply.Add(TEXT("NPC sim: not running."));
		}
		const UDAWorldEnvironmentSubsystem* EnvSystem = UDAWorldEnvironmentSubsystem::Get(Invocation.World);
		const ADAWorldEnvironment* Environment = EnvSystem ? EnvSystem->GetEnvironment() : nullptr;
		if (Environment)
		{
			const FDASkyState Sky = Environment->GetSkyState();
			Reply.Add(FString::Printf(TEXT("World: second %.0f, day %d (%s), world hour %.2f, sky hour %.2f, daylight %.2f, ratio %.2f"),
				Environment->GetWorldSeconds(), Sky.DayNumber, *UEnum::GetDisplayValueAsText(Sky.Season).ToString(), Sky.WorldHour, Sky.Hour,
				Sky.Daylight, Environment->GetTimeRatio()));
		}
		else
		{
			Reply.Add(TEXT("World: no environment actor."));
		}
		return true;
	}

	FString DescribePerson(const FDAPersonRef& Person, bool bKnown)
	{
		if (!bKnown || !Person.IsValid())
		{
			return TEXT("someone");
		}
		return FString::Printf(TEXT("%s %lld"), Person.IsNpc() ? TEXT("npc") : TEXT("player"), Person.Id);
	}

	bool Npc(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		const UDANpcSimulationSubsystem* Simulation = UDANpcSimulationSubsystem::Get(Invocation.World);
		int64 Id = 0;
		FDANpcRecord Npc;
		if (!Simulation || !FDAAdminCommandLine::ParseInt64(Args[0], Id) || !Simulation->GetNpc(FDANpcId(Id), Npc))
		{
			Reply.Add(FString::Printf(TEXT("No NPC '%s'. Try: npcs"), *Args[0]));
			return false;
		}
		Reply.Add(FString::Printf(TEXT("#%lld %s [%s] %s, %s, faction %s, home %s at %s"), Npc.Id.Value, *Npc.DisplayName, *Npc.ArchetypeId.ToString(),
			Npc.bAlive ? TEXT("alive") : TEXT("DEAD"), *UEnum::GetDisplayValueAsText(Npc.Standing).ToString(), *Npc.FactionId.ToString(),
			*Npc.HomeRegion.ToString(), *Loc(Npc.HomeLocation)));
		Reply.Add(FString::Printf(TEXT("Needs: hunger %.2f  rest %.2f  safety %.2f   action %s %s (%.0f s left)  starving %.0f s"),
			Npc.Needs.Hunger, Npc.Needs.Rest, Npc.Needs.Safety, *UEnum::GetDisplayValueAsText(Npc.Action).ToString(), *Npc.CurrentRecipeId.ToString(),
			Npc.ActionRemainingSeconds, Npc.StarvingSeconds));
		TArray<FString> Carried;
		for (const FDAInventorySlot& Slot : Npc.Inventory.Slots)
		{
			if (!Slot.IsEmpty())
			{
				Carried.Add(FString::Printf(TEXT("%d %s"), Slot.Count, *Slot.ItemId.ToString()));
			}
		}
		Reply.Add(FString::Printf(TEXT("Coin %lld; carries: %s"), Npc.Coins, Carried.IsEmpty() ? TEXT("nothing") : *FString::Join(Carried, TEXT(", "))));
		TArray<FString> Family;
		for (const FDANpcId Relative : Simulation->GetRelatives(Npc.Id))
		{
			Family.Add(FString::Printf(TEXT("%lld (%s)"), Relative.Value, *UEnum::GetDisplayValueAsText(Simulation->GetKinship(Npc.Id, Relative)).ToString()));
		}
		Reply.Add(FString::Printf(TEXT("Family: %s"), Family.IsEmpty() ? TEXT("none") : *FString::Join(Family, TEXT(", "))));
		Reply.Add(FString::Printf(TEXT("Memories: %d"), Npc.Memories.Num()));
		int32 Shown = 0;
		for (const FDANpcMemory& Memory : Npc.Memories)
		{
			if (++Shown > 25)
			{
				Reply.Add(TEXT("  ..."));
				break;
			}
			Reply.Add(FString::Printf(TEXT("  %s: %s -> %s in %s, severity %.2f, %s hops %d, confidence %.2f%s"),
				*UEnum::GetDisplayValueAsText(Memory.Fact.Kind).ToString(), *DescribePerson(Memory.Fact.Actor, Memory.bKnowsActor),
				*DescribePerson(Memory.Fact.Target, Memory.bKnowsTarget), Memory.bKnowsRegion ? *Memory.Fact.Region.ToString() : TEXT("?"),
				Memory.Fact.Severity, *UEnum::GetDisplayValueAsText(Memory.Source).ToString(), Memory.Hops, Memory.Confidence,
				Memory.bDistorted ? TEXT(" [distorted]") : TEXT("")));
		}
		return true;
	}

	bool Npcs(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		const UDANpcSimulationSubsystem* Simulation = UDANpcSimulationSubsystem::Get(Invocation.World);
		const APawn* Pawn = Invocation.Caller ? Invocation.Caller->GetPawn() : nullptr;
		double RadiusMetres = 50.0;
		if (Args.Num() > 0 && (!FDAAdminCommandLine::ParseDouble(Args[0], RadiusMetres) || RadiusMetres <= 0.0 || RadiusMetres > 5000.0))
		{
			Reply.Add(TEXT("Radius is in metres, 1 to 5000."));
			return false;
		}
		if (!Simulation || !Simulation->IsSimulationRunning() || !Pawn)
		{
			Reply.Add(TEXT("No simulation running, or you have no body."));
			return false;
		}
		const FVector Origin = Pawn->GetActorLocation();
		const TArray<FDANpcId> Ids = Simulation->GetAliveNpcsNear(Origin, static_cast<float>(RadiusMetres * 100.0));
		Reply.Add(FString::Printf(TEXT("%d living NPCs within %.0f m:"), Ids.Num(), RadiusMetres));
		int32 Shown = 0;
		for (const FDANpcId Id : Ids)
		{
			FDANpcRecord Npc;
			if (!Simulation->GetNpc(Id, Npc))
			{
				continue;
			}
			if (++Shown > 60)
			{
				Reply.Add(TEXT("  ..."));
				break;
			}
			Reply.Add(FString::Printf(TEXT("  #%lld %s [%s] %s  hunger %.2f rest %.2f safety %.2f  %.0f m"), Id.Value, *Npc.DisplayName,
				*Npc.ArchetypeId.ToString(), *UEnum::GetDisplayValueAsText(Npc.Action).ToString(), Npc.Needs.Hunger, Npc.Needs.Rest, Npc.Needs.Safety,
				FVector::Dist(Origin, Npc.HomeLocation) / 100.0));
		}
		return true;
	}

	bool Market(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(Invocation.World);
		if (!Markets)
		{
			Reply.Add(TEXT("Markets are not running."));
			return false;
		}
		if (Args.Num() == 0)
		{
			const TArray<FName> Regions = Markets->GetRegionIds();
			Reply.Add(FString::Printf(TEXT("%d market regions:"), Regions.Num()));
			for (const FName Region : Regions)
			{
				const FDARegionalMarket* Market = Markets->FindMarket(Region);
				Reply.Add(FString::Printf(TEXT("  %s  %s  %d open orders  %lld coins escrowed  fees %lld  tax %lld"), *Region.ToString(),
					Markets->IsRegionOpen(Region) ? TEXT("open") : TEXT("CLOSED"), Market ? Market->NumOpenOrders() : 0,
					Market ? Market->GetEscrowedCoins() : 0, Market ? Market->GetListingFeesCollected() : 0, Market ? Market->GetSalesTaxCollected() : 0));
			}
			return true;
		}
		const FName Region(*Args[0]);
		const FDARegionalMarket* Market = Markets->FindMarket(Region);
		if (!Market)
		{
			Reply.Add(FString::Printf(TEXT("No market region '%s'. Try: market"), *Args[0]));
			return false;
		}
		if (Args.Num() == 1)
		{
			const TArray<FDAMarketListing> Listings = Market->GetListings(0, 40);
			Reply.Add(FString::Printf(TEXT("%s: %d open orders, first %d items:"), *Args[0], Market->NumOpenOrders(), Listings.Num()));
			for (const FDAMarketListing& Listing : Listings)
			{
				Reply.Add(FString::Printf(TEXT("  %s  bid %lld  ask %lld  last %lld"), *Listing.ItemId.ToString(), Listing.BestBid, Listing.BestAsk, Listing.LastTradePrice));
			}
			return true;
		}
		const FDAMarketItemSummary Summary = Market->GetItemSummary(FName(*Args[1]), 10);
		Reply.Add(FString::Printf(TEXT("%s in %s: last trade %lld, %lld traded, escrowed items %lld"), *Args[1], *Args[0], Summary.LastTradePrice,
			Summary.TradedQuantity, Market->GetEscrowedItems(FName(*Args[1]))));
		for (const FDAMarketPriceLevel& Level : Summary.Asks)
		{
			Reply.Add(FString::Printf(TEXT("  ask %lld x %lld (%d orders)"), Level.UnitPrice, Level.Quantity, Level.OrderCount));
		}
		for (const FDAMarketPriceLevel& Level : Summary.Bids)
		{
			Reply.Add(FString::Printf(TEXT("  bid %lld x %lld (%d orders)"), Level.UnitPrice, Level.Quantity, Level.OrderCount));
		}
		if (Summary.Asks.IsEmpty() && Summary.Bids.IsEmpty())
		{
			Reply.Add(TEXT("  no open orders for that item"));
		}
		return true;
	}

	bool Stats(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		APlayerController* Target = FindPlayer(Invocation, Args, 0, Reply);
		ADAPlayerState* PlayerState = Target ? Target->GetPlayerState<ADAPlayerState>() : nullptr;
		if (!PlayerState)
		{
			return false;
		}
		Reply.Add(FString::Printf(TEXT("%s"), *UDAAdminSubsystem::DescribePlayer(Target)));

		const APawn* Pawn = Target->GetPawn();
		if (const ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			const UCharacterMovementComponent* Moves = Character->GetCharacterMovement();
			Reply.Add(FString::Printf(TEXT("At %s, speed %.0f, mode %s"), *Loc(Pawn->GetActorLocation()), Pawn->GetVelocity().Size(),
				Moves ? *Moves->GetMovementName() : TEXT("?")));
		}
		else
		{
			Reply.Add(TEXT("No body (dead or spectating)."));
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
					Reply.Add(FString::Join(Row, TEXT("   ")));
					Row.Reset();
				}
			}
			if (Row.Num() > 0)
			{
				Reply.Add(FString::Join(Row, TEXT("   ")));
			}
			Reply.Add(FString::Printf(TEXT("Tags: %s   active effects %d"), *ASC->GetOwnedGameplayTags().ToStringSimple(), ASC->GetActiveEffects(FGameplayEffectQuery()).Num()));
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
		Reply.Add(FString::Printf(TEXT("Coin %lld   bag %d/%d slots, weight %.1f"), Wallet ? Wallet->GetCoins() : 0, UsedSlots,
			Inventory ? Inventory->GetInventory().Slots.Num() : 0, Inventory ? Inventory->GetTotalWeight() : 0.f));

		if (const UDAInfamySubsystem* InfamySystem = UDAInfamySubsystem::Get(Invocation.World))
		{
			Reply.Add(FString::Printf(TEXT("Infamy %.1f (%s), %d bounties on them"), InfamySystem->GetInfamy(PlayerState),
				*UEnum::GetDisplayValueAsText(InfamySystem->GetInfamyTier(PlayerState)).ToString(), InfamySystem->GetBountiesOn(PlayerState).Num()));
		}
		if (const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(Invocation.World); Zones && Pawn)
		{
			Reply.Add(FString::Printf(TEXT("Zone tier %s"), *UEnum::GetDisplayValueAsText(Zones->GetTierAt(Pawn->GetActorLocation())).ToString()));
		}
		if (const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Invocation.World))
		{
			const FDAGuild* Guild = Guilds->GetRoster().FindGuildOf(FDAPlayerKey::FromPlayerState(PlayerState));
			Reply.Add(Guild ? FString::Printf(TEXT("Guild [%s] %s"), *Guild->Tag, *Guild->Name) : FString(TEXT("No guild")));
		}
		if (const UDAAdminComponent* Admin = UDAAdminComponent::FindFor(Target))
		{
			Reply.Add(FString::Printf(TEXT("Admin: role %s, god %s, movement %s x%.2f"), FDAAdminPermissions::RoleName(Admin->GetRole()),
				Admin->IsGodMode() ? TEXT("on") : TEXT("off"), *UEnum::GetDisplayValueAsText(Admin->GetMovement()).ToString(), Admin->GetSpeedScale()));
		}
		return true;
	}
}

void DAAdminDebugViews::BindAll(FDAAdminCommandRegistry& Registry, UDAAdminSubsystem& Subsystem)
{
	using namespace DAAdminDebugViewsPrivate;
	Registry.Bind(TEXT("players"), &Players);
	Registry.Bind(TEXT("items"), &Items);
	Registry.Bind(TEXT("zone"), &Zone);
	Registry.Bind(TEXT("guilds"), &Guilds);
	Registry.Bind(TEXT("sim"), &Sim);
	Registry.Bind(TEXT("npc"), &Npc);
	Registry.Bind(TEXT("npcs"), &Npcs);
	Registry.Bind(TEXT("market"), &Market);
	Registry.Bind(TEXT("stats"), &Stats);
}

#endif // WITH_DA_ADMIN
