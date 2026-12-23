// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Town commands: every settlement at a glance (towns), one in full (town) and, in development builds, settling an
// emptied one again (refound) and running its building work ahead (growtown). The two views only read.

#include "DAAdmin.h"
#include "DAAdminCommands.h"
#include "DAAdminExtraViews.h"
#include "Engine/World.h"
#include "Settlements/DASettlement.h"
#include "Stalls/DAEconomySettings.h"
#include "Stalls/DAStallSubsystem.h"
#include "Towns/DATownGrowthSubsystem.h"
#include "Towns/DATownSubsystem.h"

namespace DAAdminTownsPrivate
{
	const FName CatTowns(TEXT("World"));

	FString ShortRegion(FName Region)
	{
		FString Text = Region.ToString();
		Text.RemoveFromStart(TEXT("Region_"));
		return Text;
	}

	/** Exact region name first, with or without "Region_"; then the only one containing the text. */
	const FDATownState* FindTown(const FDATownLedger& Ledger, const FString& Word, FString& OutError)
	{
		const FDATownState* Partial = nullptr;
		int32 NumPartial = 0;
		for (const FDATownState& Town : Ledger.GetTowns())
		{
			if (Town.Region.ToString().Equals(Word, ESearchCase::IgnoreCase) || ShortRegion(Town.Region).Equals(Word, ESearchCase::IgnoreCase))
			{
				return &Town;
			}
			if (!Word.IsEmpty() && Town.Region.ToString().Contains(Word, ESearchCase::IgnoreCase))
			{
				Partial = &Town;
				++NumPartial;
			}
		}
		if (NumPartial != 1)
		{
			OutError = NumPartial == 0 ? FString::Printf(TEXT("No town \"%s\". \"da towns\" lists them."), *Word)
				: FString::Printf(TEXT("%d towns match \"%s\"; type more of the name."), NumPartial, *Word);
			return nullptr;
		}
		return Partial;
	}

	FString MoodText(const FDATownState& Town)
	{
		return Town.DaysCounted > 0 ? FString(LexToString(Town.Mood)) : FString(TEXT("not counted yet"));
	}

	FString DescribeRow(const FDATownState& Town, const FDATownCensus& Now)
	{
		return FString::Printf(TEXT("%-12s %-15s people %3d (founded %d), idle %d, food %.1f days, starving %d, fields %d/%d, coin %lld"),
			*ShortRegion(Town.Region), *MoodText(Town), Now.People, Town.FoundedPeople, Now.Idle, Now.FoodDays(), Now.Starving,
			Now.FieldsSown, Now.Fields, Now.Coins);
	}

	TArray<FString> DescribeTown(const FDATownState& Town, const FDATownCensus& Now)
	{
		TArray<FString> Lines;
		Lines.Add(FString::Printf(TEXT("%s (%s): %s"), *Town.Region.ToString(), *Town.FactionId.ToString(), *MoodText(Town)));
		if (Town.bFounded)
		{
			Lines.Add(FString::Printf(TEXT("Founded with %d; counted on %d day(s)%s"), Town.FoundedPeople, Town.DaysCounted,
				Town.EmptySinceDay >= 0 ? *FString::Printf(TEXT("; empty since day %lld"), Town.EmptySinceDay) : TEXT("")));
		}
		else
		{
			Lines.Add(TEXT("Never settled"));
		}

		TArray<FString> Roles;
		for (const TPair<FName, int32>& Role : Now.PeopleByRole)
		{
			Roles.Add(FString::Printf(TEXT("%s %d"), Role.Key.IsNone() ? TEXT("Other") : *Role.Key.ToString(), Role.Value));
		}
		Roles.Sort();
		Lines.Add(FString::Printf(TEXT("People now: %d, idle %d, starving %d%s%s"), Now.People, Now.Idle, Now.Starving,
			Roles.IsEmpty() ? TEXT("") : TEXT(" | "), *FString::Join(Roles, TEXT(", "))));
		Lines.Add(FString::Printf(TEXT("Food in packs: %.1f days (market listings not included)"), Now.FoodDays()));
		Lines.Add(FString::Printf(TEXT("Fields: %d, sown %d. Animals: %d. Coin: %lld"), Now.Fields, Now.FieldsSown, Now.Animals, Now.Coins));

		TArray<FString> Goods;
		for (const TPair<FName, int32>& Item : Now.Materials)
		{
			Goods.Add(FString::Printf(TEXT("%s %d"), *Item.Key.ToString(), Item.Value));
		}
		Goods.Sort();
		Lines.Add(FString::Printf(TEXT("Building goods in packs: %s"), Goods.IsEmpty() ? TEXT("none") : *FString::Join(Goods, TEXT(", "))));
		TArray<FString> Stored;
		for (const TPair<FName, int32>& Item : Town.Store)
		{
			Stored.Add(FString::Printf(TEXT("%s %d"), *Item.Key.ToString(), Item.Value));
		}
		Stored.Sort();
		Lines.Add(FString::Printf(TEXT("Town store, for building: %s"), Stored.IsEmpty() ? TEXT("empty") : *FString::Join(Stored, TEXT(", "))));
		Lines.Add(FString::Printf(TEXT("Deaths since the last count: %d, killed %d"), Now.Deaths, Now.Killed));
		if (Town.DaysCounted > 0)
		{
			const FDATownAverages& Avg = Town.Averages;
			Lines.Add(FString::Printf(TEXT("Average: people %.1f, food %.1f days, starving %.0f%%, idle %.0f%%, killed per day %.1f%%"),
				Avg.People, Avg.FoodDays, Avg.StarvingShare * 100.0, Avg.IdleShare * 100.0, Avg.KilledShare * 100.0));
		}

		const FDATownLand& Land = Town.Land;
		if (Land.bSurveyed)
		{
			Lines.Add(FString::Printf(TEXT("Land: soil %.0f%%, room for %d fields, woodland %.0f%%, stone %.0f%%, ore %.0f%%, salt %.0f%%, water %s, roads %d"),
				Land.Fertility * 100.f, Land.FieldRoom, Land.Woodland * 100.f, Land.Stone * 100.f, Land.Ore * 100.f, Land.Salt * 100.f,
				Land.WaterDistanceMetres >= 0.f ? *FString::Printf(TEXT("%.0f m"), Land.WaterDistanceMetres) : TEXT("none near"), Land.RoadLinks));
		}
		else
		{
			Lines.Add(TEXT("Land: not surveyed (re-run place_settlements.py)"));
		}
		return Lines;
	}

	FString DescribeBuildings(const UWorld* World, FName Region)
	{
		const UDATownGrowthSubsystem* Growth = World ? World->GetSubsystem<UDATownGrowthSubsystem>() : nullptr;
		if (!Growth)
		{
			return TEXT("Own buildings: not available");
		}
		const TMap<EDATownPlotStage, int32> Count = Growth->CountBuildings(Region);
		return FString::Printf(TEXT("Own buildings: %d standing, %d going up, %d staked out, %d boarded up, %d ruined"),
			Count.FindRef(EDATownPlotStage::Standing), Count.FindRef(EDATownPlotStage::Building), Count.FindRef(EDATownPlotStage::Staked),
			Count.FindRef(EDATownPlotStage::Derelict), Count.FindRef(EDATownPlotStage::Ruined));
	}

	FString DescribeMarket(const UWorld* World, const UDATownSubsystem& TownsHere, FName Region)
	{
		const FString Purse = FString::Printf(TEXT("Treasury: %lld coin"), TownsHere.GetTreasury().GetCoins(Region));
		const UDAStallSubsystem* Stalls = World ? World->GetSubsystem<UDAStallSubsystem>() : nullptr;
		return Stalls ? FString::Printf(TEXT("%s. Market: %d of %d sellers"), *Purse, Stalls->GetMarket().NumSellers(Region),
			GetDefault<UDAEconomySettings>()->Stalls.GetSellerRoom(Region)) : Purse;
	}

	UDATownSubsystem* Towns(const FDAAdminContext& Ctx)
	{
		return Ctx.World ? Ctx.World->GetSubsystem<UDATownSubsystem>() : nullptr;
	}
}

namespace DAAdminBuiltins
{
	void RegisterTowns(FDAAdminRegistry& R)
	{
		using namespace DAAdminTownsPrivate;

		R.Register({TEXT("towns"), {TEXT("settlements")}, TEXT("[filter]"),
			TEXT("Every settlement: how it is doing, people, idle hands, days of food, starving, fields and coin, as of now."),
			CatTowns, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				const UDATownSubsystem* TownsHere = Towns(Ctx);
				if (!TownsHere || TownsHere->GetLedger().GetTowns().IsEmpty())
				{
					return FDAAdminResult::Fail(TEXT("No settlements on this map."));
				}
				const FString Filter = Ctx.Args.Rest(0).TrimStartAndEnd();
				const TMap<FName, FDATownCensus> Counts = TownsHere->CountNow();
				TArray<FString> Lines;
				for (const FDATownState& Town : TownsHere->GetLedger().GetTowns())
				{
					if (Filter.IsEmpty() || Town.Region.ToString().Contains(Filter, ESearchCase::IgnoreCase))
					{
						Lines.Add(DescribeRow(Town, Counts.FindRef(Town.Region)));
					}
				}
				return Lines.IsEmpty() ? FDAAdminResult::Fail(TEXT("No town matches.")) : FDAAdminResult::Ok(DAAdminExtraViews::JoinCapped(Lines));
			}});

		R.Register({TEXT("town"), {TEXT("settlement")}, TEXT("<region>"),
			TEXT("One settlement in full: people by trade, food, fields, goods, deaths, averages, its land, treasury and market."),
			CatTowns, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				const UDATownSubsystem* TownsHere = Towns(Ctx);
				if (!TownsHere)
				{
					return FDAAdminResult::Fail(TEXT("No settlements on this map."));
				}
				FString Error;
				const FDATownState* Town = FindTown(TownsHere->GetLedger(), Ctx.Args.Rest(0).TrimStartAndEnd(), Error);
				if (!Town)
				{
					return FDAAdminResult::Fail(Error);
				}
				TArray<FString> Lines = DescribeTown(*Town, TownsHere->CountNow().FindRef(Town->Region));
				Lines.Add(DescribeBuildings(Ctx.World, Town->Region));
				Lines.Add(DescribeMarket(Ctx.World, *TownsHere, Town->Region));
				return FDAAdminResult::Ok(DAAdminExtraViews::JoinCapped(Lines));
			}});

#if DA_WITH_DEV_CHEATS
		R.Register({TEXT("refound"), {}, TEXT("<region>"),
			TEXT("Settles an emptied town again with its founding people. Refused while anyone lives there. Developer builds only."),
			CatTowns, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				const UDATownSubsystem* TownsHere = Towns(Ctx);
				if (!TownsHere)
				{
					return FDAAdminResult::Fail(TEXT("No settlements on this map."));
				}
				FString Error;
				const FDATownState* Town = FindTown(TownsHere->GetLedger(), Ctx.Args.Rest(0).TrimStartAndEnd(), Error);
				if (!Town)
				{
					return FDAAdminResult::Fail(Error);
				}
				const FName Region = Town->Region;
				ADASettlement* Settlement = ADASettlement::FindByRegion(Ctx.World, Region);
				const int32 Added = Settlement ? Settlement->SeedIfEmpty(true) : 0;
				return Added > 0 ? FDAAdminResult::Ok(FString::Printf(TEXT("%d people settled in %s."), Added, *Region.ToString()))
					: FDAAdminResult::Fail(FString::Printf(TEXT("%s was not settled: people live there, or the simulation is off."), *Region.ToString()));
			}});

		R.Register({TEXT("stocktown"), {}, TEXT("<region> <item> <count>"),
			TEXT("Puts building goods in a town's store, such as Item_Plank 100. Made from nothing. Developer builds only."),
			CatTowns, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				UDATownSubsystem* TownsHere = Towns(Ctx);
				if (!TownsHere)
				{
					return FDAAdminResult::Fail(TEXT("No settlements on this map."));
				}
				FString Error;
				const FDATownState* Town = FindTown(TownsHere->GetLedger(), Ctx.Args.Get(0), Error);
				if (!Town)
				{
					return FDAAdminResult::Fail(Error);
				}
				const FName Item(*Ctx.Args.Get(1));
				int64 Count = 0;
				if (!TownsHere->GetRules().MaterialItems.Contains(Item) || !DAAdminExtraViews::ParseCount(Ctx.Args.Get(2), 100000, Count))
				{
					return FDAAdminResult::Fail(TEXT("Usage: da stocktown <region> <item> <count>. The item must be one of the town's building goods, such as Item_Log, Item_Plank or Item_Stone."));
				}
				TMap<FName, int32> Store = Town->Store;
				int32& Held = Store.FindOrAdd(Item);
				Held = static_cast<int32>(FMath::Min<int64>(Held + Count, 1000000));
				const int32 Now = Held;
				TownsHere->SetStore(Town->Region, Store);
				return FDAAdminResult::Ok(FString::Printf(TEXT("%s has %d %s in store."), *Town->Region.ToString(), Now, *Item.ToString()));
			}});

		R.Register({TEXT("growtown"), {}, TEXT("<region> <days> [thriving | steady | failing | empty]"),
			TEXT("Runs up to 100 days of a town's building work at once, as if it were doing that well. Only its buildings and its store change. Developer builds only."),
			CatTowns, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				const UDATownSubsystem* TownsHere = Towns(Ctx);
				UDATownGrowthSubsystem* Growth = Ctx.World ? Ctx.World->GetSubsystem<UDATownGrowthSubsystem>() : nullptr;
				if (!TownsHere || !Growth)
				{
					return FDAAdminResult::Fail(TEXT("No settlements on this map."));
				}
				FString Error;
				const FDATownState* Found = FindTown(TownsHere->GetLedger(), Ctx.Args.Get(0), Error);
				if (!Found)
				{
					return FDAAdminResult::Fail(Error);
				}
				int64 Days = 0;
				if (!DAAdminExtraViews::ParseCount(Ctx.Args.Get(1), 100, Days))
				{
					return FDAAdminResult::Fail(TEXT("Usage: da growtown <region> <days, 1 to 100> [thriving | steady | failing | empty]"));
				}
				const ADASettlement* Settlement = ADASettlement::FindByRegion(Ctx.World, Found->Region);
				if (!Settlement)
				{
					return FDAAdminResult::Fail(TEXT("That settlement is not loaded; go there first."));
				}

				// A copy: the ledger keeps what was really counted.
				FDATownState Town = *Found;
				Town.Latest = TownsHere->CountNow().FindRef(Town.Region);
				Town.bFounded |= Town.Latest.People > 0;
				Town.FoundedPeople = Town.FoundedPeople > 0 ? Town.FoundedPeople : Town.Latest.People;
				Town.Averages.People = Town.Latest.People;
				const FString Word = Ctx.Args.Get(2);
				if (Word.Equals(TEXT("empty"), ESearchCase::IgnoreCase))
				{
					Town.Mood = EDATownMood::Empty;
					Town.Latest = FDATownCensus();
					Town.Averages.People = 0.0;
				}
				else if (!Word.IsEmpty())
				{
					const EDATownMood Moods[] = {EDATownMood::Thriving, EDATownMood::Steady, EDATownMood::Failing};
					bool bKnown = false;
					for (const EDATownMood Mood : Moods)
					{
						if (Word.Equals(LexToString(Mood), ESearchCase::IgnoreCase))
						{
							Town.Mood = Mood;
							bKnown = true;
						}
					}
					if (!bKnown)
					{
						return FDAAdminResult::Fail(TEXT("How it is doing: thriving, steady, failing or empty."));
					}
				}
				const int32 Steps = Growth->RunDays(*Settlement, Town, static_cast<int32>(Days));
				if (Steps < 0)
				{
					return FDAAdminResult::Fail(TEXT("Buildings are not loaded yet, or their save was refused."));
				}
				return FDAAdminResult::Ok(FString::Printf(TEXT("%lld days, %d steps. %s"), Days, Steps, *DescribeBuildings(Ctx.World, Town.Region)));
			}});
#endif
	}
}
