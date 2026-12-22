// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAWorldPopulatorSubsystem.h"
#include "Bank/DABankVault.h"
#include "Combat/DARespawnShrine.h"
#include "DASkyWeatherDriver.h"
#include "World/DALoreMarker.h"
#include "World/DAWorldEnvironment.h"
#include "Crafting/DACraftingStation.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Enemies/DAEnemySpawnRegion.h"
#include "Engine/World.h"
#include "Gathering/DAGatherNode.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogDAWorldPopulator, Log, All);

bool UDAWorldPopulatorSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UDAWorldPopulatorSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const ENetMode NetMode = InWorld.GetNetMode();
	if (NetMode == NM_Client)
	{
		return;
	}

	// Respect hand-placed level content if shrines are already present.
	if (ADARespawnShrine::FindNearestShrine(&InWorld, FVector::ZeroVector) != nullptr)
	{
		return;
	}

	const FString MapName = InWorld.GetMapName();
	if (MapName.Contains(TEXT("Lvl_SunderedReach")))
	{
		const FString SitesPath = FPaths::ProjectDir() / TEXT("Data/World/sundered_reach_sites.json");
		FString JsonText;
		TArray<FDASitePlacement> Sites;
		if (FFileHelper::LoadFileToString(JsonText, *SitesPath) && ParseSitesJson(JsonText, Sites))
		{
			PopulateSunderedReach(InWorld, Sites);
		}
	}
	else if (MapName.Contains(TEXT("Lvl_Hollow")))
	{
		PopulateHollow(InWorld);
	}
}

bool UDAWorldPopulatorSubsystem::ParseSitesJson(const FString& JsonText, TArray<FDASitePlacement>& OutSites)
{
	OutSites.Reset();
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* SitesArray = nullptr;
	if (!Root->TryGetArrayField(TEXT("sites"), SitesArray) || !SitesArray)
	{
		return false;
	}

	for (const TSharedPtr<FJsonValue>& Val : *SitesArray)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj)
		{
			continue;
		}
		FDASitePlacement Site;
		(*Obj)->TryGetStringField(TEXT("id"), Site.Id);
		(*Obj)->TryGetStringField(TEXT("kind"), Site.Kind);
		double X = 0.0, Y = 0.0, Z = 0.0;
		(*Obj)->TryGetNumberField(TEXT("x"), X);
		(*Obj)->TryGetNumberField(TEXT("y"), Y);
		(*Obj)->TryGetNumberField(TEXT("z"), Z);
		Site.Location = FVector(X, Y, Z);
		FString FactionStr;
		if ((*Obj)->TryGetStringField(TEXT("faction"), FactionStr))
		{
			Site.Faction = FName(*FactionStr);
		}
		if (!Site.Id.IsEmpty())
		{
			OutSites.Add(MoveTemp(Site));
		}
	}
	return !OutSites.IsEmpty();
}

void UDAWorldPopulatorSubsystem::SpawnSettlementKit(UWorld& World, const FVector& Center, const FText& ShrineLabel)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ADARespawnShrine* Shrine = World.SpawnActor<ADARespawnShrine>(ADARespawnShrine::StaticClass(), Center, FRotator::ZeroRotator, Params))
	{
		Shrine->ShrineName = ShrineLabel;
	}
	World.SpawnActor<ADABankVault>(ADABankVault::StaticClass(), Center + FVector(0.f, -350.f, 0.f), FRotator::ZeroRotator, Params);

	const TArray<FVector> StationOffsets = {
		FVector(400.f, 0.f, 0.f),
		FVector(-400.f, 0.f, 0.f),
		FVector(0.f, 400.f, 0.f)
	};
	for (const FVector& Offset : StationOffsets)
	{
		World.SpawnActor<ADACraftingStation>(ADACraftingStation::StaticClass(), Center + Offset, FRotator::ZeroRotator, Params);
	}

	const TArray<FVector> GatherOffsets = {
		FVector(1400.f, 600.f, 0.f),
		FVector(-1400.f, 600.f, 0.f),
		FVector(600.f, -1400.f, 0.f),
		FVector(-600.f, -1400.f, 0.f)
	};
	for (const FVector& Offset : GatherOffsets)
	{
		World.SpawnActor<ADAGatherNode>(ADAGatherNode::StaticClass(), Center + Offset, FRotator::ZeroRotator, Params);
	}
}

void UDAWorldPopulatorSubsystem::PopulateSunderedReach(UWorld& World, const TArray<FDASitePlacement>& Sites)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	int32 Settlements = 0;
	int32 EncounterRegions = 0;
	const TArray<FName> BossIds = {
		FName(TEXT("Boss_GraftKnot")),
		FName(TEXT("Boss_SealEater")),
		FName(TEXT("Boss_PyreWarden")),
		FName(TEXT("Boss_HillReturned"))
	};
	int32 BossIdx = 0;

	for (const FDASitePlacement& Site : Sites)
	{
		if (Site.Kind == TEXT("city") || Site.Kind == TEXT("hold") || Site.Kind == TEXT("town") || Site.Kind == TEXT("village"))
		{
			SpawnSettlementKit(World, Site.Location, FText::FromString(Site.Id));
			if (ADALoreMarker* Marker = World.SpawnActor<ADALoreMarker>(ADALoreMarker::StaticClass(), Site.Location + FVector(220.f, 220.f, 0.f), FRotator::ZeroRotator, Params))
			{
				Marker->RegionName = FName(*Site.Id);
				Marker->FactionId = Site.Faction;
				Marker->MarkerTitle = FText::Format(NSLOCTEXT("DarkAge", "SiteStoneTitle", "{0} Milestone"), FText::FromString(Site.Id));
			}
			++Settlements;
		}
		else
		{
			if (ADAEnemySpawnRegion* Region = World.SpawnActor<ADAEnemySpawnRegion>(ADAEnemySpawnRegion::StaticClass(), Site.Location, FRotator::ZeroRotator, Params))
			{
				Region->RegionName = FName(*Site.Id);
				Region->StarterFaction = Site.Faction;
				if (Site.Kind == TEXT("ruin") && BossIdx < BossIds.Num())
				{
					Region->StarterTable = EDAStarterSpawnTable::BossLair;
					Region->StarterBoss = BossIds[BossIdx++];
				}
				else
				{
					Region->StarterTable = Site.Faction.IsNone() ? EDAStarterSpawnTable::Wilds : EDAStarterSpawnTable::OutlawCamp;
				}
				++EncounterRegions;
			}
		}
	}

	FActorSpawnParameters DriverParams;
	DriverParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADASkyWeatherDriver* Driver = World.SpawnActor<ADASkyWeatherDriver>(ADASkyWeatherDriver::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, DriverParams))
	{
		Driver->WeatherRegion = FName(TEXT("SunderedReach"));
	}

	if (const UDAWorldEnvironmentSubsystem* EnvSub = UDAWorldEnvironmentSubsystem::Get(&World))
	{
		if (ADAWorldEnvironment* Env = EnvSub->GetEnvironment())
		{
			Env->RegisterRegion(FName(TEXT("SunderedReach")));
			for (const FDASitePlacement& Site : Sites)
			{
				Env->RegisterRegion(FName(*Site.Id));
			}
		}
	}

	UE_LOG(LogDAWorldPopulator, Log, TEXT("Populated Lvl_SunderedReach: %d settlements (shrines/stations/nodes), %d enemy regions"),
		Settlements, EncounterRegions);
}

void UDAWorldPopulatorSubsystem::PopulateHollow(UWorld& World)
{
	SpawnSettlementKit(World, FVector(0.f, 0.f, 100.f), NSLOCTEXT("DarkAge", "HollowShrine", "Hollow Arena Shrine"));

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ADALoreMarker* HollowStone = World.SpawnActor<ADALoreMarker>(ADALoreMarker::StaticClass(), FVector(250.f, 250.f, 100.f), FRotator::ZeroRotator, Params))
	{
		HollowStone->RegionName = FName(TEXT("Lvl_Hollow"));
		HollowStone->MarkerTitle = NSLOCTEXT("DarkAge", "HollowStoneTitle", "Hollow Proving Stone");
		HollowStone->InscriptionText = NSLOCTEXT("DarkAge", "HollowStoneText", "Here blades are weighed and guards broken before a man walks the Sundered Reach.");
	}

	if (ADAEnemySpawnRegion* Outlaws = World.SpawnActor<ADAEnemySpawnRegion>(ADAEnemySpawnRegion::StaticClass(), FVector(2200.f, 0.f, 100.f), FRotator::ZeroRotator, Params))
	{
		Outlaws->RegionName = FName(TEXT("Hollow_Outlaws"));
		Outlaws->StarterTable = EDAStarterSpawnTable::OutlawCamp;
		Outlaws->Radius = 1500.f;
	}
	if (ADAEnemySpawnRegion* Wilds = World.SpawnActor<ADAEnemySpawnRegion>(ADAEnemySpawnRegion::StaticClass(), FVector(-2200.f, 0.f, 100.f), FRotator::ZeroRotator, Params))
	{
		Wilds->RegionName = FName(TEXT("Hollow_Wilds"));
		Wilds->StarterTable = EDAStarterSpawnTable::Wilds;
		Wilds->Radius = 1500.f;
	}

	if (ADASkyWeatherDriver* Driver = World.SpawnActor<ADASkyWeatherDriver>(ADASkyWeatherDriver::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params))
	{
		Driver->WeatherRegion = FName(TEXT("Lvl_Hollow"));
	}
	if (const UDAWorldEnvironmentSubsystem* EnvSub = UDAWorldEnvironmentSubsystem::Get(&World))
	{
		if (ADAWorldEnvironment* Env = EnvSub->GetEnvironment())
		{
			Env->RegisterRegion(FName(TEXT("Lvl_Hollow")));
		}
	}

	UE_LOG(LogDAWorldPopulator, Log, TEXT("Populated Lvl_Hollow combat arena with shrine, crafting, gather nodes, and 2 enemy regions"));
}
