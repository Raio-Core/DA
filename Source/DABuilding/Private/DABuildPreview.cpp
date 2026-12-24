// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DABuildPreview.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "DAPartShape.h"
#include "DAStructureSettings.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace DABuildPreviewPrivate
{
	constexpr double CubeSize = 100.0;
	/** A plot is drawn as a low frame. */
	constexpr double PlotHeight = 60.0;
}

ADABuildPreview::ADABuildPreview()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetCanBeDamaged(false);
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	const auto MakeMesh = [this, Root](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Root);
		Mesh->SetStaticMesh(CubeFinder.Object);
		Mesh->SetMaterial(0, PaintFinder.Object);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		return Mesh;
	};
	Beams = MakeMesh(TEXT("Beams"));
	Faces = MakeMesh(TEXT("Faces"));
}

void ADABuildPreview::BeginPlay()
{
	Super::BeginPlay();
	BeamPaint = Beams->CreateDynamicMaterialInstance(0);
	if (UMaterialInterface* SeeThrough = GetDefault<UDAStructureSettings>()->PreviewMaterial.LoadSynchronous())
	{
		FacePaint = Faces->CreateDynamicMaterialInstance(0, SeeThrough);
	}
}

void ADABuildPreview::AddBeams(const FDAShapeBox& Box, const FTransform& Place, double Thickness, TArray<FTransform>& OutBeams)
{
	const FTransform BoxPlace = FTransform(Box.Rotation, Box.Middle) * Place;
	const FVector Half = Box.Size * 0.5;
	for (int32 Along = 0; Along < 3; ++Along)
	{
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			FVector At = FVector::ZeroVector;
			At[(Along + 1) % 3] = Corner & 1 ? Half[(Along + 1) % 3] : -Half[(Along + 1) % 3];
			At[(Along + 2) % 3] = Corner & 2 ? Half[(Along + 2) % 3] : -Half[(Along + 2) % 3];
			FVector Size(Thickness);
			Size[Along] = Box.Size[Along] + Thickness;
			OutBeams.Add(FTransform(FQuat::Identity, At, Size / DABuildPreviewPrivate::CubeSize) * BoxPlace);
		}
	}
}

void ADABuildPreview::Draw(const TArray<FDAShapeBox>& Boxes, const FTransform& Place, bool bGood)
{
	const UDAStructureSettings* Settings = GetDefault<UDAStructureSettings>();
	TArray<FTransform> BeamCopies;
	TArray<FTransform> FaceCopies;
	for (const FDAShapeBox& Box : Boxes)
	{
		AddBeams(Box, Place, Settings->PreviewLineWidth, BeamCopies);
		if (FacePaint)
		{
			FaceCopies.Add(FTransform(Box.Rotation, Box.Middle, Box.Size / DABuildPreviewPrivate::CubeSize) * Place);
		}
	}
	// This actor stays at the origin, so its own space is the world's.
	Beams->ClearInstances();
	Beams->AddInstances(BeamCopies, /*bShouldReturnIndices*/ false);
	Faces->ClearInstances();
	if (FaceCopies.Num() > 0)
	{
		Faces->AddInstances(FaceCopies, /*bShouldReturnIndices*/ false);
	}
	const FLinearColor& Color = bGood ? Settings->PreviewGoodColor : Settings->PreviewBadColor;
	for (UMaterialInstanceDynamic* Paint : { BeamPaint.Get(), FacePaint.Get() })
	{
		if (Paint)
		{
			Paint->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
	SetActorHiddenInGame(false);
}

void ADABuildPreview::ShowPiece(const FTransform& Structure, const FDAStructurePart& Part, bool bGood)
{
	const FDAPartRules& Rules = GetDefault<UDAStructureSettings>()->Parts;
	TArray<FDAShapeBox> Boxes;
	if (Part.Kind == EDAPartKind::Foundation)
	{
		// Its lower part is in the ground.
		const FBox Frame = FDAPartShape::GetFrame(Part, Rules);
		FDAShapeBox& Slab = Boxes.AddDefaulted_GetRef();
		Slab.Middle = FVector(Frame.GetCenter().X, Frame.GetCenter().Y, Frame.Max.Z * 0.5);
		Slab.Size = FVector(Frame.GetSize().X, Frame.GetSize().Y, Frame.Max.Z);
	}
	else
	{
		FDAPartShape::AddBoxes(Part, Rules, Boxes);
	}
	Draw(Boxes, FDAPartShape::GetPlace(Part, Rules) * Structure, bGood);
}

void ADABuildPreview::ShowPlot(const FTransform& Plot, const FVector2D& HalfExtent, bool bGood)
{
	FDAShapeBox Frame;
	Frame.Middle = FVector(0.0, 0.0, DABuildPreviewPrivate::PlotHeight * 0.5);
	Frame.Size = FVector(HalfExtent.X * 2.0, HalfExtent.Y * 2.0, DABuildPreviewPrivate::PlotHeight);
	Draw({ Frame }, Plot, bGood);
}

void ADABuildPreview::Hide()
{
	SetActorHiddenInGame(true);
}
