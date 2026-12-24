// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Information/DAInformationSubsystem.h"
#include "Chat/DAChatComponent.h"
#include "Chat/DAChatTypes.h"
#include "DALivelihoodPersistence.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Gathering/DAGatherNode.h"
#include "Information/DAInformationSettings.h"
#include "Information/DASurveyLandmark.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Market/DAMarketComponent.h"
#include "Market/DAMarketRegionVolume.h"
#include "Market/DAMarketSubsystem.h"
#include "Misc/DateTime.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Persistence/DASaveCodec.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillLogic.h"
#include "TimerManager.h"

namespace DAInformationSubsystemPrivate
{
	/** The activity a survey trains (Skill_Cartography lists it). */
	FName SurveyActivity()
	{
		return FDASkillLogic::MakeActivity(TEXT("Survey"), FString(TEXT("Cairn")));
	}

	FString ItemName(const UObject* WorldContext, FName ItemId)
	{
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(WorldContext);
		const UDAItemDefinition* Def = Catalog ? Catalog->FindItemDefinition(ItemId) : nullptr;
		if (Def && !Def->DisplayName.IsEmpty())
		{
			return Def->DisplayName.ToString();
		}
		FString Raw = ItemId.ToString();
		Raw.RemoveFromStart(TEXT("Item_"));
		return Raw;
	}
}

UDAInformationSubsystem* UDAInformationSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAInformationSubsystem>() : nullptr;
}

bool UDAInformationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAInformationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAInformationSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAInformationSections::Hearsay, DAInformationSections::HearsayVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAInformationSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				FDASaveWriter Writer;
				Self->Hearsay.Write(Writer);
				OutData = Writer.GetBuffer();
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAInformationSubsystem* Self = WeakThis.Get();
				if (!Self || SavedVersion != DAInformationSections::HearsayVersion)
				{
					OutError = TEXT("hearsay section is from an unknown version");
					return false;
				}
				FDASaveReader Reader(Data);
				FDATradeHearsayNetwork Loaded;
				if (!Loaded.Read(Reader, OutError) || !Reader.IsAtEnd())
				{
					if (OutError.IsEmpty())
					{
						OutError = TEXT("hearsay section has trailing data");
					}
					return false;
				}
				Loaded.ClampToNow(Self->GetWorldHours());
				Self->Hearsay = MoveTemp(Loaded);
				Self->bRoutesBuilt = false; // Routes are tuning, not saved: rebuild them on the next pass.
				return true;
			});
		Persistence->RegisterWorldSection(DAInformationSections::SurveyLoose, DAInformationSections::SurveyLooseVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAInformationSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				FDASaveWriter Writer;
				Self->SurveyMaps.WriteWorld(Writer);
				OutData = Writer.GetBuffer();
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAInformationSubsystem* Self = WeakThis.Get();
				if (!Self || SavedVersion != DAInformationSections::SurveyLooseVersion)
				{
					OutError = TEXT("survey world section is from an unknown version");
					return false;
				}
				FDASaveReader Reader(Data);
				if (!Self->SurveyMaps.ReadWorld(Reader, OutError) || !Reader.IsAtEnd())
				{
					if (OutError.IsEmpty())
					{
						OutError = TEXT("survey world section has trailing data");
					}
					return false;
				}
				return true;
			});
		Persistence->RegisterPlayerSection(DAInformationSections::SurveyPlayer, DAInformationSections::SurveyPlayerVersion,
			[WeakThis](const APlayerState& Player, TArray<uint8>& OutData)
			{
				const UDAInformationSubsystem* Self = WeakThis.Get();
				const FName Key = Self ? Self->HolderKeyOf(&Player) : NAME_None;
				if (Key.IsNone())
				{
					return false;
				}
				FDASaveWriter Writer;
				if (!Self->SurveyMaps.WriteHolder(Key, Writer))
				{
					return false;
				}
				OutData = Writer.GetBuffer();
				return true;
			},
			[WeakThis](APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAInformationSubsystem* Self = WeakThis.Get();
				const FName Key = Self ? Self->HolderKeyOf(&Player) : NAME_None;
				if (Key.IsNone() || SavedVersion != DAInformationSections::SurveyPlayerVersion)
				{
					OutError = TEXT("survey maps section is from an unknown version");
					return false;
				}
				FDASaveReader Reader(Data);
				if (!Self->SurveyMaps.ReadHolder(Key, Reader, OutError) || !Reader.IsAtEnd())
				{
					if (OutError.IsEmpty())
					{
						OutError = TEXT("survey maps section has trailing data");
					}
					return false;
				}
				return true;
			});
	}

	const UDAInformationSettings* Settings = GetDefault<UDAInformationSettings>();
	InWorld.GetTimerManager().SetTimer(PassTimer, this, &UDAInformationSubsystem::RunPass, FMath::Max(1.f, Settings->PassIntervalSeconds), true);
}

void UDAInformationSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PassTimer);
	}
	Travellers.Reset();
	Super::Deinitialize();
}

double UDAInformationSubsystem::GetWorldHours() const
{
	return DALivelihoodTime::GetWorldHours(this);
}

FName UDAInformationSubsystem::HolderKeyOf(const APlayerState* Player) const
{
	return DALivelihoodKeys::PlayerKey(Player);
}

void UDAInformationSubsystem::BuildRoutes()
{
	bRoutesBuilt = true;
	const UDAInformationSettings* Settings = GetDefault<UDAInformationSettings>();
	if (!Settings->Routes.IsEmpty() || !Settings->bAutoRoutes)
	{
		Hearsay.SetRoutes(Settings->Routes);
		return;
	}

	// Each region's centre is the average of its volumes; link each to its nearest few. Roads go both ways.
	TMap<FName, FVector> Sums;
	TMap<FName, int32> Counts;
	for (TActorIterator<ADAMarketRegionVolume> It(GetWorld()); It; ++It)
	{
		const FName Region = It->GetRegionId();
		if (!Region.IsNone())
		{
			Sums.FindOrAdd(Region) += It->GetActorLocation();
			++Counts.FindOrAdd(Region);
		}
	}
	TArray<FName> Regions;
	Sums.GetKeys(Regions);
	Regions.Sort([](const FName& A, const FName& B) { return A.Compare(B) < 0; });

	const double CmPerHour = FMath::Max(0.1, static_cast<double>(Settings->WordSpeedKmPerWorldHour)) * 100000.0;
	TArray<FDATradeRoute> Auto;
	for (const FName From : Regions)
	{
		const FVector FromCentre = Sums[From] / static_cast<double>(Counts[From]);
		TArray<TPair<double, FName>> ByDistance;
		for (const FName To : Regions)
		{
			if (To != From)
			{
				ByDistance.Emplace(FVector::Dist2D(FromCentre, Sums[To] / static_cast<double>(Counts[To])), To);
			}
		}
		ByDistance.Sort([](const TPair<double, FName>& A, const TPair<double, FName>& B)
		{
			return A.Key != B.Key ? A.Key < B.Key : A.Value.Compare(B.Value) < 0;
		});
		for (int32 Index = 0; Index < FMath::Min(Settings->AutoRouteNeighbours, ByDistance.Num()); ++Index)
		{
			FDATradeRoute& Route = Auto.AddDefaulted_GetRef();
			Route.FromRegion = From;
			Route.ToRegion = ByDistance[Index].Value;
			Route.TravelWorldHours = static_cast<float>(FMath::Max(0.5, ByDistance[Index].Key / CmPerHour));
			Route.bBothWays = true;
		}
	}
	Hearsay.SetRoutes(Auto);
	UE_LOG(LogDALivelihoods, Log, TEXT("Hearsay: %d one-way roads between %d market regions"), Hearsay.NumRoutes(), Regions.Num());
}

void UDAInformationSubsystem::RunPass()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const UDAInformationSettings* Settings = GetDefault<UDAInformationSettings>();
	const double Now = GetWorldHours();
	const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	const AGameStateBase* GameState = World->GetGameState();

	// ---- Trade hearsay ----
	if (Settings->bHearsayEnabled)
	{
		if (!bRoutesBuilt)
		{
			BuildRoutes();
		}
		if (Markets && (NextSnapshotHours < 0.0 || Now >= NextSnapshotHours))
		{
			for (const FName Region : Markets->GetRegionIds())
			{
				if (const FDARegionalMarket* Market = Markets->FindMarket(Region))
				{
					Hearsay.Dispatch(FDAMarketSnapshot::Take(*Market, Now, Settings->Hearsay.ItemsPerSnapshot, SnapshotRotation), Settings->Hearsay);
				}
			}
			++SnapshotRotation;
			NextSnapshotHours = Now + FMath::Max(0.5, static_cast<double>(Settings->Hearsay.SnapshotIntervalWorldHours));
		}

		// Players carry word of the last market they stood in to the next one they reach.
		if (Settings->bPlayersCarryWord && Markets && GameState)
		{
			TSet<const APlayerState*> Seen;
			for (APlayerState* PlayerState : GameState->PlayerArray)
			{
				const ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
				const UDAMarketComponent* MarketComp = Player ? Player->GetMarketComponent() : nullptr;
				if (!MarketComp)
				{
					continue;
				}
				Seen.Add(Player);
				const FName Here = MarketComp->GetCurrentRegion();
				FTravellerState& Traveller = Travellers.FindOrAdd(Player);
				if (Here.IsNone())
				{
					continue;
				}
				if (!Traveller.LastRegion.IsNone() && Traveller.LastRegion != Here)
				{
					const double Age = Now - Traveller.CarriedWord.TakenAtHours;
					if (Traveller.CarriedWord.Region == Traveller.LastRegion && Age <= Settings->Hearsay.ForgetAfterWorldHours)
					{
						Hearsay.CarryByTraveller(Traveller.CarriedWord, Here, Now, Settings->Hearsay);
					}
				}
				// What they know of this market is what it looks like as they stand in it.
				if (const FDARegionalMarket* Market = Markets->FindMarket(Here))
				{
					Traveller.CarriedWord = FDAMarketSnapshot::Take(*Market, Now, Settings->Hearsay.ItemsPerSnapshot, SnapshotRotation);
				}
				Traveller.LastRegion = Here;
			}
			for (auto It = Travellers.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid() || !Seen.Contains(It.Key().Get()))
				{
					It.RemoveCurrent();
				}
			}
		}

		const FDAHearsayAdvanceStats Stats = Hearsay.Advance(Now, Settings->Hearsay);
		if (Stats.Delivered > 0)
		{
			UE_LOG(LogDALivelihoods, Verbose, TEXT("Hearsay: %d delivered, %d learned, %d passed on, %d forgotten, %d dropped"),
				Stats.Delivered, Stats.Learned, Stats.Forwarded, Stats.Forgotten, Stats.Dropped);
		}
	}

	// ---- Survey maps follow the inked map item between bags ----
	if (Settings->bSurveyMapsEnabled && GameState)
	{
		TArray<FDASurveyHolderCount> Holders;
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			const ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
			const UDAInventoryComponent* Inventory = Player ? Player->GetInventoryComponent() : nullptr;
			// Never while a player's saved bags are still loading: an empty bag then would cost them their maps.
			if (!Inventory || !UDAPersistenceSubsystem::IsPlayerReadyToTrade(Player))
			{
				continue;
			}
			FDASurveyHolderCount& Holder = Holders.AddDefaulted_GetRef();
			Holder.HolderKey = HolderKeyOf(Player);
			const UDAMarketComponent* MarketComp = Player->GetMarketComponent();
			Holder.Region = MarketComp ? MarketComp->GetCurrentRegion() : NAME_None;
			Holder.HeldMaps = Inventory->GetInventory().CountItem(Settings->SurveyMapItem);
		}
		Holders.RemoveAll([](const FDASurveyHolderCount& Holder) { return Holder.HolderKey.IsNone(); });
		const FDASurveyReconcileStats Stats = SurveyMaps.Reconcile(Holders, Now, Settings->Survey);
		if (Stats.Loosened + Stats.Claimed + Stats.Blank > 0)
		{
			UE_LOG(LogDALivelihoods, Verbose, TEXT("Survey maps: %d changed hands, %d found, %d blank, %d expired"),
				Stats.Loosened, Stats.Claimed, Stats.Blank, Stats.Expired);
		}
	}
}

void UDAInformationSubsystem::SendLine(ADAPlayerState& Player, const FString& Speaker, const FString& Text) const
{
	UDAChatComponent* Chat = Player.GetChatComponent();
	if (!Chat)
	{
		return;
	}
	FDAChatMessage Message;
	Message.Channel = Speaker.IsEmpty() ? EDAChatChannel::System : EDAChatChannel::Nearby;
	Message.SenderName = Speaker;
	Message.Text = Text;
	Message.SentAt = FDateTime::UtcNow().ToUnixTimestamp();
	Chat->DeliverToOwner(Message);
}

int32 UDAInformationSubsystem::TellHearsay(ADAPlayerState& Player, const FString& TellerName, FName Region)
{
	const UDAInformationSettings* Settings = GetDefault<UDAInformationSettings>();
	if (!Settings->bHearsayEnabled)
	{
		return 0;
	}
	TArray<FDAHearsayReport> Reports;
	Hearsay.Query(Region, GetWorldHours(), Settings->Hearsay, Reports, NAME_None, Settings->Hearsay.LinesPerTelling);
	if (Reports.IsEmpty())
	{
		SendLine(Player, TellerName, TEXT("No word from the other markets lately. Ask again when a caravan's been through."));
		return 0;
	}
	for (const FDAHearsayReport& Report : Reports)
	{
		SendLine(Player, TellerName, FDATradeHearsayNetwork::FormatReport(Report,
			FDATradeHearsayNetwork::PrettyRegionName(Report.SourceRegion), DAInformationSubsystemPrivate::ItemName(this, Report.ItemId)));
	}
	return Reports.Num();
}

void UDAInformationSubsystem::GatherSurveyFeatures(TArray<FDASurveyFeature>& OutFeatures) const
{
	OutFeatures.Reset();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ADAGatherNode> It(World); It; ++It)
	{
		FDASurveyFeature Feature;
		switch (It->GetKind())
		{
		case EDAGatherNodeKind::IronVein: Feature.Kind = EDASurveyFeatureKind::OreVein; Feature.Detail = TEXT("Iron"); break;
		case EDAGatherNodeKind::SaltDeposit: Feature.Kind = EDASurveyFeatureKind::SaltDeposit; break;
		case EDAGatherNodeKind::HerbPatch: Feature.Kind = EDASurveyFeatureKind::HerbPatch; break;
		default: continue; // Trees and plain rock are everywhere; nobody maps them.
		}
		Feature.FeatureKey = It->GetFName();
		const FVector Where = It->GetActorLocation();
		Feature.Location = FVector2D(Where.X, Where.Y);
		Feature.bActive = It->GetChargesLeft() > 0;
		OutFeatures.Add(Feature);
	}
	for (TActorIterator<ADASurveyLandmark> It(World); It; ++It)
	{
		OutFeatures.Add(It->GetSurveyFeature());
	}
}

EDAInteractResult UDAInformationSubsystem::SurveyAt(ADAPlayerState& Player, const FVector2D& Centre, float RadiusCm, const FString& PlaceName)
{
	const UDAInformationSettings* Settings = GetDefault<UDAInformationSettings>();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
	const FName Key = HolderKeyOf(&Player);
	if (!Settings->bSurveyMapsEnabled || !Catalog || !Inventory || Key.IsNone())
	{
		return EDAInteractResult::InvalidTarget;
	}
	if (Inventory->GetInventory().CountItem(Settings->SurveySheetItem) <= 0)
	{
		return EDAInteractResult::MissingRequirement;
	}
	if (SurveyMaps.NumMaps(Key) >= Settings->Survey.MaxMapsPerHolder)
	{
		return EDAInteractResult::NoRoom;
	}

	// The sheet becomes the map in one step, all or nothing.
	FDAInventory Updated = Inventory->GetInventory();
	const FDAItemAmount Sheet(Settings->SurveySheetItem, 1);
	const FDAItemAmount Inked(Settings->SurveyMapItem, 1);
	if (Updated.Exchange(*Catalog, MakeArrayView(&Sheet, 1), MakeArrayView(&Inked, 1)) != EDAInventoryResult::Success)
	{
		return EDAInteractResult::NoRoom;
	}

	UDASkillComponent* Skills = Player.GetSkillComponent();
	const int32 Skill = Skills ? Skills->GetSkillLevel(Settings->CartographySkill) : 1;
	TArray<FDASurveyFeature> Features;
	GatherSurveyFeatures(Features);
	const UDAMarketComponent* MarketComp = Player.GetMarketComponent();
	const FDASurveyMap Map = FDASurveyMapLibrary::DrawSurvey(SurveyMaps.AllocateMapId(), MarketComp ? MarketComp->GetCurrentRegion() : NAME_None,
		Centre, RadiusCm, PlaceName, Features, Skill, GetWorldHours(), Player.GetPlayerName(), Settings->Survey);

	// Contents first, then the item, so the next reconcile finds them matched.
	if (!SurveyMaps.AddMap(Key, Map, Settings->Survey))
	{
		return EDAInteractResult::NoRoom;
	}
	if (Inventory->CommitServerInventory(Updated) != EDAInventoryResult::Success)
	{
		SurveyMaps.RemoveMap(Key, Map.MapId);
		return EDAInteractResult::NoRoom;
	}
	if (Skills)
	{
		const FName Activity = DAInformationSubsystemPrivate::SurveyActivity();
		Skills->ServerRecordUse(MakeArrayView(&Activity, 1), -1.f, 1.f, FName(*PlaceName));
	}

	SendLine(Player, FString(), FString::Printf(TEXT("You survey the land from %s and mark %d thing%s on your map."),
		*PlaceName, Map.Entries.Num(), Map.Entries.Num() == 1 ? TEXT("") : TEXT("s")));
	TArray<FDASurveyReading> Readings;
	FDASurveyMapLibrary::Read(Map, GetWorldHours(), Settings->Survey, Readings);
	for (const FDASurveyReading& Reading : Readings)
	{
		SendLine(Player, FString(), FDASurveyMapLibrary::FormatReading(Reading, Map));
	}
	return EDAInteractResult::Ok;
}

int32 UDAInformationSubsystem::ReadMapsTo(ADAPlayerState& Player, int32 MaxMaps)
{
	const UDAInformationSettings* Settings = GetDefault<UDAInformationSettings>();
	const TArray<FDASurveyMap>* Held = SurveyMaps.FindMaps(HolderKeyOf(&Player));
	if (!Held || Held->IsEmpty())
	{
		SendLine(Player, FString(), TEXT("You carry no survey maps. A blank survey sheet and a cairn will make one."));
		return 0;
	}
	const double Now = GetWorldHours();
	int32 NumRead = 0;
	for (int32 Index = Held->Num() - 1; Index >= 0 && NumRead < FMath::Max(1, MaxMaps); --Index, ++NumRead)
	{
		const FDASurveyMap& Map = (*Held)[Index];
		const double AgeDays = FMath::Max(0.0, Now - Map.SurveyedAtHours) / 24.0;
		SendLine(Player, FString(), FString::Printf(TEXT("Your map from %s, drawn by %s %s:"), *Map.PlaceName, *Map.SurveyorName,
			AgeDays < 1.0 ? TEXT("today") : *FString::Printf(TEXT("%d days ago"), FMath::RoundToInt32(AgeDays))));
		TArray<FDASurveyReading> Readings;
		FDASurveyMapLibrary::Read(Map, Now, Settings->Survey, Readings);
		for (const FDASurveyReading& Reading : Readings)
		{
			SendLine(Player, FString(), FDASurveyMapLibrary::FormatReading(Reading, Map));
		}
	}
	return NumRead;
}
