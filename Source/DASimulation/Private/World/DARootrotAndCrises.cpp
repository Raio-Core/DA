// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DARootrotAndCrises.h"
#include "World/DAWorldCrisisSubsystem.h"
#include "Engine/World.h"

void FDARootrotAndCrisesLogic::StepRootrotGraph(TMap<FName, FDARootrotNode>& Nodes,
	const float SpreadRate, const float DaysElapsed)
{
	if (SpreadRate <= 0.f || DaysElapsed <= 0.f)
	{
		return;
	}

	TMap<FName, float> DeltaByNode;
	for (const TPair<FName, FDARootrotNode>& Pair : Nodes)
	{
		const FDARootrotNode& Src = Pair.Value;
		if (Src.Infestation <= 0.15f || Src.bSalted)
		{
			continue;
		}
		for (const FName NeighborId : Src.Neighbors)
		{
			if (const FDARootrotNode* Dst = Nodes.Find(NeighborId))
			{
				if (!Dst->bSalted)
				{
					// Drains carry moisture and spread Rootrot 1.5x faster.
					const float DrainBoost = (Dst->Kind == EDARootrotSiteKind::Drain) ? 1.5f : 1.0f;
					DeltaByNode.FindOrAdd(NeighborId) += Src.Infestation * SpreadRate * DrainBoost * DaysElapsed;
				}
			}
		}
	}

	for (const TPair<FName, float>& Delta : DeltaByNode)
	{
		if (FDARootrotNode* Node = Nodes.Find(Delta.Key))
		{
			Node->Infestation = FMath::Clamp(Node->Infestation + Delta.Value, 0.f, 1.0f);
		}
	}
}

void FDARootrotAndCrisesLogic::SaltNode(FDARootrotNode& Node, const bool bEnableSalt)
{
	Node.bSalted = bEnableSalt;
}

void FDARootrotAndCrisesLogic::BurnNode(FDARootrotNode& Node, const float BurnAmount, const bool bCompleteBurn)
{
	if (BurnAmount <= 0.f)
	{
		return;
	}
	Node.Infestation = FMath::Clamp(Node.Infestation - BurnAmount, 0.f, 1.0f);
	if (!bCompleteBurn && Node.Infestation > 0.05f)
	{
		// Partial burns leave viable crowns that sucker back slightly.
		Node.Infestation = FMath::Clamp(Node.Infestation + 0.08f, 0.f, 1.0f);
	}
}

bool FDARootrotAndCrisesLogic::AdvanceCrisisResolution(FDAWorldCrisisEvent& Crisis, const float Contribution)
{
	if (Crisis.bResolved || Contribution <= 0.f)
	{
		return false;
	}
	Crisis.ProgressToResolve = FMath::Clamp(Crisis.ProgressToResolve + Contribution, 0.f, 1.0f);
	if (Crisis.ProgressToResolve >= 1.0f)
	{
		Crisis.bResolved = true;
		return true;
	}
	return false;
}

UDAWorldCrisisSubsystem* UDAWorldCrisisSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UDAWorldCrisisSubsystem>() : nullptr;
}

bool UDAWorldCrisisSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->GetNetMode() < NM_Client;
	}
	return false;
}

bool UDAWorldCrisisSubsystem::HasServerAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() < NM_Client;
}

void UDAWorldCrisisSubsystem::ServerRegisterRootrotNode(const FDARootrotNode& Node)
{
	if (!HasServerAuthority() || Node.NodeId.IsNone())
	{
		return;
	}
	RootrotNodes.Add(Node.NodeId, Node);
}

void UDAWorldCrisisSubsystem::ServerSaltNode(const FName NodeId, const bool bEnableSalt)
{
	if (!HasServerAuthority())
	{
		return;
	}
	if (FDARootrotNode* Node = RootrotNodes.Find(NodeId))
	{
		FDARootrotAndCrisesLogic::SaltNode(*Node, bEnableSalt);
	}
}

void UDAWorldCrisisSubsystem::ServerBurnNode(const FName NodeId, const float BurnAmount, const bool bCompleteBurn)
{
	if (!HasServerAuthority())
	{
		return;
	}
	if (FDARootrotNode* Node = RootrotNodes.Find(NodeId))
	{
		FDARootrotAndCrisesLogic::BurnNode(*Node, BurnAmount, bCompleteBurn);
	}
}

void UDAWorldCrisisSubsystem::ServerStepRootrot(const float SpreadRate, const float DaysElapsed)
{
	if (!HasServerAuthority())
	{
		return;
	}
	FDARootrotAndCrisesLogic::StepRootrotGraph(RootrotNodes, SpreadRate, DaysElapsed);
}

int64 UDAWorldCrisisSubsystem::ServerTriggerCrisis(const EDAWorldCrisisKind Kind, const FName RegionId, const float Severity)
{
	if (!HasServerAuthority() || Kind == EDAWorldCrisisKind::None || RegionId.IsNone())
	{
		return 0;
	}
	FDAWorldCrisisEvent& Event = Crises.AddDefaulted_GetRef();
	Event.CrisisId = NextCrisisId++;
	Event.Kind = Kind;
	Event.RegionId = RegionId;
	Event.Severity = FMath::Clamp(Severity, 0.f, 1.0f);
	return Event.CrisisId;
}

bool UDAWorldCrisisSubsystem::ServerContributeToCrisis(const int64 CrisisId, const float Contribution)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	for (FDAWorldCrisisEvent& Event : Crises)
	{
		if (Event.CrisisId == CrisisId)
		{
			return FDARootrotAndCrisesLogic::AdvanceCrisisResolution(Event, Contribution);
		}
	}
	return false;
}

TArray<FDAWorldCrisisEvent> UDAWorldCrisisSubsystem::GetActiveCrises() const
{
	TArray<FDAWorldCrisisEvent> Out;
	for (const FDAWorldCrisisEvent& Event : Crises)
	{
		if (!Event.bResolved)
		{
			Out.Add(Event);
		}
	}
	return Out;
}
