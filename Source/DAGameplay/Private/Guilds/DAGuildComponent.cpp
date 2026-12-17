// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guilds/DAGuildComponent.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Territory/DATerritoryVolume.h"

namespace DAGuildComponentPrivate
{
	/** Longer than any valid name, tag or player id; anything past it is refused before it reaches the rules. */
	constexpr int32 MaxClientStringLength = 128;
}

UDAGuildComponent::UDAGuildComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAGuildComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Everyone: enough for a nameplate.
	DOREPLIFETIME(UDAGuildComponent, GuildId);
	DOREPLIFETIME(UDAGuildComponent, GuildName);
	DOREPLIFETIME(UDAGuildComponent, GuildTag);
	DOREPLIFETIME(UDAGuildComponent, Rank);
	// Owner only: the roster, their invites and the treasury.
	DOREPLIFETIME_CONDITION(UDAGuildComponent, Members, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAGuildComponent, Invites, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAGuildComponent, Treasury, COND_OwnerOnly);
}

void UDAGuildComponent::SetServerState(const FDAGuildId& InGuildId, const FString& InName, const FString& InTag, EDAGuildRank InRank,
	const TArray<FDAGuildMemberView>& InMembers, const TArray<FDAGuildInviteView>& InInvites, int64 InTreasury)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	const bool bPublicChanged = GuildId != InGuildId.Value || GuildName != InName || GuildTag != InTag || Rank != InRank;
	const bool bOwnerChanged = Members != InMembers || Invites != InInvites || Treasury != InTreasury;
	if (!bPublicChanged && !bOwnerChanged)
	{
		return;
	}
	GuildId = InGuildId.Value;
	GuildName = InName;
	GuildTag = InTag;
	Rank = InRank;
	Members = InMembers;
	Invites = InInvites;
	Treasury = InTreasury;
	// Listen servers get no OnRep.
	OnGuildViewChanged.Broadcast();
}

void UDAGuildComponent::OnRep_Public()
{
	OnGuildViewChanged.Broadcast();
}

void UDAGuildComponent::OnRep_OwnerView()
{
	OnGuildViewChanged.Broadcast();
}

// ---- Requests ----

void UDAGuildComponent::RequestCreateGuild(const FString& Name, const FString& Tag) { ServerCreateGuild(Name, Tag); }
void UDAGuildComponent::RequestInvite(APlayerState* Target) { ServerInvite(Target); }
void UDAGuildComponent::RequestRespondToInvite(int64 InGuildId, bool bAccept) { ServerRespondToInvite(InGuildId, bAccept); }
void UDAGuildComponent::RequestLeave() { ServerLeave(); }
void UDAGuildComponent::RequestKick(const FString& MemberKey) { ServerKick(MemberKey); }
void UDAGuildComponent::RequestSetRank(const FString& MemberKey, EDAGuildRank NewRank) { ServerSetRank(MemberKey, NewRank); }
void UDAGuildComponent::RequestTransferLeadership(const FString& MemberKey) { ServerTransferLeadership(MemberKey); }
void UDAGuildComponent::RequestDisband() { ServerDisband(); }
void UDAGuildComponent::RequestDeposit(int64 Coins) { ServerDeposit(Coins); }
void UDAGuildComponent::RequestWithdraw(int64 Coins) { ServerWithdraw(Coins); }
void UDAGuildComponent::RequestClaimTerritory(ADATerritoryVolume* Territory) { ServerClaimTerritory(Territory); }
void UDAGuildComponent::RequestReleaseTerritory(ADATerritoryVolume* Territory) { ServerReleaseTerritory(Territory); }
void UDAGuildComponent::RequestDeclareSiege(ADATerritoryVolume* Territory) { ServerDeclareSiege(Territory); }
void UDAGuildComponent::RequestSetSiegeWindow(ADATerritoryVolume* Territory, int32 HourOfWeek) { ServerSetSiegeWindow(Territory, HourOfWeek); }

// ---- Server side of the requests ----

bool UDAGuildComponent::PassRateLimit()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (LastRequestTime >= 0.0 && Now - LastRequestTime < MinSecondsBetweenRequests)
	{
		return false;
	}
	LastRequestTime = Now;
	return true;
}

void UDAGuildComponent::ReplyGuild(EDAGuildAction Action, EDAGuildResult Result)
{
	if (Result != EDAGuildResult::Ok)
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("%s: guild %s refused (%s)"), *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(Action),
			*UEnum::GetValueAsString(Result));
	}
	ClientGuildResult(Action, Result);
}

void UDAGuildComponent::ReplyTerritory(EDATerritoryAction Action, EDATerritoryResult Result)
{
	if (Result != EDATerritoryResult::Ok)
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("%s: territory %s refused (%s)"), *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(Action),
			*UEnum::GetValueAsString(Result));
	}
	ClientTerritoryResult(Action, Result);
}

// Every handler: rate limit, find the subsystem and the owning player state, then let the subsystem decide.
#define DA_GUILD_PRELUDE(Action) \
	if (!PassRateLimit()) { ReplyGuild(Action, EDAGuildResult::RateLimited); return; } \
	UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this); \
	ADAPlayerState* Self = Cast<ADAPlayerState>(GetOwner()); \
	if (!Guilds || !Self) { ReplyGuild(Action, EDAGuildResult::ServerError); return; }

#define DA_TERRITORY_PRELUDE(Action) \
	if (!PassRateLimit()) { ReplyTerritory(Action, EDATerritoryResult::RateLimited); return; } \
	UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this); \
	ADAPlayerState* Self = Cast<ADAPlayerState>(GetOwner()); \
	if (!Guilds || !Self) { ReplyTerritory(Action, EDATerritoryResult::ServerError); return; }

void UDAGuildComponent::ServerCreateGuild_Implementation(const FString& Name, const FString& Tag)
{
	DA_GUILD_PRELUDE(EDAGuildAction::Create);
	if (Name.Len() > DAGuildComponentPrivate::MaxClientStringLength || Tag.Len() > DAGuildComponentPrivate::MaxClientStringLength)
	{
		ReplyGuild(EDAGuildAction::Create, EDAGuildResult::NameInvalid);
		return;
	}
	ReplyGuild(EDAGuildAction::Create, Guilds->CreateGuild(Self, Name, Tag));
}

void UDAGuildComponent::ServerInvite_Implementation(APlayerState* Target)
{
	DA_GUILD_PRELUDE(EDAGuildAction::Invite);
	// A made-up or stale reference arrives as null.
	ReplyGuild(EDAGuildAction::Invite, Guilds->Invite(Self, Cast<ADAPlayerState>(Target)));
}

void UDAGuildComponent::ServerRespondToInvite_Implementation(int64 InGuildId, bool bAccept)
{
	DA_GUILD_PRELUDE(EDAGuildAction::RespondToInvite);
	ReplyGuild(EDAGuildAction::RespondToInvite, Guilds->RespondToInvite(Self, FDAGuildId(InGuildId), bAccept));
}

void UDAGuildComponent::ServerLeave_Implementation()
{
	DA_GUILD_PRELUDE(EDAGuildAction::Leave);
	ReplyGuild(EDAGuildAction::Leave, Guilds->Leave(Self));
}

void UDAGuildComponent::ServerKick_Implementation(const FString& MemberKey)
{
	DA_GUILD_PRELUDE(EDAGuildAction::Kick);
	if (MemberKey.IsEmpty() || MemberKey.Len() > DAGuildComponentPrivate::MaxClientStringLength)
	{
		ReplyGuild(EDAGuildAction::Kick, EDAGuildResult::InvalidPlayer);
		return;
	}
	ReplyGuild(EDAGuildAction::Kick, Guilds->Kick(Self, FDAPlayerKey(MemberKey)));
}

void UDAGuildComponent::ServerSetRank_Implementation(const FString& MemberKey, EDAGuildRank NewRank)
{
	DA_GUILD_PRELUDE(EDAGuildAction::SetRank);
	if (MemberKey.IsEmpty() || MemberKey.Len() > DAGuildComponentPrivate::MaxClientStringLength)
	{
		ReplyGuild(EDAGuildAction::SetRank, EDAGuildResult::InvalidPlayer);
		return;
	}
	ReplyGuild(EDAGuildAction::SetRank, Guilds->SetRank(Self, FDAPlayerKey(MemberKey), NewRank));
}

void UDAGuildComponent::ServerTransferLeadership_Implementation(const FString& MemberKey)
{
	DA_GUILD_PRELUDE(EDAGuildAction::TransferLeadership);
	if (MemberKey.IsEmpty() || MemberKey.Len() > DAGuildComponentPrivate::MaxClientStringLength)
	{
		ReplyGuild(EDAGuildAction::TransferLeadership, EDAGuildResult::InvalidPlayer);
		return;
	}
	ReplyGuild(EDAGuildAction::TransferLeadership, Guilds->TransferLeadership(Self, FDAPlayerKey(MemberKey)));
}

void UDAGuildComponent::ServerDisband_Implementation()
{
	DA_GUILD_PRELUDE(EDAGuildAction::Disband);
	ReplyGuild(EDAGuildAction::Disband, Guilds->Disband(Self));
}

void UDAGuildComponent::ServerDeposit_Implementation(int64 Coins)
{
	DA_GUILD_PRELUDE(EDAGuildAction::Deposit);
	ReplyGuild(EDAGuildAction::Deposit, Guilds->Deposit(Self, Coins));
}

void UDAGuildComponent::ServerWithdraw_Implementation(int64 Coins)
{
	DA_GUILD_PRELUDE(EDAGuildAction::Withdraw);
	ReplyGuild(EDAGuildAction::Withdraw, Guilds->Withdraw(Self, Coins));
}

void UDAGuildComponent::ServerClaimTerritory_Implementation(ADATerritoryVolume* Territory)
{
	DA_TERRITORY_PRELUDE(EDATerritoryAction::Claim);
	ReplyTerritory(EDATerritoryAction::Claim, Guilds->ClaimTerritory(Self, Territory));
}

void UDAGuildComponent::ServerReleaseTerritory_Implementation(ADATerritoryVolume* Territory)
{
	DA_TERRITORY_PRELUDE(EDATerritoryAction::Release);
	ReplyTerritory(EDATerritoryAction::Release, Guilds->ReleaseTerritory(Self, Territory));
}

void UDAGuildComponent::ServerDeclareSiege_Implementation(ADATerritoryVolume* Territory)
{
	DA_TERRITORY_PRELUDE(EDATerritoryAction::DeclareSiege);
	ReplyTerritory(EDATerritoryAction::DeclareSiege, Guilds->DeclareSiege(Self, Territory));
}

void UDAGuildComponent::ServerSetSiegeWindow_Implementation(ADATerritoryVolume* Territory, int32 HourOfWeek)
{
	DA_TERRITORY_PRELUDE(EDATerritoryAction::SetSiegeWindow);
	ReplyTerritory(EDATerritoryAction::SetSiegeWindow, Guilds->SetSiegeWindow(Self, Territory, HourOfWeek));
}

#undef DA_GUILD_PRELUDE
#undef DA_TERRITORY_PRELUDE

void UDAGuildComponent::ClientGuildResult_Implementation(EDAGuildAction Action, EDAGuildResult Result)
{
	OnGuildResult.Broadcast(Action, Result);
}

void UDAGuildComponent::ClientTerritoryResult_Implementation(EDATerritoryAction Action, EDATerritoryResult Result)
{
	OnTerritoryResult.Broadcast(Action, Result);
}
