// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Skills/DASkillComponent.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DARecipeDefinition.h"
#include "Net/UnrealNetwork.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillCatalogSubsystem.h"
#include "Skills/DASkillSettings.h"
#include "TimerManager.h"

namespace DASkillComponentPrivate
{
	/** How often an online player's idle skills are checked for rust. Rust takes days, so this only has to be regular. */
	constexpr float RustCheckSeconds = 600.f;

	int64 NowUnix()
	{
		return FDateTime::UtcNow().ToUnixTimestamp();
	}
}

UDASkillComponent::UDASkillComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UDASkillComponent* UDASkillComponent::FindFor(const AActor* Actor)
{
	if (!Actor)
	{
		return nullptr;
	}
	if (const APawn* Pawn = Cast<APawn>(Actor))
	{
		Actor = Pawn->GetPlayerState();
		if (!Actor)
		{
			return nullptr;
		}
	}
	return Actor->FindComponentByClass<UDASkillComponent>();
}

void UDASkillComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDASkillComponent, Skills, COND_OwnerOnly);
}

void UDASkillComponent::BeginPlay()
{
	Super::BeginPlay();

	// Crafts are learned from on the server, from the inventory's own finished-craft event: the craft timer and the
	// recipe check both ran on the server, so nothing the client says can fake one.
	if (HasServerAuthority())
	{
		if (const ADAPlayerState* PlayerState = Cast<ADAPlayerState>(GetOwner()))
		{
			if (UDAInventoryComponent* Inventory = PlayerState->GetInventoryComponent())
			{
				Inventory->OnCraftFinished.AddDynamic(this, &UDASkillComponent::HandleCraftFinished);
			}
		}
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(RustTimerHandle, this, &UDASkillComponent::ServerApplyRust, DASkillComponentPrivate::RustCheckSeconds, true);
		}
	}
}

void UDASkillComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const ADAPlayerState* PlayerState = Cast<ADAPlayerState>(GetOwner()))
	{
		if (UDAInventoryComponent* Inventory = PlayerState->GetInventoryComponent())
		{
			Inventory->OnCraftFinished.RemoveDynamic(this, &UDASkillComponent::HandleCraftFinished);
		}
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RustTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

const FDASkillCatalog* UDASkillComponent::GetCatalog() const
{
	const UDASkillCatalogSubsystem* Subsystem = UDASkillCatalogSubsystem::Get(this);
	return Subsystem ? &Subsystem->GetCatalog() : nullptr;
}

bool UDASkillComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

float UDASkillComponent::GetEffectiveSkillLevel(FName SkillId) const
{
	const FDASkillCatalog* Catalog = GetCatalog();
	const FDASkillSpec* Spec = Catalog ? Catalog->Find(SkillId) : nullptr;
	return Spec
		? 1.f + FDASkillLogic::EffectFraction(*Spec, UDASkillSettings::Get().Rules, Skills.GetLevel(SkillId)) * static_cast<float>(Spec->MasteryLevel - 1)
		: 1.f;
}

bool UDASkillComponent::MeetsRequirement(const AActor* Actor, FName SkillId, int32 Level)
{
	if (SkillId.IsNone() || Level <= 1)
	{
		return true;
	}
	const UDASkillComponent* Component = FindFor(Actor);
	return Component && Component->GetSkillLevel(SkillId) >= Level;
}

float UDASkillComponent::GetSkillProgress(FName SkillId) const
{
	const FDASkillCatalog* Catalog = GetCatalog();
	const FDASkillSpec* Spec = Catalog ? Catalog->Find(SkillId) : nullptr;
	const FDASkillProgress* Progress = Skills.Find(SkillId);
	return Spec ? FDASkillLogic::ProgressInLevel(*Spec, UDASkillSettings::Get().Rules, Progress ? Progress->Xp : 0) : 0.f;
}

EDASkillLock UDASkillComponent::GetSkillLock(FName SkillId) const
{
	const FDASkillProgress* Progress = Skills.Find(SkillId);
	return Progress ? Progress->Lock : EDASkillLock::Raise;
}

int32 UDASkillComponent::GetTotalSkillPoints() const
{
	const FDASkillCatalog* Catalog = GetCatalog();
	return Catalog ? FDASkillLogic::TotalPoints(Skills, *Catalog) : 0;
}

int32 UDASkillComponent::GetSkillPointCap() const
{
	return UDASkillSettings::Get().Rules.TotalPointCap;
}

float UDASkillComponent::GetMultiplier(EDASkillEffect Effect, TConstArrayView<FName> Activities) const
{
	const FDASkillCatalog* Catalog = GetCatalog();
	return Catalog ? FDASkillLogic::MultiplierForUse(Skills, *Catalog, UDASkillSettings::Get().Rules, Activities, Effect) : 1.f;
}

float UDASkillComponent::GetEffect(EDASkillEffect Effect, TConstArrayView<FName> Activities) const
{
	const FDASkillCatalog* Catalog = GetCatalog();
	return Catalog ? FDASkillLogic::EffectForUse(Skills, *Catalog, UDASkillSettings::Get().Rules, Activities, Effect) : 0.f;
}

TArray<FDASkillGain> UDASkillComponent::ServerRecordUse(TConstArrayView<FName> Activities, float Challenge, float Weight, FName SourceKey)
{
	TArray<FDASkillGain> Gains;
	const UDASkillSettings& Settings = UDASkillSettings::Get();
	const FDASkillCatalog* Catalog = GetCatalog();
	const UWorld* World = GetWorld();
	if (!HasServerAuthority() || !Settings.bSkillGainsEnabled || !Catalog || !World || Activities.IsEmpty())
	{
		return Gains;
	}

	// Rust first, so a use after a long break doesn't wipe out the days before it.
	ServerApplyRust();

	FDASkillUse Use;
	Use.Activities = TArray<FName>(Activities.GetData(), Activities.Num());
	Use.Challenge = Challenge;
	Use.Weight = Weight;
	Use.SourceKey = SourceKey;
	Use.NowSeconds = World->GetTimeSeconds();
	Use.NowUnix = DASkillComponentPrivate::NowUnix();
	Gains = FDASkillLogic::RecordUse(Skills, &Tracker, *Catalog, Settings.Rules, Use);

	// TODO(AntiCheat): UDAAntiCheatSubsystem::ScoreAnomaly (SkillGainRate) with the XP gained here. This is the only
	// place use turns into XP.
	bool bChanged = false;
	for (const FDASkillGain& Gain : Gains)
	{
		bChanged |= Gain.XpGained > 0 || !Gain.LoweredSkills.IsEmpty();
	}
	if (bChanged)
	{
		// Replicates to the owner; on the server the change event fires here.
		OnSkillsChanged.Broadcast();
		NotifyLevelChanges(Gains);
	}
	return Gains;
}

void UDASkillComponent::NotifyLevelChanges(const TArray<FDASkillGain>& Gains)
{
	TArray<FName> Changed;
	for (const FDASkillGain& Gain : Gains)
	{
		if (Gain.NewLevel != Gain.OldLevel)
		{
			Changed.AddUnique(Gain.SkillId);
			UE_LOG(LogDAGameplay, Log, TEXT("%s: %s %d -> %d"), *GetNameSafe(GetOwner()), *Gain.SkillId.ToString(), Gain.OldLevel, Gain.NewLevel);
		}
		for (const FName Lowered : Gain.LoweredSkills)
		{
			Changed.AddUnique(Lowered);
		}
	}
	for (const FName SkillId : Changed)
	{
		NotifyLevel(SkillId);
	}
}

void UDASkillComponent::NotifyLevel(FName SkillId)
{
	const int32 Level = Skills.GetLevel(SkillId);
	OnSkillLevelChanged.Broadcast(SkillId, Level);
	ClientSkillLevelChanged(SkillId, Level);
}

void UDASkillComponent::ServerApplyRust()
{
	const UDASkillSettings& Settings = UDASkillSettings::Get();
	const FDASkillCatalog* Catalog = GetCatalog();
	if (!HasServerAuthority() || !Settings.bSkillGainsEnabled || !Catalog)
	{
		return;
	}
	const TArray<FName> Fallen = FDASkillLogic::ApplyRust(Skills, *Catalog, Settings.Rules, DASkillComponentPrivate::NowUnix());
	if (Fallen.IsEmpty())
	{
		return; // Experience lost inside a level still replicates with the list.
	}
	OnSkillsChanged.Broadcast();
	for (const FName SkillId : Fallen)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("%s: %s rusted to %d"), *GetNameSafe(GetOwner()), *SkillId.ToString(), Skills.GetLevel(SkillId));
		NotifyLevel(SkillId);
	}
}

void UDASkillComponent::ServerSetSkillSet(const FDASkillSet& InSkills)
{
	if (!HasServerAuthority())
	{
		return;
	}
	Skills = InSkills;
	if (const FDASkillCatalog* Catalog = GetCatalog())
	{
		FDASkillLogic::Sanitize(Skills, *Catalog, UDASkillSettings::Get().Rules);
	}
	Tracker = FDASkillGainTracker();
	ServerApplyRust(); // The time since they last logged out.
	OnSkillsChanged.Broadcast();
}

void UDASkillComponent::RequestSetSkillLock(FName SkillId, EDASkillLock Lock)
{
	if (HasServerAuthority())
	{
		ServerSetSkillLock_Implementation(SkillId, Lock);
	}
	else
	{
		ServerSetSkillLock(SkillId, Lock);
	}
}

void UDASkillComponent::ServerSetSkillLock_Implementation(FName SkillId, EDASkillLock Lock)
{
	const UWorld* World = GetWorld();
	const FDASkillCatalog* Catalog = GetCatalog();
	if (!World || !Catalog)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now - LockWindowStart >= 60.0)
	{
		LockWindowStart = Now;
		LockRequestsThisWindow = 0;
	}
	if (++LockRequestsThisWindow > UDASkillSettings::Get().MaxLockRequestsPerMinute)
	{
		return;
	}
	// SetLock refuses unknown skills and out-of-range values, so a hostile client can only change its own locks.
	if (FDASkillLogic::SetLock(Skills, *Catalog, SkillId, Lock))
	{
		OnSkillsChanged.Broadcast();
	}
}

void UDASkillComponent::ClientSkillLevelChanged_Implementation(FName SkillId, int32 NewLevel)
{
	if (HasServerAuthority())
	{
		return; // A listen-server host already heard it.
	}
	OnSkillLevelChanged.Broadcast(SkillId, NewLevel);
}

void UDASkillComponent::OnRep_Skills()
{
	OnSkillsChanged.Broadcast();
}

void UDASkillComponent::HandleCraftFinished(FName RecipeId, EDAInventoryResult Result)
{
	if (!HasServerAuthority() || Result != EDAInventoryResult::Success)
	{
		return;
	}
	const UDAItemCatalogSubsystem* Items = UDAItemCatalogSubsystem::Get(this);
	const UDARecipeDefinition* Recipe = Items ? Items->FindRecipeDefinition(RecipeId) : nullptr;
	if (!Recipe)
	{
		return;
	}
	// Longer crafts are harder and count as more uses. No source key: the fatigue rule already slows grinding one
	// recipe, and making twenty arrows in a row is a normal day for a fletcher.
	const FDASkillRules& Rules = UDASkillSettings::Get().Rules;
	const float Seconds = FMath::Max(0.f, Recipe->CraftSeconds);
	const float Challenge = Seconds * Rules.ChallengePerCraftSecond;
	const float Weight = FMath::Max(1.f, Seconds / FMath::Max(0.1f, Rules.CraftSecondsPerUse));
	const TArray<FName> Activities = DASkillActivities::ForRecipe(*Recipe);
	ServerRecordUse(Activities, Challenge, Weight, NAME_None);
}
