// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DABuildLand.h"
#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "DAPartShape.h"
#include "DAStructureActor.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Guilds/DAGuildSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "LandscapeProxy.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DABuildLandPrivate
{
	/** How far up and down the ground is looked for, cm. */
	constexpr double GroundSearch = 2000.0;
	/** Ground samples along each side of a plot. */
	constexpr int32 PlotSamples = 7;
	/** Pieces on the ground floor ignore what is lower than this, so bumps and test floors do not count as obstacles. */
	constexpr double ObstacleBottom = 15.0;
	/** A foundation also needs this much air above it: no floors around tree trunks. */
	constexpr double FoundationAir = 100.0;
	/** Pieces may touch things. */
	constexpr double Squeeze = 6.0;
	/** Someone standing this close below the top of a new floor simply steps up. */
	constexpr double StepUp = 45.0;

#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<bool> IgnoreLandVariable(TEXT("DA.Building.IgnoreLand"), false,
		TEXT("Players may stake plots near towns, on slopes, in water and in any zone. For testing; set it on the server."));
#endif

	bool IgnoresLand()
	{
#if !UE_BUILD_SHIPPING
		return IgnoreLandVariable.GetValueOnGameThread();
#else
		return false;
#endif
	}

	bool IsNear(const FTransform& Plot, const FVector2D& HalfExtent, const FVector& Point, double Distance)
	{
		const FVector Local = Plot.InverseTransformPosition(Point);
		const FVector2D Outside(FMath::Max(FMath::Abs(Local.X) - HalfExtent.X, 0.0), FMath::Max(FMath::Abs(Local.Y) - HalfExtent.Y, 0.0));
		return Outside.SizeSquared() < FMath::Square(Distance);
	}

	bool HasFoundationAt(const TArray<FDAStructurePart>& Parts, int32 X, int32 Y)
	{
		return Parts.ContainsByPredicate([X, Y](const FDAStructurePart& Part) { return Part.Kind == EDAPartKind::Foundation && Part.X == X && Part.Y == Y; });
	}

	bool RestsOnFoundation(const FDAStructurePart& NewPart, const TArray<FDAStructurePart>& Parts)
	{
		if (HasFoundationAt(Parts, NewPart.X, NewPart.Y))
		{
			return true;
		}
		const int32 AcrossX = NewPart.X + (NewPart.Turn == 0 ? 1 : (NewPart.Turn == 2 ? -1 : 0));
		const int32 AcrossY = NewPart.Y + (NewPart.Turn == 1 ? 1 : (NewPart.Turn == 3 ? -1 : 0));
		return FDAStructureParts::IsEdgeKind(NewPart.Kind) && HasFoundationAt(Parts, AcrossX, AcrossY);
	}
}

bool FDABuildLand::FindGround(const UWorld& World, const FVector& Near, double& OutZ)
{
	using namespace DABuildLandPrivate;
	TArray<FHitResult> Hits;
	const FVector Up(0.0, 0.0, GroundSearch);
	World.LineTraceMultiByObjectType(Hits, Near + Up, Near - Up, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(DABuildGround), false));
	bool bLandscape = false;
	bool bFound = false;
	for (const FHitResult& Hit : Hits)
	{
		const AActor* HitActor = Hit.GetActor();
		if (!HitActor || HitActor->IsA<ADAStructureActor>())
		{
			continue;
		}
		// Landscape is the ground wherever there is one. On test maps without it, the lowest thing is.
		const bool bIsLandscape = HitActor->IsA<ALandscapeProxy>();
		if (!bFound || (bIsLandscape && !bLandscape) || (bIsLandscape == bLandscape && Hit.ImpactPoint.Z < OutZ))
		{
			OutZ = Hit.ImpactPoint.Z;
			bLandscape = bIsLandscape;
			bFound = true;
		}
	}
	return bFound;
}

EDABuildResult FDABuildLand::CheckPlot(const UWorld& World, const FTransform& Plot, const FDAPlotKind& Kind, const FDAPlayerBuildRules& Rules)
{
	using namespace DABuildLandPrivate;
	if (IgnoresLand())
	{
		return EDABuildResult::Ok;
	}
	const FVector Middle = Plot.GetLocation();
	const UDAZoneRiskSubsystem* Zones = World.GetSubsystem<UDAZoneRiskSubsystem>();
	const UDAGuildSubsystem* Guilds = World.GetSubsystem<UDAGuildSubsystem>();

	double Lowest = TNumericLimits<double>::Max();
	double Highest = TNumericLimits<double>::Lowest();
	for (int32 AtX = 0; AtX < PlotSamples; ++AtX)
	{
		for (int32 AtY = 0; AtY < PlotSamples; ++AtY)
		{
			const FVector Local((2.0 * AtX / (PlotSamples - 1) - 1.0) * Kind.HalfExtent.X, (2.0 * AtY / (PlotSamples - 1) - 1.0) * Kind.HalfExtent.Y, 0.0);
			const FVector Sample = Plot.TransformPosition(Local);
			if (Kind.AllowedZones.Num() > 0 && Zones && !Kind.AllowedZones.Contains(Zones->GetTierAt(Sample)))
			{
				return EDABuildResult::WrongZone;
			}
			if (!Kind.bAllowOnGuildLand && Guilds && !Guilds->GetTerritoryIdAt(Sample).IsNone())
			{
				return EDABuildResult::GuildLand;
			}
			double GroundZ = 0.0;
			if (!FindGround(World, Sample, GroundZ))
			{
				return EDABuildResult::NoGround;
			}
			Lowest = FMath::Min(Lowest, GroundZ);
			Highest = FMath::Max(Highest, GroundZ);
		}
	}
	if (Rules.bRefuseLowGround && Lowest < Rules.LowestGround)
	{
		return EDABuildResult::TooWet;
	}
	if (Highest - Lowest > Rules.MaxPlotRise)
	{
		return EDABuildResult::TooSteep;
	}

	for (const FDANoBuildNear& Rule : Rules.NoBuildNear)
	{
		// Get, not load: a class that is not loaded has no actors here.
		UClass* RuleClass = Rule.bEnabled ? Rule.ActorClass.Get() : nullptr;
		if (!RuleClass)
		{
			continue;
		}
		for (TActorIterator<AActor> It(&World, RuleClass); It; ++It)
		{
			if ((Rule.RequiredActorTag.IsNone() || It->ActorHasTag(Rule.RequiredActorTag)) && IsNear(Plot, Kind.HalfExtent, It->GetActorLocation(), Rule.Distance))
			{
				return EDABuildResult::TooClose;
			}
		}
	}
	return EDABuildResult::Ok;
}

EDABuildResult FDABuildLand::CheckPiece(const UWorld& World, const FTransform& Structure, const FDAStructurePart& NewPart, const TArray<FDAStructurePart>& Parts,
	const FDAPartRules& PartRules, const FDAPlayerBuildRules& Rules)
{
	using namespace DABuildLandPrivate;
	const FTransform Place = FDAPartShape::GetPlace(NewPart, PartRules) * Structure;
	const FBox Frame = FDAPartShape::GetFrame(NewPart, PartRules);
	const bool bFoundation = NewPart.Kind == EDAPartKind::Foundation;

	// Everything on the ground floor stands on the ground, but for a roof held up from the side.
	if (NewPart.Z == 0 && NewPart.Kind != EDAPartKind::Roof)
	{
		const double MaxGap = bFoundation ? -Frame.Min.Z : Rules.MaxGap;
		const bool bMayHang = !bFoundation && RestsOnFoundation(NewPart, Parts);
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const FVector Foot = Place.TransformPosition(FVector(Corner & 1 ? Frame.Max.X : Frame.Min.X, Corner & 2 ? Frame.Max.Y : Frame.Min.Y, 0.0));
			double GroundZ = 0.0;
			if (!FindGround(World, Foot, GroundZ))
			{
				return EDABuildResult::NoGround;
			}
			if (GroundZ - Foot.Z > Rules.MaxBuried)
			{
				return EDABuildResult::GroundTooHigh;
			}
			if (!bMayHang && Foot.Z - GroundZ > MaxGap)
			{
				return EDABuildResult::GroundTooLow;
			}
		}
	}

	FBox Space = Frame;
	if (NewPart.Z == 0)
	{
		Space.Min.Z = FMath::Max(Space.Min.Z, ObstacleBottom);
		Space.Max.Z = bFoundation ? FoundationAir : Space.Max.Z;
	}
	const FVector HalfSpace = (Space.GetExtent() - FVector(Squeeze)).ComponentMax(FVector(1.0));
	FCollisionObjectQueryParams Kinds;
	Kinds.AddObjectTypesToQuery(ECC_WorldStatic);
	Kinds.AddObjectTypesToQuery(ECC_WorldDynamic);
	Kinds.AddObjectTypesToQuery(ECC_Pawn);
	TArray<FOverlapResult> Overlaps;
	World.OverlapMultiByObjectType(Overlaps, Place.TransformPosition(Space.GetCenter()), Place.GetRotation(), Kinds, FCollisionShape::MakeBox(HalfSpace),
		FCollisionQueryParams(SCENE_QUERY_STAT(DABuildPiece), false));
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const AActor* Other = Overlap.GetActor();
		const UPrimitiveComponent* Solid = Overlap.GetComponent();
		// The ground was judged above, and the pieces of this structure by their slots.
		if (!Other || !Solid || Other->IsA<ALandscapeProxy>() || Other->IsA<ADAStructureActor>() || Solid->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
		{
			continue;
		}
		if (Other->IsA<APawn>() && (bFoundation || NewPart.Kind == EDAPartKind::Floor))
		{
			const double Feet = Solid->Bounds.Origin.Z - Solid->Bounds.BoxExtent.Z;
			if (Feet + StepUp >= Place.GetLocation().Z + Frame.Max.Z)
			{
				continue;
			}
		}
		return EDABuildResult::InTheWay;
	}
	return EDABuildResult::Ok;
}

FVector FDABuildLand::GetMiddle(const FTransform& Structure, const FDAStructurePart& Part, const FDAPartRules& PartRules)
{
	return (FDAPartShape::GetPlace(Part, PartRules) * Structure).TransformPosition(FDAPartShape::GetFrame(Part, PartRules).GetCenter());
}
