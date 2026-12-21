// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAMentorship.generated.h"

/** Player-authored skill treatise / manual that teaches up to 85% of the author's mastery. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASkillTreatise
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skills|Mentorship")
	FName SkillId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skills|Mentorship")
	FString AuthorName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skills|Mentorship")
	float AuthorLevelAtWriting = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skills|Mentorship")
	float MaxTeachableLevel = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skills|Mentorship", meta = (ClampMin = "0"))
	int32 ChaptersRemaining = 0;

	bool IsValid() const { return !SkillId.IsNone() && ChaptersRemaining > 0 && MaxTeachableLevel > 0.f; }
};

/** Result of a mentored sparring session. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASparringOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Skills|Mentorship")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skills|Mentorship")
	float ApprenticeGain = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Skills|Mentorship")
	float MentorGain = 0.f;
};

/** Pure deterministic mentorship sparring & treatise authoring/study rules. */
struct DAGAMEPLAY_API FDAMentorshipLogic
{
	static constexpr float MinAuthorSkillLevel = 10.f;

	static FDASparringOutcome ComputeSparringGain(float MentorLevel, float ApprenticeLevel,
		float BaseGain, bool bMutualPractice);

	static bool AuthorTreatise(FName SkillId, const FString& AuthorName, float AuthorLevel,
		int32 Chapters, FDASkillTreatise& OutTreatise);

	static float StudyTreatise(FDASkillTreatise& Treatise, float ReaderLevel, float BaseStudyGain);
};
