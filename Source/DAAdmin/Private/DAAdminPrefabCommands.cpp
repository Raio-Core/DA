// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// "da prefab": drops a grey-box structure (wall, doorway, room, tower...) where you look, as ordinary block-out
// props. Props save, load, clear and undo (DAAdminBuild.cpp) therefore cover prefabs with no extra code.

#include "DAAdmin.h"
#include "DAAdminCommands.h"
#include "DAAdminPrefabs.h"
#include "DAAdminProps.h"
#include "DAAdminSettings.h"
#include "DAAdminSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace DAAdminPrefabCommands
{
	FDAAdminResult RunPrefab(FDAAdminContext& Ctx)
	{
		const FString Word = Ctx.Args.Get(0).ToLower();
		if (Word.IsEmpty() || Word == TEXT("list"))
		{
			return FDAAdminResult::Ok(TEXT("Prefabs: ") + FString::Join(DAAdminPrefabs::GetNames(), TEXT(", ")) +
				TEXT(". \"da prefab <name> [scale]\" places one where you look, facing you."));
		}
		TArray<FDAAdminPrefabPiece> Pieces;
		if (!DAAdminPrefabs::Build(Word, Pieces) || Pieces.Num() == 0)
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No prefab \"%s\". \"da prefab list\" shows them."), *Word));
		}
		double PrefabScale = 1.0;
		Ctx.Args.GetFloat(1, PrefabScale);
		PrefabScale = FMath::Clamp(PrefabScale, 0.1, 10.0);

		const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
		if (DAAdminProps::Count(Ctx.World) + Pieces.Num() > Settings->MaxProps)
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("That needs %d props and the prop limit would be passed (settings: Max Props)."), Pieces.Num()));
		}

		// Load every shape first, so a missing mesh places nothing rather than half a building.
		TMap<int32, UStaticMesh*> Meshes;
		for (const FDAAdminPrefabPiece& Piece : Pieces)
		{
			const int32 Key = static_cast<int32>(Piece.Shape);
			if (!Meshes.Contains(Key))
			{
				UStaticMesh* Mesh = DAAdminProps::LoadMesh(DAAdminPrefabs::ShapeAlias(Piece.Shape));
				if (!Mesh)
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("The \"%s\" shape is missing (settings: Prop Aliases)."), DAAdminPrefabs::ShapeAlias(Piece.Shape)));
				}
				Meshes.Add(Key, Mesh);
			}
		}

		FVector Start;
		FRotator View;
		Ctx.Caller->GetPlayerViewPoint(Start, View);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminPrefab), false, Ctx.Caller->GetPawn());
		const FVector Point = Ctx.World->LineTraceSingleByChannel(Hit, Start, Start + View.Vector() * Settings->TargetTraceDistance, ECC_Visibility, Params)
			? Hit.ImpactPoint : Start + View.Vector() * 500.0;
		const FVector PrefabOrigin = DAAdminPrefabs::Origin(Point, Settings->PlaceGridCm);
		const double Facing = DAAdmin::SnapAngle(View.Yaw, Settings->RotationSnapDegrees);

		TArray<AActor*> Placed;
		for (const FDAAdminPrefabPiece& Piece : Pieces)
		{
			const FTransform Transform(FRotator(Piece.Pitch, Facing + Piece.Yaw, Piece.Roll),
				DAAdminPrefabs::PieceLocation(Piece, PrefabOrigin, Facing, PrefabScale), DAAdminPrefabs::PieceScale(Piece, PrefabScale));
			if (AStaticMeshActor* Prop = DAAdminProps::Spawn(Ctx.World, Meshes.FindChecked(static_cast<int32>(Piece.Shape)), Transform))
			{
				Placed.Add(Prop);
			}
		}
		if (Placed.Num() == 0)
		{
			return FDAAdminResult::Fail(TEXT("Could not place it."));
		}
		DAAdminProps::RememberPlacement(Ctx.World, Placed);
		return FDAAdminResult::Ok(FString::Printf(TEXT("Placed %s: %d of %d pieces at %.0f %.0f %.0f, facing %.0f. \"da props undo\" removes it; \"da props save\" keeps it."),
			*Word, Placed.Num(), Pieces.Num(), PrefabOrigin.X, PrefabOrigin.Y, PrefabOrigin.Z, Facing));
	}
}

namespace DAAdminBuiltins
{
	void RegisterPrefabs(FDAAdminRegistry& Registry)
	{
		Registry.Register({TEXT("prefab"), {}, TEXT("<name | list> [scale 0.1-10]"),
			TEXT("Places a grey-box wall, doorway, floor, pillar, stairs, ramp, room or tower where you look, facing you, as block-out props (props undo/save/clear cover it)."),
			FName(TEXT("Build")), EDAAdminRole::Developer, true, &DAAdminPrefabCommands::RunPrefab});
	}
}
