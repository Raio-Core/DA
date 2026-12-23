// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonSettings.h"
#include "Engine/StaticMesh.h"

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
}

const TSoftObjectPtr<UStaticMesh>* UDADungeonSettings::FindMesh(EDADungeonPiece Piece) const
{
	const FDADungeonMesh* Entry = BarrowMeshes.FindByPredicate([Piece](const FDADungeonMesh& Candidate) { return Candidate.Piece == Piece; });
	return Entry ? &Entry->Mesh : nullptr;
}

const FDADungeonLockoutRules& UDADungeonSettings::GetLockoutRules(FName DungeonId) const
{
	const FDADungeonLockoutOverride* Override = LockoutOverrides.FindByPredicate([DungeonId](const FDADungeonLockoutOverride& Entry)
	{
		return !Entry.DungeonId.IsNone() && Entry.DungeonId == DungeonId;
	});
	return Override ? Override->Rules : Lockout;
}
