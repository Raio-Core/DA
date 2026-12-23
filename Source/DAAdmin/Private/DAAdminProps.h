// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class AActor;
class AStaticMeshActor;
class UStaticMesh;
class UWorld;

/** Block-out props shared by the building commands. DAAdminBuild.cpp owns them; prefabs place through here. */
namespace DAAdminProps
{
	/** A "da place" alias (Project Settings > DarkAge Admin > Prop Aliases) or a /Game/... mesh path, loaded. Null if unknown. */
	UStaticMesh* LoadMesh(const FString& AliasOrPath);

	/** Placed props in World. */
	int32 Count(UWorld* World);

	/** Spawns one replicated, movable, tagged prop. Null if it could not spawn. */
	AStaticMeshActor* Spawn(UWorld* World, UStaticMesh* Mesh, const FTransform& Transform);

	/** Records one placement (a prop or a whole prefab) so "da props undo" can remove it. */
	void RememberPlacement(UWorld* World, const TArray<AActor*>& Actors);
}
