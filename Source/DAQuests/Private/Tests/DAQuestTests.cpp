// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for quest generation from the NPC simulation and the pure quest rules. No world is needed.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Quests;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetype.h"
#include "DANpcSimulation.h"
#include "DANpcSocial.h"
#include "DAQuestGenerator.h"
#include "DAQuestRules.h"
#include "Items/DAItemDefinition.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAQuestTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	const FName Bread(TEXT("Item_Bread"));
	const FName Dale(TEXT("Dale"));

	/** Items and archetypes as transient objects, standing in for both catalog subsystems. */
	class FWorldData : public FDAItemCatalog, public FDANpcArchetypeSource
	{
	public:
		FWorldData()
		{
			Package.Reset(CreatePackage(*FString::Printf(TEXT("/Temp/DAQuestTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			Package->SetFlags(RF_Transient);
			UDAItemDefinition* Item = NewObject<UDAItemDefinition>(Package.Get(), Bread, RF_Transient);
			Item->MaxStack = 20;
			ItemHolder.Reset(Item);
		}

		/** An archetype that eats bread; the needs start at the given levels. */
		FName AddArchetype(const TCHAR* Name, float StartHunger, float StartSafety)
		{
			UDANpcArchetype* Archetype = NewObject<UDANpcArchetype>(Package.Get(), Name, RF_Transient);
			Archetype->Hunger = FDANeedRule(0.f, StartHunger, 0.4f);
			Archetype->Rest = FDANeedRule(0.f, 1.f, 0.4f);
			Archetype->Safety = FDANeedRule(0.f, StartSafety, 0.4f);
			FDANpcConsumable Eats;
			Eats.Item = FPrimaryAssetId(UDAItemDefinition::ItemAssetType, Bread);
			Eats.Need = EDANeed::Hunger;
			Eats.Restore = 0.25f;
			Archetype->Consumables.Add(Eats);
			Holders.Add(TStrongObjectPtr<UDANpcArchetype>(Archetype));
			Archetypes.Add(Archetype->GetFName(), Archetype);
			return Archetype->GetFName();
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override { return ItemId == Bread ? ItemHolder.Get() : nullptr; }
		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override { return nullptr; }
		virtual const UDANpcArchetype* FindArchetype(FName ArchetypeId) const override
		{
			const TObjectPtr<UDANpcArchetype>* Found = Archetypes.Find(ArchetypeId);
			return Found ? Found->Get() : nullptr;
		}

		FDANpcId Spawn(FDANpcSimulation& Sim, FName Archetype, const TCHAR* Name, const FVector& Home = FVector::ZeroVector, TArray<FDAItemAmount> Extra = {})
		{
			FDANpcSpawnParams Params;
			Params.ArchetypeId = Archetype;
			Params.DisplayName = Name;
			Params.HomeRegion = Dale;
			Params.HomeLocation = Home;
			Params.ExtraItems = MoveTemp(Extra);
			const FDANpcSimContext Context(*this, *this, 4.0);
			return Sim.AddNpc(Context, Params);
		}

	private:
		TStrongObjectPtr<UPackage> Package;
		TStrongObjectPtr<UDAItemDefinition> ItemHolder;
		TArray<TStrongObjectPtr<UDANpcArchetype>> Holders;
		TMap<FName, TObjectPtr<UDANpcArchetype>> Archetypes;
	};

	TArray<FDAQuest> Generate(const FWorldData& Data, const FDANpcSimulation& Sim, const FDAQuestRules& Rules, int32 Room = 10)
	{
		FDAQuestGenInput Input(Sim, Data, Rules);
		Input.Region = Dale;
		Input.Room = Room;
		TArray<FDAQuest> Out;
		FDAQuestGenerator::Generate(Input, Out);
		return Out;
	}
}

using namespace DAQuestTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestHungerTest, "DA.Quests.Generator.HungryNpcAsksForFood", DAQuestTests::Flags)
bool FDAQuestHungerTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Starving = Data.AddArchetype(TEXT("Npc_Starving"), 0.2f, 1.f);
	const FName Fed = Data.AddArchetype(TEXT("Npc_Fed"), 0.2f, 1.f);
	const FDANpcId Hungry = Data.Spawn(Sim, Starving, TEXT("Maren"));
	// Holds bread, so would eat it herself: no quest.
	Data.Spawn(Sim, Fed, TEXT("Tobin"), FVector::ZeroVector, { FDAItemAmount(Bread, 2) });

	const FDAQuestRules Rules;
	const TArray<FDAQuest> Offers = Generate(Data, Sim, Rules);
	if (!TestEqual(TEXT("Exactly one offer"), Offers.Num(), 1))
	{
		return false;
	}
	const FDAQuest& Quest = Offers[0];
	TestEqual(TEXT("Kind"), Quest.Kind, EDAQuestKind::Deliver);
	TestEqual(TEXT("Reason"), Quest.Reason, EDAQuestReason::Hunger);
	TestEqual(TEXT("Giver"), Quest.Giver, Hungry);
	TestEqual(TEXT("Item"), Quest.ItemId, Bread);
	TestEqual(TEXT("Count: (1 - 0.2) / 0.25 rounded up"), Quest.ItemCount, 4);
	TestTrue(TEXT("Paid, within the cap"), Quest.RewardCoins > 0 && Quest.RewardCoins <= Rules.MaxRewardCoins);
	TestEqual(TEXT("Region"), Quest.Region, Dale);
	TestTrue(TEXT("Expires later"), Quest.ExpiresSimTime > Quest.CreatedSimTime);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestSafetyTest, "DA.Quests.Generator.UnsafeNpcAsksForHunt", DAQuestTests::Flags)
bool FDAQuestSafetyTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Scared = Data.AddArchetype(TEXT("Npc_Scared"), 1.f, 0.1f);
	Data.Spawn(Sim, Scared, TEXT("Edda"));
	const TArray<FDAQuest> Offers = Generate(Data, Sim, FDAQuestRules());
	if (!TestEqual(TEXT("One offer"), Offers.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("Hunt"), Offers[0].Kind, EDAQuestKind::Hunt);
	TestEqual(TEXT("Reason"), Offers[0].Reason, EDAQuestReason::Safety);
	TestTrue(TEXT("Has targets"), Offers[0].TargetEnemyIds.Num() > 0);
	TestTrue(TEXT("Has kills"), Offers[0].KillsRequired >= 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestGrievanceTest, "DA.Quests.Generator.RumourDrivesHunt", DAQuestTests::Flags)
bool FDAQuestGrievanceTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Calm = Data.AddArchetype(TEXT("Npc_Calm"), 1.f, 1.f);
	Data.Spawn(Sim, Calm, TEXT("Hild"), FVector(100, 0, 0));
	TArray<FDAItemAmount> None;

	// A robbery by someone nobody recognised, seen by Hild.
	FDANpcSocialSystem Social;
	const FDANpcSocialRules SocialRules;
	FDANpcFact Fact;
	Fact.Kind = EDAFactKind::Robbed;
	Fact.Region = Dale;
	Fact.Location = FVector::ZeroVector;
	Fact.Severity = 3.f;
	const int64 FactId = Social.ReportIncident(Sim, SocialRules, Fact);

	TArray<FDAQuest> Offers = Generate(Data, Sim, FDAQuestRules());
	if (!TestEqual(TEXT("A grievance quest"), Offers.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("Reason"), Offers[0].Reason, EDAQuestReason::Grievance);
	TestEqual(TEXT("Tied to the story"), Offers[0].SourceFactId, FactId);
	TestEqual(TEXT("Severe means more kills"), Offers[0].KillsRequired, 4);

	// A known player culprit is a bounty matter, not a quest.
	FDANpcSimulation Second;
	Data.Spawn(Second, Calm, TEXT("Ivo"), FVector(100, 0, 0));
	FDANpcSocialSystem SecondSocial;
	Fact.Actor = FDAPersonRef::FromPlayer(7);
	SecondSocial.ReportIncident(Second, SocialRules, Fact);
	TestEqual(TEXT("No quest for a player culprit"), Generate(Data, Second, FDAQuestRules()).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestRoomTest, "DA.Quests.Generator.MostPressingFirstAndBounded", DAQuestTests::Flags)
bool FDAQuestRoomTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Hungry = Data.AddArchetype(TEXT("Npc_Hungry"), 0.3f, 1.f);
	const FName Starving = Data.AddArchetype(TEXT("Npc_VeryHungry"), 0.05f, 1.f);
	Data.Spawn(Sim, Hungry, TEXT("A"));
	const FDANpcId Worst = Data.Spawn(Sim, Starving, TEXT("B"));
	const TArray<FDAQuest> One = Generate(Data, Sim, FDAQuestRules(), 1);
	if (!TestEqual(TEXT("Room limits the offers"), One.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("The emptier belly goes first"), One[0].Giver, Worst);
	TestEqual(TEXT("Busy givers are skipped"), Generate(Data, Sim, FDAQuestRules(), 0).Num(), 0);

	FDAQuestGenInput Input(Sim, Data, FDAQuestRules());
	Input.Region = Dale;
	Input.Room = 5;
	Input.BusyGivers.Add(Worst);
	TArray<FDAQuest> Out;
	FDAQuestGenerator::Generate(Input, Out);
	TestEqual(TEXT("One giver is busy"), Out.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestLogicTest, "DA.Quests.Logic.KillsRewardsExpiry", DAQuestTests::Flags)
bool FDAQuestLogicTest::RunTest(const FString& Parameters)
{
	FDAQuestRules Rules;
	FDAQuest Quest;
	Quest.Kind = EDAQuestKind::Hunt;
	Quest.Status = EDAQuestStatus::Active;
	Quest.Region = Dale;
	Quest.TargetEnemyIds = { TEXT("Enemy_Wolf") };
	Quest.KillsRequired = 2;
	Quest.ExpiresSimTime = 1000.0;

	TestFalse(TEXT("Wrong enemy"), FDAQuestLogic::ApplyKill(Quest, TEXT("Enemy_Bandit"), Dale, Rules));
	TestTrue(TEXT("First wolf"), FDAQuestLogic::ApplyKill(Quest, TEXT("Enemy_Wolf"), Dale, Rules));
	TestEqual(TEXT("Still active"), Quest.Status, EDAQuestStatus::Active);
	TestTrue(TEXT("Second wolf"), FDAQuestLogic::ApplyKill(Quest, TEXT("Enemy_Wolf"), NAME_None, Rules));
	TestEqual(TEXT("Ready"), Quest.Status, EDAQuestStatus::ReadyToTurnIn);
	TestFalse(TEXT("No credit past the target"), FDAQuestLogic::ApplyKill(Quest, TEXT("Enemy_Wolf"), Dale, Rules));
	TestEqual(TEXT("Progress capped"), Quest.Progress, 2);

	Rules.bHuntRequiresRegionMatch = true;
	FDAQuest Strict = Quest;
	Strict.Status = EDAQuestStatus::Active;
	Strict.Progress = 0;
	TestFalse(TEXT("Wrong region"), FDAQuestLogic::ApplyKill(Strict, TEXT("Enemy_Wolf"), TEXT("Elsewhere"), Rules));

	TestFalse(TEXT("Not expired"), FDAQuestLogic::IsExpired(Quest, 999.0));
	TestTrue(TEXT("Expired"), FDAQuestLogic::IsExpired(Quest, 1000.0));

	Rules.MaxRewardCoins = 100;
	TestEqual(TEXT("Reward capped"), FDAQuestLogic::DeliverReward(Rules, 50, 0.f), (int64)100);
	TestEqual(TEXT("Hunt reward capped"), FDAQuestLogic::HuntReward(Rules, 99), (int64)100);
	TestTrue(TEXT("Emptier pays more"), FDAQuestLogic::DeliverReward(FDAQuestRules(), 2, 0.f) > FDAQuestLogic::DeliverReward(FDAQuestRules(), 2, 0.9f));
	return true;
}

#endif
