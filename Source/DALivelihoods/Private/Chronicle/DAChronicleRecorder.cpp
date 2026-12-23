// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Chronicle/DAChronicleRecorder.h"

#include "Boss/DABossDefinition.h"
#include "Chronicle/DAChronicleSettings.h"
#include "DALivelihoods.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Settlements/DASettlement.h"
#include "Territory/DATerritoryVolume.h"
#include "World/DAChronicleSubsystem.h"

bool UDAChronicleRecorder::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAChronicleRecorder::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}
	KilledHandle = ADAEnemyCharacter::OnEnemyKilledNative.AddUObject(this, &UDAChronicleRecorder::HandleEnemyKilled);
	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		BountyHandle = Infamy->OnBountyClaimedNative.AddUObject(this, &UDAChronicleRecorder::HandleBountyClaimed);
	}
	if (UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
	{
		TerritoryHandle = Guilds->OnTerritoryEventNative.AddUObject(this, &UDAChronicleRecorder::HandleTerritoryEvent);
	}
}

void UDAChronicleRecorder::Deinitialize()
{
	ADAEnemyCharacter::OnEnemyKilledNative.Remove(KilledHandle);
	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		Infamy->OnBountyClaimedNative.Remove(BountyHandle);
	}
	if (UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
	{
		Guilds->OnTerritoryEventNative.Remove(TerritoryHandle);
	}
	Super::Deinitialize();
}

void UDAChronicleRecorder::HandleEnemyKilled(const FDAEnemyKillEvent& Event)
{
	const FDAChronicleRules& Rules = GetDefault<UDAChronicleSettings>()->Rules;
	const ADAEnemyCharacter* Enemy = Event.Enemy.Get();
	// The kill delegate is static: with several worlds in one process (PIE), take only our own.
	if (!Rules.bRecordBossKills || !Enemy || Enemy->GetWorld() != GetWorld())
	{
		return;
	}
	const UDAEnemyDefinition* Definition = DAEnemyPresets::FindDefinition(Event.EnemyId);
	if (!Definition || !Definition->IsA<UDABossDefinition>())
	{
		return;
	}

	// The killing blow leads the story; if an NPC or a fall landed it, the first player who helped does.
	const ADAPlayerState* Lead = Event.Killer.Get();
	int32 NumPlayers = 0;
	for (const TWeakObjectPtr<ADAPlayerState>& Weak : Event.Participants)
	{
		if (const ADAPlayerState* Player = Weak.Get())
		{
			++NumPlayers;
			Lead = Lead ? Lead : Player;
		}
	}
	if (!Lead)
	{
		return;
	}

	FDAChronicleFeat Feat;
	Feat.Kind = EDAChronicleKind::BossSlain;
	Feat.Actor = FDAChronicleRules::DescribeParty(Lead->GetPlayerName(), NumPlayers - 1);
	Feat.Subject = Definition->DisplayName.IsEmpty() ? Event.EnemyId.ToString() : Definition->DisplayName.ToString();
	Write(Feat, Event.Region, &Event.Location);
}

void UDAChronicleRecorder::HandleBountyClaimed(const FDABountyClaim& Claim, int64 TotalCoinsPaid)
{
	if (!GetDefault<UDAChronicleSettings>()->Rules.bRecordBountyClaims)
	{
		return;
	}
	// Both were in the fight that settled this. If one is gone already there is no name to tell the story with.
	const ADAPlayerState* Hunter = FindPlayer(Claim.Hunter);
	const ADAPlayerState* Target = FindPlayer(Claim.Bounty.Target);
	if (!Hunter || !Target)
	{
		return;
	}

	FDAChronicleFeat Feat;
	Feat.Kind = EDAChronicleKind::BountyClaimed;
	Feat.Actor = Hunter->GetPlayerName();
	Feat.Subject = Target->GetPlayerName();
	const APawn* Pawn = Hunter->GetPawn() ? Hunter->GetPawn() : Target->GetPawn();
	const FVector Location = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	Write(Feat, NAME_None, Pawn ? &Location : nullptr);
}

void UDAChronicleRecorder::HandleTerritoryEvent(const FDATerritoryEvent& Event)
{
	const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this);
	const FDAGuild* Guild = Guilds ? Guilds->GetRoster().FindGuild(Event.Guild) : nullptr;
	if (!Guild)
	{
		return;
	}
	const FDAGuild* Other = Guilds->GetRoster().FindGuild(Event.OtherGuild);

	const ADATerritoryVolume* Volume = nullptr;
	for (TActorIterator<ADATerritoryVolume> It(GetWorld()); It; ++It)
	{
		if (It->GetTerritoryId() == Event.TerritoryId)
		{
			Volume = *It;
			break;
		}
	}
	FString Keep = Event.TerritoryId.ToString();
	if (Volume && Volume->Definition && !Volume->Definition->Data.DisplayName.IsEmpty())
	{
		Keep = Volume->Definition->Data.DisplayName.ToString();
	}

	FDAChronicleFeat Feat;
	if (GetDefault<UDAChronicleSettings>()->Rules.FeatForTerritoryEvent(Event.Type, Guild->Name, Other ? Other->Name : FString(), Keep, Feat))
	{
		const FVector Location = Volume ? Volume->GetActorLocation() : FVector::ZeroVector;
		Write(Feat, NAME_None, Volume ? &Location : nullptr);
	}
}

void UDAChronicleRecorder::Write(const FDAChronicleFeat& Feat, FName Region, const FVector* Location)
{
	const FDAChronicleRules& Rules = GetDefault<UDAChronicleSettings>()->Rules;
	UDAChronicleSubsystem* Chronicle = UDAChronicleSubsystem::GetServer(this);
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Rules.bEnabled || !Chronicle || Rules.IsRepeat(Feat, Sim ? Sim->GetSimTimeSeconds() : 0.0, Chronicle->GetLog().GetEntries()))
	{
		return;
	}

	const ADASettlement* Settlement = Region.IsNone() ? nullptr : ADASettlement::FindByRegion(this, Region);
	if (!Settlement && Location)
	{
		Settlement = ADASettlement::FindNearest(this, *Location);
	}
	if (Region.IsNone() && Settlement)
	{
		Region = Settlement->GetRegion();
	}
	const int64 Id = Chronicle->RecordFeat(Feat.Kind, Feat.Actor, Feat.Subject, Region, Settlement ? Settlement->GetFactionId() : NAME_None,
		Rules.MilestoneKinds.Contains(Feat.Kind));
	UE_LOG(LogDALivelihoods, Verbose, TEXT("Chronicle #%lld: %s / %s at %s"), Id, *Feat.Actor, *Feat.Subject, *Region.ToString());
}

const ADAPlayerState* UDAChronicleRecorder::FindPlayer(const FDAPlayerKey& Key) const
{
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!GameState || !Key.IsValid())
	{
		return nullptr;
	}
	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		const ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
		if (Player && FDAPlayerKey::FromPlayerState(Player) == Key)
		{
			return Player;
		}
	}
	return nullptr;
}
