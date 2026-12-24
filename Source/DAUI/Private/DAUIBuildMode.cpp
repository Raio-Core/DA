// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIBuildMode.h"
#include "Blueprint/UserWidget.h"
#include "DABuildAim.h"
#include "DABuildLand.h"
#include "DABuildPreview.h"
#include "DAPartList.h"
#include "DAPlayerBuildComponent.h"
#include "DAPlayerState.h"
#include "DAStructureActor.h"
#include "DAStructureSettings.h"
#include "DAUIBuildLogic.h"
#include "DAUIBuildPanel.h"
#include "DAUIFormat.h"
#include "DAUISettings.h"
#include "DAUIUserPrefs.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/HitResult.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Territory/DATerritoryVolume.h"

#define LOCTEXT_NAMESPACE "DAUIBuildMode"

namespace DAUIBuildModePrivate
{
	constexpr float AimInterval = 0.1f;
	constexpr double AnswerSeconds = 3.0;
	constexpr double PlotTurnDegrees = 15.0;
	/** Above every context the character adds. */
	constexpr int32 KeyBlockPriority = 100;

	const FDAPlayerBuildRules& GetRules()
	{
		return GetDefault<UDAStructureSettings>()->Players;
	}

	double GetFlatDistance(const FDAPlotView& Plot, const FVector& Location)
	{
		const FVector Local = Plot.GetTransform().InverseTransformPosition(Location);
		return FVector2D(FMath::Max(FMath::Abs(Local.X) - Plot.HalfExtent.X, 0.0), FMath::Max(FMath::Abs(Local.Y) - Plot.HalfExtent.Y, 0.0)).Size();
	}
}

void UDAUIBuildMode::Start(APlayerController* Controller)
{
	UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	if (bOn || !World)
	{
		return;
	}
	Builder = Controller;
	bOn = true;
	bHaveAim = false;
	Answer = FText::GetEmpty();
	GiveUpUntil = 0.0;
	SecondsSinceAim = DAUIBuildModePrivate::AimInterval;
	FRotator View;
	FVector Eye;
	Controller->GetPlayerViewPoint(Eye, View);
	PlotYaw = FMath::GridSnap(View.Yaw, DAUIBuildModePrivate::PlotTurnDegrees);

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Preview = World->SpawnActor<ADABuildPreview>(ADABuildPreview::StaticClass(), FTransform::Identity, Params);
	HidePreview();
	Panel = CreateWidget<UDAUIBuildPanel>(Controller, UDAUIBuildPanel::StaticClass());
	if (Panel)
	{
		Panel->AddToViewport(12);
	}
	BlockGameKeys(true);
}

void UDAUIBuildMode::Stop()
{
	if (!bOn)
	{
		return;
	}
	bOn = false;
	BlockGameKeys(false);
	if (UDAPlayerBuildComponent* Component = Requests.Get())
	{
		Component->OnAnswer.RemoveDynamic(this, &UDAUIBuildMode::HandleAnswer);
	}
	Requests = nullptr;
	Structure = nullptr;
	if (IsValid(Preview))
	{
		Preview->Destroy();
	}
	Preview = nullptr;
	if (Panel)
	{
		Panel->RemoveFromParent();
		Panel = nullptr;
	}
}

void UDAUIBuildMode::BlockGameKeys(bool bBlock)
{
	const APlayerController* Controller = Builder.Get();
	UEnhancedInputLocalPlayerSubsystem* Input = Controller ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer()) : nullptr;
	if (!Input)
	{
		return;
	}
	if (!bBlock)
	{
		if (KeyBlock)
		{
			Input->RemoveMappingContext(KeyBlock);
			KeyBlock = nullptr;
		}
		return;
	}
	// Nothing listens to this action. It only takes the keys before the character's own actions see them; build mode reads
	// the keys themselves.
	KeyBlock = NewObject<UInputMappingContext>(this);
	UInputAction* Nothing = NewObject<UInputAction>(KeyBlock);
	Nothing->bConsumeInput = true;
	const FDAUIBuildKeys& Keys = GetDefault<UDAUISettings>()->BuildKeys;
	for (const FKey& Key : { Keys.Place, Keys.TakeDown, Keys.NextPiece, Keys.PreviousPiece, Keys.NextMaterial, Keys.Turn, Keys.PayUpkeep })
	{
		if (Key.IsValid())
		{
			KeyBlock->MapKey(Nothing, Key);
		}
	}
	Input->AddMappingContext(KeyBlock, DAUIBuildModePrivate::KeyBlockPriority);
}

ADAPlayerState* UDAUIBuildMode::GetPlayer() const
{
	const APlayerController* Controller = Builder.Get();
	return Controller ? Cast<ADAPlayerState>(Controller->PlayerState) : nullptr;
}

void UDAUIBuildMode::BindAnswers()
{
	// The component is made at login and can arrive after build mode is opened.
	const ADAPlayerState* Player = Requests.IsValid() ? nullptr : GetPlayer();
	if (UDAPlayerBuildComponent* Component = Player ? Player->FindComponentByClass<UDAPlayerBuildComponent>() : nullptr)
	{
		Component->OnAnswer.AddUniqueDynamic(this, &UDAUIBuildMode::HandleAnswer);
		Requests = Component;
	}
}

void UDAUIBuildMode::HandleAnswer(EDABuildResult Result)
{
	const UWorld* World = GetWorld();
	// A click too many needs no scolding.
	if (World && Result != EDABuildResult::TooFrequent)
	{
		Answer = DAUIBuildLogic::Result(Result);
		AnswerUntil = World->GetTimeSeconds() + DAUIBuildModePrivate::AnswerSeconds;
	}
	SecondsSinceAim = DAUIBuildModePrivate::AimInterval;
}

const FDAPlotKind* UDAUIBuildMode::GetPlotKind() const
{
	const TArray<FDAPlotKind>& Kinds = DAUIBuildModePrivate::GetRules().Plots;
	return Kinds.IsValidIndex(PlotIndex) ? &Kinds[PlotIndex] : (Kinds.Num() > 0 ? &Kinds[0] : nullptr);
}

const FDAPlotView* UDAUIBuildMode::FindPlotNear(const FVector& Location) const
{
	const UDAPlayerBuildComponent* Component = Requests.Get();
	const FDAPlotView* Nearest = nullptr;
	double NearestDistance = DAUIBuildModePrivate::GetRules().Reach;
	if (Component)
	{
		for (const FDAPlotView& Own : Component->GetPlots())
		{
			const double Distance = DAUIBuildModePrivate::GetFlatDistance(Own, Location);
			if (Distance <= NearestDistance)
			{
				Nearest = &Own;
				NearestDistance = Distance;
			}
		}
	}
	return Nearest;
}

ADAStructureActor* UDAUIBuildMode::FindStructure(const FDAPlotView& OfPlot) const
{
	if (Structure.IsValid() && Structure->GetLooks().Id == OfPlot.Id.Value)
	{
		return Structure.Get();
	}
	for (TActorIterator<ADAStructureActor> It(GetWorld()); It; ++It)
	{
		if (It->GetLooks().Id == OfPlot.Id.Value)
		{
			return *It;
		}
	}
	return nullptr;
}

void UDAUIBuildMode::Tick(float DeltaTime, bool bActive)
{
	if (!bOn)
	{
		return;
	}
	const APlayerController* Controller = Builder.Get();
	if (!Controller || !Controller->GetPawn())
	{
		Stop();
		return;
	}
	BindAnswers();
	if (Panel)
	{
		Panel->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (!bActive)
	{
		HidePreview();
		bHaveAim = false;
		SecondsSinceAim = DAUIBuildModePrivate::AimInterval;
		return;
	}
	ReadKeys();
	SecondsSinceAim += DeltaTime;
	if (SecondsSinceAim >= DAUIBuildModePrivate::AimInterval)
	{
		SecondsSinceAim = 0.f;
		Aim();
		ShowPanel();
	}
}

void UDAUIBuildMode::ReadKeys()
{
	const APlayerController* Controller = Builder.Get();
	const FDAUIBuildKeys& Keys = GetDefault<UDAUISettings>()->BuildKeys;
	const FDAPlayerBuildRules& Rules = DAUIBuildModePrivate::GetRules();
	const auto Pressed = [Controller](const FKey& Key) { return Key.IsValid() && Controller->WasInputKeyJustPressed(Key); };
	const bool bPiece = Plot.Id.IsValid();
	bool bChanged = true;
	if (const int32 Step = (Pressed(Keys.NextPiece) ? 1 : 0) - (Pressed(Keys.PreviousPiece) ? 1 : 0); Step != 0)
	{
		if (bPiece)
		{
			PaletteIndex = DAUIBuildLogic::StepKind(Rules.Palette, PaletteIndex, Step);
		}
		else if (Rules.Plots.Num() > 0)
		{
			PlotIndex = (PlotIndex + Step + Rules.Plots.Num()) % Rules.Plots.Num();
		}
	}
	else if (Pressed(Keys.NextMaterial))
	{
		PaletteIndex = DAUIBuildLogic::StepMaterial(Rules.Palette, PaletteIndex);
	}
	else if (Pressed(Keys.Turn))
	{
		Turns = (Turns + 1) & 3;
		PlotYaw = bPiece ? PlotYaw : FRotator::NormalizeAxis(PlotYaw + DAUIBuildModePrivate::PlotTurnDegrees);
	}
	else if (Pressed(Keys.Place))
	{
		// Aimed again first, so what goes up is what the player looks at now.
		Aim();
		Place();
	}
	else if (Pressed(Keys.TakeDown))
	{
		Aim();
		TakeDown();
	}
	else if (Pressed(Keys.PayUpkeep) && bPiece && Requests.IsValid())
	{
		if (Plot.IsKeep())
		{
			Requests->RequestRepairKeep(Plot.Id);
		}
		else
		{
			Requests->RequestPayUpkeep(Plot.Id);
		}
	}
	else
	{
		bChanged = false;
	}
	if (bChanged)
	{
		SecondsSinceAim = DAUIBuildModePrivate::AimInterval;
	}
}

void UDAUIBuildMode::Aim()
{
	bHaveAim = false;
	bHasAimedPiece = false;
	Problem = EDABuildResult::Ok;
	Plot = FDAPlotView();
	FarPlot = FText::GetEmpty();
	const APlayerController* Controller = Builder.Get();
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	const UWorld* World = GetWorld();
	if (!Pawn || !World || !IsValid(Preview) || !DAUIBuildModePrivate::GetRules().bEnabled)
	{
		HidePreview();
		return;
	}
	const FDAPlayerBuildRules& Rules = DAUIBuildModePrivate::GetRules();
	const FDAPlotView* Near = FindPlotNear(Pawn->GetActorLocation());
	if (Near)
	{
		Plot = *Near;
	}

	FVector Eye;
	FRotator View;
	Controller->GetPlayerViewPoint(Eye, View);
	// Reach is measured from the character, not from a camera behind them.
	const double Length = FVector::Dist(Eye, Pawn->GetActorLocation()) + (Near ? Rules.Reach : Rules.StakeReach);
	const FVector End = Eye + View.Vector() * Length;
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DAUIBuildAim), false, Pawn);
	const bool bHit = World->LineTraceSingleByChannel(Hit, Eye, End, ECC_Visibility, Params);
	const FVector Look = bHit ? FVector(Hit.ImpactPoint) : End;
	if (Near)
	{
		AimPiece(*Pawn, Eye, Look, bHit);
	}
	else
	{
		AimPlot(*Pawn, Look, bHit);
	}
	if (!bHaveAim)
	{
		HidePreview();
	}
}

void UDAUIBuildMode::AimPlot(const APawn& Pawn, const FVector& Look, bool bHit)
{
	const FDAPlayerBuildRules& Rules = DAUIBuildModePrivate::GetRules();
	const FDAPlotKind* Kind = GetPlotKind();
	const UDAPlayerBuildComponent* Component = Requests.Get();
	if (!Kind || !Component)
	{
		return;
	}
	int32 Held = 0;
	const FDAPlotView* Nearest = nullptr;
	for (const FDAPlotView& Own : Component->GetPlots())
	{
		if (Own.Purpose == Kind->Purpose && !(Own.IsKeep() && Own.State == EDAStructureState::Ruined))
		{
			++Held;
			if (!Nearest || FVector::DistSquared(Own.Location, Pawn.GetActorLocation()) < FVector::DistSquared(Nearest->Location, Pawn.GetActorLocation()))
			{
				Nearest = &Own;
			}
		}
	}
	if (Held >= Kind->MaxPerPlayer)
	{
		if (Nearest)
		{
			FarPlot = FText::Format(LOCTEXT("FarPlot", "Your {0} is {1} m away. Go there to build."), Kind->DisplayName,
				FText::AsNumber(FMath::RoundToInt32(FVector::Dist2D(Nearest->Location, Pawn.GetActorLocation()) / 100.0)));
		}
		return;
	}

	double GroundZ = 0.0;
	if (!bHit || !FDABuildLand::FindGround(*GetWorld(), Look, GroundZ))
	{
		return;
	}
	StakeAt = FVector(Look.X, Look.Y, GroundZ);
	const FTransform StakePlace(FRotator(0.0, PlotYaw, 0.0), StakeAt);
	const int64 Price = FMath::Max<int64>(0, Kind->ClaimCoins) + (Rules.HasUpkeep(*Kind) ? Kind->WeeklyUpkeep : 0);
	const ADAPlayerState* Player = GetPlayer();
	const UDAWalletComponent* Wallet = Player ? Player->GetWalletComponent() : nullptr;
	Problem = FDABuildLand::CheckPlot(*GetWorld(), StakePlace, *Kind, Rules);
	if (Problem == EDABuildResult::Ok && FVector::Dist(StakeAt, Pawn.GetActorLocation()) > Rules.StakeReach)
	{
		Problem = EDABuildResult::TooFar;
	}
	if (Problem == EDABuildResult::Ok && Price > 0 && Wallet && !Wallet->CanAfford(Price))
	{
		Problem = EDABuildResult::CannotAfford;
	}
	bHaveAim = true;
	Preview->ShowPlot(StakePlace, Kind->HalfExtent, Problem == EDABuildResult::Ok);
}

void UDAUIBuildMode::AimPiece(const APawn& Pawn, const FVector& Start, const FVector& End, bool bHit)
{
	const UDAStructureSettings* Settings = GetDefault<UDAStructureSettings>();
	const FDAPlayerBuildRules& Rules = Settings->Players;
	const FDAPartRules& PartRules = Settings->Parts;
	ADAStructureActor* Building = FindStructure(Plot);
	Structure = Building;
	if (!Building || Plot.State == EDAStructureState::Ruined)
	{
		return;
	}
	const FTransform PlotPlace = Plot.GetTransform();
	const TArray<FDAStructurePart>& Parts = Building->GetParts();
	const FVector LocalStart = PlotPlace.InverseTransformPosition(Start);
	const FVector LocalEnd = PlotPlace.InverseTransformPosition(End);
	if (bHit)
	{
		const int32 Found = FDABuildAim::FindPiece(LocalEnd, Parts, PartRules);
		bHasAimedPiece = Found != INDEX_NONE;
		AimedPiece = bHasAimedPiece ? FDAPartList::Pack(Parts[Found]) : 0;
	}

	if (!Rules.Palette.IsValidIndex(PaletteIndex))
	{
		PaletteIndex = 0;
	}
	if (Rules.Palette.Num() == 0)
	{
		return;
	}
	const FDAPaletteEntry& Choice = Rules.Palette[PaletteIndex];
	// Looking at something, the piece belongs near it. Looking at the sky, anywhere along the look will do.
	const double MaxBack = bHit ? PartRules.CellSize * 1.5 : FVector::Dist(LocalStart, LocalEnd);
	Problem = FDAPlayerBuildRules::FromProblem(FDABuildAim::Pick(LocalStart, LocalEnd, MaxBack, Choice.Kind, Choice.Material, Turns, Parts, Plot.HalfExtent, PartRules, Piece));
	if (Plot.State == EDAStructureState::Derelict)
	{
		Problem = EDABuildResult::Abandoned;
	}
	if (Problem == EDABuildResult::Ok && FVector::Dist(Pawn.GetActorLocation(), FDABuildLand::GetMiddle(PlotPlace, Piece, PartRules)) > Rules.Reach)
	{
		Problem = EDABuildResult::TooFar;
	}
	if (Problem == EDABuildResult::Ok && Parts.Num() >= Settings->Limits.GetMaxParts(Plot.Purpose))
	{
		Problem = EDABuildResult::PieceLimit;
	}
	if (Problem == EDABuildResult::Ok)
	{
		Problem = FDABuildLand::CheckPiece(*GetWorld(), PlotPlace, Piece, Parts, PartRules, Rules);
	}
	if (Problem == EDABuildResult::Ok && Rules.bUseMaterials)
	{
		TArray<FDAItemAmount> Cost;
		FText Unused;
		FDAStructureParts::MakeBill({ Piece }, PartRules, Cost);
		Problem = DescribeCost(Cost, Unused) ? EDABuildResult::Ok : EDABuildResult::NotEnoughMaterials;
	}
	bHaveAim = true;
	Preview->ShowPiece(PlotPlace, Piece, Problem == EDABuildResult::Ok);
}

void UDAUIBuildMode::Place()
{
	UDAPlayerBuildComponent* Component = Requests.Get();
	if (!bHaveAim || !Component)
	{
		return;
	}
	if (Problem != EDABuildResult::Ok)
	{
		HandleAnswer(Problem);
		return;
	}
	if (Plot.Id.IsValid())
	{
		Component->RequestPlacePiece(Plot.Id, FDAPartList::Pack(Piece));
	}
	else if (const FDAPlotKind* Kind = GetPlotKind())
	{
		Component->RequestStakePlot(Kind->Purpose, StakeAt, static_cast<float>(PlotYaw));
	}
}

void UDAUIBuildMode::TakeDown()
{
	UDAPlayerBuildComponent* Component = Requests.Get();
	const UWorld* World = GetWorld();
	if (!Component || !World || !Plot.Id.IsValid())
	{
		return;
	}
	if (bHasAimedPiece)
	{
		Component->RequestTakeDownPiece(Plot.Id, AimedPiece);
		return;
	}
	if (Plot.State != EDAStructureState::Staked && Plot.State != EDAStructureState::Ruined)
	{
		HandleAnswer(EDABuildResult::NoSuchPiece);
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now < GiveUpUntil)
	{
		GiveUpUntil = 0.0;
		Component->RequestGiveUpPlot(Plot.Id);
		return;
	}
	GiveUpUntil = Now + DAUIBuildModePrivate::AnswerSeconds;
	Answer = LOCTEXT("ConfirmGiveUp", "Press again to give up this plot. What you paid is not returned.");
	AnswerUntil = GiveUpUntil;
}

bool UDAUIBuildMode::DescribeCost(const TArray<FDAItemAmount>& Items, FText& OutText) const
{
	const ADAPlayerState* Player = GetPlayer();
	const UDAInventoryComponent* Bags = Player ? Player->GetInventoryComponent() : nullptr;
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	bool bHasAll = Bags != nullptr;
	TArray<FText> Lines;
	for (const FDAItemAmount& Item : Items)
	{
		const UDAItemDefinition* Definition = Catalog ? Catalog->FindItemDefinition(Item.GetItemId()) : nullptr;
		const int32 Have = Bags ? Bags->GetInventory().CountItem(Item.GetItemId()) : 0;
		bHasAll &= Have >= Item.Count;
		Lines.Add(FText::Format(LOCTEXT("CostItem", "{0} {1} (you have {2})"), FText::AsNumber(Item.Count),
			Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName : FText::FromName(Item.GetItemId()), FText::AsNumber(Have)));
	}
	OutText = FText::Join(LOCTEXT("CostJoin", ", "), Lines);
	return bHasAll;
}

void UDAUIBuildMode::ShowPanel()
{
	const UWorld* World = GetWorld();
	if (!Panel || !World)
	{
		return;
	}
	const UDAStructureSettings* Settings = GetDefault<UDAStructureSettings>();
	const FDAPlayerBuildRules& Rules = Settings->Players;
	const FDAUIBuildKeys& Keys = GetDefault<UDAUISettings>()->BuildKeys;
	const FText Leave = UDAUIUserPrefs::Get().GetHotkey(EDAUIHotkey::Build).GetDisplayName();
	FDAUIBuildLines Lines;
	if (!Rules.bEnabled)
	{
		Lines.Title = DAUIBuildLogic::Result(EDABuildResult::Disabled);
	}
	else if (Plot.Id.IsValid())
	{
		if (Rules.Palette.IsValidIndex(PaletteIndex))
		{
			const FDAPaletteEntry& Choice = Rules.Palette[PaletteIndex];
			Lines.Title = FText::Format(LOCTEXT("PieceTitle", "{0} {1}"), DAUIBuildLogic::MaterialName(Choice.Material), DAUIBuildLogic::KindName(Choice.Kind));
			if (Rules.bUseMaterials)
			{
				FDAStructurePart Sample;
				Sample.Kind = Choice.Kind;
				Sample.Material = Choice.Material;
				TArray<FDAItemAmount> Cost;
				FDAStructureParts::MakeBill({ Sample }, Settings->Parts, Cost);
				Lines.bCanPay = DescribeCost(Cost, Lines.Cost);
			}
		}
		const FDAPlotKind* Kind = Rules.FindPlot(Plot.Purpose);
		const int64 UtcNow = FDateTime::UtcNow().ToUnixTimestamp();
		FText Upkeep = Kind ? DAUIBuildLogic::Upkeep(Plot, Kind->WeeklyUpkeep, UtcNow) : FText::GetEmpty();
		if (Plot.IsKeep())
		{
			const ADATerritoryVolume* Region = nullptr;
			for (TActorIterator<ADATerritoryVolume> It(GetWorld()); It && !Region; ++It)
			{
				Region = It->GetTerritoryId() == Plot.TerritoryId ? *It : nullptr;
			}
			Upkeep = DAUIBuildLogic::Keep(Plot, Region ? Region->GetKeepHealth() : 0, Region ? Region->GetKeepMaxHealth() : 0, UtcNow);
		}
		const FText Count = FText::Format(LOCTEXT("PieceCount", "{0} of {1} pieces"),
			FText::AsNumber(Structure.IsValid() ? Structure->GetNumPartsReceived() : 0), FText::AsNumber(Settings->Limits.GetMaxParts(Plot.Purpose)));
		Lines.Plot = Upkeep.IsEmpty() ? Count : FText::Format(LOCTEXT("PlotLine", "{0}.  {1}"), Count, Upkeep);
		if (Plot.State == EDAStructureState::Ruined && !Plot.IsKeep())
		{
			Lines.Problem = DAUIBuildLogic::Result(EDABuildResult::Abandoned);
		}
		Lines.Keys = FText::Format(LOCTEXT("PieceKeys", "[{0}] place   [{1}] take down   [{2}] / [{3}] piece   [{4}] material   [{5}] turn   [{6}] {8}   [{7}] leave"),
			Keys.Place.GetDisplayName(false), Keys.TakeDown.GetDisplayName(false), Keys.PreviousPiece.GetDisplayName(false), Keys.NextPiece.GetDisplayName(false),
			Keys.NextMaterial.GetDisplayName(false), Keys.Turn.GetDisplayName(false), Keys.PayUpkeep.GetDisplayName(false), Leave,
			Plot.IsKeep() ? LOCTEXT("RepairKey", "repair") : LOCTEXT("UpkeepKey", "pay upkeep"));
	}
	else if (const FDAPlotKind* Kind = GetPlotKind())
	{
		const double Metres = 0.02;
		Lines.Title = FText::Format(LOCTEXT("StakeTitle", "Stake a {0}, {1} x {2} m"), Kind->DisplayName,
			FText::AsNumber(FMath::RoundToInt32(Kind->HalfExtent.X * Metres)), FText::AsNumber(FMath::RoundToInt32(Kind->HalfExtent.Y * Metres)));
		const int64 Weekly = Rules.HasUpkeep(*Kind) ? Kind->WeeklyUpkeep : 0;
		const int64 Price = FMath::Max<int64>(0, Kind->ClaimCoins) + Weekly;
		if (Price > 0)
		{
			Lines.Cost = Weekly > 0
				? FText::Format(LOCTEXT("StakeCostWeekly", "{0} now, then {1} a week"), DAUIFormat::Coins(Price), DAUIFormat::Coins(Weekly))
				: FText::Format(LOCTEXT("StakeCost", "{0} now"), DAUIFormat::Coins(Price));
			Lines.bCanPay = Problem != EDABuildResult::CannotAfford;
		}
		Lines.Plot = FarPlot;
		Lines.Keys = FText::Format(LOCTEXT("StakeKeys", "[{0}] stake   [{1}] turn   [{2}] leave"), Keys.Place.GetDisplayName(false), Keys.Turn.GetDisplayName(false), Leave);
	}

	if (World->GetTimeSeconds() < AnswerUntil && !Answer.IsEmpty())
	{
		Lines.Problem = Answer;
	}
	else if (bHaveAim && Problem != EDABuildResult::Ok)
	{
		Lines.Problem = DAUIBuildLogic::Result(Problem);
	}
	Panel->SetLines(Lines);
}

void UDAUIBuildMode::HidePreview()
{
	if (IsValid(Preview))
	{
		Preview->Hide();
	}
}

#undef LOCTEXT_NAMESPACE
