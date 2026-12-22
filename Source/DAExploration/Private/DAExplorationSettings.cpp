// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAExplorationSettings.h"
#include "Engine/StaticMesh.h"

namespace DAExplorationSettingsPrivate
{
	/** Engine shapes are 100 cm across with the pivot in the middle. */
	FDADiscoveryLook Shape(EDADiscoveryKind Kind, const TCHAR* Name, const FVector& Scale)
	{
		FDADiscoveryLook Look;
		Look.Kind = Kind;
		Look.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name)));
		Look.Scale = Scale;
		Look.PivotHeight = static_cast<float>(Scale.Z * 50.0);
		return Look;
	}
}

UDAExplorationSettings::UDAExplorationSettings()
{
	using namespace DAExplorationSettingsPrivate;
	DigTools = {FName(TEXT("Item_IronShodSpade")), FName(TEXT("Item_Pickaxe"))};
	Looks = {
		Shape(EDADiscoveryKind::Lookout, TEXT("Cone"), FVector(1.2, 1.2, 2.2)),
		Shape(EDADiscoveryKind::Keep, TEXT("Cube"), FVector(1.4, 0.8, 1.8)),
		Shape(EDADiscoveryKind::Barrow, TEXT("Cube"), FVector(0.5, 1.2, 2.0)),
		Shape(EDADiscoveryKind::Cairn, TEXT("Cylinder"), FVector(0.9, 0.9, 1.8)),
		Shape(EDADiscoveryKind::Record, TEXT("Cube"), FVector(0.3, 0.9, 1.4)),
		Shape(EDADiscoveryKind::Bell, TEXT("Cone"), FVector(1.2, 1.2, 1.0)),
		Shape(EDADiscoveryKind::Wonder, TEXT("Cylinder"), FVector(0.7, 0.7, 2.4)),
		Shape(EDADiscoveryKind::Cache, TEXT("Cube"), FVector(0.9, 0.9, 0.6)),
	};
	BuiltLook = Shape(EDADiscoveryKind::Wonder, TEXT("Cube"), FVector(0.2, 0.5, 0.9));
}

const FDADiscoveryLook* UDAExplorationSettings::FindLook(EDADiscoveryKind Kind) const
{
	return Looks.FindByPredicate([Kind](const FDADiscoveryLook& Look) { return Look.Kind == Kind; });
}
