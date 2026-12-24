// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPlayerBuildComponent.h"
#include "DAPlayerBuildSubsystem.h"
#include "DAPlayerState.h"
#include "DAStructureSettings.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

UDAPlayerBuildComponent::UDAPlayerBuildComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UDAPlayerBuildComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDAPlayerBuildComponent, Plots, COND_OwnerOnly);
}

void UDAPlayerBuildComponent::Serve(TFunctionRef<EDABuildResult(UDAPlayerBuildSubsystem&, ADAPlayerState&)> Request)
{
	UDAPlayerBuildSubsystem* Building = UDAPlayerBuildSubsystem::GetServer(this);
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	const UWorld* World = GetWorld();
	EDABuildResult Result = EDABuildResult::Disabled;
	if (Building && Player && World)
	{
		const double Now = World->GetTimeSeconds();
		Result = EDABuildResult::TooFrequent;
		if (Now - LastRequestTime >= GetDefault<UDAStructureSettings>()->Players.SecondsBetweenRequests)
		{
			LastRequestTime = Now;
			Result = Request(*Building, *Player);
		}
	}
	Client_Answer(Result);
}

void UDAPlayerBuildComponent::Server_StakePlot_Implementation(FName Purpose, FVector Location, float Yaw)
{
	Serve([&](UDAPlayerBuildSubsystem& Building, ADAPlayerState& Player) { return Building.StakePlot(Player, Purpose, Location, Yaw); });
}

void UDAPlayerBuildComponent::Server_PlacePiece_Implementation(FDAStructureId Structure, uint32 PackedPart)
{
	Serve([&](UDAPlayerBuildSubsystem& Building, ADAPlayerState& Player) { return Building.PlacePiece(Player, Structure, PackedPart); });
}

void UDAPlayerBuildComponent::Server_TakeDownPiece_Implementation(FDAStructureId Structure, uint32 PackedPart)
{
	Serve([&](UDAPlayerBuildSubsystem& Building, ADAPlayerState& Player) { return Building.TakeDownPiece(Player, Structure, PackedPart); });
}

void UDAPlayerBuildComponent::Server_PayUpkeep_Implementation(FDAStructureId Structure)
{
	Serve([&](UDAPlayerBuildSubsystem& Building, ADAPlayerState& Player) { return Building.PayUpkeep(Player, Structure); });
}

void UDAPlayerBuildComponent::Server_GiveUpPlot_Implementation(FDAStructureId Structure)
{
	Serve([&](UDAPlayerBuildSubsystem& Building, ADAPlayerState& Player) { return Building.GiveUpPlot(Player, Structure); });
}

void UDAPlayerBuildComponent::Server_RepairKeep_Implementation(FDAStructureId Structure)
{
	Serve([&](UDAPlayerBuildSubsystem& Building, ADAPlayerState& Player) { return Building.RepairKeep(Player, Structure); });
}

void UDAPlayerBuildComponent::Client_Answer_Implementation(EDABuildResult Result)
{
	OnAnswer.Broadcast(Result);
}
