// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAEscort.h"
#include "DAQuestRules.h"

void FDAEscortTrail::Record(const FVector& LeaderLocation, float Spacing)
{
	if (!Points.IsEmpty() && FVector::DistSquared2D(Points.Last(), LeaderLocation) < FMath::Square(FMath::Max(1.f, Spacing)))
	{
		return;
	}
	if (Points.Num() >= MaxPoints)
	{
		Points.RemoveAt(0, Points.Num() - MaxPoints + 1, EAllowShrinking::No);
	}
	Points.Add(LeaderLocation);
}

void FDAEscortTrail::Consume(const FVector& FollowerLocation, float Reach)
{
	const double ReachSquared = FMath::Square(static_cast<double>(FMath::Max(1.f, Reach)));
	// Skip ahead to the newest point already reached: walking a corner the long way round is not needed.
	int32 Reached = INDEX_NONE;
	for (int32 Index = Points.Num() - 1; Index >= 0; --Index)
	{
		if (FVector::DistSquared2D(Points[Index], FollowerLocation) <= ReachSquared)
		{
			Reached = Index;
			break;
		}
	}
	if (Reached != INDEX_NONE)
	{
		Points.RemoveAt(0, Reached + 1, EAllowShrinking::No);
	}
}

bool FDAEscortLogic::HasArrived(const FVector& NpcLocation, const FVector& Destination, const FDAQuestRules& Rules)
{
	return FVector::DistSquared2D(NpcLocation, Destination) <= FMath::Square(static_cast<double>(Rules.EscortArriveRadiusCm));
}

int32 FDAEscortLogic::ProgressPercent(double RouteCm, const FVector& NpcLocation, const FVector& Destination)
{
	if (RouteCm <= 1.0)
	{
		return 0;
	}
	const double Done = 1.0 - FVector::Dist2D(NpcLocation, Destination) / RouteCm;
	return FMath::Clamp(FMath::FloorToInt32(Done * 20.0) * 5, 0, 95);
}

EDAEscortStep FDAEscortLogic::Step(FDAEscortState& State, const FVector& NpcLocation, const FVector& PlayerLocation, const FVector& Destination,
	float DeltaSeconds, const FDAQuestRules& Rules, FDAEscortMove& OutMove)
{
	OutMove = FDAEscortMove();
	if (HasArrived(NpcLocation, Destination, Rules))
	{
		return EDAEscortStep::Arrived;
	}

	const double Gap = FVector::Dist2D(NpcLocation, PlayerLocation);
	if (Gap > Rules.EscortLeashCm)
	{
		State.AwaySeconds += FMath::Max(0.f, DeltaSeconds);
		return State.AwaySeconds >= Rules.EscortGiveUpSeconds ? EDAEscortStep::GaveUp : EDAEscortStep::Waiting;
	}
	State.AwaySeconds = 0.f;

	// The player's footsteps, then whatever of them the NPC has already walked past.
	const float Spacing = FMath::Max(25.f, Rules.EscortTrailSpacingCm);
	State.Trail.Record(PlayerLocation, Spacing);
	State.Trail.Consume(NpcLocation, Spacing * 0.5f);

	if (Gap <= Rules.EscortFollowDistanceCm)
	{
		return EDAEscortStep::Following; // Close enough behind: stand.
	}
	OutMove.bMove = true;
	OutMove.Target = State.Trail.Points.IsEmpty() ? PlayerLocation : State.Trail.Points[0];
	OutMove.Speed = Gap > Rules.EscortHurryDistanceCm ? Rules.EscortHurrySpeed : Rules.EscortWalkSpeed;
	return EDAEscortStep::Following;
}
