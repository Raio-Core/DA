// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonSettings.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace DADungeonSettingsPrivate
{
	const TCHAR* const Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const Ground = TEXT("/Game/Megascans/Surfaces/MossyGround/MI_MossyGround.MI_MossyGround");
	const TCHAR* const CaveRock = TEXT("/Game/SoulCave/Environment/Materials/Rocks/MI_Cave_Rock_CurvedWall.MI_Cave_Rock_CurvedWall");
	const TCHAR* const Canvas = TEXT("/Game/SoulCave/Environment/Materials/Building/MI_Slums_Cloth_01.MI_Slums_Cloth_01");

	FString InFolder(const TCHAR* Folder, const TCHAR* Name)
	{
		return FString::Printf(TEXT("/Game/%s/%s.%s"), Folder, Name, Name);
	}

	/** A mesh from any pack, with plain boxes to bump into. */
	void Add(TArray<FDADungeonMesh>& Kit, EDADungeonPiece Piece, const FString& Mesh, const FTransform& Fit = FTransform::Identity, const TCHAR* Material = nullptr)
	{
		FDADungeonMesh& Entry = Kit.AddDefaulted_GetRef();
		Entry.Piece = Piece;
		Entry.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Mesh));
		Entry.Fit = Fit;
		Entry.bBoxCollision = true;
		if (Material)
		{
			Entry.Material = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(FString(Material)));
		}
	}

	/** The engine cube, 100 wide with its pivot in the middle, stretched over a box. */
	void AddBox(TArray<FDADungeonMesh>& Kit, EDADungeonPiece Piece, const FVector& Min, const FVector& Max, const TCHAR* Material)
	{
		Add(Kit, Piece, Cube, FTransform(FQuat::Identity, (Min + Max) * 0.5, (Max - Min) * 0.01), Material);
	}

	FTransform Fitted(const FVector& Move, const FVector& Scale, const FQuat& Turn = FQuat::Identity)
	{
		return FTransform(Turn, Move, Scale);
	}

	/** Mesh sizes were read from the packs' files; the comments give them before fitting. */
	void FillHideout(TArray<FDADungeonMesh>& Kit)
	{
		const TCHAR* const Houses = TEXT("Medieval_Environment/Medieval_Houses_Vol2/Meshes");
		const TCHAR* const Dungeon = TEXT("Dungeon_Modular_V1/Meshes");
		const FQuat QuarterTurn(FVector::ZAxisVector, UE_DOUBLE_HALF_PI);

		AddBox(Kit, EDADungeonPiece::Floor, FVector(-200.0, -200.0, -13.0), FVector(200.0, 200.0, 5.0), Ground);
		// 24 by 24, 301 high.
		Add(Kit, EDADungeonPiece::PalisadeLog, InFolder(Houses, TEXT("SM_MH_02_Wood_Pillar_02")), Fitted(FVector::ZeroVector, FVector(1.9, 1.9, 1.4)));
		Add(Kit, EDADungeonPiece::TowerPost, InFolder(Houses, TEXT("SM_MH_02_Wood_Pillar_02")), Fitted(FVector::ZeroVector, FVector(1.67, 1.67, 2.0)));
		// Along X from 0 to 300, 40 wide.
		Add(Kit, EDADungeonPiece::GateBeam, InFolder(Houses, TEXT("SM_MH_02_Wood_Beam_01")), Fitted(FVector(0.0, -150.0, 0.0), FVector::OneVector, QuarterTurn));
		AddBox(Kit, EDADungeonPiece::TentSheet, FVector(-115.0, 0.0, -2.0), FVector(115.0, 222.0, 2.0), Canvas);
		// 24 by 20, 300 high.
		Add(Kit, EDADungeonPiece::TentPole, InFolder(Houses, TEXT("SM_MH_02_Wood_Pillar_04")), Fitted(FVector::ZeroVector, FVector(0.4, 0.5, 0.68)));
		// 156 across: a little smaller, so nobody starts out with a foot in it.
		Add(Kit, EDADungeonPiece::Firepit, InFolder(Dungeon, TEXT("SM_FirePit_01")), Fitted(FVector::ZeroVector, FVector(0.9)));
		Add(Kit, EDADungeonPiece::Crate, InFolder(Dungeon, TEXT("SM_Crate_02")));
		Add(Kit, EDADungeonPiece::Barrel, InFolder(Dungeon, TEXT("SM_Barrel_01")));
		Add(Kit, EDADungeonPiece::Sack, InFolder(TEXT("DarkMedieval/Meshes"), TEXT("SM_DM_Sack01")));
		// X 0 to 300, Y -300 to 0, top at 10.
		Add(Kit, EDADungeonPiece::TowerDeck, InFolder(Houses, TEXT("SM_MH_02_Wood_Floor_03")), Fitted(FVector(-180.0, 180.0, 0.0), FVector(1.2)));
		// Along X from -6 to 295, 116 high.
		Add(Kit, EDADungeonPiece::TowerRail, InFolder(Houses, TEXT("SM_MH_02_Wood_GuardRail_03")), Fitted(FVector(0.0, -144.0, 0.0), FVector(1.0, 1.0, 0.95), QuarterTurn));
		// Along X from -35 to 38, 290 high.
		Add(Kit, EDADungeonPiece::TowerLadder, InFolder(Dungeon, TEXT("SM_Ladder_01")), Fitted(FVector::ZeroVector, FVector(1.0, 1.0, 1.55), QuarterTurn));
	}

	void FillWarren(TArray<FDADungeonMesh>& Kit)
	{
		const TCHAR* const Rocks = TEXT("SoulCave/Environment/Meshes/Rocks");
		const TCHAR* const Nature = TEXT("SoulCave/Environment/Meshes/Nature");

		AddBox(Kit, EDADungeonPiece::Floor, FVector(-200.0, -200.0, -13.0), FVector(200.0, 200.0, 5.0), Ground);
		AddBox(Kit, EDADungeonPiece::Ceiling, FVector(0.0, -400.0, 0.0), FVector(400.0, 0.0, 10.0), CaveRock);
		AddBox(Kit, EDADungeonPiece::Wall, FVector(-5.0, -400.0, 0.0), FVector(5.0, 0.0, 400.0), CaveRock);
		AddBox(Kit, EDADungeonPiece::Lintel, FVector(-20.0, -200.0, 0.0), FVector(20.0, 200.0, 100.0), CaveRock);
		// 290 across, 1290 high.
		Add(Kit, EDADungeonPiece::Pillar, InFolder(TEXT("SoulCave/Environment/Meshes/Building"), TEXT("SM_Cave_Rock_Pillar01REDO")), Fitted(FVector::ZeroVector, FVector(0.21, 0.21, 0.311)));
		// 334 by 342 by 454 with its pivot in the middle.
		Add(Kit, EDADungeonPiece::Boulder, InFolder(Rocks, TEXT("SM_Cave_Rock_Medium01")), Fitted(FVector(0.0, 0.0, 60.0), FVector(0.37, 0.37, 0.36)));
		// Hangs 415 down from its pivot.
		Add(Kit, EDADungeonPiece::Stalactite, InFolder(Rocks, TEXT("SM_Cave_Rocks_Stalactite_05")), Fitted(FVector::ZeroVector, FVector(0.4)));

		// Flat mats of roots in the XY plane, growing towards -Y: X -139 to 68 and -373 to 397, Y -595 to 68, 72 thick.
		const FString SmallRoots = InFolder(Nature, TEXT("SM_Cave_Roots02"));
		// Tilted so -Y points down.
		Add(Kit, EDADungeonPiece::HangingRoots, SmallRoots, Fitted(FVector(0.0, 0.0, -20.0), FVector(0.3), FQuat(FVector::XAxisVector, UE_DOUBLE_HALF_PI)));
		Add(Kit, EDADungeonPiece::FloorRoots, SmallRoots, Fitted(FVector(0.0, 130.0, 5.0), FVector(0.5)));
		// X, Y and Z turn into Y, Z and X: flat against the wall, growing down it.
		Add(Kit, EDADungeonPiece::WallRoots, InFolder(Nature, TEXT("SM_Cave_Roots01")), Fitted(FVector(18.0, 0.0, 300.0), FVector(0.5), FQuat(0.5, 0.5, 0.5, 0.5)));
	}
}

UDADungeonSettings::UDADungeonSettings()
{
	const auto Use = [this](EDADungeonPiece Piece, const TCHAR* Name)
	{
		FDADungeonMesh& Entry = BarrowMeshes.AddDefaulted_GetRef();
		Entry.Piece = Piece;
		Entry.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/Dungeon_Modular_V1/Meshes/%s.%s"), Name, Name)));
	};
	Use(EDADungeonPiece::Floor, TEXT("SM_Floor_Flagstone_01"));
	Use(EDADungeonPiece::Ceiling, TEXT("SM_Ceiling_01"));
	Use(EDADungeonPiece::Wall, TEXT("SM_Wall_Stone_01_Sml"));
	Use(EDADungeonPiece::CryptWall, TEXT("SM_Wall_Stone_Crypt_01_Sml"));
	Use(EDADungeonPiece::DoorWall, TEXT("SM_Wall_Doorway_Smooth_01"));
	Use(EDADungeonPiece::DoorSurround, TEXT("SM_Doorway_Smooth_01"));
	Use(EDADungeonPiece::ArchWall, TEXT("SM_Wall_Stone_01_Arch_Sml"));
	Use(EDADungeonPiece::ArchRib, TEXT("SM_Arch_Brick_01_Sml"));
	Use(EDADungeonPiece::Vault, TEXT("SM_Ceiling_Arch_Brick_01_1Way_Sml"));
	Use(EDADungeonPiece::VaultLedge, TEXT("SM_Ceiling_Arch_Border_01"));
	Use(EDADungeonPiece::Stairs, TEXT("SM_Stairs_01_Sml"));
	Use(EDADungeonPiece::Pillar, TEXT("SM_Pillar_02"));
	Use(EDADungeonPiece::WallTorch, TEXT("SM_Torch_Sconce_01"));
	Use(EDADungeonPiece::Brazier, TEXT("SM_StandingBrazier_01"));
	Use(EDADungeonPiece::Coffin, TEXT("SM_StoneCoffin_01"));
	Use(EDADungeonPiece::SkeletonLying, TEXT("SM_Skeleton_Pose_01"));
	Use(EDADungeonPiece::SkeletonSprawled, TEXT("SM_Skeleton_Pose_02"));
	Use(EDADungeonPiece::SkeletonSitting, TEXT("SM_Skeleton_Pose_03"));
	Use(EDADungeonPiece::Rubble, TEXT("SM_Ruble_Pile_01"));

	DADungeonSettingsPrivate::FillHideout(HideoutMeshes);
	DADungeonSettingsPrivate::FillWarren(WarrenMeshes);
}

const FDADungeonMesh* UDADungeonSettings::FindMesh(EDADungeonPiece Piece, EDADungeonKitType Kit) const
{
	const auto IsPiece = [Piece](const FDADungeonMesh& Candidate) { return Candidate.Piece == Piece; };
	const FDADungeonMesh* Entry = Kit == EDADungeonKitType::BanditHideout ? HideoutMeshes.FindByPredicate(IsPiece)
		: Kit == EDADungeonKitType::RootrotWarren ? WarrenMeshes.FindByPredicate(IsPiece)
		: nullptr;
	return Entry ? Entry : BarrowMeshes.FindByPredicate(IsPiece);
}

const FDADungeonLockoutRules& UDADungeonSettings::GetLockoutRules(FName DungeonId) const
{
	const FDADungeonLockoutOverride* Override = LockoutOverrides.FindByPredicate([DungeonId](const FDADungeonLockoutOverride& Entry)
	{
		return !Entry.DungeonId.IsNone() && Entry.DungeonId == DungeonId;
	});
	return Override ? Override->Rules : Lockout;
}
