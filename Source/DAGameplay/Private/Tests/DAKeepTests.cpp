// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Daily siege windows, sieges won by breaking a Keep, how strong Keeps are and what towns pay to the guild that holds them.
// Plain data, no world. Run: Automation RunTests DA.Gameplay.Territory

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Territory/DAKeepTypes.h"
#include "Territory/DATerritoryMap.h"
#include "Territory/DATerritoryTax.h"

namespace DAKeepTests
{
	constexpr int64 Hour = 3600;
	constexpr int64 Day = 24 * Hour;
	/** Friday 08:00 UTC. */
	constexpr int64 T0 = 1800000000;
	const FName Land(TEXT("Ashford"));
	const FName OtherLand(TEXT("Brant"));

	FDAPlayerKey Key(const TCHAR* Prefix, int32 Index)
	{
		return FDAPlayerKey(FString::Printf(TEXT("%s%d"), Prefix, Index));
	}

	struct FWorld
	{
		FDAGuildRules GuildRules;
		FDATerritoryRules Rules;
		FDAGuildRoster Roster;
		FDATerritoryMap Map;
		FDAGuildId Defenders;
		FDAGuildId Attackers;

		FWorld()
		{
			GuildRules.JoinCooldownSeconds = 0;
			for (const FName Id : { Land, OtherLand })
			{
				FDATerritoryDefinitionData Definition;
				Definition.TerritoryId = Id;
				Definition.ZoneTier = EDAZoneRiskTier::Partial;
				Definition.ClaimCost = 1000;
				Definition.UpkeepCost = 0;
				Definition.DeclarationCost = 500;
				Definition.NumObjectives = 1;
				Definition.DefaultWindowHourOfWeek = 122; // 02:00 UTC
				Map.RegisterTerritory(Definition);
			}
			Defenders = MakeGuild(TEXT("def"), TEXT("DEF"));
			Attackers = MakeGuild(TEXT("att"), TEXT("ATT"));
			Map.Claim(Key(TEXT("def"), 0), Land, T0 - 10 * Day, Roster, GuildRules, Rules);
		}

		FDAGuildId MakeGuild(const TCHAR* Prefix, const TCHAR* Tag)
		{
			const int64 Joined = T0 - 30 * Day;
			FDAGuildId Id;
			Roster.CreateGuild(Key(Prefix, 0), FString::Printf(TEXT("%s Company"), Tag), FString(Tag), Joined, GuildRules, &Id);
			for (int32 Index = 1; Index < 5; ++Index)
			{
				Roster.Invite(Key(Prefix, 0), Key(Prefix, Index), Joined, GuildRules);
				Roster.AcceptInvite(Key(Prefix, Index), Id, Joined, GuildRules);
			}
			Roster.AddToTreasury(Id, 5000);
			return Id;
		}

		/** A siege of Land that has just started. */
		int64 StartSiege()
		{
			int64 Id = 0;
			Map.DeclareSiege(Key(TEXT("att"), 0), Land, T0, Roster, GuildRules, Rules, &Id);
			if (const FDASiege* Siege = Map.FindSiege(Id))
			{
				Map.Advance(Siege->StartsAt, Roster, Rules);
			}
			return Id;
		}

		int64 GetTreasury(const FDAGuildId& Guild) const
		{
			const FDAGuild* Found = Roster.FindGuild(Guild);
			return Found ? Found->Treasury : 0;
		}
	};

	class FTestTowns final : public IDATaxSource
	{
	public:
		TMap<FName, TArray<FName>> Towns;
		TMap<FName, int64> Purses;

		virtual void GetTowns(FName TerritoryId, TArray<FName>& OutTowns) const override { OutTowns = Towns.FindRef(TerritoryId); }
		virtual int64 GetCoins(FName Town) const override { return Purses.FindRef(Town); }
		virtual bool Take(FName Town, int64 Amount) override
		{
			int64* Purse = Purses.Find(Town);
			if (!Purse || *Purse < Amount)
			{
				return false;
			}
			*Purse -= Amount;
			return true;
		}
		virtual void GiveBack(FName Town, int64 Amount) override { Purses.FindOrAdd(Town) += Amount; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryDailyWindowTest, "DA.Gameplay.Territory.DailyWindow", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDATerritoryDailyWindowTest::RunTest(const FString& Parameters)
{
	using namespace DAKeepTests;
	const EDASiegeWindowCycle Daily = EDASiegeWindowCycle::Daily;
	const int64 Opens = T0 + 18 * Hour; // Saturday 02:00
	TestEqual(TEXT("The next 02:00"), FDATerritoryMap::NextWindowStart(T0, 122, Daily), Opens);
	TestEqual(TEXT("The day of the week does not matter"), FDATerritoryMap::NextWindowStart(T0, 2, Daily), Opens);
	TestEqual(TEXT("On the dot counts"), FDATerritoryMap::NextWindowStart(Opens, 122, Daily), Opens);
	TestEqual(TEXT("A second late is tomorrow"), FDATerritoryMap::NextWindowStart(Opens + 1, 122, Daily), Opens + Day);
	TestEqual(TEXT("Weekly waits a week"), FDATerritoryMap::NextWindowStart(Opens + 1, 122, EDASiegeWindowCycle::Weekly), Opens + 7 * Day);

	FWorld W;
	TestEqual(TEXT("The window is three hours"), W.Rules.WindowDurationSeconds, 3 * Hour);
	const int64 Id = W.StartSiege();
	const FDASiege* Siege = W.Map.FindSiege(Id);
	if (!TestNotNull(TEXT("Declared"), Siege))
	{
		return false;
	}
	TestEqual(TEXT("First window with a day's notice"), Siege->StartsAt, Opens + Day);
	TestEqual(TEXT("Over three hours later"), Siege->EndsAt, Opens + Day + 3 * Hour);

	FString Error;
	FDATerritoryRules Long;
	Long.WindowDurationSeconds = Day;
	TestFalse(TEXT("A daily window must be shorter than a day"), Long.Validate(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryBreakKeepTest, "DA.Gameplay.Territory.BreakKeep", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDATerritoryBreakKeepTest::RunTest(const FString& Parameters)
{
	using namespace DAKeepTests;
	{
		FWorld W;
		TestEqual(TEXT("No siege, no capture"), W.Map.BreakKeep(Land, T0, W.Roster, W.Rules), EDATerritoryResult::SiegeNotActive);
		TestEqual(TEXT("Unknown land"), W.Map.BreakKeep(TEXT("Nowhere"), T0, W.Roster, W.Rules), EDATerritoryResult::UnknownTerritory);
		TestEqual(TEXT("Still the defenders'"), W.Map.GetOwner(Land), W.Defenders);

		const int64 Id = W.StartSiege();
		const FDASiege* Siege = W.Map.FindSiege(Id);
		if (!TestTrue(TEXT("The siege runs"), Siege && Siege->Phase == EDASiegePhase::Active))
		{
			return false;
		}
		const int64 Now = Siege->StartsAt + 60;

		// Holding every point is not enough while a Keep stands.
		FDASiegePresence Held;
		Held.Attackers = 5;
		for (int32 Step = 0; Step < 400; ++Step)
		{
			W.Map.StepSiege(Id, { Held }, 1.f, Now, W.Roster, W.Rules, nullptr, /*bHoldingWins*/ false);
		}
		TestEqual(TEXT("Points alone do not win"), W.Map.GetOwner(Land), W.Defenders);

		TArray<FDATerritoryEvent> Events;
		TestEqual(TEXT("The Keep breaks"), W.Map.BreakKeep(Land, Now, W.Roster, W.Rules, &Events), EDATerritoryResult::Ok);
		TestEqual(TEXT("The region changes hands"), W.Map.GetOwner(Land), W.Attackers);
		TestTrue(TEXT("Told"), Events.ContainsByPredicate([](const FDATerritoryEvent& Event) { return Event.Type == EDATerritoryEventType::KeepBroken; })
			&& Events.ContainsByPredicate([](const FDATerritoryEvent& Event) { return Event.Type == EDATerritoryEventType::SiegeWonByAttackers; }));
		TestEqual(TEXT("Only once"), W.Map.BreakKeep(Land, Now, W.Roster, W.Rules), EDATerritoryResult::SiegeNotActive);
	}
	{
		FWorld W;
		const int64 Id = W.StartSiege();
		const FDASiege* Siege = W.Map.FindSiege(Id);
		const int64 EndsAt = Siege ? Siege->EndsAt : 0;
		TestEqual(TEXT("Too late"), W.Map.BreakKeep(Land, EndsAt, W.Roster, W.Rules), EDATerritoryResult::SiegeNotActive);
		W.Map.Advance(EndsAt, W.Roster, W.Rules);
		TestEqual(TEXT("A Keep that stands holds the region"), W.Map.GetOwner(Land), W.Defenders);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryKeepRulesTest, "DA.Gameplay.Territory.KeepRules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDATerritoryKeepRulesTest::RunTest(const FString& Parameters)
{
	FDAKeepRules Rules;
	Rules.Tiers.Reset();
	const auto Tier = [&Rules](int32 MinPieces, int32 Health)
	{
		FDAKeepTier& Entry = Rules.Tiers.AddDefaulted_GetRef();
		Entry.MinPieces = MinPieces;
		Entry.Health = Health;
	};
	Tier(200, 5000);
	Tier(40, 1000);
	TestNull(TEXT("Too small for any tier"), Rules.FindTier(39));
	TestEqual(TEXT("...but it has the lowest tier's health"), Rules.GetMaxHealth(39), 1000.f);
	TestEqual(TEXT("Lowest tier"), Rules.GetMaxHealth(40), 1000.f);
	TestEqual(TEXT("In any order"), Rules.GetMaxHealth(200), 5000.f);
	Rules.Tiers.Reset();
	TestTrue(TEXT("Never divides by nothing"), Rules.GetMaxHealth(500) >= 1.f);

	Rules.SlashMultiplier = 0.1f;
	Rules.BluntMultiplier = 0.5f;
	Rules.HeavyMultiplier = 2.f;
	TestEqual(TEXT("Blunt"), Rules.GetDamage(10.f, EDADamageType::Blunt, false), 5.f, 0.001f);
	TestEqual(TEXT("Heavy"), Rules.GetDamage(10.f, EDADamageType::Blunt, true), 10.f, 0.001f);
	TestEqual(TEXT("No kind counts as a slash"), Rules.GetDamage(10.f, TOptional<EDADamageType>(), false), 1.f, 0.001f);
	TestEqual(TEXT("Never heals"), Rules.GetDamage(-10.f, EDADamageType::Blunt, false), 0.f);

	const FDAKeepRules Defaults;
	TestTrue(TEXT("The built-in rules have tiers and repair materials"), Defaults.Tiers.Num() == 3 && Defaults.RepairMaterials.Num() > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATerritoryTaxTest, "DA.Gameplay.Territory.Tax", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDATerritoryTaxTest::RunTest(const FString& Parameters)
{
	using namespace DAKeepTests;
	const FName Mill(TEXT("Mill"));
	const FName Ford(TEXT("Ford"));
	const FName Free(TEXT("Free"));
	FDATaxRules Rules;
	Rules.TaxPercent = 10.0;
	Rules.LeftForTown = 0;
	TestEqual(TEXT("A share, rounded down"), Rules.GetDue(99), int64(9));
	TestEqual(TEXT("Nothing from nothing"), Rules.GetDue(0), int64(0));
	Rules.LeftForTown = 95;
	TestEqual(TEXT("The town keeps its floor"), Rules.GetDue(99), int64(4));
	Rules.LeftForTown = 0;

	FWorld W;
	FTestTowns Towns;
	// Both regions name the mill; only Land is owned.
	Towns.Towns.Add(Land, { Mill, Ford });
	Towns.Towns.Add(OtherLand, { Mill, Free });
	Towns.Purses.Add(Mill, 1000);
	Towns.Purses.Add(Ford, 55);
	Towns.Purses.Add(Free, 1000);
	const int64 Before = W.GetTreasury(W.Defenders);
	TArray<FDATerritoryEvent> Events;
	TestEqual(TEXT("Coin moved"), FDATerritoryTax::Collect(Towns, W.Map, W.Roster, Rules, &Events), int64(105));
	TestEqual(TEXT("All of it reached the guild"), W.GetTreasury(W.Defenders) - Before, int64(105));
	TestTrue(TEXT("...out of the towns"), Towns.Purses[Mill] == 900 && Towns.Purses[Ford] == 50);
	TestEqual(TEXT("Unowned land pays nobody"), Towns.Purses[Free], int64(1000));
	TestTrue(TEXT("Told once"), Events.Num() == 1 && Events[0].Type == EDATerritoryEventType::TaxCollected && Events[0].Coins == 105);

	W.Map.Claim(Key(TEXT("att"), 0), OtherLand, T0 - 10 * Day, W.Roster, W.GuildRules, W.Rules);
	TestEqual(TEXT("No town pays twice"), FDATerritoryTax::Collect(Towns, W.Map, W.Roster, Rules), int64(90 + 5 + 100));

	W.StartSiege();
	const int64 MillCoins = Towns.Purses[Mill];
	const int64 FordCoins = Towns.Purses[Ford];
	Rules.bPauseDuringSiege = true;
	FDATerritoryTax::Collect(Towns, W.Map, W.Roster, Rules);
	TestEqual(TEXT("A region under siege pays nothing"), Towns.Purses[Ford], FordCoins);
	TestTrue(TEXT("...but the mill still pays the region at peace"), Towns.Purses[Mill] < MillCoins);
	Rules.bTaxes = false;
	TestEqual(TEXT("Switched off"), FDATerritoryTax::Collect(Towns, W.Map, W.Roster, Rules), int64(0));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
