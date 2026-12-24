// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAInfamySubsystem.h"
#include "AbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "GameplayEffect.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletBountyBank.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Infamy/DAInfamyComponent.h"
#include "Infamy/DAPowerRating.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Persistence/DAInfamyPersistence.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAInfamySubsystemPrivate
{
	const TCHAR* BlockToString(EDABountyClaimBlock Block)
	{
		switch (Block)
		{
		case EDABountyClaimBlock::None: return TEXT("None");
		case EDABountyClaimBlock::NoHunter: return TEXT("NoHunter");
		case EDABountyClaimBlock::HunterIsTarget: return TEXT("HunterIsTarget");
		case EDABountyClaimBlock::HunterIsFunder: return TEXT("HunterIsFunder");
		case EDABountyClaimBlock::Associated: return TEXT("Associated");
		case EDABountyClaimBlock::RepeatKills: return TEXT("RepeatKills");
		case EDABountyClaimBlock::ClaimCooldown: return TEXT("ClaimCooldown");
		default: return TEXT("Unknown");
		}
	}

	const TCHAR* ReportSourceToString(EDACrimeReportSource Source)
	{
		switch (Source)
		{
		case EDACrimeReportSource::Witnessed: return TEXT("witnesses");
		case EDACrimeReportSource::Rumour: return TEXT("rumour");
		case EDACrimeReportSource::Victim: return TEXT("the victim's report");
		case EDACrimeReportSource::Discovered: return TEXT("the remains being found");
		default: return TEXT("unknown");
		}
	}
}

UDAInfamySubsystem* UDAInfamySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAInfamySubsystem>() : nullptr;
}

bool UDAInfamySubsystem::ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		OutError = TEXT("no world");
		return false;
	}
	FDAInfamyLedger LoadedLedger;
	FDABountyPayouts LoadedPayouts;
	if (!DAInfamyPersistence::Read(SavedVersion, Data, World->GetTimeSeconds(), LoadedLedger, LoadedPayouts, OutError))
	{
		return false;
	}
	// Normally nothing has happened yet when the save arrives. If something did (a late load), keep every coin the
	// live state holds: owed payments carry over, and live player bounties are refunded to their funders.
	LoadedPayouts.Owed.Append(Payouts.Owed);
	for (const FDABounty& Live : Ledger.Board.Bounties)
	{
		if (Live.EscrowedCoins > 0 && Live.Funder.IsValid())
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Infamy: bounty %lld posted before the save loaded; refunding %lld coins to %s"),
				Live.BountyId, Live.EscrowedCoins, *Live.Funder.ToString());
			FDAOwedBountyPayment& Refund = LoadedPayouts.Owed.AddDefaulted_GetRef();
			Refund.Player = Live.Funder;
			Refund.Amount = Live.EscrowedCoins;
			Refund.Reason = EDABountyCoinReason::PlayerBountyRefund;
		}
	}
	Ledger = MoveTemp(LoadedLedger);
	Payouts = MoveTemp(LoadedPayouts);
	UE_LOG(LogDAGameplay, Log, TEXT("Infamy: restored %d records, %d bounties and %d owed payments (%lld coins held)"), Ledger.Records.Num(),
		Ledger.Board.Bounties.Num(), Payouts.Owed.Num(), DAInfamyPersistence::CoinsHeld(Ledger, Payouts));
	Payouts.PayOwed(CoinBank.Get());
	return true;
}

bool UDAInfamySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAInfamySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UDAZoneRiskSubsystem>();
	Super::Initialize(Collection);

	Rules = FDAInfamyRules();
	if (!RulesAsset.IsNull())
	{
		if (const UDAInfamyRulesAsset* Loaded = RulesAsset.LoadSynchronous())
		{
			Rules = Loaded->Rules;
		}
		else
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Infamy: RulesAsset %s did not load; using built-in rules"), *RulesAsset.ToString());
		}
	}
	FString Error;
	if (!Rules.Validate(Error))
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Infamy: rules are invalid (%s); using built-in rules"), *Error);
		Rules = FDAInfamyRules();
	}

	// Bounty coins move through connected players' wallets. Without this, rewards stay owed and unpaid.
	if (IsServerWorld() && !CoinBank)
	{
		CoinBank = MakeShared<FDAWalletBountyBank>(GetWorld());
	}

	Season = FDAPvPSeasonModifiers();
	if (!SeasonRule.IsNull())
	{
		const UDAPvPSeasonRule* LoadedSeason = SeasonRule.LoadSynchronous();
		if (LoadedSeason)
		{
			Season = LoadedSeason->Modifiers;
		}
		else
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Infamy: SeasonRule %s did not load; no season modifiers"), *SeasonRule.ToString());
		}
	}
}

bool UDAInfamySubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UDAInfamySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}

	if (UDAZoneRiskSubsystem* Zone = UDAZoneRiskSubsystem::Get(this))
	{
		DeathHandle = Zone->OnPlayerDiedNative.AddUObject(this, &UDAInfamySubsystem::HandlePlayerDied);
		if (bInstallGearScorePowerRating)
		{
			// Gear plus combat skill (Rules.PowerRating), read at the moment of death, before anything drops. Reads the
			// rules each time, so a rules change applies to the next death.
			TWeakObjectPtr<UDAInfamySubsystem> WeakSelf(this);
			Zone->SetPowerRatingProvider([WeakSelf](const ADAPlayerState& PlayerState) -> float
			{
				const UDAInfamySubsystem* RatingSource = WeakSelf.Get();
				return FDAPowerRating::RatePlayer(PlayerState, RatingSource ? RatingSource->Rules.PowerRating : FDAPowerRatingRules());
			});
		}
	}
	else
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Infamy: no zone risk subsystem, so no deaths will be seen"));
	}
	DamageHandle = UDAAttributeSet::OnAnyDamageTakenNative.AddUObject(this, &UDAInfamySubsystem::HandleDamageTaken);

	// Infamy, the bounty board (escrow is real coin) and owed payments go into the world checkpoint, next to the
	// wallets they came from. Registered even if saving is off, so a server that turns saving on later finds it.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAInfamySubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAInfamyPersistence::SectionId, DAInfamyPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAInfamySubsystem* Self = WeakThis.Get();
				const UWorld* World = Self ? Self->GetWorld() : nullptr;
				if (!World)
				{
					return false;
				}
				DAInfamyPersistence::Write(Self->Ledger, Self->Payouts, World->GetTimeSeconds(), OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAInfamySubsystem* Self = WeakThis.Get();
				return Self && Self->ImportSaved(SavedVersion, Data, OutError);
			});
	}

	LastTickTime = InWorld.GetTimeSeconds();
	LastRumourCheckTime = LastTickTime;
	InWorld.GetTimerManager().SetTimer(TickHandle, this, &UDAInfamySubsystem::TickInfamy, FMath::Max(0.5f, TickIntervalSeconds), true);

	UE_LOG(LogDAGameplay, Log, TEXT("Infamy: active, season '%s'"), *Season.SeasonId.ToString());
}

void UDAInfamySubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickHandle);
		if (UDAZoneRiskSubsystem* Zone = World->GetSubsystem<UDAZoneRiskSubsystem>())
		{
			Zone->OnPlayerDiedNative.Remove(DeathHandle);
		}
	}
	DeathHandle.Reset();
	UDAAttributeSet::OnAnyDamageTakenNative.Remove(DamageHandle);
	DamageHandle.Reset();
	CoinBank.Reset();
	AssociationProvider = nullptr;
	ExtraAssociationProviders.Reset();
	SanctionedKillProvider = nullptr;
	LawLocationProvider = nullptr;
	WitnessProvider = nullptr;
	RumourProvider = nullptr;
	OnCrimeCommittedNative.Clear();
	OnCrimeReportedNative.Clear();
	OnTownCrimeNative.Clear();
	Hindrances.Reset();
	OnBountyClaimedNative.Clear();
	OnBountyPostedNative.Clear();
	OnInfamyTierChangedNative.Clear();
	Super::Deinitialize();
}

// ---- Reads ----

float UDAInfamySubsystem::GetInfamy(const APlayerState* Player) const
{
	return Ledger.GetInfamy(FDAPlayerKey::FromPlayerState(Player));
}

EDAInfamyTier UDAInfamySubsystem::GetInfamyTier(const APlayerState* Player) const
{
	return Ledger.GetTier(FDAPlayerKey::FromPlayerState(Player), Rules);
}

TArray<FDABounty> UDAInfamySubsystem::GetBountiesOn(const APlayerState* Player) const
{
	return Ledger.Board.GetBountiesOn(FDAPlayerKey::FromPlayerState(Player));
}

int64 UDAInfamySubsystem::GetOwedCoins(const FDAPlayerKey& Player) const
{
	return Payouts.GetOwedCoins(Player);
}

// ---- Changes ----

void UDAInfamySubsystem::SetSeasonRule(const UDAPvPSeasonRule* NewRule)
{
	if (!IsServerWorld())
	{
		return;
	}
	Season = NewRule ? NewRule->Modifiers : FDAPvPSeasonModifiers();
	UE_LOG(LogDAGameplay, Log, TEXT("Infamy: season rule is now '%s'"), *Season.SeasonId.ToString());
}

void UDAInfamySubsystem::SetExtraAssociationProvider(FName Source, FDAPlayerAssociationQuery InProvider)
{
	if (InProvider)
	{
		ExtraAssociationProviders.Add(Source, MoveTemp(InProvider));
	}
	else
	{
		ExtraAssociationProviders.Remove(Source);
	}
}

FDAPlayerAssociationQuery UDAInfamySubsystem::MakeAssociationQuery() const
{
	if (ExtraAssociationProviders.Num() == 0)
	{
		return AssociationProvider;
	}
	// Copies, so the query stays valid for the whole kill even if a source is swapped while it runs.
	return [Main = AssociationProvider, Extras = ExtraAssociationProviders](const FDAPlayerKey& A, const FDAPlayerKey& B)
	{
		if (Main && Main(A, B))
		{
			return true;
		}
		for (const auto& Extra : Extras)
		{
			if (Extra.Value && Extra.Value(A, B))
			{
				return true;
			}
		}
		return false;
	};
}

void UDAInfamySubsystem::SetCoinBank(TSharedPtr<IDABountyCoinBank> InBank)
{
	CoinBank = MoveTemp(InBank);
	Payouts.PayOwed(CoinBank.Get());
}

EDAPostBountyResult UDAInfamySubsystem::PostPlayerBounty(ADAPlayerState* Funder, const FDAPlayerKey& Target, int64 Coins)
{
	if (!IsServerWorld() || !Funder || !Funder->HasAuthority())
	{
		return EDAPostBountyResult::NoAuthority;
	}
	const FDAPlayerKey FunderKey = FDAPlayerKey::FromPlayerState(Funder);
	// Escrow first (inside Payouts): the bounty goes up only once the coins have really left the funder.
	int64 BountyId = 0;
	const EDAPostBountyResult Result = Payouts.PostPlayerBounty(Ledger, CoinBank.Get(), FunderKey, Target, Coins,
		GetWorld()->GetTimeSeconds(), Rules, &BountyId);
	if (Result != EDAPostBountyResult::Success)
	{
		return Result;
	}

	UE_LOG(LogDAGameplay, Log, TEXT("Bounty %lld: %s put %lld coins on %s"), BountyId, *FunderKey.ToString(), Coins, *Target.ToString());
	if (const FDABounty* Bounty = Ledger.Board.Find(BountyId))
	{
		OnBountyPostedNative.Broadcast(*Bounty);
	}
	RefreshNameplate(Target);
	return EDAPostBountyResult::Success;
}

void UDAInfamySubsystem::HandleDamageTaken(AActor* Victim, AActor* InstigatorActor, float Damage)
{
	// The hook is shared by every world (PIE runs several): only this world's hits count.
	if (!Victim || Victim->GetWorld() != GetWorld())
	{
		return;
	}
	ReportHostileHit(UDAZoneRiskSubsystem::ResolvePlayerState(InstigatorActor), UDAZoneRiskSubsystem::ResolvePlayerState(Victim));
}

void UDAInfamySubsystem::ReportHostileHit(const ADAPlayerState* Attacker, const ADAPlayerState* Defender)
{
	const UWorld* World = GetWorld();
	if (!Attacker || !Defender || Attacker == Defender || !World || !IsServerWorld())
	{
		return;
	}
	const FDAPlayerKey AttackerKey = FDAPlayerKey::FromPlayerState(Attacker);
	const FDAPlayerKey DefenderKey = FDAPlayerKey::FromPlayerState(Defender);
	if (Ledger.NoteHostileHit(AttackerKey, DefenderKey, World->GetTimeSeconds(), Rules))
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("Infamy: %s started a fight with %s"), *AttackerKey.ToString(), *DefenderKey.ToString());
	}
}

void UDAInfamySubsystem::HandlePlayerDied(const FDAPlayerDeathEvent& Event)
{
	UWorld* World = GetWorld();
	if (!Event.Victim || !World || !IsServerWorld())
	{
		return;
	}

	FDAKillReport Report;
	bool bVictimKeyStable = false;
	Report.Victim = FDAPlayerKey::FromPlayerState(Event.Victim, &bVictimKeyStable);
	Report.Killer = Event.Killer ? FDAPlayerKey::FromPlayerState(Event.Killer) : FDAPlayerKey();
	Report.ZoneTier = Event.ZoneTier;
	Report.bHasPowerGap = Event.bHasPowerGap;
	Report.KillerPower = Event.KillerPower;
	Report.VictimPower = Event.VictimPower;
	Report.Time = World->GetTimeSeconds();

	if (!bVictimKeyStable)
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("Infamy: %s has no unique net ID; records use a session key"), *Report.Victim.ToString());
	}
	if (!Report.Killer.IsValid())
	{
		// Creatures, falls and suicides: no infamy, and bounties stay up for a hunter.
		return;
	}

	Report.bSanctionedWar = SanctionedKillProvider && SanctionedKillProvider(Report.Killer, Report.Victim, Event.Location);

	// Whose land, and who saw. Towns always see. Elsewhere the witness source (NPCs) decides; NPCs remember every
	// killing they see, crime or not, so it is asked for every player kill.
	Report.Law = GetLawAt(Event.Location);
	if (Report.Law.bInTown)
	{
		Report.Witnessing = EDAKillWitnessing::Witnessed;
	}
	if (WitnessProvider)
	{
		FDACrimeWitnessRequest Request;
		Request.Killer = Event.Killer;
		Request.Victim = Event.Victim;
		Request.Location = Event.Location;
		Request.Law = Report.Law;
		Request.MinConfidence = Rules.MinRumourConfidence;
		const FDACrimeWitnessReport Seen = WitnessProvider(Request);
		if (Seen.bAvailable && !Report.Law.bInTown)
		{
			Report.Witnessing = Seen.Believers >= FMath::Max(1, Rules.BelieversToReport) ? EDAKillWitnessing::Witnessed : EDAKillWitnessing::Unwitnessed;
			Report.WitnessFactId = Seen.FactId;
			Report.KillerPersonId = Seen.KillerPersonId;
		}
	}

	const FDAKillResolution Result = Ledger.ResolveKill(Report, Rules, Season, MakeAssociationQuery());
	if (Result.bSanctionedWar)
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("Infamy: %s killed %s in a siege; no infamy"), *Report.Killer.ToString(), *Report.Victim.ToString());
	}
	if (Result.PendingCrimeId != 0)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s killed %s unseen in region %s; crime %lld (%.1f infamy) waits for a report"),
			*Report.Killer.ToString(), *Report.Victim.ToString(), *Report.Law.Region.ToString(), Result.PendingCrimeId, Result.PendingInfamy);
	}
	if (Result.InfamyGained > 0.f || Result.PendingCrimeId != 0)
	{
		OnCrimeCommittedNative.Broadcast(Report.Killer, Report.Law, Result.PendingCrimeId == 0);
	}
	if (Report.Law.bInTown && Result.InfamyGained > 0.f)
	{
		OnTownCrimeNative.Broadcast(Report.Killer, Report.Law, Event.Location);
	}
	if (Result.InfamyGained > 0.f)
	{
		FDAKnownCrime Known;
		Known.Offender = Report.Killer;
		Known.Victim = Report.Victim;
		Known.Kind = EDACrimeKind::Murder;
		Known.Law = Report.Law;
		Known.Infamy = Result.InfamyGained;
		OnCrimeKnownNative.Broadcast(Known);
	}

	// Pay the claims (escrow, minted reward, and the forfeit with the first automatic bounty). Anything a wallet
	// refuses is kept owed, never lost.
	const FDABountyClaimPayout Payout = Payouts.PayClaims(Result, Report.Victim, CoinBank.Get());
	for (int32 ClaimIndex = 0; ClaimIndex < Result.Claims.Num(); ++ClaimIndex)
	{
		const FDABountyClaim& Claim = Result.Claims[ClaimIndex];
		const int64 Paid = Payout.EarnedPerClaim.IsValidIndex(ClaimIndex) ? Payout.EarnedPerClaim[ClaimIndex] : 0;
		UE_LOG(LogDAGameplay, Log, TEXT("Bounty %lld on %s claimed by %s for %lld coins"),
			Claim.Bounty.BountyId, *Claim.Bounty.Target.ToString(), *Claim.Hunter.ToString(), Paid);
		OnBountyClaimedNative.Broadcast(Claim, Paid);
	}
	for (const FDABlockedClaim& Blocked : Result.Blocked)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Bounty %lld on %s not claimed by %s: %s"), Blocked.BountyId, *Report.Victim.ToString(),
			*Report.Killer.ToString(), DAInfamySubsystemPrivate::BlockToString(Blocked.Reason));
	}

	if (Result.bSelfDefence)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s killed %s in self-defence; no infamy"), *Report.Killer.ToString(), *Report.Victim.ToString());
	}
	if (Result.InfamyGained > 0.f)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s +%.1f (now %.1f) for killing %s in %s zone, power %.1f vs %.1f"),
			*Report.Killer.ToString(), Result.InfamyGained, Ledger.GetInfamy(Report.Killer), *Report.Victim.ToString(),
			*UEnum::GetValueAsString(Report.ZoneTier), Report.KillerPower, Report.VictimPower);
	}
	if (Result.PostedOrRaisedBountyId != 0)
	{
		if (const FDABounty* Bounty = Ledger.Board.Find(Result.PostedOrRaisedBountyId))
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Bounty %lld on %s now at %s for %lld coins"), Bounty->BountyId, *Bounty->Target.ToString(),
				*UEnum::GetValueAsString(Bounty->Tier), Bounty->MintedReward);
			OnBountyPostedNative.Broadcast(*Bounty);
		}
	}
	if (Result.KillerTierAfter != Result.KillerTierBefore)
	{
		OnInfamyTierChangedNative.Broadcast(Report.Killer, Result.KillerTierBefore, Result.KillerTierAfter);
	}
	if (Result.VictimTierAfter != Result.VictimTierBefore)
	{
		OnInfamyTierChangedNative.Broadcast(Report.Victim, Result.VictimTierBefore, Result.VictimTierAfter);
	}

	RefreshNameplate(*Event.Victim, Report.Victim);
	RefreshNameplate(*Event.Killer, Report.Killer);
}

void UDAInfamySubsystem::TickInfamy()
{
	UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	// Clamp so a long hitch or a paused world doesn't wipe infamy in one step.
	const float Delta = static_cast<float>(FMath::Clamp(Now - LastTickTime, 0.0, 60.0));
	LastTickTime = Now;

	TArray<TPair<ADAPlayerState*, FDAPlayerKey>> Online;
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (ADAPlayerState* DAPlayerState = Cast<ADAPlayerState>(PlayerState))
			{
				Online.Emplace(DAPlayerState, FDAPlayerKey::FromPlayerState(DAPlayerState));
			}
		}
	}

	TArray<FDAPlayerKey> ToDecay;
	if (Rules.bDecayWhileOffline)
	{
		Ledger.Records.GetKeys(ToDecay);
	}
	else
	{
		for (const TPair<ADAPlayerState*, FDAPlayerKey>& Entry : Online)
		{
			ToDecay.Add(Entry.Value);
		}
	}
	for (const FDAPlayerKey& Key : ToDecay)
	{
		const EDAInfamyTier Before = Ledger.GetTier(Key, Rules);
		if (Ledger.AdvanceTime(Key, Delta, Rules, Season))
		{
			const EDAInfamyTier After = Ledger.GetTier(Key, Rules);
			if (After != Before)
			{
				OnInfamyTierChangedNative.Broadcast(Key, Before, After);
			}
		}
	}

	// Sentences count online time only, so logging out doesn't serve them.
	ServeSentences(Online, Delta);

	TArray<FDABounty> Expired;
	TArray<FDAPendingCrime> ColdCrimes;
	Ledger.Expire(Now, Rules, Expired, &ColdCrimes);
	for (const FDABounty& Bounty : Expired)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Bounty %lld on %s expired; refunding %lld coins to %s"), Bounty.BountyId, *Bounty.Target.ToString(),
			Bounty.EscrowedCoins, *Bounty.Funder.ToString());
	}
	for (const FDAPendingCrime& Crime : ColdCrimes)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: nobody reported crime %lld (%s killed %s); the trail went cold"), Crime.CrimeId,
			*Crime.Killer.ToString(), *Crime.Victim.ToString());
	}
	if (Now - LastRumourCheckTime >= FMath::Max(1.f, RumourCheckIntervalSeconds))
	{
		LastRumourCheckTime = Now;
		CheckRumours();
	}
	Payouts.RefundExpired(Expired, CoinBank.Get());
	Payouts.PayOwed(CoinBank.Get());

	for (const TPair<ADAPlayerState*, FDAPlayerKey>& Entry : Online)
	{
		RefreshNameplate(*Entry.Key, Entry.Value);
	}
}

ADAPlayerState* UDAInfamySubsystem::FindOnlinePlayer(const FDAPlayerKey& Player) const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState || !Player.IsValid())
	{
		return nullptr;
	}
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ADAPlayerState* DAPlayerState = Cast<ADAPlayerState>(PlayerState);
		if (DAPlayerState && FDAPlayerKey::FromPlayerState(DAPlayerState) == Player)
		{
			return DAPlayerState;
		}
	}
	return nullptr;
}

void UDAInfamySubsystem::RefreshNameplate(const FDAPlayerKey& Player)
{
	if (ADAPlayerState* PlayerState = FindOnlinePlayer(Player))
	{
		RefreshNameplate(*PlayerState, Player);
	}
}

void UDAInfamySubsystem::RefreshNameplate(ADAPlayerState& PlayerState, const FDAPlayerKey& Key)
{
	if (UDAInfamyComponent* Component = PlayerState.GetInfamyComponent())
	{
		Component->SetServerState(Ledger.GetTier(Key, Rules), Ledger.Board.HasBountyOn(Key));
	}
}

#if !UE_BUILD_SHIPPING
bool UDAInfamySubsystem::DevSetInfamy(const APlayerState* Player, float NewInfamy)
{
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	if (!IsServerWorld() || !Key.IsValid() || !FMath::IsFinite(NewInfamy))
	{
		return false;
	}
	const float Clamped = FMath::Clamp(NewInfamy, 0.f, 1000000.f);
	if (Clamped <= 0.f)
	{
		Ledger.Records.Remove(Key);
	}
	else
	{
		FDAInfamyRecord& Record = Ledger.Records.FindOrAdd(Key);
		Record.Infamy = Clamped;
		Record.SecondsUntilDecay = FMath::Max(0.f, Rules.DecayDelaySeconds);
	}
	UE_LOG(LogDAGameplay, Warning, TEXT("Infamy: DEV set %s to %.1f"), *Key.ToString(), Clamped);
	RefreshNameplate(Key);
	return true;
}
#endif

// ---- Law ----

FDALawContext UDAInfamySubsystem::GetLawAt(const FVector& Location) const
{
	return LawLocationProvider ? LawLocationProvider(Location) : FDALawContext();
}

bool UDAInfamySubsystem::ApplyCrimeReport(int64 CrimeId, EDACrimeReportSource Source)
{
	const UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return false;
	}
	FDACrimeReportResult Result;
	if (!Ledger.ReportCrime(CrimeId, Source, World->GetTimeSeconds(), Rules, Season, Result))
	{
		return false;
	}
	UE_LOG(LogDAGameplay, Log, TEXT("Infamy: crime %lld (%s killed %s) reported through %s; +%.1f infamy (now %.1f)"), Result.CrimeId,
		*Result.Killer.ToString(), *Result.Victim.ToString(), DAInfamySubsystemPrivate::ReportSourceToString(Source), Result.InfamyGained,
		Ledger.GetInfamy(Result.Killer));
	OnCrimeReportedNative.Broadcast(Result);
	if (Result.InfamyGained > 0.f)
	{
		FDAKnownCrime Known;
		Known.Offender = Result.Killer;
		Known.Victim = Result.Victim;
		Known.Kind = Result.Kind;
		Known.Law = Result.Law;
		Known.Infamy = Result.InfamyGained;
		Known.Source = Source;
		OnCrimeKnownNative.Broadcast(Known);
	}
	if (Result.PostedOrRaisedBountyId != 0)
	{
		if (const FDABounty* Bounty = Ledger.Board.Find(Result.PostedOrRaisedBountyId))
		{
			OnBountyPostedNative.Broadcast(*Bounty);
		}
	}
	if (Result.KillerTierAfter != Result.KillerTierBefore)
	{
		OnInfamyTierChangedNative.Broadcast(Result.Killer, Result.KillerTierBefore, Result.KillerTierAfter);
	}
	RefreshNameplate(Result.Killer);
	return true;
}

float UDAInfamySubsystem::Pardon(const APlayerState* Player, float ForgivenShare)
{
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	if (!IsServerWorld() || !Key.IsValid())
	{
		return 0.f;
	}
	const EDAInfamyTier TierBefore = Ledger.GetTier(Key, Rules);
	const float Forgiven = Ledger.Pardon(Key, ForgivenShare, Rules);
	if (Forgiven > 0.f)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s pardoned %.1f infamy (now %.1f)"), *Key.ToString(), Forgiven, Ledger.GetInfamy(Key));
		const EDAInfamyTier TierAfter = Ledger.GetTier(Key, Rules);
		if (TierAfter != TierBefore)
		{
			OnInfamyTierChangedNative.Broadcast(Key, TierBefore, TierAfter);
		}
		RefreshNameplate(Key);
	}
	return Forgiven;
}

int32 UDAInfamySubsystem::ReportCrimesAsVictim(ADAPlayerState* Reporter)
{
	if (!Reporter || !IsServerWorld() || Ledger.PendingCrimes.Num() == 0)
	{
		return 0;
	}
	// Word has to be carried to a town of that region. Without a law location source there are no towns, so the
	// report can be made anywhere.
	FName Region;
	if (LawLocationProvider)
	{
		const APawn* Body = Reporter->GetPawn();
		if (!Body)
		{
			return 0;
		}
		const FDALawContext Here = LawLocationProvider(Body->GetActorLocation());
		if (!Here.bInTown)
		{
			return 0;
		}
		Region = Here.Region;
	}
	const TArray<int64> Ids = Ledger.FindCrimesReportableBy(FDAPlayerKey::FromPlayerState(Reporter), Region, !LawLocationProvider,
		MakeAssociationQuery());
	int32 Reported = 0;
	for (const int64 CrimeId : Ids)
	{
		Reported += ApplyCrimeReport(CrimeId, EDACrimeReportSource::Victim) ? 1 : 0;
	}
	return Reported;
}

int32 UDAInfamySubsystem::ReportRemainsFound(const APlayerState* Finder, const APlayerState* Victim)
{
	if (!Finder || !Victim || !IsServerWorld() || Ledger.PendingCrimes.Num() == 0)
	{
		return 0;
	}
	const TArray<int64> Ids = Ledger.FindCrimesDiscoverableBy(FDAPlayerKey::FromPlayerState(Finder), FDAPlayerKey::FromPlayerState(Victim),
		MakeAssociationQuery());
	int32 Reported = 0;
	for (const int64 CrimeId : Ids)
	{
		Reported += ApplyCrimeReport(CrimeId, EDACrimeReportSource::Discovered) ? 1 : 0;
	}
	return Reported;
}

void UDAInfamySubsystem::CheckRumours()
{
	const int32 Count = Ledger.PendingCrimes.Num();
	if (!RumourProvider || Count == 0)
	{
		RumourCursor = 0;
		return;
	}
	const int32 Budget = FMath::Clamp(MaxRumourChecksPerPass, 1, Count);
	const int32 Needed = FMath::Max(1, Rules.BelieversToReport);
	RumourCursor = RumourCursor % Count;

	TArray<int64> Heard;
	for (int32 Step = 0; Step < Budget; ++Step)
	{
		const FDAPendingCrime& Crime = Ledger.PendingCrimes[(RumourCursor + Step) % Count];
		if (Crime.WitnessFactId != 0 && RumourProvider(Crime, Rules.MinRumourConfidence) >= Needed)
		{
			Heard.Add(Crime.CrimeId);
		}
	}
	RumourCursor = (RumourCursor + Budget) % Count;
	for (const int64 CrimeId : Heard)
	{
		ApplyCrimeReport(CrimeId, EDACrimeReportSource::Rumour);
	}
}

// ---- Redemption ----

FDALawContext UDAInfamySubsystem::GetLawAtPlayer(const ADAPlayerState* Player) const
{
	const APawn* Body = Player ? Player->GetPawn() : nullptr;
	return Body ? GetLawAt(Body->GetActorLocation()) : FDALawContext();
}

EDARedemptionPath UDAInfamySubsystem::GetPathAtPlayer(const ADAPlayerState* Player, FName* OutLand) const
{
	if (OutLand)
	{
		*OutLand = NAME_None;
	}
	if (!LawLocationProvider)
	{
		// No towns on this server: every crime is in no one's land, and the default path works anywhere.
		return Rules.DefaultRedemption;
	}
	const FDALawContext Here = GetLawAtPlayer(Player);
	if (!Here.bInTown)
	{
		return EDARedemptionPath::None;
	}
	if (OutLand)
	{
		*OutLand = Here.Jurisdiction;
	}
	return FDAInfamyLedger::GetRedemptionPath(Rules, Here.Jurisdiction);
}

EDARedemptionPath UDAInfamySubsystem::QuoteRedemption(const ADAPlayerState* Player, FDARedemptionQuote& OutQuote) const
{
	OutQuote = FDARedemptionQuote();
	if (!Player || !IsServerWorld())
	{
		return EDARedemptionPath::None;
	}
	FName Land;
	const EDARedemptionPath Path = GetPathAtPlayer(Player, &Land);
	if (Path == EDARedemptionPath::None)
	{
		return Path;
	}
	// Only what was earned in this faction's land can be settled here.
	const float Owed = Ledger.GetInfamyInLand(FDAPlayerKey::FromPlayerState(Player), Land);
	OutQuote.Infamy = Owed;
	OutQuote.CoinsToClearAll = FDAInfamyLedger::QuoteRedemptionCoins(Rules, Path, Owed);
	OutQuote.JailSeconds = FDAInfamyLedger::GetSentenceSeconds(Rules, EDASentenceKind::Jail, Owed);
	OutQuote.HinderedSeconds = FDAInfamyLedger::GetSentenceSeconds(Rules, EDASentenceKind::Hindered, Owed);
	OutQuote.Crime = Ledger.GetWorstCrimeInLand(FDAPlayerKey::FromPlayerState(Player), Land);
	OutQuote.LockedUpKind = FDAInfamyLedger::ChooseConfinement(Rules, OutQuote.Crime, Owed);
	OutQuote.LockedUpSeconds = FDAInfamyLedger::GetSentenceSeconds(Rules, OutQuote.LockedUpKind, Owed, OutQuote.Crime);
	OutQuote.bHinderedAllowed = OutQuote.LockedUpKind != EDASentenceKind::Prison || Rules.Justice.bAllowHinderedForPrisonCrimes;
	return Path;
}

void UDAInfamySubsystem::AfterRedemption(const FDAPlayerKey& Player, EDAInfamyTier Before, float Cleared, const TCHAR* How)
{
	if (Cleared <= 0.f)
	{
		return;
	}
	UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s cleared %.1f infamy by %s (now %.1f)"), *Player.ToString(), Cleared, How, Ledger.GetInfamy(Player));
	const EDAInfamyTier After = Ledger.GetTier(Player, Rules);
	if (After != Before)
	{
		OnInfamyTierChangedNative.Broadcast(Player, Before, After);
	}
	RefreshNameplate(Player);
}

float UDAInfamySubsystem::ApplyRedemption(const FDAPlayerKey& Player, FName Land, float Amount, const TCHAR* How)
{
	const EDAInfamyTier Before = Ledger.GetTier(Player, Rules);
	const float Cleared = Ledger.ReduceInfamyInLand(Player, Land, Amount, Rules);
	AfterRedemption(Player, Before, Cleared, How);
	return Cleared;
}

EDARedemptionResult UDAInfamySubsystem::SettleInfamy(ADAPlayerState* Player, int64 MaxCoins, int64& OutCoinsPaid)
{
	OutCoinsPaid = 0;
	if (!Player || !Player->HasAuthority() || !IsServerWorld())
	{
		return EDARedemptionResult::NoAuthority;
	}
	if (LawLocationProvider && !GetLawAtPlayer(Player).bInTown)
	{
		return EDARedemptionResult::NotInTown;
	}
	FName Land;
	const EDARedemptionPath Path = GetPathAtPlayer(Player, &Land);
	if (Path != EDARedemptionPath::Fine && Path != EDARedemptionPath::BloodPrice)
	{
		return EDARedemptionResult::WrongPath;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	const float Owed = Ledger.GetInfamyInLand(Key, Land);
	if (Owed <= 0.f)
	{
		return EDARedemptionResult::NothingToSettle;
	}

	// Pay no more than clears this land's share, than they offered, or than they have.
	const int64 Needed = FDAInfamyLedger::QuoteRedemptionCoins(Rules, Path, Owed);
	const int64 Pay = CoinBank ? FMath::Min3(Needed, MaxCoins, CoinBank->GetCoins(Key)) : 0;
	const float Covered = FMath::Min(Owed, FDAInfamyLedger::InfamyCoveredBy(Rules, Path, Pay));
	if (Pay <= 0 || Covered <= 0.f)
	{
		return EDARedemptionResult::NotEnoughCoins;
	}
	const EDABountyCoinReason Reason = Path == EDARedemptionPath::Fine ? EDABountyCoinReason::CrownFine : EDABountyCoinReason::BloodPrice;
	if (!CoinBank->TakeCoins(Key, Pay, Reason))
	{
		return EDARedemptionResult::NotEnoughCoins;
	}
	OutCoinsPaid = Pay;

	if (Path == EDARedemptionPath::BloodPrice)
	{
		// Split between the recent victims; the first takes the remainder. Anyone the bank can't pay now is kept owed.
		// With no victim on record (shouldn't happen) the coins go nowhere, like a fine.
		TArray<FDAPlayerKey> Victims;
		if (const FDAInfamyRecord* Record = Ledger.FindRecord(Key))
		{
			for (const FDAPlayerKey& Victim : Record->RecentVictims)
			{
				if (Victim.IsValid() && Victim != Key)
				{
					Victims.AddUnique(Victim);
				}
			}
		}
		if (Victims.Num() > 0)
		{
			const int64 Share = Pay / Victims.Num();
			const int64 Remainder = Pay - Share * Victims.Num();
			for (int32 Index = 0; Index < Victims.Num(); ++Index)
			{
				const int64 Amount = Share + (Index == 0 ? Remainder : 0);
				if (Amount > 0)
				{
					Payouts.Pay(CoinBank.Get(), Victims[Index], Amount, EDABountyCoinReason::BloodPrice);
				}
			}
		}
	}

	ApplyRedemption(Key, Land, Covered, Path == EDARedemptionPath::Fine ? TEXT("a crown fine") : TEXT("blood-price"));
	return EDARedemptionResult::Success;
}

EDARedemptionResult UDAInfamySubsystem::StartSentence(ADAPlayerState* Player, EDASentenceKind Kind, float& OutSeconds)
{
	OutSeconds = 0.f;
	if (!Player || !Player->HasAuthority() || !IsServerWorld())
	{
		return EDARedemptionResult::NoAuthority;
	}
	if (LawLocationProvider && !GetLawAtPlayer(Player).bInTown)
	{
		return EDARedemptionResult::NotInTown;
	}
	FName Land;
	if (GetPathAtPlayer(Player, &Land) == EDARedemptionPath::None)
	{
		return EDARedemptionResult::WrongPath;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	const EDARedemptionResult Result = Ledger.StartSentence(Key, Land, Kind, Rules, OutSeconds);
	if (Result == EDARedemptionResult::Success)
	{
		if (const FDASentence* Started = Ledger.FindSentence(Key))
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s began a %s sentence for %s in %s land: %.0f s"), *Key.ToString(),
				*UEnum::GetValueAsString(Started->Kind), *UEnum::GetValueAsString(Started->Crime), *Land.ToString(), OutSeconds);
			OnSentenceStartedNative.Broadcast(*Started);
		}
		RefreshHindrance(*Player, Key);
	}
	return Result;
}

EDASentenceActivityResult UDAInfamySubsystem::SetSentenceActivity(ADAPlayerState* Player, FName ActivityId)
{
	if (!Player || !Player->HasAuthority() || !IsServerWorld())
	{
		return EDASentenceActivityResult::NoAuthority;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	const EDASentenceActivityResult Result = Ledger.SetSentenceActivity(Key, ActivityId, Rules);
	if (Result == EDASentenceActivityResult::Success)
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("Infamy: %s now spends their sentence on %s"), *Key.ToString(),
			ActivityId.IsNone() ? TEXT("nothing") : *ActivityId.ToString());
	}
	return Result;
}

FDACrimeResolution UDAInfamySubsystem::RecordCrime(const APlayerState* Offender, const FDAPlayerKey& Victim, EDACrimeKind Kind, float Magnitude,
	const FVector& Location, EDAKillWitnessing Witnessing)
{
	const UWorld* World = GetWorld();
	if (!Offender || !World || !IsServerWorld())
	{
		return FDACrimeResolution();
	}
	FDACrimeReport Report;
	Report.Offender = FDAPlayerKey::FromPlayerState(Offender);
	Report.Victim = Victim;
	Report.Kind = Kind;
	Report.Magnitude = Magnitude;
	Report.Law = GetLawAt(Location);
	Report.Witnessing = Report.Law.bInTown ? EDAKillWitnessing::Witnessed : Witnessing;
	Report.Time = World->GetTimeSeconds();
	const FDACrimeResolution Result = Ledger.ResolveCrime(Report, Rules, Season, MakeAssociationQuery());
	if (Result.PendingCrimeId != 0)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s committed %s unseen; crime %lld (%.1f infamy) waits for a report"), *Report.Offender.ToString(),
			*UEnum::GetValueAsString(Kind), Result.PendingCrimeId, Result.PendingInfamy);
	}
	if (Result.InfamyGained > 0.f)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s +%.1f (now %.1f) for %s"), *Report.Offender.ToString(), Result.InfamyGained,
			Ledger.GetInfamy(Report.Offender), *UEnum::GetValueAsString(Kind));
		FDAKnownCrime Known;
		Known.Offender = Report.Offender;
		Known.Victim = Victim;
		Known.Kind = Kind;
		Known.Law = Report.Law;
		Known.Infamy = Result.InfamyGained;
		OnCrimeKnownNative.Broadcast(Known);
	}
	if (Result.PostedOrRaisedBountyId != 0)
	{
		if (const FDABounty* Bounty = Ledger.Board.Find(Result.PostedOrRaisedBountyId))
		{
			OnBountyPostedNative.Broadcast(*Bounty);
		}
	}
	if (Result.OffenderTierAfter != Result.OffenderTierBefore)
	{
		OnInfamyTierChangedNative.Broadcast(Report.Offender, Result.OffenderTierBefore, Result.OffenderTierAfter);
	}
	RefreshNameplate(Report.Offender);
	return Result;
}

const FDACriminalHistory* UDAInfamySubsystem::GetCriminalHistory(const APlayerState* Player) const
{
	return Player ? Ledger.FindHistory(FDAPlayerKey::FromPlayerState(Player)) : nullptr;
}

EDACrimeKind UDAInfamySubsystem::GetKnownFor(const APlayerState* Player) const
{
	const FDACriminalHistory* History = GetCriminalHistory(Player);
	return History ? History->GetKnownFor(Rules.Justice) : EDACrimeKind::Unknown;
}

void UDAInfamySubsystem::ServeSentences(const TArray<TPair<ADAPlayerState*, FDAPlayerKey>>& Online, float Delta)
{
	for (const TPair<ADAPlayerState*, FDAPlayerKey>& Entry : Online)
	{
		const FDASentence* Sentence = Ledger.FindSentence(Entry.Value);
		if (!Sentence)
		{
			RefreshHindrance(*Entry.Key, Entry.Value);
			continue;
		}
		// Jail and prison count only inside a town of the sentence's own land (anywhere on a server with no towns).
		// Prison sites will replace the town check for prison once they are placed.
		bool bInPlace = true;
		if (Sentence->IsLockedUp() && LawLocationProvider)
		{
			const FDALawContext Here = GetLawAtPlayer(Entry.Key);
			bInPlace = Here.bInTown && Here.Jurisdiction == Sentence->Land;
		}
		const EDAInfamyTier Before = Ledger.GetTier(Entry.Value, Rules);
		bool bEnded = false;
		FDASentence Served;
		const float Cleared = Ledger.ServeSentence(Entry.Value, Delta, bInPlace, Rules, &bEnded, &Served);
		if (bEnded)
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s finished their %s sentence"), *Entry.Value.ToString(), *UEnum::GetValueAsString(Served.Kind));
			AfterRedemption(Entry.Value, Before, Cleared, TEXT("serving a sentence"));
			if (const FDACriminalHistory* History = Ledger.FindHistory(Entry.Value))
			{
				OnSentenceEndedNative.Broadcast(Served, *History);
			}
			else
			{
				OnSentenceEndedNative.Broadcast(Served, FDACriminalHistory());
			}
		}
		RefreshHindrance(*Entry.Key, Entry.Value);
	}
}

void UDAInfamySubsystem::RefreshHindrance(ADAPlayerState& Player, const FDAPlayerKey& Key)
{
	UAbilitySystemComponent* ASC = Player.GetAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}
	const FDASentence* Sentence = Ledger.FindSentence(Key);
	const bool bWant = Sentence && Sentence->Kind == EDASentenceKind::Hindered;
	FDAHindranceHandle* Applied = Hindrances.Find(Key);
	// A reconnect brings a new ability component: the old handle means nothing there.
	if (Applied && Applied->Component.Get() != ASC)
	{
		Hindrances.Remove(Key);
		Applied = nullptr;
	}
	if (bWant && !Applied)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
		Effect->DurationPolicy = EGameplayEffectDurationType::Infinite;
		auto AddScale = [Effect](const FGameplayAttribute& Attribute, float Scale)
		{
			FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
			Modifier.Attribute = Attribute;
			Modifier.ModifierOp = EGameplayModOp::Multiplicitive;
			Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(FMath::Clamp(Scale, 0.f, 1.f)));
		};
		AddScale(UDAAttributeSet::GetMaxStaminaAttribute(), Rules.HinderedMaxStaminaScale);
		AddScale(UDAAttributeSet::GetStaminaRegenRateAttribute(), Rules.HinderedStaminaRegenScale);
		FDAHindranceHandle& NewHandle = Hindrances.Add(Key);
		NewHandle.Component = ASC;
		NewHandle.Handle = ASC->ApplyGameplayEffectToSelf(Effect, 1.f, ASC->MakeEffectContext());
	}
	else if (!bWant && Applied)
	{
		ASC->RemoveActiveGameplayEffect(Applied->Handle);
		Hindrances.Remove(Key);
	}
}

float UDAInfamySubsystem::CreditPenanceLabour(const ADAPlayerState* Player, int32 Units)
{
	if (!Player || Units <= 0 || !IsServerWorld())
	{
		return 0.f;
	}
	FName Land;
	if (GetPathAtPlayer(Player, &Land) != EDARedemptionPath::Penance)
	{
		return 0.f;
	}
	const float Amount = static_cast<float>(Units) * FMath::Max(0.f, Rules.PenanceInfamyPerUnit);
	return ApplyRedemption(FDAPlayerKey::FromPlayerState(Player), Land, Amount, TEXT("penance labour"));
}

bool UDAInfamySubsystem::IsLockedOutOf(const APlayerState* Player, FName Jurisdiction) const
{
	return Player && Ledger.IsLockedOut(FDAPlayerKey::FromPlayerState(Player), Jurisdiction, Rules);
}
