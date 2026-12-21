// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Skills/DAMentorship.h"
#include "DAMentorshipSubsystem.generated.h"

class APlayerState;

/**
 * Server-authoritative world subsystem managing mentor-apprentice pairs,
 * sparring sessions, and skill treatise authoring/study.
 */
UCLASS()
class DAGAMEPLAY_API UDAMentorshipSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAMentorshipSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mentorship")
	bool ServerFormApprenticeship(const APlayerState* Mentor, const APlayerState* Apprentice);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mentorship")
	void ServerBreakApprenticeship(const APlayerState* Apprentice);

	UFUNCTION(BlueprintPure, Category = "DA|Mentorship")
	const APlayerState* GetMentorFor(const APlayerState* Apprentice) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mentorship")
	FDASparringOutcome ServerEvaluateSparring(const APlayerState* Mentor, const APlayerState* Apprentice,
		float MentorLevel, float ApprenticeLevel, float BaseGain, bool bMutualPractice);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mentorship")
	bool ServerAuthorTreatise(FName SkillId, const FString& AuthorName, float AuthorLevel,
		int32 Chapters, FDASkillTreatise& OutTreatise);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mentorship")
	float ServerStudyTreatise(UPARAM(ref) FDASkillTreatise& Treatise, float ReaderLevel, float BaseStudyGain);

private:
	bool HasServerAuthority() const;

	TMap<TWeakObjectPtr<const APlayerState>, TWeakObjectPtr<const APlayerState>> MentorByApprentice;
};
