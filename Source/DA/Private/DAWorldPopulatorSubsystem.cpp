// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAWorldPopulatorSubsystem.h"
#include "Bank/DABankVault.h"
#include "Combat/DARespawnShrine.h"
#include "DASkyWeatherDriver.h"
#include "World/DALoreMarker.h"
#include "World/DAWorldEnvironment.h"
#include "Crafting/DACraftingStation.h"
#include "Crafting/DACraftingTags.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Enemies/DAEnemySpawnRegion.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Gathering/DAGatherNode.h"
#include "Merchant/DAMerchant.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Settlements/DAJobBoard.h"
#include "Settlements/DASettlement.h"
#include "Zones/DAZoneRiskVolume.h"

DEFINE_LOG_CATEGORY_STATIC(LogDAWorldPopulator, Log, All);

namespace DAWorldPopulatorPrivate
{
	/** Half the height of the engine shapes these actors are made of: their middle goes this far above the ground. */
	constexpr float ShapeHalfHeight = 50.f;
	/** Everything people use in a settlement stands on this ring around its shrine, facing it. */
	constexpr float KitRadius = 700.f;
	/** Sets the market stalls' first ring at 13.2 m (they start at 0.8 of this), clear of the ring of stations. */
	constexpr float SquareRadius = 1650.f;

	/** Places on the ring, 40 degrees apart, so 5 m stalls and workshops keep a way through between them. */
	enum class EKitPlace : uint8 { Merchant, Hearth, Alchemy, Bank, Milestone, Workbench, Forge, Tannery, JobBoard, Num };

	/** The ground under Where, or Where itself if nothing solid is near its height (a level whose ground is not loaded). */
	FVector OnGround(const UWorld& World, const FVector& Where)
	{
		FHitResult Hit;
		// From not far above: a trace from the sky would land on roofs.
		const bool bHit = World.LineTraceSingleByObjectType(Hit, Where + FVector(0.0, 0.0, 250.0), Where - FVector(0.0, 0.0, 600.0), FCollisionObjectQueryParams(ECC_WorldStatic));
		return bHit ? Hit.ImpactPoint : Where;
	}

	FTransform KitTransform(const UWorld& World, const FVector& Center, EKitPlace Place)
	{
		const double Angle = UE_DOUBLE_TWO_PI * static_cast<double>(Place) / static_cast<double>(EKitPlace::Num);
		const FVector Away(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
		return FTransform((-Away).Rotation(), OnGround(World, Center + Away * KitRadius) + FVector(0.0, 0.0, ShapeHalfHeight));
	}

	void SpawnZoneRiskVolume(UWorld& World, const FVector& Center, const FVector& HalfExtents, EDAZoneRiskTier Tier, int32 Priority, const FText& ZoneName)
	{
		const FTransform Transform(FRotator::ZeroRotator, Center);
		if (ADAZoneRiskVolume* Volume = World.SpawnActorDeferred<ADAZoneRiskVolume>(ADAZoneRiskVolume::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Volume->Tier = Tier;
			Volume->Priority = Priority;
			Volume->ZoneName = ZoneName;
			Volume->FallbackBoxHalfExtents = HalfExtents;
			Volume->FinishSpawning(Transform);
		}
	}
}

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
		else
		{
			UE_LOG(LogDAWorldPopulator, Error, TEXT("Could not read %s: no settlements or enemies in %s. In a packaged build, check that Data/World is staged (DefaultGame.ini)."), *SitesPath, *MapName);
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
	using namespace DAWorldPopulatorPrivate;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ADARespawnShrine* Shrine = World.SpawnActor<ADARespawnShrine>(ADARespawnShrine::StaticClass(), OnGround(World, Center), FRotator::ZeroRotator, Params))
	{
		Shrine->ShrineName = ShrineLabel;
	}
	World.SpawnActor<ADABankVault>(ADABankVault::StaticClass(), KitTransform(World, Center, EKitPlace::Bank), Params);

	const struct { EKitPlace Place; FGameplayTag Tag; } StationPlacements[] = {
		{ EKitPlace::Workbench, DACraftingTags::Station_Workbench },
		{ EKitPlace::Forge,     DACraftingTags::Station_Forge },
		{ EKitPlace::Tannery,   DACraftingTags::Station_Tannery },
		{ EKitPlace::Hearth,    DACraftingTags::Station_Hearth },
		{ EKitPlace::Alchemy,   DACraftingTags::Station_Alchemy },
	};
	for (const auto& Placement : StationPlacements)
	{
		if (ADACraftingStation* Station = World.SpawnActor<ADACraftingStation>(ADACraftingStation::StaticClass(), KitTransform(World, Center, Placement.Place), Params))
		{
			Station->SetStationTag(Placement.Tag);
		}
	}

	const struct { FVector Offset; EDAGatherNodeKind Kind; } GatherPlacements[] = {
		{ FVector(1400.f, 600.f, 0.f),   EDAGatherNodeKind::Tree },
		{ FVector(-1400.f, 600.f, 0.f),  EDAGatherNodeKind::Rock },
		{ FVector(600.f, -1400.f, 0.f),  EDAGatherNodeKind::IronVein },
		{ FVector(-600.f, -1400.f, 0.f), EDAGatherNodeKind::HerbPatch },
	};
	for (const auto& Placement : GatherPlacements)
	{
		const FTransform SpawnTransform(FRotator::ZeroRotator, OnGround(World, Center + Placement.Offset) + FVector(0.0, 0.0, ShapeHalfHeight));
		if (ADAGatherNode* Node = World.SpawnActorDeferred<ADAGatherNode>(ADAGatherNode::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Node->SetKind(Placement.Kind);
			Node->FinishSpawning(SpawnTransform);
		}
	}

	World.SpawnActor<ADAMerchant>(ADAMerchant::StaticClass(), KitTransform(World, Center, EKitPlace::Merchant), Params);
}

void UDAWorldPopulatorSubsystem::PopulateSunderedReach(UWorld& World, const TArray<FDASitePlacement>& Sites)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	int32 Settlements = 0;
	int32 EncounterRegions = 0;

	// Default the Sundered Reach wilds to Partial loot so leaving town carries real risk.
	DAWorldPopulatorPrivate::SpawnZoneRiskVolume(World, FVector::ZeroVector, FVector(450000.f, 450000.f, 100000.f),
		EDAZoneRiskTier::Partial, 0, NSLOCTEXT("DarkAge", "SunderedReachWilds", "Sundered Reach Wilds"));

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
			FName TownRegion(*Site.Id);
			bool bHasPlacedSettlement = false;
			for (TActorIterator<ADASettlement> It(&World); It; ++It)
			{
				if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) < FMath::Square(6500.f))
				{
					bHasPlacedSettlement = true;
					TownRegion = It->GetRegion();
					It->SetMarketAreaRadius(FMath::Max(It->GetMarketAreaRadius(), DAWorldPopulatorPrivate::SquareRadius));
					break;
				}
			}
			if (!bHasPlacedSettlement)
			{
				const FTransform SettleTransform(FRotator::ZeroRotator, Site.Location);
				if (ADASettlement* Settlement = World.SpawnActorDeferred<ADASettlement>(ADASettlement::StaticClass(), SettleTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
				{
					Settlement->ConfigureSettlement(FName(*Site.Id), Site.Faction.IsNone() ? FName(TEXT("Faction_EmberCrown")) : Site.Faction);
					Settlement->SetMarketAreaRadius(DAWorldPopulatorPrivate::SquareRadius);
					Settlement->FinishSpawning(SettleTransform);
				}
			}
			// Jobs belong to a region's people, so the board needs the same region name as the settlement.
			const FTransform BoardTransform = DAWorldPopulatorPrivate::KitTransform(World, Site.Location, DAWorldPopulatorPrivate::EKitPlace::JobBoard);
			if (ADAJobBoard* Board = World.SpawnActorDeferred<ADAJobBoard>(ADAJobBoard::StaticClass(), BoardTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Board->SetRegion(TownRegion);
				Board->FinishSpawning(BoardTransform);
			}
			if (ADALoreMarker* Marker = World.SpawnActor<ADALoreMarker>(ADALoreMarker::StaticClass(), DAWorldPopulatorPrivate::KitTransform(World, Site.Location, DAWorldPopulatorPrivate::EKitPlace::Milestone), Params))
			{
				Marker->RegionName = FName(*Site.Id);
				Marker->FactionId = Site.Faction;
				Marker->MarkerTitle = FText::Format(NSLOCTEXT("DarkAge", "SiteStoneTitle", "{0} Milestone"), FText::FromString(Site.Id));
			}
			DAWorldPopulatorPrivate::SpawnZoneRiskVolume(World, Site.Location, FVector(4500.f, 4500.f, 10000.f),
				EDAZoneRiskTier::Safe, 10, FText::FromString(Site.Id));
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
				if (Site.Kind == TEXT("ruin"))
				{
					DAWorldPopulatorPrivate::SpawnZoneRiskVolume(World, Site.Location, FVector(3500.f, 3500.f, 10000.f),
						EDAZoneRiskTier::Full, 5, FText::FromString(Site.Id));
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
	DAWorldPopulatorPrivate::SpawnZoneRiskVolume(World, FVector::ZeroVector, FVector(10000.f, 10000.f, 5000.f),
		EDAZoneRiskTier::Partial, 0, NSLOCTEXT("DarkAge", "HollowWildsZone", "Hollow Proving Grounds"));
	DAWorldPopulatorPrivate::SpawnZoneRiskVolume(World, FVector(0.f, 0.f, 100.f), FVector(1100.f, 1100.f, 2000.f),
		EDAZoneRiskTier::Safe, 10, NSLOCTEXT("DarkAge", "HollowSanctuaryZone", "Hollow Shrine"));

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
