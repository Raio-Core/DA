// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#if WITH_DEV_AUTOMATION_TESTS

#include "DALivelihoodPersistence.h"
#include "Misc/AutomationTest.h"
#include "Tests/DALivelihoodTestCatalog.h"

namespace
{
	FDAHireContract MakeContract(int64 Id, const TCHAR* Employer, int64 Npc)
	{
		FDAHireContract C;
		C.ContractId = Id;
		C.EmployerKey = Employer;
		C.Npc = FDANpcId(Npc);
		C.Role = TEXT("Labourer");
		C.Task = EDAHireTask::Labour;
		C.DailyWage = 9;
		C.Days = 3;
		C.StartSimTime = 1000.0;
		C.EndSimTime = 1000.0 + 3 * 86400.0;
		C.LabourAccountedSimTime = 1000.0 + 86400.0;
		C.Owed = {FDAItemAmount(TEXT("Item_Log"), 5), FDAItemAmount(TEXT("Item_Stone"), 5)};
		return C;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALivelihoodSaveHireTest, "DA.Livelihoods.Saving.HireContracts", DALivelihoodTests::Flags)

bool FDALivelihoodSaveHireTest::RunTest(const FString& Parameters)
{
	TArray<FDAHireContract> Contracts = {MakeContract(4, TEXT("Steam_7"), 12), MakeContract(2, TEXT("Session_3"), 13)};
	Contracts[0].Task = EDAHireTask::Guard;

	TArray<uint8> Data, Again;
	DALivelihoodPersistence::WriteHire(Contracts, 5, Data);
	DALivelihoodPersistence::WriteHire(Contracts, 5, Again);
	TestTrue(TEXT("Same contracts, same bytes"), Data == Again);

	TArray<FDAHireContract> Loaded;
	int64 NextId = 0;
	FString Error;
	if (!TestTrue(TEXT("Reads back"), DALivelihoodPersistence::ReadHire(DALivelihoodPersistence::HireSectionVersion, Data, Loaded, NextId, Error)))
	{
		AddError(Error);
		return false;
	}
	TestEqual(TEXT("A per-session employer's contract is not saved"), Loaded.Num(), 1);
	TestEqual(TEXT("Next ID kept"), NextId, static_cast<int64>(5));
	if (Loaded.Num() == 1)
	{
		const FDAHireContract& C = Loaded[0];
		TestTrue(TEXT("Employer"), C.EmployerKey == FName(TEXT("Steam_7")));
		TestTrue(TEXT("NPC"), C.Npc == FDANpcId(12));
		TestTrue(TEXT("Task"), C.Task == EDAHireTask::Guard);
		TestEqual(TEXT("Wage"), C.DailyWage, static_cast<int64>(9));
		TestEqual(TEXT("End time exact"), C.EndSimTime, Contracts[0].EndSimTime);
		TestEqual(TEXT("Labour owed kept"), C.CountOwed(), 10);
	}

	TArray<uint8> Truncated = Data;
	Truncated.SetNum(Data.Num() - 3);
	TArray<FDAHireContract> Untouched = {MakeContract(1, TEXT("Steam_1"), 1)};
	TestFalse(TEXT("Truncated data is refused"), DALivelihoodPersistence::ReadHire(DALivelihoodPersistence::HireSectionVersion, Truncated, Untouched, NextId, Error));
	TestEqual(TEXT("Refused read leaves outputs alone"), Untouched.Num(), 1);
	TestFalse(TEXT("Unknown version is refused"), DALivelihoodPersistence::ReadHire(99, Data, Untouched, NextId, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALivelihoodSaveFactionsTest, "DA.Livelihoods.Saving.Factions", DALivelihoodTests::Flags)

bool FDALivelihoodSaveFactionsTest::RunTest(const FString& Parameters)
{
	FDAFactionLedger Ledger;
	Ledger.AddStanding(TEXT("Steam_7"), TEXT("Faction_EmberCrown"), 30.f);
	Ledger.AddStanding(TEXT("Steam_7"), TEXT("Faction_SteppeHosts"), -16.f);
	Ledger.AddStanding(TEXT("Session_2"), TEXT("Faction_EmberCrown"), 10.f);
	Ledger.SetStanding(TEXT("Steam_8"), TEXT("Faction_EmberCrown"), 512.5f);
	Ledger.SetStanding(TEXT("Steam_8"), TEXT("Faction_SteppeHosts"), -640.f);
	Ledger.AddInfluence(TEXT("Region_Vale"), TEXT("Faction_EmberCrown"), 35.f);
	Ledger.AddInfluence(TEXT("Region_Vale"), TEXT("Faction_SteppeHosts"), 15.f);
	TMap<FString, double> Schedule = {{TEXT("Faction_EmberCrown|Faction_SteppeHosts"), 36.5}};

	TArray<uint8> Data;
	DALivelihoodPersistence::WriteFactions(Ledger, Schedule, Data);
	FDAFactionLedger Loaded;
	TMap<FString, double> LoadedSchedule;
	FString Error;
	if (!TestTrue(TEXT("Reads back"), DALivelihoodPersistence::ReadFactions(DALivelihoodPersistence::FactionSectionVersion, Data, Loaded, LoadedSchedule, Error)))
	{
		AddError(Error);
		return false;
	}
	TestEqual(TEXT("Standing kept"), Loaded.GetStanding(TEXT("Steam_7"), TEXT("Faction_EmberCrown")), 30.f);
	TestEqual(TEXT("Negative standing kept"), Loaded.GetStanding(TEXT("Steam_7"), TEXT("Faction_SteppeHosts")), -16.f);
	TestEqual(TEXT("Standing past 100 kept"), Loaded.GetStanding(TEXT("Steam_8"), TEXT("Faction_EmberCrown")), 512.5f);
	TestEqual(TEXT("...and far below"), Loaded.GetStanding(TEXT("Steam_8"), TEXT("Faction_SteppeHosts")), -640.f);
	TestEqual(TEXT("Per-session standing is not saved"), Loaded.GetStanding(TEXT("Session_2"), TEXT("Faction_EmberCrown")), 0.f);
	TestEqual(TEXT("Influence kept"), Loaded.GetInfluence(TEXT("Region_Vale"), TEXT("Faction_SteppeHosts")), 15.f);
	TestTrue(TEXT("Dominant faction kept"), Loaded.GetDominantFaction(TEXT("Region_Vale")) == FName(TEXT("Faction_EmberCrown")));
	const double* Next = LoadedSchedule.Find(TEXT("Faction_EmberCrown|Faction_SteppeHosts"));
	TestTrue(TEXT("War schedule kept"), Next && *Next == 36.5);

	TArray<uint8> Extra = Data;
	Extra.Add(0);
	TestFalse(TEXT("Extra bytes are refused"), DALivelihoodPersistence::ReadFactions(DALivelihoodPersistence::FactionSectionVersion, Extra, Loaded, LoadedSchedule, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALivelihoodSavePerishablesTest, "DA.Livelihoods.Saving.Perishables", DALivelihoodTests::Flags)

bool FDALivelihoodSavePerishablesTest::RunTest(const FString& Parameters)
{
	FDAPerishableLedger Ledger;
	Ledger.Reconcile(TEXT("Item_RawMeat"), 4, 10.0);
	Ledger.Reconcile(TEXT("Item_RawMeat"), 7, 20.5);
	Ledger.Reconcile(TEXT("Item_Herbs"), 2, 21.0);

	TArray<uint8> Data;
	DALivelihoodPersistence::WriteLedger(Ledger, Data);
	FDAPerishableLedger Loaded;
	FString Error;
	if (!TestTrue(TEXT("Player ledger reads back"), DALivelihoodPersistence::ReadLedger(DALivelihoodPersistence::PlayerPerishablesSectionVersion, Data, Loaded, Error)))
	{
		AddError(Error);
		return false;
	}
	TestEqual(TEXT("Every batch kept"), Loaded.Batches.Num(), Ledger.Batches.Num());
	constexpr double ShelfLife = 24.0;
	TestEqual(TEXT("The oldest meat still spoils on time"), Loaded.TakeExpired(TEXT("Item_RawMeat"), 34.5, ShelfLife), Ledger.TakeExpired(TEXT("Item_RawMeat"), 34.5, ShelfLife));

	TMap<FDANpcId, FDAPerishableLedger> Npcs;
	Npcs.Add(FDANpcId(5), Loaded);
	Npcs.Add(FDANpcId(2), FDAPerishableLedger());
	TArray<uint8> NpcData;
	DALivelihoodPersistence::WriteNpcLedgers(Npcs, NpcData);
	TMap<FDANpcId, FDAPerishableLedger> LoadedNpcs;
	TestTrue(TEXT("NPC ledgers read back"), DALivelihoodPersistence::ReadNpcLedgers(DALivelihoodPersistence::NpcPerishablesSectionVersion, NpcData, LoadedNpcs, Error));
	TestEqual(TEXT("Both NPCs kept"), LoadedNpcs.Num(), 2);
	const FDAPerishableLedger* Five = LoadedNpcs.Find(FDANpcId(5));
	TestTrue(TEXT("NPC 5's batches kept"), Five && Five->Batches.Num() == Loaded.Batches.Num());
	return true;
}

#endif
