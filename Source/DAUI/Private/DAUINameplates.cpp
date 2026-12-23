// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUINameplates.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "DAUISettings.h"
#include "DAUIWidgets.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "SimulationNpc/DANpcAttentionComponent.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "Weather/DAEnvironmentSenses.h"

namespace DAUINameplatesPrivate
{
	constexpr float ScanInterval = 0.25f;

	/** How far names carry from Pawn, shorter in fog, rain and snow. */
	float GetRange(const APawn& Pawn)
	{
		return GetDefault<UDAUISettings>()->NameplateRange * UDAEnvironmentSensesSubsystem::GetSenses(&Pawn, Pawn.GetActorLocation()).Sight;
	}
}

TSharedRef<SWidget> UDAUINameplates::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = Canvas;
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UDAUINameplates::EnsurePool(int32 Count)
{
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	while (Pool.Num() < Count && Canvas && WidgetTree)
	{
		UTextBlock* Label = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), Settings->NameplateFontSize);
		Label->SetJustification(ETextJustify::Center);
		Label->SetShadowOffset(FVector2D(1.f, 1.f));
		Label->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Label);
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetAlignment(FVector2D(0.5f, 1.f));
		Label->SetVisibility(ESlateVisibility::Collapsed);
		Pool.Add(Label);
	}
}

void UDAUINameplates::Rescan()
{
	Shown.Reset();
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UWorld* World = GetWorld();
	if (!Settings->bShowNpcNameplates || !Pawn || !World)
	{
		return;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector Forward = ViewRotation.Vector();
	const double RangeSquared = FMath::Square(static_cast<double>(DAUINameplatesPrivate::GetRange(*Pawn)));

	TArray<TPair<double, ADASimulationNpc*>> Candidates;
	for (TActorIterator<ADASimulationNpc> It(World); It; ++It)
	{
		ADASimulationNpc* Npc = *It;
		if (Npc->IsDead() || Npc->GetTitle().IsEmpty())
		{
			continue;
		}
		const double DistSquared = FVector::DistSquared(Pawn->GetActorLocation(), Npc->GetActorLocation());
		// Only in range and in front of the camera.
		if (DistSquared <= RangeSquared && FVector::DotProduct(Npc->GetActorLocation() - ViewLocation, Forward) > 0.0)
		{
			Candidates.Emplace(DistSquared, Npc);
		}
	}
	Candidates.Sort([](const TPair<double, ADASimulationNpc*>& A, const TPair<double, ADASimulationNpc*>& B) { return A.Key < B.Key; });

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DAUINameplateSight), false, Pawn);
	for (const TPair<double, ADASimulationNpc*>& Candidate : Candidates)
	{
		if (Shown.Num() >= Settings->MaxNameplates)
		{
			break;
		}
		ADASimulationNpc* Npc = Candidate.Value;
		if (Settings->bNameplatesNeedLineOfSight)
		{
			FHitResult Hit;
			const FVector Head = Npc->GetActorLocation() + FVector(0.0, 0.0, Settings->NameplateHeight * 0.5);
			if (World->LineTraceSingleByChannel(Hit, ViewLocation, Head, ECC_Visibility, Params) && Hit.GetActor() != Npc)
			{
				continue;
			}
		}
		Shown.Add(Npc);
	}
}

void UDAUINameplates::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	SecondsSinceScan += InDeltaTime;
	if (SecondsSinceScan >= DAUINameplatesPrivate::ScanInterval)
	{
		SecondsSinceScan = 0.f;
		Rescan();
	}

	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	EnsurePool(Shown.Num());
	const float Range = Pawn && !Shown.IsEmpty() ? DAUINameplatesPrivate::GetRange(*Pawn) : Settings->NameplateRange;

	// Every frame: move each name to its body, so names keep up with walking NPCs and the turning camera.
	int32 Used = 0;
	for (const TWeakObjectPtr<ADASimulationNpc>& Weak : Shown)
	{
		const ADASimulationNpc* Npc = Weak.Get();
		if (!Npc || !Pawn || Npc->IsDead() || !Pool.IsValidIndex(Used))
		{
			continue;
		}
		FVector2D Position;
		const FVector Head = Npc->GetActorLocation() + FVector(0.0, 0.0, Settings->NameplateHeight);
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Head, Position, true))
		{
			continue;
		}
		const float Distance = FVector::Dist(Pawn->GetActorLocation(), Npc->GetActorLocation());
		const float FadeStart = Range - Settings->NameplateFadeDistance;
		const float Alpha = Settings->NameplateFadeDistance > 0.f
			? FMath::Clamp(1.f - (Distance - FadeStart) / Settings->NameplateFadeDistance, 0.f, 1.f)
			: 1.f;

		UTextBlock* Label = Pool[Used++];
		// A greeting shows under the name for a few seconds.
		const UDANpcAttentionComponent* Attention = Settings->bShowNpcGreetings ? Npc->GetAttention() : nullptr;
		const FText Bark = Attention ? Attention->GetActiveBark() : FText::GetEmpty();
		Label->SetText(Bark.IsEmpty() ? Npc->GetTitle() : FText::Format(NSLOCTEXT("DAUINameplates", "TitleWithGreeting", "{0}\n\"{1}\""), Npc->GetTitle(), Bark));
		Label->SetRenderOpacity(Alpha);
		if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Label->Slot))
		{
			PanelSlot->SetPosition(Position);
		}
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	for (int32 Index = Used; Index < Pool.Num(); ++Index)
	{
		Pool[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}
}
