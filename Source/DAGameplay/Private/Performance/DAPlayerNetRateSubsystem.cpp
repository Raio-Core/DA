// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Performance/DAPlayerNetRateSubsystem.h"
#include "AbilitySystemComponent.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Performance/DAServerBudgetSettings.h"
#include "Performance/DAServerStats.h"
#include "TimerManager.h"

DECLARE_CYCLE_STAT(TEXT("Player net rate: refresh"), STAT_DAPlayerNetRateRefresh, STATGROUP_DAServer);

bool UDAPlayerNetRateSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// Net mode is not known yet; OnWorldBeginPlay checks authority.
	const UWorld* World = Cast<UWorld>(Outer);
	return Super::ShouldCreateSubsystem(Outer) && World && World->IsGameWorld();
}

void UDAPlayerNetRateSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client || InWorld.GetNetMode() == NM_Standalone)
	{
		return; // Nothing is sent to anyone.
	}
	InWorld.GetTimerManager().SetTimer(RefreshTimer, this, &UDAPlayerNetRateSubsystem::Refresh, 0.5f, true);
}

void UDAPlayerNetRateSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
	}
	Watched.Reset();
	Super::Deinitialize();
}

double UDAPlayerNetRateSubsystem::GetNow() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

int32 UDAPlayerNetRateSubsystem::NumIdle() const
{
	const float Active = FMath::Max(1.f, GetDefault<UDAServerBudgetSettings>()->PlayerStateActiveRate);
	int32 Count = 0;
	for (const FWatchedPlayer& Entry : Watched)
	{
		Count += Entry.AppliedRate > 0.f && Entry.AppliedRate < Active ? 1 : 0;
	}
	return Count;
}

void UDAPlayerNetRateSubsystem::Refresh()
{
	DA_SERVER_SCOPE(STAT_DAPlayerNetRateRefresh, PlayerNetRateRefresh);
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	Watched.RemoveAll([](const FWatchedPlayer& Entry) { return !Entry.PlayerState.IsValid(); });
	for (APlayerState* Candidate : GameState->PlayerArray)
	{
		ADAPlayerState* PlayerState = Cast<ADAPlayerState>(Candidate);
		if (PlayerState && !Watched.ContainsByPredicate([PlayerState](const FWatchedPlayer& Entry) { return Entry.PlayerState.Get() == PlayerState; }))
		{
			Watch(*PlayerState);
		}
	}
	const double Now = GetNow();
	for (FWatchedPlayer& Entry : Watched)
	{
		ApplyRate(Entry, Now, false);
	}
}

void UDAPlayerNetRateSubsystem::Watch(ADAPlayerState& PlayerState)
{
	FWatchedPlayer& Entry = Watched.AddDefaulted_GetRef();
	Entry.PlayerState = &PlayerState;
	Entry.LastActivitySeconds = GetNow();
	ApplyRate(Entry, Entry.LastActivitySeconds, false);

	UAbilitySystemComponent* AbilitySystem = PlayerState.GetAbilitySystemComponent();
	if (!AbilitySystem)
	{
		return;
	}
	// Weak on both ends: the subsystem or the player state can go first, and a dead binding then does nothing.
	TWeakObjectPtr<ADAPlayerState> WeakPlayer(&PlayerState);
	AbilitySystem->AbilityActivatedCallbacks.AddWeakLambda(this, [this, WeakPlayer](UGameplayAbility*)
		{
			NoteActivity(WeakPlayer.Get());
		});
	AbilitySystem->OnActiveGameplayEffectAddedDelegateToSelf.AddWeakLambda(this,
		[this, WeakPlayer](UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle)
		{
			NoteActivity(WeakPlayer.Get());
		});
	AbilitySystem->OnAnyGameplayEffectRemovedDelegate().AddWeakLambda(this, [this, WeakPlayer](const FActiveGameplayEffect&)
		{
			NoteActivity(WeakPlayer.Get());
		});
	TArray<FGameplayAttribute> Attributes;
	AbilitySystem->GetAllAttributes(Attributes);
	for (const FGameplayAttribute& Attribute : Attributes)
	{
		AbilitySystem->GetGameplayAttributeValueChangeDelegate(Attribute).AddWeakLambda(this, [this, WeakPlayer](const FOnAttributeChangeData&)
			{
				NoteActivity(WeakPlayer.Get());
			});
	}
}

void UDAPlayerNetRateSubsystem::NoteActivity(ADAPlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return;
	}
	FWatchedPlayer* Entry = Watched.FindByPredicate([PlayerState](const FWatchedPlayer& Candidate) { return Candidate.PlayerState.Get() == PlayerState; });
	if (!Entry)
	{
		return; // Not seen by Refresh yet: still at the rate it was built with.
	}
	Entry->LastActivitySeconds = GetNow();
	ApplyRate(*Entry, Entry->LastActivitySeconds, true);
}

void UDAPlayerNetRateSubsystem::ApplyRate(FWatchedPlayer& Entry, double Now, bool bSendNow)
{
	ADAPlayerState* PlayerState = Entry.PlayerState.Get();
	if (!PlayerState)
	{
		return;
	}
	const float Rate = GetDefault<UDAServerBudgetSettings>()->GetPlayerStateNetRate(Now - Entry.LastActivitySeconds);
	const bool bWasSlower = Entry.AppliedRate > 0.f && Entry.AppliedRate < Rate;
	if (!FMath::IsNearlyEqual(Entry.AppliedRate, Rate))
	{
		PlayerState->SetNetUpdateFrequency(Rate);
		Entry.AppliedRate = Rate;
	}
	// Waking from idle: send this change now rather than at the end of the slow interval.
	if (bSendNow && bWasSlower)
	{
		PlayerState->ForceNetUpdate();
	}
}
