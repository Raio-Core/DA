// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Character/DACharacterSubsystem.h"
#include "Character/DACharacterComponent.h"
#include "Character/DACharacterPersistence.h"
#include "DAGameplay.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Market/DAMarketComponent.h"
#include "Misc/DateTime.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Skills/DASkillCatalogSubsystem.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillSettings.h"

UDACharacterSubsystem* UDACharacterSubsystem::GetServer(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDACharacterSubsystem>() : nullptr;
}

bool UDACharacterSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDACharacterSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Registered now rather than at begin play: a listen-server host logs in before the world begins play, and a
	// character that was not read then would look like a player who may create a new one.
	UDAPersistenceSubsystem* Persistence = Collection.InitializeDependency<UDAPersistenceSubsystem>();
	if (!Persistence)
	{
		return;
	}
	TWeakObjectPtr<UDACharacterSubsystem> WeakThis(this);
	Persistence->RegisterWorldSection(DACharacterPersistence::NamesSectionId, DACharacterPersistence::SectionVersion,
		[WeakThis](TArray<uint8>& OutData)
		{
			const UDACharacterSubsystem* Self = WeakThis.Get();
			if (!Self || Self->bNamesUnreadable || Self->Names.GetClaims().IsEmpty())
			{
				return false;
			}
			DACharacterPersistence::WriteNames(Self->Names, OutData);
			return true;
		},
		[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDACharacterSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				OutError = TEXT("character names: the subsystem is gone");
				return false;
			}
			Self->bNamesUnreadable = !DACharacterPersistence::ReadNames(SavedVersion, Data, Self->Names, OutError);
			return !Self->bNamesUnreadable;
		});
	Persistence->RegisterPlayerSection(DACharacterPersistence::PlayerSectionId, DACharacterPersistence::SectionVersion,
		[](const APlayerState& Player, TArray<uint8>& OutData)
		{
			const UDACharacterComponent* Character = Player.FindComponentByClass<UDACharacterComponent>();
			if (!Character || !Character->HasCharacter())
			{
				return false;
			}
			DACharacterPersistence::Write(Character->GetProfile(), OutData);
			return true;
		},
		[WeakThis](APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDACharacterSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				OutError = TEXT("character: the subsystem is gone");
				return false;
			}
			return Self->LoadPlayer(Player, SavedVersion, Data, OutError);
		});
}

bool UDACharacterSubsystem::LoadPlayer(APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	UDACharacterComponent* Character = Player.FindComponentByClass<UDACharacterComponent>();
	if (!Character)
	{
		OutError = TEXT("character: player has no character component");
		return false;
	}
	FDACharacterProfile Loaded;
	if (!DACharacterPersistence::Read(SavedVersion, Data, Loaded, OutError))
	{
		return false;
	}
	Loaded.Look = FDACharacterCreation::CompleteLook(FDACharacterCreation::GetData(), Loaded.Homeland, Loaded.Look);

	// The player file and the name list are written in one checkpoint, so this only repairs hand-edited saves.
	const FString PlayerKey = UDAMarketComponent::MakeTraderId(&Player).Key.ToString();
	if (!bNamesUnreadable && !Names.Claim(Loaded.CharacterName, PlayerKey, /*bSaved*/ true))
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Characters: %s is also claimed by another player; both keep it until an admin renames one."), *Loaded.CharacterName);
	}
	Character->ServerSetProfile(Loaded);
	Player.SetPlayerName(Loaded.CharacterName);
	return true;
}

EDACharacterCreateResult UDACharacterSubsystem::CreateCharacter(APlayerState& Player, const FDACharacterRequest& Request)
{
	UDACharacterComponent* Character = Player.FindComponentByClass<UDACharacterComponent>();
	UDASkillComponent* Skills = Player.FindComponentByClass<UDASkillComponent>();
	const UDASkillCatalogSubsystem* SkillCatalog = UDASkillCatalogSubsystem::Get(this);
	if (!Character || !Skills || !SkillCatalog)
	{
		return EDACharacterCreateResult::NotReady;
	}
	if (Character->HasCharacter())
	{
		return EDACharacterCreateResult::AlreadyCreated;
	}
	// While a save is loading, or failed to load, the player may already have a character we can't see yet.
	if (bNamesUnreadable || !UDAPersistenceSubsystem::IsPlayerReadyToTrade(&Player))
	{
		return EDACharacterCreateResult::NotReady;
	}

	const FDACharacterCreationData& Data = FDACharacterCreation::GetData();
	if (!FDACharacterCreation::IsNameAllowed(Request.CharacterName))
	{
		return EDACharacterCreateResult::BadName;
	}
	const FDAHomelandDef* Homeland = Data.FindHomeland(Request.Homeland);
	if (!Homeland)
	{
		return EDACharacterCreateResult::BadHomeland;
	}
	if (!FDACharacterCreation::IsLookAllowed(Data, Request.Homeland, Request.Look))
	{
		return EDACharacterCreateResult::BadLook;
	}
	const FDATraderId PlayerId = UDAMarketComponent::MakeTraderId(&Player);
	if (FDACharacterCreation::IsNameReserved(Data, Request.CharacterName)
		|| !Names.Claim(Request.CharacterName, PlayerId.Key.ToString(), PlayerId.IsPersistable()))
	{
		return EDACharacterCreateResult::NameTaken;
	}

	FDACharacterProfile Created;
	Created.CharacterId = FGuid::NewGuid();
	Created.CreatedAt = FDateTime::UtcNow().ToUnixTimestamp();
	Created.CharacterName = Request.CharacterName;
	Created.Homeland = Homeland->Id;
	Created.Look = FDACharacterCreation::CompleteLook(Data, Homeland->Id, Request.Look);

	FDASkillSet NewSkills = Skills->GetSkillSet();
	FDACharacterCreation::ApplyHomelandSkills(Data, *Homeland, SkillCatalog->GetCatalog(), UDASkillSettings::Get().Rules, NewSkills);
	Skills->ServerSetSkillSet(NewSkills);

	Character->ServerSetProfile(Created);
	Player.SetPlayerName(Created.CharacterName);
	UE_LOG(LogDAGameplay, Log, TEXT("Characters: %s of %s created (%s)."), *Created.CharacterName, *Homeland->Name, *Created.CharacterId.ToString());
	return EDACharacterCreateResult::Success;
}

bool UDACharacterSubsystem::FilterPlayerName(const APlayerState& Player, bool bIsRename, FString& InOutName) const
{
	const UDACharacterComponent* Character = Player.FindComponentByClass<UDACharacterComponent>();
	if (Character && Character->HasCharacter())
	{
		return false;
	}
	if (Names.IsHeldByOther(InOutName, UDAMarketComponent::MakeTraderId(&Player).Key.ToString()))
	{
		if (bIsRename)
		{
			return false;
		}
		InOutName += FString::Printf(TEXT("#%d"), Player.GetPlayerId());
	}
	return true;
}

void UDACharacterSubsystem::HandlePlayerLeft(const APlayerState& Player, const FDACharacterProfile& Profile)
{
	const FDATraderId PlayerId = UDAMarketComponent::MakeTraderId(&Player);
	if (!PlayerId.IsPersistable())
	{
		Names.Release(Profile.CharacterName, PlayerId.Key.ToString());
	}
}
