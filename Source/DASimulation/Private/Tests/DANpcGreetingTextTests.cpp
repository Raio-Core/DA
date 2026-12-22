// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Every spoken greeting has its words, and nothing is said for a line that doesn't exist (a bad packet shows nothing).
// Run: Automation RunTests DA.Simulation.NpcBody.Greeting.Text

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SimulationNpc/DANpcGreeting.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGreetingTextTest, "DA.Simulation.NpcBody.Greeting.Text",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcGreetingTextTest::RunTest(const FString& Parameters)
{
	const UEnum* Enum = StaticEnum<EDANpcGreeting>();
	const int32 Count = Enum ? Enum->NumEnums() - 1 : 0; // Minus the generated _MAX.
	TestTrue(TEXT("Enum found"), Count > 0);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const EDANpcGreeting Kind = static_cast<EDANpcGreeting>(Enum->GetValueByIndex(Index));
		const FString Name = Enum->GetNameStringByIndex(Index);
		const int32 Lines = FDANpcGreetingRules::NumLines(Kind);
		for (int32 Line = 0; Line < Lines; ++Line)
		{
			TestFalse(FString::Printf(TEXT("%s line %d has words"), *Name, Line), FDANpcGreetingRules::GetLine(Kind, static_cast<uint8>(Line)).IsEmpty());
		}
		TestTrue(FString::Printf(TEXT("%s: nothing past its last line"), *Name), FDANpcGreetingRules::GetLine(Kind, static_cast<uint8>(Lines)).IsEmpty());
		TestTrue(FString::Printf(TEXT("%s: nothing for line 255"), *Name), FDANpcGreetingRules::GetLine(Kind, 255).IsEmpty());
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
