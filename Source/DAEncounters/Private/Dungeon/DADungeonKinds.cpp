// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonKinds.h"
#include "Dungeon/DADungeonGarrison.h"

#define LOCTEXT_NAMESPACE "DADungeonKinds"

ADABanditHideout::ADABanditHideout()
{
	Kit = EDADungeonKitType::BanditHideout;
	Rules = FDADungeonRules::BanditHideout();
	Dressing = FDADungeonDressing::BanditHideout();
	Garrison->Rules = FDADungeonGarrisonRules::BanditHideout();
}

ADARootrotWarren::ADARootrotWarren()
{
	Kit = EDADungeonKitType::RootrotWarren;
	Rules = FDADungeonRules::RootrotWarren();
	Dressing = FDADungeonDressing::RootrotWarren();
	Garrison->Rules = FDADungeonGarrisonRules::RootrotWarren();
}

ADABanditHideoutGate::ADABanditHideoutGate()
{
	DungeonClass = ADABanditHideout::StaticClass();
	DungeonId = TEXT("BanditHideout");
	DungeonName = LOCTEXT("Hideout", "the bandit hideout");
}

ADARootrotWarrenGate::ADARootrotWarrenGate()
{
	DungeonClass = ADARootrotWarren::StaticClass();
	DungeonId = TEXT("RootrotWarren");
	DungeonName = LOCTEXT("Warren", "the Rootrot warren");
}

TSubclassOf<ADADungeon> DADungeonKinds::TakeKind(const TArray<FString>& Args, TArray<FString>& OutRest)
{
	UClass* Kind = ADADungeon::StaticClass();
	OutRest.Reset();
	for (const FString& Arg : Args)
	{
		if (Arg.Equals(TEXT("hideout"), ESearchCase::IgnoreCase))
		{
			Kind = ADABanditHideout::StaticClass();
		}
		else if (Arg.Equals(TEXT("warren"), ESearchCase::IgnoreCase))
		{
			Kind = ADARootrotWarren::StaticClass();
		}
		else if (!Arg.Equals(TEXT("barrow"), ESearchCase::IgnoreCase))
		{
			OutRest.Add(Arg);
		}
	}
	return Kind;
}

TSubclassOf<ADADungeonGate> DADungeonKinds::GateFor(TSubclassOf<ADADungeon> Kind)
{
	if (Kind == ADABanditHideout::StaticClass())
	{
		return ADABanditHideoutGate::StaticClass();
	}
	if (Kind == ADARootrotWarren::StaticClass())
	{
		return ADARootrotWarrenGate::StaticClass();
	}
	return ADADungeonGate::StaticClass();
}

#undef LOCTEXT_NAMESPACE
