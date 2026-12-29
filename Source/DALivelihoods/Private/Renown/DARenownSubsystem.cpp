// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Renown/DARenownSubsystem.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "AbilitySystemComponent.h"
#include "Battles/DABattleSubsystem.h"
#include "DAGameplayTags.h"
#include "DALivelihoodPersistence.h"
#include "DALivelihoods.h"
#include "DANpcSimulationSubsystem.h"
#include "DANpcSocial.h"
#include "DAPlayerState.h"
#include "DAQuestSubsystem.h"
#include "DAQuestTypes.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Infamy/DAInfamyLedger.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Interaction/DAServerInteraction.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Renown/DARenownComponent.h"
#include "Renown/DARenownSettings.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "TimerManager.h"
#include "World/DAWorldNames.h"

#define LOCTEXT_NAMESPACE "DARenown"

namespace DARenownPrivate
{
	void Notify(const APlayerState* Player, const FText& Text, bool bBad)
	{
		const ADAPlayerState* DAPlayer = Cast<ADAPlayerState>(Player);
		if (UDAInteractionComponent* Interaction = DAPlayer ? DAPlayer->GetInteractionComponent() : nullptr)
		{
			Interaction->ServerNotify(Text, bBad);
		}
	}

	FText FactionText(FName Faction)
	{
		return FText::FromString(FDAWorldNames::Get().FactionName(Faction));
	}

	FText FactionTextAtStart(FName Faction)
	{
		return FText::FromString(FDAWorldNames::Get().FactionNameAtStart(Faction));
	}

	/** The simulation's number for this killing, from anyone in Region who knows who did it. 0 = nobody does. */
	int64 FindKillingFact(const FDANpcSimulation& Sim, FName Region, const FDAPersonRef& Killer, const FDAPersonRef& Victim)
	{
		for (const FDANpcRecord& Npc : Sim.GetNpcs())
		{
			if (!Npc.IsAlive() || Npc.HomeRegion != Region)
			{
				continue;
			}
			for (const FDANpcMemory& Memory : Npc.Memories)
			{
				if (Memory.bKnowsActor && Memory.Fact.Kind == EDAFactKind::Killed && Memory.Fact.Actor == Killer && Memory.Fact.Target == Victim)
				{
					return Memory.Fact.FactId;
				}
			}
		}
		return 0;
	}
}

UDARenownSubsystem* UDARenownSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDARenownSubsystem>() : nullptr;
}

bool UDARenownSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

const UDARenownSettings& UDARenownSubsystem::GetSettings() const
{
	return *UDARenownSettings::Get();
}

void UDARenownSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Registered even when renown is off, so switching it off never loses what was saved.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDARenownSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DARenownPersistence::SectionId, DARenownPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDARenownSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DARenownPersistence::Write(Self->Ledger, OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDARenownSubsystem* Self = WeakThis.Get();
				return Self && DARenownPersistence::Read(SavedVersion, Data, Self->Ledger, OutError);
			});
	}

	const UDARenownSettings& Settings = GetSettings();
	if (!Settings.bRenownEnabled)
	{
		return;
	}

	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDARenownSubsystem::HandlePostLogin);
	MurderHandle = ADASimulationNpc::OnMurderedNative.AddUObject(this, &UDARenownSubsystem::HandleMurder);
	if (UDAQuestSubsystem* Quests = InWorld.GetSubsystem<UDAQuestSubsystem>())
	{
		QuestHandle = Quests->OnQuestCompletedNative.AddUObject(this, &UDARenownSubsystem::HandleQuestCompleted);
	}
	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		CrimeHandle = Infamy->OnCrimeCommittedNative.AddUObject(this, &UDARenownSubsystem::HandleCrimeCommitted);
		ReportHandle = Infamy->OnCrimeReportedNative.AddUObject(this, &UDARenownSubsystem::HandleCrimeReported);
		TownCrimeHandle = Infamy->OnTownCrimeNative.AddUObject(this, &UDARenownSubsystem::HandleTownCrime);
		ClaimHandle = Infamy->OnBountyClaimedNative.AddUObject(this, &UDARenownSubsystem::HandleBountyClaimed);
	}

	FTimerManager& Timers = InWorld.GetTimerManager();
	Timers.SetTimer(RefreshTimer, this, &UDARenownSubsystem::RefreshAll, FMath::Max(0.5f, Settings.RefreshSeconds), true);
	Timers.SetTimer(RumourTimer, this, &UDARenownSubsystem::CheckRumours, FMath::Max(1.f, Settings.RumourCheckSeconds), true);

	// Listen-server hosts are already in.
	RefreshAll();
}

void UDARenownSubsystem::Deinitialize()
{
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	ADASimulationNpc::OnMurderedNative.Remove(MurderHandle);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
		World->GetTimerManager().ClearTimer(RumourTimer);
		if (UDAQuestSubsystem* Quests = World->GetSubsystem<UDAQuestSubsystem>())
		{
			Quests->OnQuestCompletedNative.Remove(QuestHandle);
		}
		if (UDAInfamySubsystem* Infamy = World->GetSubsystem<UDAInfamySubsystem>())
		{
			Infamy->OnCrimeCommittedNative.Remove(CrimeHandle);
			Infamy->OnCrimeReportedNative.Remove(ReportHandle);
			Infamy->OnTownCrimeNative.Remove(TownCrimeHandle);
			Infamy->OnBountyClaimedNative.Remove(ClaimHandle);
		}
	}
	Super::Deinitialize();
}

// ---- Reads ----

float UDARenownSubsystem::GetRenown(const APlayerState* Player, FName Faction) const
{
	const UDABattleSubsystem* Battles = UDABattleSubsystem::Get(this);
	return Battles && !Faction.IsNone() ? Battles->GetStanding(Player, Faction) : 0.f;
}

float UDARenownSubsystem::GetMorality(const APlayerState* Player) const
{
	return Ledger.GetMorality(DALivelihoodKeys::PlayerKey(Player));
}

EDARenownAttitude UDARenownSubsystem::GetAttitude(const APlayerState* Player, FName Faction) const
{
	const UDARenownSettings& Settings = GetSettings();
	return Settings.bRenownEnabled ? FDARenownLogic::GetAttitude(GetRenown(Player, Faction), Settings.GetReaction(Faction)) : EDARenownAttitude::Neutral;
}

int32 UDARenownSubsystem::GetShopPercent(const APlayerState* Player, FName Faction) const
{
	const UDARenownSettings& Settings = GetSettings();
	return Settings.bRenownEnabled ? FDARenownLogic::ShopPercent(GetRenown(Player, Faction), Settings.GetReaction(Faction)) : 0;
}

bool UDARenownSubsystem::IsRefusedTrade(const APlayerState* Player, FName Faction) const
{
	return GetSettings().GetReaction(Faction).bMerchantsRefuseHostile && GetAttitude(Player, Faction) == EDARenownAttitude::Hostile;
}

bool UDARenownSubsystem::IsWantedBy(const APlayerState* Player, FName Faction) const
{
	const UDARenownSettings& Settings = GetSettings();
	if (!Player || Faction.IsNone() || !Settings.bRenownEnabled)
	{
		return false;
	}
	if (Settings.GetReaction(Faction).bGuardsAttackHostile && GetAttitude(Player, Faction) == EDARenownAttitude::Hostile)
	{
		return true;
	}
	const UWorld* World = GetWorld();
	const double* Until = WantedUntil.Find(TPair<FName, FName>(DALivelihoodKeys::PlayerKey(Player), Faction));
	if (Until && World && World->GetTimeSeconds() < *Until)
	{
		return true;
	}
	const UDAInfamySubsystem* Infamy = Settings.bGuardsAttackInfamous ? UDAInfamySubsystem::Get(this) : nullptr;
	if (!Infamy)
	{
		return false;
	}
	const EDAInfamyTier Tier = Infamy->GetInfamyTier(Player);
	return Tier != EDAInfamyTier::Clean && Tier >= Settings.GuardsAttackInfamyTier;
}

// ---- Deeds ----

float UDARenownSubsystem::DeedRenown(EDARenownDeed Deed) const
{
	const FDARenownDeedRule* Rule = GetSettings().Deeds.Find(Deed);
	return Rule ? Rule->Renown : 0.f;
}

void UDARenownSubsystem::ApplyMorality(const APlayerState* Player, EDARenownDeed Deed)
{
	const UDARenownSettings& Settings = GetSettings();
	const FDARenownDeedRule* Rule = Settings.bRenownEnabled ? Settings.Deeds.Find(Deed) : nullptr;
	if (Rule)
	{
		Ledger.AddMorality(DALivelihoodKeys::PlayerKey(Player), Rule->Morality);
	}
}

void UDARenownSubsystem::ApplyKnownDeed(const APlayerState* Player, FName Faction, EDARenownDeed Deed, float Share)
{
	if (Player)
	{
		MoveRenown(DALivelihoodKeys::PlayerKey(Player), Player, Faction, DeedRenown(Deed) * Share);
	}
}

void UDARenownSubsystem::MoveRenown(FName PlayerKey, const APlayerState* Online, FName Faction, float Delta)
{
	const UDARenownSettings& Settings = GetSettings();
	UDABattleSubsystem* Battles = UDABattleSubsystem::Get(this);
	if (!Settings.bRenownEnabled || !Battles || PlayerKey.IsNone() || Faction.IsNone() || !FMath::IsFinite(Delta) || Delta == 0.f)
	{
		return;
	}
	const FDARenownReaction& Reaction = Settings.GetReaction(Faction);
	const float Before = Battles->GetLedger().GetStanding(PlayerKey, Faction);
	Battles->GetLedger().AddStanding(PlayerKey, Faction, Delta);
	const float After = Battles->GetLedger().GetStanding(PlayerKey, Faction);
	UE_LOG(LogDALivelihoods, Log, TEXT("Renown: %s with %s %.1f -> %.1f"), *PlayerKey.ToString(), *Faction.ToString(), Before, After);

	const int32 Shown = FMath::RoundToInt32(After) - FMath::RoundToInt32(Before);
	if (!Online || !Settings.bNotifyPlayers || Shown == 0)
	{
		return;
	}
	const FText Who = DARenownPrivate::FactionTextAtStart(Faction);
	const FText Points = FText::AsNumber(FMath::Abs(Shown));
	DARenownPrivate::Notify(Online, FText::Format(Shown > 0 ? LOCTEXT("Up", "Renown up: {0} (+{1}).") : LOCTEXT("Down", "Renown down: {0} (-{1})."), Who, Points), Shown < 0);
	const EDARenownAttitude Now = FDARenownLogic::GetAttitude(After, Reaction);
	if (Now != FDARenownLogic::GetAttitude(Before, Reaction))
	{
		const FText Line = Now == EDARenownAttitude::Friendly ? LOCTEXT("NowFriendly", "{0} now counts you as a friend.")
			: Now == EDARenownAttitude::Hostile ? LOCTEXT("NowHostile", "{0} now counts you as an enemy.")
			: LOCTEXT("NowNeutral", "{0} no longer has strong feelings about you.");
		DARenownPrivate::Notify(Online, FText::Format(Line, Who), Now == EDARenownAttitude::Hostile);
	}
}

void UDARenownSubsystem::MarkWanted(FName PlayerKey, FName Faction)
{
	const float Seconds = GetSettings().TownCrimeWantedSeconds;
	const UWorld* World = GetWorld();
	if (World && Seconds > 0.f && !PlayerKey.IsNone() && !Faction.IsNone())
	{
		WantedUntil.Add(TPair<FName, FName>(PlayerKey, Faction), World->GetTimeSeconds() + Seconds);
	}
}

void UDARenownSubsystem::HandleQuestCompleted(ADAPlayerState& Player, const FDAQuest& Quest, FName GiverFaction)
{
	EDARenownDeed Deed = EDARenownDeed::FinishedEscort; // Every kind that is neither of these walks someone somewhere.
	switch (Quest.Kind)
	{
	case EDAQuestKind::Deliver: Deed = EDARenownDeed::HelpedTownsfolk; break;
	case EDAQuestKind::Hunt:    Deed = EDARenownDeed::HuntedForTown; break;
	default: break;
	}
	ApplyMorality(&Player, Deed);
	ApplyKnownDeed(&Player, GiverFaction, Deed);
}

void UDARenownSubsystem::HandleMurder(const ADAPlayerState& Killer, FDANpcId Victim, const FVector& Location)
{
	// The event is global: only this world's players.
	if (Killer.GetWorld() == GetWorld())
	{
		HandleNpcKilling(Killer, Victim, EDARenownDeed::KilledInnocent, Location);
	}
}

int32 UDARenownSubsystem::CountBelievers(FName Region, int64 KillerPersonId, int64 FactId) const
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning() || KillerPersonId <= 0 || FactId <= 0)
	{
		return 0;
	}
	return FDANpcSocialSystem::CountBelieversOfFact(Sim->GetSimulation(), Region, FDAPersonRef::FromPlayer(KillerPersonId), FactId,
		EDAFactKind::Killed, GetSettings().MinRumourConfidence);
}

void UDARenownSubsystem::HandleNpcKilling(const ADAPlayerState& Killer, FDANpcId Victim, EDARenownDeed Deed, const FVector& Location)
{
	const UDARenownSettings& Settings = GetSettings();
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Record = Sim ? Sim->GetSimulation().FindNpc(Victim) : nullptr;
	const FName Key = DALivelihoodKeys::PlayerKey(&Killer);
	if (!Settings.bRenownEnabled || !Record || Key.IsNone())
	{
		return;
	}
	ApplyMorality(&Killer, Deed);
	const FName Faction = Record->FactionId;
	const FName Region = Record->HomeRegion;
	if (Faction.IsNone())
	{
		return;
	}

	if (Settings.bKillingsNeedWitnesses)
	{
		const FDAPersonRef Person = Sim->GetPlayerPerson(&Killer);
		const int64 FactId = DARenownPrivate::FindKillingFact(Sim->GetSimulation(), Region, Person, FDAPersonRef::FromNpc(Victim));
		if (FactId == 0)
		{
			UE_LOG(LogDALivelihoods, Log, TEXT("Renown: %s killed NPC %lld with nobody to tell of it"), *Key.ToString(), Victim.Value);
			return;
		}
		if (CountBelievers(Region, Person.Id, FactId) < FMath::Max(1, Settings.BelieversNeeded))
		{
			FDAHiddenCrime Crime;
			Crime.Killer = Key;
			Crime.Faction = Faction;
			Crime.Region = Region;
			Crime.Deed = Deed;
			Crime.FactId = FactId;
			Crime.KillerPersonId = Person.Id;
			Crime.SecondsLeft = Settings.HiddenCrimeSeconds;
			Ledger.AddHiddenCrime(Crime, Settings.MaxHiddenCrimes);
			UE_LOG(LogDALivelihoods, Log, TEXT("Renown: %s killed NPC %lld; too few know yet"), *Key.ToString(), Victim.Value);
			return;
		}
	}

	ApplyKnownDeed(&Killer, Faction, Deed);
	const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this);
	const FDALawContext Law = Infamy ? Infamy->GetLawAt(Location) : FDALawContext();
	if (Law.bInTown)
	{
		MarkWanted(Key, Law.Jurisdiction);
	}
}

void UDARenownSubsystem::CheckRumours()
{
	if (Ledger.HiddenCrimes.IsEmpty())
	{
		return;
	}
	const UDARenownSettings& Settings = GetSettings();
	TArray<FDAHiddenCrime> Known;
	Ledger.StepHiddenCrimes(FMath::Max(1.f, Settings.RumourCheckSeconds),
		[this, &Settings](const FDAHiddenCrime& Crime)
		{
			return CountBelievers(Crime.Region, Crime.KillerPersonId, Crime.FactId) >= FMath::Max(1, Settings.BelieversNeeded);
		}, Known);
	for (const FDAHiddenCrime& Crime : Known)
	{
		const APlayerState* Online = FindOnline(Crime.Killer);
		if (Settings.bNotifyPlayers)
		{
			DARenownPrivate::Notify(Online, LOCTEXT("WordGotOut", "Word has got round about a killing of yours."), true);
		}
		MoveRenown(Crime.Killer, Online, Crime.Faction, DeedRenown(Crime.Deed));
	}
}

void UDARenownSubsystem::HandleCrimeCommitted(const FDAPlayerKey& Killer, const FDALawContext& Law, bool bKnown)
{
	const APlayerState* Online = nullptr;
	const FName Key = ToPlayerKey(Killer, &Online);
	ApplyMorality(Online, EDARenownDeed::KilledPlayer);
	if (bKnown)
	{
		MoveRenown(Key, Online, Law.Jurisdiction, DeedRenown(EDARenownDeed::KilledPlayer));
	}
}

void UDARenownSubsystem::HandleCrimeReported(const FDACrimeReportResult& Report)
{
	const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this);
	const float Share = Infamy ? FDAInfamyLedger::GetReportShare(Infamy->GetRules(), Report.Source) : 1.f;
	const APlayerState* Online = nullptr;
	const FName Key = ToPlayerKey(Report.Killer, &Online);
	MoveRenown(Key, Online, Report.Law.Jurisdiction, DeedRenown(EDARenownDeed::KilledPlayer) * Share);
}

void UDARenownSubsystem::HandleTownCrime(const FDAPlayerKey& Killer, const FDALawContext& Law, const FVector& Location)
{
	MarkWanted(ToPlayerKey(Killer), Law.Jurisdiction);
}

void UDARenownSubsystem::HandleBountyClaimed(const FDABountyClaim& Claim, int64 CoinsPaid)
{
	// Only the law's own bounties: a grudge someone paid for is no service to the town.
	const APlayerState* Hunter = nullptr;
	ToPlayerKey(Claim.Hunter, &Hunter);
	const APawn* Pawn = Hunter ? Hunter->GetPawn() : nullptr;
	const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this);
	if (Claim.Bounty.Source != EDABountySource::System || !Pawn || !Infamy)
	{
		return;
	}
	ApplyMorality(Hunter, EDARenownDeed::BroughtDownOutlaw);
	ApplyKnownDeed(Hunter, Infamy->GetLawAt(Pawn->GetActorLocation()).Jurisdiction, EDARenownDeed::BroughtDownOutlaw);
}

// ---- Who is who ----

FName UDARenownSubsystem::ToPlayerKey(const FDAPlayerKey& Key, const APlayerState** OutOnline) const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (GameState && Key.IsValid())
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (PlayerState && FDAPlayerKey::FromPlayerState(PlayerState) == Key)
			{
				if (OutOnline)
				{
					*OutOnline = PlayerState;
				}
				return DALivelihoodKeys::PlayerKey(PlayerState);
			}
		}
	}
	// Both keys spell a lasting online ID the same way; a session key means nothing once its player has left.
	return Key.IsValid() && !Key.ToString().StartsWith(TEXT("Session:")) ? FName(*Key.ToString()) : FName();
}

const APlayerState* UDARenownSubsystem::FindOnline(FName PlayerKey) const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (GameState && !PlayerKey.IsNone())
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (PlayerState && DALivelihoodKeys::PlayerKey(PlayerState) == PlayerKey)
			{
				return PlayerState;
			}
		}
	}
	return nullptr;
}

// ---- Amnesty ----

FName UDARenownSubsystem::FindAmnesty(const APlayerState& Player, int64& OutCoins) const
{
	OutCoins = 0;
	const UDARenownSettings& Settings = GetSettings();
	const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this);
	const APawn* Pawn = Player.GetPawn();
	if (!Settings.bRenownEnabled || !Settings.Amnesty.bEnabled || !Infamy || !Pawn)
	{
		return NAME_None;
	}
	const FDALawContext Law = Infamy->GetLawAt(Pawn->GetActorLocation());
	if (Law.Jurisdiction.IsNone() || (Settings.Amnesty.bOnlyInTown && !Law.bInTown))
	{
		return NAME_None;
	}
	OutCoins = FDARenownLogic::AmnestyCost(GetRenown(&Player, Law.Jurisdiction), Infamy->GetInfamy(&Player), Settings.Amnesty);
	return OutCoins > 0 ? Law.Jurisdiction : FName();
}

bool UDARenownSubsystem::PayAmnesty(ADAPlayerState& Player, int64 MaxCoins)
{
	const UAbilitySystemComponent* ASC = Player.GetAbilitySystemComponent();
	if (!UDAPersistenceSubsystem::IsPlayerReadyToTrade(&Player) || !ASC || ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead))
	{
		return false;
	}
	int64 Coins = 0;
	const FName Faction = FindAmnesty(Player, Coins);
	if (Faction.IsNone())
	{
		DARenownPrivate::Notify(&Player, LOCTEXT("NoAmnesty", "Nobody here will take a fine from you."), true);
		return false;
	}
	if (Coins > MaxCoins)
	{
		DARenownPrivate::Notify(&Player, LOCTEXT("AmnestyDearer", "The fine has gone up. Look at it again."), true);
		return false;
	}
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	FDAEconomyReasonScope Why(DAEconomyReasons::RenownAmends);
	if (!Wallet || !Wallet->RemoveCoins(Coins))
	{
		DARenownPrivate::Notify(&Player, LOCTEXT("AmnestyPoor", "You can't afford the fine."), true);
		return false;
	}
	// A fine paid to the faction leaves the economy.
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->PostCoin(DAEconomyHolders::World, Coins);
	}

	// The coin leaves the world: a fine is a sink, like the bounty mint is a source.
	const UDARenownSettings& Settings = GetSettings();
	const FName Key = DALivelihoodKeys::PlayerKey(&Player);
	const float Before = GetRenown(&Player, Faction);
	const float After = FDARenownLogic::RenownAfterAmnesty(Before, DeedRenown(EDARenownDeed::PaidAmnesty), Settings.GetReaction(Faction), Settings.Amnesty);
	ApplyMorality(&Player, EDARenownDeed::PaidAmnesty);
	MoveRenown(Key, &Player, Faction, After - Before);
	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		Infamy->Pardon(&Player, Settings.Amnesty.InfamyForgivenShare);
	}
	WantedUntil.Remove(TPair<FName, FName>(Key, Faction));
	DARenownPrivate::Notify(&Player, FText::Format(LOCTEXT("AmnestyPaid", "You have paid your fine to {0}."), DARenownPrivate::FactionText(Faction)), false);
	UE_LOG(LogDALivelihoods, Log, TEXT("Renown: %s paid %lld coin to %s for amnesty"), *Key.ToString(), Coins, *Faction.ToString());
	RefreshPlayer(Player);
	return true;
}

// ---- What players see ----

UDARenownComponent* UDARenownSubsystem::EnsureComponent(APlayerState* PlayerState) const
{
	if (!PlayerState)
	{
		return nullptr;
	}
	if (UDARenownComponent* Existing = PlayerState->FindComponentByClass<UDARenownComponent>())
	{
		return Existing;
	}
	UDARenownComponent* Component = NewObject<UDARenownComponent>(PlayerState, TEXT("RenownComponent"));
	Component->SetIsReplicated(true);
	Component->RegisterComponent();
	return Component;
}

void UDARenownSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		EnsureComponent(Controller ? Controller->PlayerState.Get() : nullptr);
	}
}

void UDARenownSubsystem::RefreshAll()
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		if (PlayerState)
		{
			RefreshPlayer(*PlayerState);
		}
	}

	const double Now = World->GetTimeSeconds();
	for (auto It = WantedUntil.CreateIterator(); It; ++It)
	{
		if (Now >= It.Value())
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Greeted.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

void UDARenownSubsystem::RefreshPlayer(APlayerState& Player)
{
	UDARenownComponent* Component = EnsureComponent(&Player);
	UDABattleSubsystem* Battles = UDABattleSubsystem::Get(this);
	if (!Component || !Battles)
	{
		return;
	}
	const UDARenownSettings& Settings = GetSettings();
	const FName Key = DALivelihoodKeys::PlayerKey(&Player);

	FDARenownOwnView View;
	const FDARenownTitle* BestTitle = nullptr;
	FName BestFaction;
	float BestRenown = 0.f;
	bool bAnyBelowZero = false;
	if (const TMap<FName, float>* Standing = Battles->GetLedger().Standing.Find(Key))
	{
		for (const TPair<FName, float>& Pair : *Standing)
		{
			bAnyBelowZero |= Pair.Value < 0.f;
			const FDARenownTitle* Title = FDARenownLogic::PickTitle(Settings.Titles, Pair.Key, Pair.Value);
			const bool bStronger = Title && (!BestTitle || FMath::Abs(Title->Renown) > FMath::Abs(BestTitle->Renown)
				|| (FMath::Abs(Title->Renown) == FMath::Abs(BestTitle->Renown) && FMath::Abs(Pair.Value) > FMath::Abs(BestRenown)));
			if (bStronger)
			{
				BestTitle = Title;
				BestFaction = Pair.Key;
				BestRenown = Pair.Value;
			}
			FDARenownEntry Entry;
			Entry.Faction = Pair.Key;
			Entry.Renown = FMath::RoundToInt32(Pair.Value);
			Entry.Attitude = FDARenownLogic::GetAttitude(Pair.Value, Settings.GetReaction(Pair.Key));
			if (Entry.Renown != 0)
			{
				View.Entries.Add(Entry);
			}
		}
	}
	View.Entries.Sort([](const FDARenownEntry& A, const FDARenownEntry& B)
	{
		return A.Renown != B.Renown ? A.Renown > B.Renown : A.Faction.LexicalLess(B.Faction);
	});
	View.Morality = FMath::RoundToInt32(Ledger.GetMorality(Key));

	// Finding whose land this is walks every settlement, so only for someone with something to forgive.
	const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this);
	if (bAnyBelowZero || (Infamy && Infamy->GetInfamy(&Player) > 0.f))
	{
		View.AmnestyFaction = FindAmnesty(Player, View.AmnestyCoins);
	}

	FText TitleText;
	if (BestTitle)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("Faction"), DARenownPrivate::FactionText(BestFaction));
		TitleText = FText::Format(BestTitle->Title, Args);
	}
	const bool bNewTitle = Component->SetServerState(View, TitleText);
	const bool bGreeted = Greeted.Contains(&Player);
	Greeted.Add(&Player);
	if (bNewTitle && bGreeted && BestTitle && Settings.bNotifyPlayers)
	{
		DARenownPrivate::Notify(&Player, FText::Format(LOCTEXT("NewTitle", "People have a name for you now: {0}."), TitleText), BestTitle->Renown < 0.f);
	}
}

#undef LOCTEXT_NAMESPACE
