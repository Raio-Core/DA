// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Animation/DALookAt.h"
#include "DANpcGlance.generated.h"

/**
 * How NPC bodies glance at players passing by. Cosmetic and client side: each machine picks who its NPC bodies look at,
 * so nothing is sent over the network for it. Project Settings > Game > DarkAge Simulation > NPC Bodies > Glance.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcGlanceSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance")
	bool bEnabled = true;

	/** Players within this distance can catch an NPC's eye. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance", meta = (ClampMin = "0.0", Units = "cm"))
	float NoticeRange = 700.f;

	/** ...if they are within this angle either side of where the NPC faces. 90 = anywhere in front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
	float NoticeHalfAngle = 100.f;

	/** A glance lasts a random time in this range, then the NPC looks away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance", meta = (ClampMin = "0.1", Units = "s"))
	float MinGlanceSeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance", meta = (ClampMin = "0.1", Units = "s"))
	float MaxGlanceSeconds = 3.5f;

	/** After a glance the NPC looks at nobody for a random time in this range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance", meta = (ClampMin = "0.0", Units = "s"))
	float MinCooldownSeconds = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance", meta = (ClampMin = "0.0", Units = "s"))
	float MaxCooldownSeconds = 8.f;

	/** How long an NPC holds a player's gaze after greeting them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance", meta = (ClampMin = "0.0", Units = "s"))
	float GreetLookSeconds = 2.5f;

	/** Seconds between each NPC's checks of who is around. Bodies spread their checks so they don't all run together. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance|Performance", meta = (ClampMin = "0.05", Units = "s"))
	float ThinkInterval = 0.25f;

	/** NPCs further than this from the local player check only once a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance|Performance", meta = (ClampMin = "0.0", Units = "cm"))
	float SlowThinkDistance = 2000.f;

	/** Head and eye limits, speed and bones (shared with the animation code). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glance")
	FDALookAtLimits Look;
};

/** Someone an NPC could look at, as seen from the NPC: Key is any number that stays the same for that person. */
struct DASIMULATION_API FDANpcGlanceCandidate
{
	int32 Key = INDEX_NONE;
	float Distance = 0.f;
	/** Relative to where the NPC faces (see FDALookAtMath::AnglesTo). */
	FDALookAngles Angles;

	FDANpcGlanceCandidate() = default;
	FDANpcGlanceCandidate(int32 InKey, float InDistance, const FDALookAngles& InAngles) : Key(InKey), Distance(InDistance), Angles(InAngles) {}
};

/** One NPC's glance state. Plain data; start each body with its own Roll so neighbours don't glance in step. */
struct DASIMULATION_API FDANpcGlanceState
{
	int32 TargetKey = INDEX_NONE;
	double LookUntil = 0.0;
	double CooldownUntil = 0.0;
	int32 ForcedKey = INDEX_NONE;
	double ForcedUntil = 0.0;
	uint32 Roll = 1;
};

/** Who an NPC body looks at. No actors, deterministic for a given Roll, unit tested. */
struct DASIMULATION_API FDANpcGlance
{
	/**
	 * Updates State at time Now (seconds, any clock) and returns the key to look at, or INDEX_NONE.
	 * A forced look (after a greeting) wins while it lasts and the person stays reachable. Otherwise a glance lasts its
	 * time unless the person walks out of range or out of reach, then a cooldown; after it, the nearest person in range
	 * and in view (lowest key on a tie) catches the NPC's eye.
	 */
	static int32 Update(FDANpcGlanceState& State, TConstArrayView<FDANpcGlanceCandidate> Candidates, double Now, const FDANpcGlanceSettings& Settings, float YawScale = 1.f);

	/** Makes the NPC look at Key for Seconds from Now (it greeted them), whatever its cooldown. */
	static void Force(FDANpcGlanceState& State, int32 Key, double Now, float Seconds);

	/** A number in [Min, Max] from State.Roll, which it advances. Max below Min is treated as Min. */
	static float RandomRange(FDANpcGlanceState& State, float Min, float Max);
};
