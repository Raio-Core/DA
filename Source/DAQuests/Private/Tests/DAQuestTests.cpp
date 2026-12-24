// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for quest generation from the NPC simulation and the pure quest rules. No world is needed.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Quests;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetype.h"
#include "DANpcSimulation.h"
#include "DANpcSocial.h"
#include "DADialogue.h"
#include "DAEscort.h"
#include "DAQuestGenerator.h"
#include "DAQuestPremises.h"
#include "DAQuestPurse.h"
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
			Archetype->bWorksShifts = false;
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

	/** NPCs hold the same coin each, unless one is listed in Overrides. */
	class FTestPurse : public IDAQuestNpcPurse
	{
	public:
		int64 Default = 1000;
		TMap<FDANpcId, int64> Overrides;
		virtual int64 GetCoins(FDANpcId Npc) const override { const int64* Found = Overrides.Find(Npc); return Found ? *Found : Default; }
		virtual bool TryTake(FDANpcId Npc, int64 Amount) override { return false; }
		virtual bool Give(FDANpcId Npc, int64 Amount) override { return false; }
	};

	TArray<FDAQuest> Generate(const FWorldData& Data, const FDANpcSimulation& Sim, const FDAQuestRules& Rules, int32 Room = 10)
	{
		FDAQuestGenInput Input(Sim, Data, Rules);
		Input.Region = Dale;
		Input.Room = Room;
		static FTestPurse RichPurse;
		Input.Purse = &RichPurse;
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
	FTestPurse Rich;
	Input.Purse = &Rich;
	Input.Region = Dale;
	Input.Room = 5;
	Input.BusyGivers.Add(Worst);
	TArray<FDAQuest> Out;
	FDAQuestGenerator::Generate(Input, Out);
	TestEqual(TEXT("One giver is busy"), Out.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestAffordTest, "DA.Quests.Generator.BrokeNpcDoesNotOffer", DAQuestTests::Flags)
bool FDAQuestAffordTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Hungry = Data.AddArchetype(TEXT("Npc_Hungry2"), 0.2f, 1.f);
	const FDANpcId Broke = Data.Spawn(Sim, Hungry, TEXT("Oswin"));

	FDAQuestGenInput Input(Sim, Data, FDAQuestRules());
	Input.Region = Dale;
	Input.Room = 5;
	TArray<FDAQuest> Out;

	FDAQuestGenerator::Generate(Input, Out);
	TestEqual(TEXT("No purse: nobody can pay, nothing offered"), Out.Num(), 0);

	FTestPurse Purse;
	Purse.Overrides.Add(Broke, 1);
	Input.Purse = &Purse;
	FDAQuestGenerator::Generate(Input, Out);
	TestEqual(TEXT("Cannot afford the reward"), Out.Num(), 0);

	Purse.Overrides.Add(Broke, 500);
	FDAQuestGenerator::Generate(Input, Out);
	if (TestEqual(TEXT("Can afford it"), Out.Num(), 1))
	{
		TestTrue(TEXT("Reward is within what they hold"), Out[0].RewardCoins <= 500);
	}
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADialogueMemoryTest, "DA.Quests.Dialogue.TellsWhatHappened", DAQuestTests::Flags)
bool FDADialogueMemoryTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Calm = Data.AddArchetype(TEXT("Npc_Talker"), 1.f, 1.f);
	const FDANpcId Hild = Data.Spawn(Sim, Calm, TEXT("Hild"), FVector(100, 0, 0));

	FDANpcSocialSystem Social;
	FDANpcFact Fact;
	Fact.Kind = EDAFactKind::Robbed;
	Fact.Region = Dale;
	Fact.Severity = 1.f;
	Social.ReportIncident(Sim, FDANpcSocialRules(), Fact); // culprit unknown

	const FDADialogueTemplates Templates;
	FDADialogueContext Context(Sim, Hild, FDAPersonRef::FromPlayer(7));
	FDADialogueResult Result;
	FDADialogueBuilder::Build(Context, Templates, Result);
	TestEqual(TEXT("Name"), Result.NpcName, FString(TEXT("Hild")));
	if (!TestTrue(TEXT("Greeting and a memory"), Result.Lines.Num() >= 2))
	{
		return false;
	}
	TestEqual(TEXT("Starts with a greeting"), Result.Lines[0].Topic, EDADialogueTopic::Greeting);
	TestEqual(TEXT("Then the story"), Result.Lines[1].Topic, EDADialogueTopic::Memory);
	TestTrue(TEXT("Culprit unknown is told as someone"), Result.Lines[1].Text.Contains(TEXT("omeone")));
	TestTrue(TEXT("Witnessed first-hand"), Result.Lines[1].Text.Contains(TEXT("saw it myself")) || Result.Lines[1].Text.Contains(TEXT("I was there")));

	FDADialogueResult Again;
	FDADialogueBuilder::Build(Context, Templates, Again);
	TestEqual(TEXT("Same seed, same words"), Again.Lines[1].Text, Result.Lines[1].Text);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADialogueListenerTest, "DA.Quests.Dialogue.AccusesTheCulprit", DAQuestTests::Flags)
bool FDADialogueListenerTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Calm = Data.AddArchetype(TEXT("Npc_Witness"), 1.f, 1.f);
	const FDANpcId Hild = Data.Spawn(Sim, Calm, TEXT("Hild"), FVector(100, 0, 0));
	const FDANpcId Victim = Data.Spawn(Sim, Calm, TEXT("Tobin"), FVector(200, 0, 0));

	FDANpcSocialSystem Social;
	FDANpcFact Fact;
	Fact.Kind = EDAFactKind::Robbed;
	Fact.Region = Dale;
	Fact.Actor = FDAPersonRef::FromPlayer(7);
	Fact.Target = FDAPersonRef::FromNpc(Victim);
	Social.ReportIncident(Sim, FDANpcSocialRules(), Fact);

	const FDADialogueTemplates Templates;
	FDADialogueResult Culprit;
	FDADialogueBuilder::Build(FDADialogueContext(Sim, Hild, FDAPersonRef::FromPlayer(7)), Templates, Culprit);
	bool bAccused = false;
	for (const FDADialogueLine& Line : Culprit.Lines)
	{
		bAccused |= Line.Topic == EDADialogueTopic::Accusation && Line.Text.Contains(TEXT("Tobin"));
	}
	TestTrue(TEXT("The culprit is accused, naming the victim"), bAccused);

	FDADialogueResult Stranger;
	FDADialogueBuilder::Build(FDADialogueContext(Sim, Hild, FDAPersonRef::FromPlayer(9)), Templates, Stranger);
	for (const FDADialogueLine& Line : Stranger.Lines)
	{
		TestTrue(TEXT("A stranger is not accused"), Line.Topic != EDADialogueTopic::Accusation);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADialogueLockedUpTest, "DA.Quests.Dialogue.RemembersWhoWasLockedUp", DAQuestTests::Flags)
bool FDADialogueLockedUpTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Calm = Data.AddArchetype(TEXT("Npc_Witness"), 1.f, 1.f);
	const FDANpcId Hild = Data.Spawn(Sim, Calm, TEXT("Hild"), FVector(100, 0, 0));

	FDANpcSocialSystem Social;
	FDANpcFact Jailed;
	Jailed.Kind = EDAFactKind::Jailed;
	Jailed.Region = Dale;
	Jailed.Actor = FDAPersonRef::FromPlayer(7);
	Social.ReportIncident(Sim, FDANpcSocialRules(), Jailed);

	const FDADialogueTemplates Templates;
	FDADialogueResult Ex;
	FDADialogueBuilder::Build(FDADialogueContext(Sim, Hild, FDAPersonRef::FromPlayer(7)), Templates, Ex);
	bool bRemarked = false;
	for (const FDADialogueLine& Line : Ex.Lines)
	{
		bRemarked |= Line.Topic == EDADialogueTopic::Accusation && Line.Text.Contains(TEXT("cell"));
	}
	TestTrue(TEXT("The one who was jailed hears about it"), bRemarked);

	FDADialogueResult Other;
	FDADialogueBuilder::Build(FDADialogueContext(Sim, Hild, FDAPersonRef::FromPlayer(9)), Templates, Other);
	bool bGossip = false;
	for (const FDADialogueLine& Line : Other.Lines)
	{
		TestTrue(TEXT("Someone else is not taken for the prisoner"), Line.Topic != EDADialogueTopic::Accusation);
		bGossip |= Line.Topic == EDADialogueTopic::Memory && (Line.Text.Contains(TEXT("cells")) || Line.Text.Contains(TEXT("locked")));
	}
	TestTrue(TEXT("Others hear it as gossip"), bGossip);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADialogueNeedAndQuestTest, "DA.Quests.Dialogue.NeedsAndOffers", DAQuestTests::Flags)
bool FDADialogueNeedAndQuestTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Starving = Data.AddArchetype(TEXT("Npc_Starved"), 0.1f, 1.f);
	const FDANpcId Maren = Data.Spawn(Sim, Starving, TEXT("Maren"));

	FDADialogueContext Context(Sim, Maren, FDAPersonRef::FromPlayer(7));
	FDAQuest Offer;
	Offer.QuestId = 42;
	Offer.Kind = EDAQuestKind::Deliver;
	Offer.ItemId = Bread;
	Offer.ItemCount = 3;
	Offer.RewardCoins = 40;
	Offer.Region = Dale;
	Context.Offers.Add(Offer);

	FDADialogueResult Result;
	FDADialogueBuilder::Build(Context, FDADialogueTemplates(), Result);
	bool bNeed = false, bAsk = false;
	for (const FDADialogueLine& Line : Result.Lines)
	{
		bNeed |= Line.Topic == EDADialogueTopic::Need;
		bAsk |= Line.Topic == EDADialogueTopic::Quest && Line.Text.Contains(TEXT("3")) && Line.Text.Contains(TEXT("40"));
	}
	TestTrue(TEXT("Says she is hungry"), bNeed);
	TestTrue(TEXT("Asks for 3 bread and names the pay"), bAsk);
	TestEqual(TEXT("Offered quest listed"), Result.OfferedQuestIds, TArray<int64>({ 42 }));

	TestEqual(TEXT("Just now"), FDADialogueBuilder::DescribeWhen(100.0, 50.0, 0.0), FString(TEXT("just now")));
	TestEqual(TEXT("Yesterday"), FDADialogueBuilder::DescribeWhen(24.0 * 3600.0, 0.0, 0.0), FString(TEXT("yesterday")));
	TestEqual(TEXT("Three days"), FDADialogueBuilder::DescribeWhen(72.0 * 3600.0, 0.0, 0.0), FString(TEXT("3 days ago")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestPremisesCatalogTest, "DA.Quests.Premises.LoadsWorldData", DAQuestTests::Flags)
bool FDAQuestPremisesCatalogTest::RunTest(const FString& Parameters)
{
	const FDAQuestPremiseCatalog& Catalog = FDAQuestPremiseCatalog::Get();
	TestTrue(TEXT("QuestPremises.json loaded"), Catalog.NumPremises() > 100);
	TestTrue(TEXT("Rumours.json loaded"), Catalog.NumRumours() > 100);
	TestFalse(TEXT("Deliver/Hunger premise non-empty"), Catalog.PickPremise(EDAQuestKind::Deliver, EDAQuestReason::Hunger, 7).IsEmpty());
	TestFalse(TEXT("Hunt/Safety premise non-empty"), Catalog.PickPremise(EDAQuestKind::Hunt, EDAQuestReason::Safety, 13).IsEmpty());
	TestFalse(TEXT("Rumour non-empty"), Catalog.PickRumour(42).IsEmpty());
	TestFalse(TEXT("Faction rumour non-empty"), Catalog.PickRumourForFaction(FName(TEXT("Faction_EmberCrown")), 3).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestEscortGeneratorTest, "DA.Quests.Escort.FrightenedNpcFleesToKin", DAQuestTests::Flags)
bool FDAQuestEscortGeneratorTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Scared = Data.AddArchetype(TEXT("Npc_EscortScared"), 1.f, 0.1f);
	const FDANpcId Edda = Data.Spawn(Sim, Scared, TEXT("Edda"));
	const FDANpcId Bram = Data.Spawn(Sim, Scared, TEXT("Bram"), FVector(50000.0, 0.0, 0.0));
	FDANpcRecord* Kin = Sim.GetMutableLivingNpc(Bram);
	if (!TestNotNull(TEXT("Kin exists"), Kin) || !TestTrue(TEXT("Married"), Sim.LinkSpouses(Edda, Bram)))
	{
		return false;
	}
	FDAQuestRules Rules;
	Rules.bEscorts = true;

	const TArray<FDAQuest> SameRegion = Generate(Data, Sim, Rules);
	TestFalse(TEXT("Kin in the same region: no escort"), SameRegion.ContainsByPredicate([](const FDAQuest& Q) { return Q.Kind == EDAQuestKind::Escort; }));

	Kin->HomeRegion = TEXT("Fell");
	const TArray<FDAQuest> Offers = Generate(Data, Sim, Rules);
	if (!TestEqual(TEXT("One offer"), Offers.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("Escort"), Offers[0].Kind, EDAQuestKind::Escort);
	TestEqual(TEXT("For good"), Offers[0].Reason, EDAQuestReason::Refuge);
	TestTrue(TEXT("To their kin"), Offers[0].DestinationNpc == Bram);
	TestEqual(TEXT("In the kin's region"), Offers[0].DestinationRegion, FName(TEXT("Fell")));
	TestTrue(TEXT("At the kin's door"), Offers[0].DestinationLocation.Equals(FVector(50000.0, 0.0, 0.0)));

	Rules.bEscorts = false;
	const TArray<FDAQuest> Off = Generate(Data, Sim, Rules);
	TestFalse(TEXT("Switched off: no escort"), Off.ContainsByPredicate([](const FDAQuest& Q) { return Q.Kind == EDAQuestKind::Escort; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestEscortLogicTest, "DA.Quests.Escort.FollowsWaitsGivesUpAndArrives", DAQuestTests::Flags)
bool FDAQuestEscortLogicTest::RunTest(const FString& Parameters)
{
	const FDAQuestRules Rules;
	const FVector Destination(100000.0, 0.0, 0.0);
	FDAEscortState State;
	FDAEscortMove Move;

	TestTrue(TEXT("Close behind: following"), FDAEscortLogic::Step(State, FVector::ZeroVector, FVector(100.0, 0.0, 0.0), Destination, 0.25f, Rules, Move) == EDAEscortStep::Following);
	TestFalse(TEXT("But standing"), Move.bMove);

	// The player rounds a corner: the NPC heads for the player's first footstep, not straight at them.
	FDAEscortLogic::Step(State, FVector::ZeroVector, FVector(400.0, 0.0, 0.0), Destination, 0.25f, Rules, Move);
	FDAEscortLogic::Step(State, FVector::ZeroVector, FVector(400.0, 600.0, 0.0), Destination, 0.25f, Rules, Move);
	TestTrue(TEXT("Walks the player's own path"), Move.bMove && Move.Target.Equals(FVector(100.0, 0.0, 0.0)));
	TestEqual(TEXT("At a walk"), Move.Speed, Rules.EscortWalkSpeed);
	FDAEscortLogic::Step(State, FVector::ZeroVector, FVector(400.0, 1500.0, 0.0), Destination, 0.25f, Rules, Move);
	TestEqual(TEXT("Hurries when far behind"), Move.Speed, Rules.EscortHurrySpeed);

	const FVector Gone(0.0, Rules.EscortLeashCm + 100.0, 0.0);
	TestTrue(TEXT("Past the leash: waits"), FDAEscortLogic::Step(State, FVector::ZeroVector, Gone, Destination, 1.f, Rules, Move) == EDAEscortStep::Waiting);
	TestFalse(TEXT("Standing still"), Move.bMove);
	TestTrue(TEXT("Too long: gives up"), FDAEscortLogic::Step(State, FVector::ZeroVector, Gone, Destination, Rules.EscortGiveUpSeconds, Rules, Move) == EDAEscortStep::GaveUp);
	TestTrue(TEXT("Home is home, even with the player gone"), FDAEscortLogic::Step(State, Destination, Gone, Destination, 1.f, Rules, Move) == EDAEscortStep::Arrived);

	TestEqual(TEXT("Reward: base plus distance"), FDAQuestLogic::EscortReward(Rules, 100000.f, false), (int64)(Rules.EscortRewardBase + 10 * Rules.EscortRewardPer100m));
	TestTrue(TEXT("Someone fleeing pays more"), FDAQuestLogic::EscortReward(Rules, 100000.f, true) > FDAQuestLogic::EscortReward(Rules, 100000.f, false));
	TestEqual(TEXT("Capped"), FDAQuestLogic::EscortReward(Rules, 1.0e9f, true), (int64)Rules.MaxRewardCoins);

	TestEqual(TEXT("At the start"), FDAEscortLogic::ProgressPercent(100000.0, FVector::ZeroVector, Destination), 0);
	TestEqual(TEXT("Shown in steps of five"), FDAEscortLogic::ProgressPercent(100000.0, FVector(48000.0, 0.0, 0.0), Destination), 45);
	TestEqual(TEXT("Never full before arriving"), FDAEscortLogic::ProgressPercent(100000.0, Destination, Destination), 95);
	TestEqual(TEXT("Walked the wrong way"), FDAEscortLogic::ProgressPercent(100000.0, FVector(-5000.0, 0.0, 0.0), Destination), 0);
	TestEqual(TEXT("No route"), FDAEscortLogic::ProgressPercent(0.0, FVector::ZeroVector, Destination), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestEscortPayTest, "DA.Quests.Escort.PayoutMultipliersAndPenalty", DAQuestTests::Flags)
bool FDAQuestEscortPayTest::RunTest(const FString& Parameters)
{
	FDAQuestRules Rules;
	Rules.EscortRewardBase = 100;
	Rules.EscortRewardPer100m = 0;
	Rules.RefugeBonusPercent = 0;
	Rules.MaxRewardCoins = 500;
	Rules.VisitPayoutMultiplier = 1.5f;
	Rules.RefugePayoutMultiplier = 2.f;
	Rules.DestinationPayoutMultipliers.Add(TEXT("Fell"), 2.f);
	TestEqual(TEXT("A visit"), FDAQuestLogic::EscortReward(Rules, 1000.f, false, TEXT("Dale")), (int64)150);
	TestEqual(TEXT("A flight"), FDAQuestLogic::EscortReward(Rules, 1000.f, true, TEXT("Dale")), (int64)200);
	TestEqual(TEXT("A region that pays double"), FDAQuestLogic::EscortReward(Rules, 1000.f, false, TEXT("Fell")), (int64)300);
	Rules.RefugePayoutMultiplier = 100.f;
	TestEqual(TEXT("Still capped"), FDAQuestLogic::EscortReward(Rules, 1000.f, true, TEXT("Fell")), (int64)500);
	Rules.VisitPayoutMultiplier = -1.f;
	TestEqual(TEXT("Never below nothing"), FDAQuestLogic::EscortReward(Rules, 1000.f, false), (int64)0);

	Rules.EscortAbandonPenaltyPercent = 10;
	Rules.bPenaltyOnlyAfterSettingOff = true;
	FDAQuest Quest;
	Quest.Kind = EDAQuestKind::Escort;
	Quest.Status = EDAQuestStatus::Active;
	Quest.RewardCoins = 45;
	TestEqual(TEXT("Not set off yet: free"), FDAQuestLogic::EscortAbandonPenalty(Rules, Quest), (int64)0);
	Quest.bEscortSetOff = true;
	TestEqual(TEXT("Left on the road, rounded up"), FDAQuestLogic::EscortAbandonPenalty(Rules, Quest), (int64)5);
	Quest.Status = EDAQuestStatus::ReadyToTurnIn;
	TestEqual(TEXT("Arrived: free"), FDAQuestLogic::EscortAbandonPenalty(Rules, Quest), (int64)0);
	Quest.Status = EDAQuestStatus::Active;
	Quest.bEscortSetOff = false;
	Rules.bPenaltyOnlyAfterSettingOff = false;
	TestEqual(TEXT("From the moment it is taken, if set so"), FDAQuestLogic::EscortAbandonPenalty(Rules, Quest), (int64)5);
	Rules.EscortAbandonPenaltyPercent = 0;
	TestEqual(TEXT("Switched off"), FDAQuestLogic::EscortAbandonPenalty(Rules, Quest), (int64)0);
	Quest.Kind = EDAQuestKind::Hunt;
	Rules.EscortAbandonPenaltyPercent = 10;
	TestEqual(TEXT("Other quests are free to give up"), FDAQuestLogic::EscortAbandonPenalty(Rules, Quest), (int64)0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestEscortNoKinTest, "DA.Quests.Escort.VisitsWithoutKin", DAQuestTests::Flags)
bool FDAQuestEscortNoKinTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Calm = Data.AddArchetype(TEXT("Npc_EscortCalm"), 1.f, 1.f);
	const FDANpcId Edda = Data.Spawn(Sim, Calm, TEXT("Edda"));
	const FDANpcId Stranger = Data.Spawn(Sim, Calm, TEXT("Stranger"), FVector(20000.0, 0.0, 0.0));
	const FDANpcId Far = Data.Spawn(Sim, Calm, TEXT("Far"), FVector(60000.0, 0.0, 0.0));
	const FDANpcId Near = Data.Spawn(Sim, Calm, TEXT("Near"), FVector(40000.0, 0.0, 0.0));
	Sim.GetMutableLivingNpc(Edda)->FactionId = TEXT("Faction_A");
	Sim.GetMutableLivingNpc(Stranger)->FactionId = TEXT("Faction_B");
	Sim.GetMutableLivingNpc(Far)->FactionId = TEXT("Faction_A");
	Sim.GetMutableLivingNpc(Near)->FactionId = TEXT("Faction_A");
	for (const FDANpcId Id : { Stranger, Far, Near })
	{
		Sim.GetMutableLivingNpc(Id)->HomeRegion = TEXT("Fell");
	}

	FDAQuestRules Rules;
	Rules.bEscorts = true;
	Rules.bVisitsWithoutKin = true;
	Rules.KinVisitChancePerDay = 1.f;
	TArray<FDAQuest> Offers = Generate(Data, Sim, Rules);
	if (!TestEqual(TEXT("One offer"), Offers.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("A visit"), Offers[0].Reason, EDAQuestReason::Kin);
	TestTrue(TEXT("To the nearest of their own faction"), Offers[0].DestinationNpc == Near);

	// Frightened, but with no family to flee to: they ask for the hostiles to be dealt with, or for company on a visit.
	Sim.GetMutableLivingNpc(Edda)->Needs.Safety = 0.05f;
	Offers = Generate(Data, Sim, Rules);
	TestFalse(TEXT("Nobody moves in with strangers"), Offers.ContainsByPredicate([](const FDAQuest& Q) { return Q.Reason == EDAQuestReason::Refuge; }));
	Sim.GetMutableLivingNpc(Edda)->Needs.Safety = 1.f;

	Rules.bVisitsWithoutKin = false;
	TestEqual(TEXT("Kin only: no offer"), Generate(Data, Sim, Rules).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestEscortDialogueTest, "DA.Quests.Escort.Dialogue", DAQuestTests::Flags)
bool FDAQuestEscortDialogueTest::RunTest(const FString& Parameters)
{
	FWorldData Data;
	FDANpcSimulation Sim;
	const FName Calm = Data.AddArchetype(TEXT("Npc_EscortTalker"), 1.f, 1.f);
	const FDANpcId Edda = Data.Spawn(Sim, Calm, TEXT("Edda"));
	const FDANpcId Bram = Data.Spawn(Sim, Calm, TEXT("Bram"));

	FDADialogueContext Context(Sim, Edda, FDAPersonRef::FromPlayer(7));
	FDAQuest Offer;
	Offer.QuestId = 5;
	Offer.Kind = EDAQuestKind::Escort;
	Offer.Reason = EDAQuestReason::Kin;
	Offer.DestinationNpc = Bram;
	Offer.DestinationRegion = Dale;
	Offer.RewardCoins = 40;
	Context.Offers.Add(Offer);
	FDADialogueResult Result;
	FDADialogueBuilder::Build(Context, FDADialogueTemplates(), Result);
	const FDADialogueLine* Ask = Result.Lines.FindByPredicate([](const FDADialogueLine& Line) { return Line.Topic == EDADialogueTopic::Quest; });
	TestTrue(TEXT("Names who, and the pay"), Ask && Ask->Text.Contains(TEXT("Bram")) && Ask->Text.Contains(TEXT("40")));
	TestTrue(TEXT("No token left over"), Ask && !Ask->Text.Contains(TEXT("{")));

	Context.EscortTalk = EDAEscortTalk::SettingOff;
	FDADialogueBuilder::Build(Context, FDADialogueTemplates(), Result);
	TestEqual(TEXT("On the road: a greeting and one line"), Result.Lines.Num(), 2);
	TestTrue(TEXT("Setting off"), Result.Lines.Num() == 2 && FDADialogueTemplates().EscortSettingOff.Contains(Result.Lines[1].Text));
	TestEqual(TEXT("And nothing to accept"), Result.OfferedQuestIds.Num(), 0);
	return true;
}

#endif
