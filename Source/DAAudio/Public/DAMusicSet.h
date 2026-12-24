// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAMusic.h"
#include "Engine/DataAsset.h"
#include "DAMusicSet.generated.h"

class USoundBase;

/** What plays in one music state. */
USTRUCT(BlueprintType)
struct DAAUDIO_API FDAMusicStateCues
{
	GENERATED_BODY()

	/** Sound waves, sound cues or MetaSounds. One is picked at random, never the same twice running. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (EditCondition = "!bSilent"))
	TArray<TSoftObjectPtr<USoundBase>> Tracks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", ClampMax = "4.0", EditCondition = "!bSilent"))
	float Volume = 1.f;

	/** No music at all in this state. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music")
	bool bSilent = false;
};

/**
 * Which music plays in which state, edited in the editor. Named in Project Settings > DarkAge Audio > Music Set.
 * scripts/editor/build_music_set.py makes one from the tracks in Audio.json. A state that is missing here, or has no
 * tracks, keeps its tracks from Audio.json. Changes are heard from the next Play In Editor.
 */
UCLASS(BlueprintType)
class DAAUDIO_API UDAMusicSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ForceInlineRow))
	TMap<EDAMusicMood, FDAMusicStateCues> States;
};
