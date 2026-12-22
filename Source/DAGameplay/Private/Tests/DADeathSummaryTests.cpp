// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DADeathSummary.h"
#include "Combat/DARespawnShrine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace DADeathSummaryTests
{
	static constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADeathSummaryFormatAndResolverTest, "DA.Gameplay.Combat.DeathSummary.FormatAndRespawnResolver", DADeathSummaryTests::TestFlags)
bool FDADeathSummaryFormatAndResolverTest::RunTest(const FString& Parameters)
{
	FDADeathSummary Summary;
	Summary.DeathLocation = FVector(100.f, 200.f, 0.f);
	Summary.RemainsLocation = FVector(150.f, 250.f, 10.f);
	Summary.bHasRemains = true;
	Summary.ItemsDroppedCount = 4;
	Summary.KillerName = TEXT("Rath");

	const FString Text = Summary.FormatDeathText();
	TestTrue(TEXT("Mentions killer"), Text.Contains(TEXT("Rath")));
	TestTrue(TEXT("Mentions dropped count"), Text.Contains(TEXT("4")));
	TestTrue(TEXT("Mentions remains coords"), Text.Contains(TEXT("150, 250, 10")));

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("Test world created"), World);
	if (World)
	{
		ADARespawnShrine* Shrine = World->SpawnActor<ADARespawnShrine>(FVector(500.f, 0.f, 0.f), FRotator::ZeroRotator);
		TestNotNull(TEXT("Shrine spawned"), Shrine);

		FTransform Out;
		TestTrue(TEXT("NearestShrine resolves"), FDARespawnResolver::ResolveTransform(World, FVector::ZeroVector, EDARespawnTarget::NearestShrine, nullptr, nullptr, Out));
		TestTrue(TEXT("Shrine location near 500"), FVector::Dist2D(Out.GetLocation(), FVector(500.f, 0.f, 0.f)) < 300.f);

		const FTransform GuildHall(FRotator::ZeroRotator, FVector(2000.f, 1000.f, 0.f));
		TestTrue(TEXT("GuildHall resolves"), FDARespawnResolver::ResolveTransform(World, FVector::ZeroVector, EDARespawnTarget::GuildHall, &GuildHall, nullptr, Out));
		TestEqual(TEXT("GuildHall location matches"), Out.GetLocation(), GuildHall.GetLocation());

		const FTransform Keep(FRotator::ZeroRotator, FVector(-3000.f, 4000.f, 0.f));
		TestTrue(TEXT("ClaimedKeep resolves"), FDARespawnResolver::ResolveTransform(World, FVector::ZeroVector, EDARespawnTarget::ClaimedKeep, nullptr, &Keep, Out));
		TestEqual(TEXT("Keep location matches"), Out.GetLocation(), Keep.GetLocation());

		World->DestroyWorld(false);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
