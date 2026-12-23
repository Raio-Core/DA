// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class FDASaveReader;
class FDASaveWriter;
struct FDAItemProvenance;

/**
 * One maker's mark as bytes, for whatever saves an item (bags, worn gear). The section around it holds the version:
 * changing this layout means a new version of every section that uses it.
 *
 *   4 x u32 InstanceId, string MakerName, string MakerKey, name Origin, u8 Quality, bool Rated, i64 CraftedAt,
 *   u8 count, then per event: u8 Kind, string ActorName, string SubjectName, name Where, i64 At.
 */
namespace DAItemProvenancePersistence
{
	/** The shortest a mark can be, for rejecting damaged counts. */
	constexpr int32 MinBytes = 16 + 4 + 4 + 4 + 1 + 1 + 8 + 1;

	/** Provenance must be set. */
	DAGAMEPLAY_API void Write(FDASaveWriter& Writer, const FDAItemProvenance& Provenance);

	/** False (Out untouched) for damaged bytes, an invalid ID, or a tier or event this build doesn't know. */
	DAGAMEPLAY_API bool Read(FDASaveReader& Reader, FDAItemProvenance& Out);
}
