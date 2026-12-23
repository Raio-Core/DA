// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Farming/DAFarmPersistence.h"
#include "Tests/DALivelihoodTestCatalog.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFarmSaveOverCapacityTest, "DA.Simulation.Farming.SaveKeepsPensOverCapacity", DALivelihoodTests::Flags)
bool FDAFarmSaveOverCapacityTest::RunTest(const FString& Parameters)
{
	// A pen saved with more animals than its capacity (the marker's capacity was lowered) still loads: the oldest
	// animals that fit are kept and the rest of the farm section is not thrown away.
	FDAAnimalPen Pen;
	Pen.Key = TEXT("Coop_Over");
	Pen.Ownership = EDAFarmOwnership::Village;
	Pen.Capacity = 2;
	Pen.Feed = 1.f;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		FDAFarmAnimal& Animal = Pen.Animals.AddDefaulted_GetRef();
		Animal.Kind = TEXT("Chicken");
		Animal.AgeSimHours = 100.f + Index;
	}
	TArray<FDAFarmPlot> Plots;
	TArray<FDAAnimalPen> Pens = {Pen};
	TArray<uint8> Data;
	DAFarmPersistence::Write(Plots, Pens, Data);

	TArray<FDAFarmPlot> LoadedPlots;
	TArray<FDAAnimalPen> LoadedPens;
	FString Error;
	TestTrue(*FString::Printf(TEXT("An over-full pen still loads (%s)"), *Error),
		DAFarmPersistence::Read(DAFarmPersistence::SectionVersion, Data, LoadedPlots, LoadedPens, Error));
	if (TestEqual(TEXT("One pen"), LoadedPens.Num(), 1))
	{
		TestEqual(TEXT("Cut to its capacity"), LoadedPens[0].Animals.Num(), 2);
		TestEqual(TEXT("The first animals are kept"), LoadedPens[0].Animals[1].AgeSimHours, 101.f);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
