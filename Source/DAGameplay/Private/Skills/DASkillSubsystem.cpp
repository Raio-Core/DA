// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Skills/DASkillSubsystem.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "GameFramework/Pawn.h"
#include "Infamy/DAPowerRating.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillPersistence.h"
#include "Skills/DASkillSettings.h"

UDASkillSubsystem* UDASkillSubsystem::GetServer(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDASkillSubsystem>() : nullptr;
}

bool UDASkillSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDASkillSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Skills ride the player's own file, next to the inventory, so a checkpoint never splits them from it.
	UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (!Persistence)
	{
		return;
	}
	Persistence->RegisterPlayerSection(DASkillPersistence::PlayerSectionId, DASkillPersistence::SectionVersion,
		[](const APlayerState& Player, TArray<uint8>& OutData)
		{
			const UDASkillComponent* Skills = Player.FindComponentByClass<UDASkillComponent>();
			if (!Skills || Skills->GetSkillSet().Skills.IsEmpty())
			{
				return false;
			}
			DASkillPersistence::Write(Skills->GetSkillSet(), OutData);
			return true;
		},
		[](APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDASkillComponent* Skills = Player.FindComponentByClass<UDASkillComponent>();
			if (!Skills)
			{
				OutError = TEXT("skills: player has no skill component");
				return false;
			}
			FDASkillSet Loaded;
			if (!DASkillPersistence::Read(SavedVersion, Data, Loaded, OutError))
			{
				return false;
			}
			Skills->ServerSetSkillSet(Loaded);
			return true;
		});
}

float UDASkillSubsystem::GetTargetChallenge(const AActor* Target) const
{
	if (!Target)
	{
		return -1.f;
	}
	// Players are rated by how well they fight, not how much health they have. Ahead of the provider, which is
	// meant for creatures and NPCs (for example enemy definitions' Level).
	const FDASkillRules& SkillRules = UDASkillSettings::Get().Rules;
	if (SkillRules.bRatePlayerTargetsBySkill)
	{
		const APawn* TargetPawn = Cast<APawn>(Target);
		const ADAPlayerState* TargetPlayer = TargetPawn ? TargetPawn->GetPlayerState<ADAPlayerState>() : nullptr;
		if (TargetPlayer)
		{
			const float PlayerChallenge = FDAPowerRating::PlayerTargetChallenge(*TargetPlayer, SkillRules.PlayerChallengePerGearPoint);
			if (PlayerChallenge >= 0.f)
			{
				return PlayerChallenge;
			}
		}
	}
	if (TargetChallengeProvider)
	{
		return TargetChallengeProvider(*Target);
	}
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Target));
	if (!ASC)
	{
		return -1.f;
	}
	bool bFound = false;
	const float MaxHealth = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxHealthAttribute(), bFound);
	return bFound && MaxHealth > 0.f ? MaxHealth * UDASkillSettings::Get().Rules.ChallengePerTargetHealth : -1.f;
}
