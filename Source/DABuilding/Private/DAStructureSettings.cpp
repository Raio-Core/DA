// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureSettings.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

UDAStructureSettings::UDAStructureSettings()
{
	const auto Paint = [this](EDAShapeLook Look, const FLinearColor& Color)
	{
		FDAShapePaint& Entry = Paints.AddDefaulted_GetRef();
		Entry.Look = Look;
		Entry.Color = Color;
	};
	Paint(EDAShapeLook::Stone, FLinearColor(0.16f, 0.15f, 0.14f));
	Paint(EDAShapeLook::Timber, FLinearColor(0.07f, 0.04f, 0.02f));
	Paint(EDAShapeLook::Plaster, FLinearColor(0.42f, 0.36f, 0.27f));
	Paint(EDAShapeLook::Thatch, FLinearColor(0.24f, 0.17f, 0.07f));

	const auto Mesh = [this](EDAPartKind Kind, EDAPartMaterial Material, const TCHAR* Name, EDAKitFit Fit = EDAKitFit::Piece)
	{
		FDAKitMesh& Entry = Kit.AddDefaulted_GetRef();
		Entry.Kind = Kind;
		Entry.Material = Material;
		Entry.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(
			TEXT("/Game/Medieval_Environment/Medieval_Houses_Vol2/Meshes/SM_MH_02_%s.SM_MH_02_%s"), Name, Name)));
		Entry.Fit = Fit;
	};
	Mesh(EDAPartKind::Foundation, EDAPartMaterial::Stone, TEXT("Stone_Floor_02"));
	Mesh(EDAPartKind::Foundation, EDAPartMaterial::Timber, TEXT("Wood_Floor_03"));
	Mesh(EDAPartKind::Floor, EDAPartMaterial::Stone, TEXT("Stone_Floor_01"));
	Mesh(EDAPartKind::Floor, EDAPartMaterial::Timber, TEXT("Wood_Floor_03"));
	Mesh(EDAPartKind::Wall, EDAPartMaterial::Stone, TEXT("Stone_Wall_01"));
	Mesh(EDAPartKind::Wall, EDAPartMaterial::Timber, TEXT("Wood_Wall_01"));
	Mesh(EDAPartKind::Window, EDAPartMaterial::Stone, TEXT("Stone_Wall_Window_01"));
	Mesh(EDAPartKind::Window, EDAPartMaterial::Timber, TEXT("Wood_Wall_Window_01"));
	Mesh(EDAPartKind::Doorway, EDAPartMaterial::Stone, TEXT("Stone_Wall_Door_01"));
	Mesh(EDAPartKind::Doorway, EDAPartMaterial::Timber, TEXT("Wood_Wall_Door_01"));
	Mesh(EDAPartKind::Fence, EDAPartMaterial::Timber, TEXT("Wood_GuardRail_03"));
	// The kit has no battlements or stone pillars.
	Mesh(EDAPartKind::Battlement, EDAPartMaterial::Stone, TEXT("Stone_Wall_01"), EDAKitFit::EachBox);
	Mesh(EDAPartKind::Battlement, EDAPartMaterial::Timber, TEXT("Wood_Wall_01"), EDAKitFit::EachBox);
	Mesh(EDAPartKind::Pillar, EDAPartMaterial::Stone, TEXT("Stone_Wall_Buttress_01"));
	Mesh(EDAPartKind::Pillar, EDAPartMaterial::Timber, TEXT("Wood_Pillar_02"));
	Mesh(EDAPartKind::Stairs, EDAPartMaterial::Stone, TEXT("Stone_Stairs_02"), EDAKitFit::ThreeFlights);
	Mesh(EDAPartKind::Stairs, EDAPartMaterial::Timber, TEXT("Wood_Stairs_04"), EDAKitFit::ThreeFlights);
	Mesh(EDAPartKind::Roof, EDAPartMaterial::Stone, TEXT("Slate_Roof_01"));
	Mesh(EDAPartKind::Roof, EDAPartMaterial::Timber, TEXT("Slate_Roof_01"));
	Mesh(EDAPartKind::Roof, EDAPartMaterial::Thatch, TEXT("Thatch_Roof_01"));
}
