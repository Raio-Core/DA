// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

/**
 * Skin, eyes and cropped hair for the clothing pack's bodies. The pack ships them painted in flat demo colours (white
 * head, red hands, green legs), so every slot still wearing one gets our own material instead, tinted per person.
 * Project Settings > Game > DarkAge People holds the materials and the colours to pick from.
 */
struct DAGAMEPLAY_API FDAPeopleLooks
{
	/**
	 * Dresses Body's demo-coloured slots; anything else it wears is left alone, so it is safe on any body. The same Seed
	 * always gives the same person. Call it after the skeletal mesh is set. Does nothing on a dedicated server.
	 */
	static void DressBody(USkeletalMeshComponent& Body, uint32 Seed);
};
