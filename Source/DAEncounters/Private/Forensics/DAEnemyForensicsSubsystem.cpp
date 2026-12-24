// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DAEnemyForensicsSubsystem.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Engine/World.h"
#include "Forensics/DADeathSiteSubsystem.h"
#include "Forensics/DAForensicsTypes.h"

bool UDAEnemyForensicsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAEnemyForensicsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UDADeathSiteSubsystem* Sites = Collection.InitializeDependency<UDADeathSiteSubsystem>();
	if (!Sites)
	{
		return;
	}
	DescriberHandle = Sites->AddKillerDescriber([](const AActor& Killer, FDADeathRecord& InOutRecord)
	{
		const ADAEnemyCharacter* Enemy = Cast<ADAEnemyCharacter>(&Killer);
		const UDAEnemyDefinition* Definition = Enemy ? Enemy->GetDefinition() : nullptr;
		if (!Definition)
		{
			return false;
		}
		DescribeEnemy(*Definition, InOutRecord);
		return true;
	});
}

void UDAEnemyForensicsSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		if (UDADeathSiteSubsystem* Sites = World->GetSubsystem<UDADeathSiteSubsystem>())
		{
			Sites->RemoveKillerDescriber(DescriberHandle);
		}
	}
	DescriberHandle = 0;
	Super::Deinitialize();
}

void UDAEnemyForensicsSubsystem::DescribeEnemy(const UDAEnemyDefinition& Definition, FDADeathRecord& InOutRecord)
{
	InOutRecord.Cause = EDAForensicCause::Violence;
	InOutRecord.bRootrotTouched = InOutRecord.bRootrotTouched || Definition.bRootrotTouched;
	if (Definition.IsAnimal())
	{
		InOutRecord.Wound = EDAForensicWound::Beast;
		InOutRecord.TrackMaker = EDAForensicTrackMaker::Beast;
	}
	else if (Definition.Faction == FName(TEXT("Bandits")) || !Definition.OriginFaction.IsNone())
	{
		InOutRecord.Wound = EDAForensicWound::Weapons;
		InOutRecord.TrackMaker = EDAForensicTrackMaker::Person;
	}
	else
	{
		InOutRecord.Wound = EDAForensicWound::Monster;
		InOutRecord.TrackMaker = EDAForensicTrackMaker::Unknown;
	}
}
