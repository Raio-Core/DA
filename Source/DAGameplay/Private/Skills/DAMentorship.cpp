// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Skills/DAMentorship.h"
#include "Skills/DAMentorshipSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"

FDASparringOutcome FDAMentorshipLogic::ComputeSparringGain(const float MentorLevel, const float ApprenticeLevel,
	const float BaseGain, const bool bMutualPractice)
{
	FDASparringOutcome Outcome;
	if (BaseGain <= 0.f || MentorLevel <= ApprenticeLevel)
	{
		return Outcome;
	}

	Outcome.bValid = true;
	const float Gap = MentorLevel - ApprenticeLevel;
	const float BonusMultiplier = 1.0f + FMath::Clamp(Gap * 0.05f, 0.f, 1.5f);
	Outcome.ApprenticeGain = FMath::Min(Gap, BaseGain * BonusMultiplier);
	Outcome.MentorGain = bMutualPractice ? (BaseGain * 0.15f) : 0.f;
	return Outcome;
}

bool FDAMentorshipLogic::AuthorTreatise(const FName SkillId, const FString& AuthorName, const float AuthorLevel,
	const int32 Chapters, FDASkillTreatise& OutTreatise)
{
	if (SkillId.IsNone() || AuthorLevel < MinAuthorSkillLevel || Chapters <= 0)
	{
		OutTreatise = FDASkillTreatise{};
		return false;
	}

	OutTreatise.SkillId = SkillId;
	OutTreatise.AuthorName = AuthorName;
	OutTreatise.AuthorLevelAtWriting = AuthorLevel;
	OutTreatise.MaxTeachableLevel = AuthorLevel * 0.85f;
	OutTreatise.ChaptersRemaining = Chapters;
	return true;
}

float FDAMentorshipLogic::StudyTreatise(FDASkillTreatise& Treatise, const float ReaderLevel, const float BaseStudyGain)
{
	if (!Treatise.IsValid() || BaseStudyGain <= 0.f || ReaderLevel >= Treatise.MaxTeachableLevel)
	{
		return 0.f;
	}

	--Treatise.ChaptersRemaining;
	return FMath::Min(BaseStudyGain, Treatise.MaxTeachableLevel - ReaderLevel);
}

UDAMentorshipSubsystem* UDAMentorshipSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UDAMentorshipSubsystem>() : nullptr;
}

bool UDAMentorshipSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->GetNetMode() < NM_Client;
	}
	return false;
}

bool UDAMentorshipSubsystem::HasServerAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() < NM_Client;
}

bool UDAMentorshipSubsystem::ServerFormApprenticeship(const APlayerState* Mentor, const APlayerState* Apprentice)
{
	if (!HasServerAuthority() || !Mentor || !Apprentice || Mentor == Apprentice)
	{
		return false;
	}
	MentorByApprentice.Add(Apprentice, Mentor);
	return true;
}

void UDAMentorshipSubsystem::ServerBreakApprenticeship(const APlayerState* Apprentice)
{
	if (!HasServerAuthority() || !Apprentice)
	{
		return;
	}
	MentorByApprentice.Remove(Apprentice);
}

const APlayerState* UDAMentorshipSubsystem::GetMentorFor(const APlayerState* Apprentice) const
{
	if (!Apprentice)
	{
		return nullptr;
	}
	if (const TWeakObjectPtr<const APlayerState>* Found = MentorByApprentice.Find(Apprentice))
	{
		return Found->Get();
	}
	return nullptr;
}

FDASparringOutcome UDAMentorshipSubsystem::ServerEvaluateSparring(const APlayerState* Mentor,
	const APlayerState* Apprentice, const float MentorLevel, const float ApprenticeLevel,
	const float BaseGain, const bool bMutualPractice)
{
	if (!HasServerAuthority() || !Mentor || !Apprentice || Mentor == Apprentice)
	{
		return FDASparringOutcome{};
	}
	if (GetMentorFor(Apprentice) != Mentor)
	{
		return FDASparringOutcome{};
	}
	return FDAMentorshipLogic::ComputeSparringGain(MentorLevel, ApprenticeLevel, BaseGain, bMutualPractice);
}

bool UDAMentorshipSubsystem::ServerAuthorTreatise(const FName SkillId, const FString& AuthorName,
	const float AuthorLevel, const int32 Chapters, FDASkillTreatise& OutTreatise)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	return FDAMentorshipLogic::AuthorTreatise(SkillId, AuthorName, AuthorLevel, Chapters, OutTreatise);
}

float UDAMentorshipSubsystem::ServerStudyTreatise(FDASkillTreatise& Treatise, const float ReaderLevel, const float BaseStudyGain)
{
	if (!HasServerAuthority())
	{
		return 0.f;
	}
	return FDAMentorshipLogic::StudyTreatise(Treatise, ReaderLevel, BaseStudyGain);
}
