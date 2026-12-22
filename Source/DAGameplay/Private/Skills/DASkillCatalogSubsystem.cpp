// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Skills/DASkillCatalogSubsystem.h"
#include "DAGameplay.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Skills/DASkillDefinition.h"
#include "Skills/DASkillPresets.h"

const UDASkillCatalogSubsystem* UDASkillCatalogSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UDASkillCatalogSubsystem>() : nullptr;
}

void UDASkillCatalogSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadAll();
}

void UDASkillCatalogSubsystem::Deinitialize()
{
	Catalog = FDASkillCatalog();
	LoadedAssets.Reset();
	Super::Deinitialize();
}

void UDASkillCatalogSubsystem::LoadAll()
{
	int32 FromAssets = 0;
	if (UAssetManager::IsInitialized())
	{
		UAssetManager& AssetManager = UAssetManager::Get();
		TArray<FPrimaryAssetId> Ids;
		AssetManager.GetPrimaryAssetIdList(UDASkillDefinition::SkillAssetType, Ids);
		if (!Ids.IsEmpty())
		{
			// Synchronous on purpose, like the item catalog: gains must work on the first server tick.
			const TSharedPtr<FStreamableHandle> Handle = AssetManager.LoadPrimaryAssets(Ids);
			if (Handle.IsValid())
			{
				Handle->WaitUntilComplete();
			}
			for (const FPrimaryAssetId& Id : Ids)
			{
				UDASkillDefinition* Def = Cast<UDASkillDefinition>(AssetManager.GetPrimaryAssetObject(Id));
				if (!Def)
				{
					UE_LOG(LogDAGameplay, Warning, TEXT("Skills: %s did not load."), *Id.ToString());
					continue;
				}
				const FDASkillSpec Spec = Def->MakeSpec();
				if (Catalog.Add(Spec))
				{
					LoadedAssets.Add(Def);
					++FromAssets;
				}
				else
				{
					UE_LOG(LogDAGameplay, Warning, TEXT("Skills: %s ignored: %s"), *Id.ToString(), *FDASkillLogic::Validate(Spec));
				}
			}
		}
	}
	else
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Skills: Asset Manager is not initialized; code presets only."));
	}

	// Real assets win: a preset only fills an ID no asset claimed.
	int32 FromPresets = 0;
	for (const FDASkillSpec& Spec : DASkillPresets::MakeAll())
	{
		if (!Catalog.Contains(Spec.SkillId) && Catalog.Add(Spec))
		{
			++FromPresets;
		}
	}
	UE_LOG(LogDAGameplay, Log, TEXT("Skills: %d from assets, %d code presets."), FromAssets, FromPresets);
}

bool UDASkillCatalogSubsystem::GetSkillSpec(FName SkillId, FDASkillSpec& OutSpec) const
{
	if (const FDASkillSpec* Spec = Catalog.Find(SkillId))
	{
		OutSpec = *Spec;
		return true;
	}
	return false;
}

FText UDASkillCatalogSubsystem::GetSkillName(const UObject* WorldContextObject, FName SkillId)
{
	const UDASkillCatalogSubsystem* Subsystem = Get(WorldContextObject);
	const FDASkillSpec* Spec = Subsystem ? Subsystem->Catalog.Find(SkillId) : nullptr;
	return Spec && !Spec->DisplayName.IsEmpty() ? Spec->DisplayName : FText::FromName(SkillId);
}

TArray<FName> UDASkillCatalogSubsystem::GetAllSkillIds() const
{
	TArray<FName> Ids;
	for (const FDASkillSpec& Spec : Catalog.GetAll())
	{
		Ids.Add(Spec.SkillId);
	}
	return Ids;
}
