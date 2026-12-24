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
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Skills/DASkillPresets.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillComponent.h"
#include "Items/DAItemTags.h"
#include "Items/DAItemDefinition.h"
#include "Persistence/DAInfamyPersistence.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAInfamySubsystemPrison
{
	float HealthFractionOf(const ADAPlayerState& Player)
	{
		const UAbilitySystemComponent* ASC = Player.GetAbilitySystemComponent();
		const UDAAttributeSet* Set = ASC ? ASC->GetSet<UDAAttributeSet>() : nullptr;
		if (!Set || Set->GetMaxHealth() <= 0.f)
		{
			return 1.f;
		}
		return FMath::Clamp(Set->GetHealth() / Set->GetMaxHealth(), 0.f, 1.f);
	}

	int32 SkillLevelOf(const ADAPlayerState& Player, FName SkillId)
	{
		const UDASkillComponent* Skills = Player.GetSkillComponent();
		return Skills && !SkillId.IsNone() ? Skills->GetSkillLevel(SkillId) : 1;
	}

	bool CarriesContraband(const ADAPlayerState& Player, const UDAItemCatalogSubsystem* Items)
	{
		const UDAInventoryComponent* Bags = Player.GetInventoryComponent();
		if (!Bags || !Items)
		{
			return false;
		}
		for (const FDAInventorySlot& Slot : Bags->GetInventory().Slots)
		{
			const UDAItemDefinition* Item = Slot.Count > 0 ? Items->FindItemDefinition(Slot.ItemId) : nullptr;
			if (Item && Item->ItemTags.HasTag(DAItemTags::Item_Contraband))
			{
				return true;
			}
		}
		return false;
	}

	/** One lesson for SkillId's activity Key, at Challenge (-1 = fair) and Weight. */
	void Teach(ADAPlayerState& Player, const FString& Key, float Challenge, float Weight, FName Source)
	{
		UDASkillComponent* Skills = Player.GetSkillComponent();
		if (!Skills || Weight <= 0.f)
		{
			return;
		}
		const FName Activity = FDASkillLogic::MakeActivity(DASkillPresets::CheckPrefix, Key);
		Skills->ServerRecordUse(MakeArrayView(&Activity, 1), Challenge, Weight, Source);
	}
}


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
		// Starting a fight where people live is assault if nobody dies (a kill makes it murder instead).
		const APawn* DefenderPawn = Defender->GetPawn();
		const FVector Where = DefenderPawn ? DefenderPawn->GetActorLocation() : FVector::ZeroVector;
		const FDALawContext Law = GetLawAt(Where);
		const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this);
		const EDAZoneRiskTier Zone = Zones ? Zones->GetTierAt(Where) : EDAZoneRiskTier::Safe;
		const bool bSanctioned = SanctionedKillProvider && SanctionedKillProvider(AttackerKey, DefenderKey, Where);
		if (DefenderPawn && !bSanctioned && FDAInfamyLedger::IsAssaultHere(Rules, Law, Zone, Ledger.GetTier(DefenderKey, Rules)))
		{
			Ledger.MarkFightAsAssault(AttackerKey, DefenderKey, Law, Where);
		}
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

	const TArray<EDAJusticeArcHook> HooksBefore = GetArcHooksOf(Report.Killer);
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
		Known.OffenderState = Event.Killer.Get();
		Known.Location = Event.Location;
		AnnounceKnownCrime(Known, HooksBefore);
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
	TArray<FDAInfamyLedger::FAggressionEntry> Assaults;
	Ledger.Expire(Now, Rules, Expired, &ColdCrimes, &Assaults);
	// Lockers nobody came back for: sold off, destroyed or kept, as each policy says.
	TArray<FDAGearLocker> Unclaimed;
	Ledger.ExpireLockers(Now, Rules, Unclaimed);
	for (const FDAGearLocker& Locker : Unclaimed)
	{
		const FDAGearPolicy& Policy = GearPolicyFor(Locker.Land, Locker.SiteId);
		UE_LOG(LogDAGameplay, Log, TEXT("Justice: %s's unclaimed gear (%d stacks) was %s"), *Locker.Player.ToString(), Locker.NumStacks(),
			Policy.Unclaimed == EDAUnclaimedGear::Auctioned ? TEXT("sold off") : TEXT("destroyed"));
		if (Policy.Unclaimed == EDAUnclaimedGear::Auctioned)
		{
			OnLockerAuctionedNative.Broadcast(Locker);
		}
	}
	for (const FDAInfamyLedger::FAggressionEntry& Fight : Assaults)
	{
		// The fight went quiet and nobody died: it was assault.
		FDACrimeReport Report;
		Report.Offender = Fight.Aggressor;
		Report.Victim = Fight.Defender;
		Report.Kind = EDACrimeKind::Assault;
		Report.Law = Fight.Law;
		Report.Time = Now;
		FillWitnessing(Report, FindOnlinePlayer(Fight.Aggressor), FindOnlinePlayer(Fight.Defender), 0, Fight.Location);
		ApplyCrime(Report, Fight.Location);
	}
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
	const FDAPendingCrime* Pending = Ledger.FindPendingCrime(CrimeId);
	const TArray<EDAJusticeArcHook> HooksBefore = Pending ? GetArcHooksOf(Pending->Killer) : TArray<EDAJusticeArcHook>();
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
		Known.OffenderState = FindOnlinePlayer(Result.Killer);
		AnnounceKnownCrime(Known, HooksBefore);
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
	FName Land;
	if (GetPathAtPlayer(Player, &Land) == EDARedemptionPath::None)
	{
		return EDARedemptionResult::WrongPath;
	}
	// Turning yourself in: in a town, or at a placed jail or prison of that land.
	const APawn* Pawn = Player->GetPawn();
	const bool bAtSite = Pawn && PrisonSites.ContainsByPredicate([&](const FDAPrisonSiteInfo& Site)
	{
		return (Site.Land == Land || Site.Land.IsNone()) && Site.IsInside(Pawn->GetActorLocation());
	});
	if (LawLocationProvider && !GetLawAtPlayer(Player).bInTown && !bAtSite)
	{
		return EDARedemptionResult::NotInTown;
	}
	return BeginSentence(Player, Land, Kind, 0.f, OutSeconds);
}

EDARedemptionResult UDAInfamySubsystem::BeginSentence(ADAPlayerState* Player, FName Land, EDASentenceKind Kind, float ShareOff, float& OutSeconds)
{
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	const EDARedemptionResult Result = Ledger.StartSentence(Key, Land, Kind, Rules, OutSeconds);
	if (Result != EDARedemptionResult::Success)
	{
		return Result;
	}
	if (ShareOff > 0.f)
	{
		Ledger.DiscountSentence(Key, ShareOff);
	}
	const FVector Where = Player->GetPawn() ? Player->GetPawn()->GetActorLocation() : FVector::ZeroVector;
	if (const FDASentence* Started = Ledger.FindSentence(Key))
	{
		OutSeconds = Started->SecondsLeft;
		if (Started->IsLockedUp())
		{
			AssignSite(Key, Where);
			TakeGear(*Player, Key, *Ledger.FindSentence(Key));
		}
		Started = Ledger.FindSentence(Key);
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s began a %s sentence for %s in %s land at %s: %.0f s"), *Key.ToString(),
			*UEnum::GetValueAsString(Started->Kind), *UEnum::GetValueAsString(Started->Crime), *Land.ToString(),
			Started->SiteId.IsNone() ? TEXT("a town") : *Started->SiteId.ToString(), OutSeconds);
		FDASentenceNews News;
		News.Sentence = *Started;
		News.Player = Player;
		News.Law = GetLawAtPlayer(Player);
		News.Location = Where;
		OnSentenceStartedNative.Broadcast(News);
	}
	RefreshHindrance(*Player, Key);
	return Result;
}

const FDAPrisonSiteInfo* UDAInfamySubsystem::FindPrisonSite(FName SiteId) const
{
	return SiteId.IsNone() ? nullptr : PrisonSites.FindByPredicate([SiteId](const FDAPrisonSiteInfo& Site) { return Site.Id == SiteId; });
}

void UDAInfamySubsystem::RegisterPrisonSite(const FDAPrisonSiteInfo& Site)
{
	if (Site.Id.IsNone())
	{
		return;
	}
	UnregisterPrisonSite(Site.Id);
	PrisonSites.Add(Site);
}

void UDAInfamySubsystem::UnregisterPrisonSite(FName SiteId)
{
	PrisonSites.RemoveAll([SiteId](const FDAPrisonSiteInfo& Site) { return Site.Id == SiteId; });
}

void UDAInfamySubsystem::AssignSite(const FDAPlayerKey& Key, const FVector& From)
{
	const FDASentence* Sentence = Ledger.FindSentence(Key);
	if (!Sentence)
	{
		return;
	}
	TArray<int32> Occupancy;
	Occupancy.Init(0, PrisonSites.Num());
	for (const FDASentence& Other : Ledger.Sentences)
	{
		const int32 Index = PrisonSites.IndexOfByPredicate([&Other](const FDAPrisonSiteInfo& Site) { return Site.Id == Other.SiteId; });
		if (Index != INDEX_NONE)
		{
			++Occupancy[Index];
		}
	}
	const FDAPrisonSiteChoice Choice = FDAJusticeOptions::ChooseSite(PrisonSites, Occupancy, Sentence->Land,
		Sentence->Kind == EDASentenceKind::Prison, Rules.Justice.GetSeverity(Sentence->Crime), From, Rules.PrisonSites);
	Ledger.SetSentenceSite(Key, PrisonSites.IsValidIndex(Choice.Index) ? PrisonSites[Choice.Index].Id : NAME_None);
}

bool UDAInfamySubsystem::IsInPlace(const ADAPlayerState* Player, const FDASentence& Sentence) const
{
	if (!Sentence.IsLockedUp())
	{
		return true;
	}
	if (const FDAPrisonSiteInfo* Site = FindPrisonSite(Sentence.SiteId))
	{
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		return Pawn && Site->IsInside(Pawn->GetActorLocation());
	}
	// No site (or it was removed from the level): a town of the sentence's land, as before sites.
	if (!LawLocationProvider)
	{
		return true;
	}
	const FDALawContext Here = GetLawAtPlayer(Player);
	return Here.bInTown && Here.Jurisdiction == Sentence.Land;
}

const FDAGearPolicy& UDAInfamySubsystem::GearPolicyFor(FName Land, FName SiteId) const
{
	const FDAPrisonSiteInfo* Site = FindPrisonSite(SiteId);
	return Rules.Gear.PolicyFor(Land, Site ? Site->GearPolicy : NAME_None);
}

const FDAGearLocker* UDAInfamySubsystem::GetLocker(const APlayerState* Player) const
{
	return Player ? Ledger.FindLocker(FDAPlayerKey::FromPlayerState(Player)) : nullptr;
}

void UDAInfamySubsystem::TakeGear(ADAPlayerState& Player, const FDAPlayerKey& Key, const FDASentence& Sentence)
{
	const FDAGearPolicy& Policy = GearPolicyFor(Sentence.Land, Sentence.SiteId);
	const UDAItemCatalogSubsystem* Items = UDAItemCatalogSubsystem::Get(this);
	UDAInventoryComponent* Bags = Player.GetInventoryComponent();
	if (Policy.Custody == EDAGearCustody::Nothing || !Items || !Bags)
	{
		return;
	}
	const auto FactsOf = [Items](FName ItemId)
	{
		FDAGearItemFacts Facts;
		if (const UDAItemDefinition* Item = Items->FindItemDefinition(ItemId))
		{
			Facts.bContraband = Item->ItemTags.HasTag(DAItemTags::Item_Contraband);
			Facts.bWeapon = Item->bIsWeapon;
			Facts.bArmour = Item->ArmourClass != EDAArmourClass::None;
		}
		return Facts;
	};
	// Worn things come off into the bags first (Tether slots never), then the bags are searched.
	if (UDAEquipmentComponent* Worn = Player.GetEquipmentComponent())
	{
		for (int32 Slot = 0; Slot < Worn->NumSlots(); ++Slot)
		{
			const FName ItemId = Worn->GetEquippedItem(Slot);
			FDAGearItemFacts Facts = FactsOf(ItemId);
			Facts.bTether = Worn->IsTetherSlot(Slot);
			if (!ItemId.IsNone() && FDAJusticeOptions::TakesItem(Policy.Custody, Facts))
			{
				Worn->UnequipToInventory(Slot);
			}
		}
	}
	TArray<FDALockedItem> Taken;
	TMap<FName, int32> Counts;
	for (const FDAInventorySlot& Slot : Bags->GetInventory().Slots)
	{
		if (!Slot.ItemId.IsNone() && Slot.Count > 0)
		{
			Counts.FindOrAdd(Slot.ItemId) += Slot.Count;
		}
	}
	int32 Destroyed = 0;
	for (const TPair<FName, int32>& Entry : Counts)
	{
		const FDAGearItemFacts Facts = FactsOf(Entry.Key);
		if (!FDAJusticeOptions::TakesItem(Policy.Custody, Facts) || Bags->RemoveItem(Entry.Key, Entry.Value) != EDAInventoryResult::Success)
		{
			continue;
		}
		// Moved out of the bags: into the locker, or gone for good if contraband is destroyed here.
		if (Facts.bContraband && Policy.Contraband == EDAContrabandFate::Destroyed)
		{
			Destroyed += Entry.Value;
			continue;
		}
		FDALockedItem& Item = Taken.AddDefaulted_GetRef();
		Item.ItemId = Entry.Key;
		Item.Count = Entry.Value;
	}
	const UWorld* World = GetWorld();
	// The policy's name goes on the locker, so unclaimed rules follow the policy it was taken under.
	FName PolicyName = Rules.Gear.DefaultPolicy;
	if (const FName* ForLand = Rules.Gear.ByLand.Find(Sentence.Land))
	{
		PolicyName = *ForLand;
	}
	if (const FDAPrisonSiteInfo* Site = FindPrisonSite(Sentence.SiteId); Site && !Site->GearPolicy.IsNone())
	{
		PolicyName = Site->GearPolicy;
	}
	Ledger.StoreInLocker(Key, Sentence.Land, Sentence.SiteId, PolicyName, Taken, World ? World->GetTimeSeconds() : 0.0);
	UE_LOG(LogDAGameplay, Log, TEXT("Justice: keepers took %d stacks from %s (%d contraband destroyed)"), Taken.Num(), *Key.ToString(), Destroyed);
}

bool UDAInfamySubsystem::ReturnGear(ADAPlayerState& Player, const FDAPlayerKey& Key)
{
	FDAGearLocker Locker;
	UDAInventoryComponent* Bags = Player.GetInventoryComponent();
	if (!Bags || !Ledger.TakeLocker(Key, Locker))
	{
		return false;
	}
	// What fits goes back; anything that doesn't stays held, so nothing is lost or made.
	TArray<FDALockedItem> Left;
	for (const FDALockedItem& Item : Locker.Items)
	{
		if (Bags->AddItem(Item.ItemId, Item.Count) != EDAInventoryResult::Success)
		{
			Left.Add(Item);
		}
	}
	if (Left.Num() > 0)
	{
		Ledger.StoreInLocker(Key, Locker.Land, Locker.SiteId, Locker.Policy, Left, Locker.TakenAt);
		Ledger.ReleaseLocker(Key, 0, Locker.ReleasedAt > 0.0 ? Locker.ReleasedAt : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0));
		return false;
	}
	return true;
}

void UDAInfamySubsystem::ReleaseGear(ADAPlayerState& Player, const FDAPlayerKey& Key, const FDASentence& Served)
{
	const FDAGearLocker* Locker = Ledger.FindLocker(Key);
	if (!Locker)
	{
		return;
	}
	const FDAGearPolicy& Policy = GearPolicyFor(Locker->Land, Locker->SiteId);
	const int64 Fee = FDAJusticeOptions::ReleaseFee(Policy, Locker->NumStacks(), Served.InfamyToClear, Rules.Justice.GetSeverity(Served.Crime));
	Ledger.ReleaseLocker(Key, Fee, GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
	if (Policy.bReturnOnRelease && Fee <= 0)
	{
		ReturnGear(Player, Key);
	}
	else if (Policy.bReturnOnRelease && CoinBank && CoinBank->GetCoins(Key) >= Fee && CoinBank->TakeCoins(Key, Fee, EDABountyCoinReason::GearFee))
	{
		ReturnGear(Player, Key);
	}
}

bool UDAInfamySubsystem::ReclaimGear(ADAPlayerState* Player)
{
	if (!Player || !Player->HasAuthority() || !IsServerWorld())
	{
		return false;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	const FDAGearLocker* Locker = Ledger.FindLocker(Key);
	if (!Locker || Locker->ReleasedAt <= 0.0 || Ledger.FindSentence(Key))
	{
		return false;
	}
	if (Locker->Fee > 0 && (!CoinBank || !CoinBank->TakeCoins(Key, Locker->Fee, EDABountyCoinReason::GearFee)))
	{
		return false;
	}
	return ReturnGear(*Player, Key);
}

bool UDAInfamySubsystem::BribeForGear(ADAPlayerState* Player, int64 Coins)
{
	if (!Player || !Player->HasAuthority() || !IsServerWorld() || !CoinBank || Coins <= 0)
	{
		return false;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	const FDAGearLocker* Locker = Ledger.FindLocker(Key);
	const FDASentence* Serving = Ledger.FindSentence(Key);
	if (!Locker || Locker->Items.Num() == 0 || CoinBank->GetCoins(Key) < Coins)
	{
		return false;
	}
	const FDAGearPolicy& Policy = GearPolicyFor(Locker->Land, Locker->SiteId);
	FDAGearBribeContext Context;
	Context.Offer = Coins;
	Context.Fee = FDAJusticeOptions::ReleaseFee(Policy, Locker->NumStacks(), Serving ? Serving->InfamyToClear : 0.f,
		Serving ? Rules.Justice.GetSeverity(Serving->Crime) : 1);
	Context.HagglingLevel = DAInfamySubsystemPrison::SkillLevelOf(*Player, TEXT("Skill_Haggling"));
	Context.GuardAlertness = Serving ? Serving->GuardAlertness : 0.f;
	Context.InfamyTier = static_cast<int32>(GetInfamyTier(Player));
	const FDAGearBribeOdds Odds = FDAJusticeOptions::JudgeBribe(Context, Policy, Rules.Gear);
	const float Roll = FMath::FRand();
	DAInfamySubsystemPrison::Teach(*Player, TEXT("Haggle"), -1.f, 0.5f, Locker->Land);
	if (Roll < Odds.AcceptChance)
	{
		// Paid and handed over: the coins leave the world (a keeper's pocket), the gear comes back.
		if (!CoinBank->TakeCoins(Key, Coins, EDABountyCoinReason::GearBribe))
		{
			return false;
		}
		return ReturnGear(*Player, Key);
	}
	if (Roll >= 1.f - Odds.ReportChance)
	{
		const FName Land = Locker->Land;
		RecordCrime(Player, nullptr, 0, EDACrimeKind::Bribery, FMath::Max(1.f, static_cast<float>(Coins) / FMath::Max<float>(1.f, Context.Fee)),
			Player->GetPawn() ? Player->GetPawn()->GetActorLocation() : FVector::ZeroVector);
		UE_LOG(LogDAGameplay, Log, TEXT("Justice: %s's bribe was refused and reported in %s"), *Key.ToString(), *Land.ToString());
	}
	return false;
}

EDABountyTerms UDAInfamySubsystem::GetBountyTerms(const APlayerState* Player) const
{
	return Player ? Ledger.GetBountyTerms(FDAPlayerKey::FromPlayerState(Player), Rules) : Rules.Arrest.Default.DefaultTerms;
}

FDALawResponseWeights UDAInfamySubsystem::GetLawResponse(const ADAPlayerState* Target, FName Land, bool bWarned) const
{
	FDALawResponseContext Context;
	if (Target)
	{
		const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Target);
		Context.WorstSeverity = Rules.Justice.GetSeverity(Ledger.GetWorstCrimeInLand(Key, Land));
		Context.InfamyTier = static_cast<int32>(GetInfamyTier(Target));
		const int32* Resisted = TimesResisted.Find(Key);
		Context.TimesResisted = Resisted ? *Resisted : 0;
		if (const UDAEquipmentComponent* Worn = Target->GetEquipmentComponent())
		{
			Context.bWeaponOut = !Worn->GetWieldedWeaponItem().IsNone();
		}
	}
	Context.bWarned = bWarned;
	return FDAJusticeOptions::JudgeResponse(Context, Rules.Arrest.PolicyFor(Land));
}

bool UDAInfamySubsystem::TryArrest(APlayerState* Arrester, ADAPlayerState* Target, int32 GuardBrawling, int32 Helpers)
{
	using namespace DAInfamySubsystemPrison;
	const UWorld* World = GetWorld();
	if (!Target || !Target->HasAuthority() || !World || !IsServerWorld() || Arrester == Target)
	{
		return false;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Target);
	if (Ledger.FindSentence(Key))
	{
		return false;
	}
	FName Land;
	if (GetPathAtPlayer(Target, &Land) == EDARedemptionPath::None && Land.IsNone())
	{
		// Arrested where no land claims the ground: the land that wants them most.
		const FDAInfamyRecord* Record = Ledger.FindRecord(Key);
		float Most = 0.f;
		for (const TPair<FName, float>& Share : Record ? Record->InfamyByLand : TMap<FName, float>())
		{
			if (Share.Value > Most)
			{
				Most = Share.Value;
				Land = Share.Key;
			}
		}
	}
	if (Ledger.GetInfamyInLand(Key, Land) <= 0.f)
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	if (const double* Last = LastArrestTry.Find(Key); Last && Now - *Last < Rules.Arrest.MinSecondsBetweenTries)
	{
		return false;
	}
	LastArrestTry.Add(Key, Now);

	const ADAPlayerState* Hunter = Cast<ADAPlayerState>(Arrester);
	FDAArrestContext Context;
	Context.ArresterBrawling = Hunter ? SkillLevelOf(*Hunter, TEXT("Skill_Brawling")) : FMath::Max(1, GuardBrawling);
	Context.Helpers = FMath::Max(0, Helpers);
	Context.TargetBrawling = SkillLevelOf(*Target, TEXT("Skill_Brawling"));
	Context.TargetAcrobatics = SkillLevelOf(*Target, TEXT("Skill_Acrobatics"));
	Context.TargetHealth = HealthFractionOf(*Target);
	if (const UAbilitySystemComponent* ASC = Target->GetAbilitySystemComponent())
	{
		const UDAAttributeSet* Set = ASC->GetSet<UDAAttributeSet>();
		Context.TargetStamina = Set && Set->GetMaxStamina() > 0.f ? FMath::Clamp(Set->GetStamina() / Set->GetMaxStamina(), 0.f, 1.f) : 1.f;
	}
	if (const UDAEquipmentComponent* Worn = Target->GetEquipmentComponent())
	{
		Context.bTargetArmed = !Worn->GetWieldedWeaponItem().IsNone();
	}
	const FDAArrestOdds Odds = FDAJusticeOptions::JudgeArrest(Context, Rules.Arrest);
	if (!Odds.bCanTry)
	{
		return false;
	}
	const FVector Where = Target->GetPawn() ? Target->GetPawn()->GetActorLocation() : FVector::ZeroVector;
	if (FMath::FRand() >= Odds.HoldChance)
	{
		// Broke free: resisting arrest, and the law remembers it next time.
		++TimesResisted.FindOrAdd(Key);
		RecordCrime(Target, Hunter, 0, EDACrimeKind::ResistingArrest, Rules.Arrest.PolicyFor(Land).ResistingCharge, Where);
		Teach(*Target, TEXT("Escape_Force"), -1.f, 0.5f, Land);
		return false;
	}
	// Taken: bounties that allow a capture pay the hunter, then the sentence begins.
	if (Hunter)
	{
		const FDAKillResolution Captured = Ledger.CaptureBounties(Key, FDAPlayerKey::FromPlayerState(Hunter), Now, Rules, MakeAssociationQuery());
		Payouts.PayClaims(Captured, Key, CoinBank.Get());
	}
	float Seconds = 0.f;
	if (BeginSentence(Target, Land, EDASentenceKind::Prison, 0.f, Seconds) != EDARedemptionResult::Success)
	{
		return false;
	}
	TimesResisted.Remove(Key);
	if (const FDASentence* Started = Ledger.FindSentence(Key))
	{
		FDASentenceNews News;
		News.Sentence = *Started;
		News.Player = Target;
		News.Law = GetLawAtPlayer(Target);
		News.Location = Where;
		OnArrestedNative.Broadcast(News, Arrester, false);
	}
	return true;
}

bool UDAInfamySubsystem::Surrender(ADAPlayerState* Player)
{
	if (!Player || !Player->HasAuthority() || !IsServerWorld())
	{
		return false;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	FName Land;
	GetPathAtPlayer(Player, &Land);
	if (Land.IsNone() || Ledger.FindSentence(Key) || Ledger.GetInfamyInLand(Key, Land) <= 0.f)
	{
		return false;
	}
	const float ShareOff = FDAJusticeOptions::SurrenderShare(Rules.Arrest.PolicyFor(Land), static_cast<int32>(GetInfamyTier(Player)));
	float Seconds = 0.f;
	if (BeginSentence(Player, Land, EDASentenceKind::Prison, ShareOff, Seconds) != EDARedemptionResult::Success)
	{
		return false;
	}
	if (const FDASentence* Started = Ledger.FindSentence(Key))
	{
		FDASentenceNews News;
		News.Sentence = *Started;
		News.Player = Player;
		News.Law = GetLawAtPlayer(Player);
		News.Location = Player->GetPawn() ? Player->GetPawn()->GetActorLocation() : FVector::ZeroVector;
		OnArrestedNative.Broadcast(News, nullptr, true);
	}
	return true;
}

EDASentenceActivityResult UDAInfamySubsystem::SetSentenceActivity(ADAPlayerState* Player, FName ActivityId)
{
	if (!Player || !Player->HasAuthority() || !IsServerWorld())
	{
		return EDASentenceActivityResult::NoAuthority;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	// A placed site can offer fewer activities than its kind.
	const FDASentence* Serving = Ledger.FindSentence(Key);
	const FDAPrisonSiteInfo* Site = Serving ? FindPrisonSite(Serving->SiteId) : nullptr;
	if (Site && !ActivityId.IsNone() && !Site->Offers(ActivityId))
	{
		return EDASentenceActivityResult::NotAllowedHere;
	}
	const EDASentenceActivityResult Result = Ledger.SetSentenceActivity(Key, ActivityId, Rules);
	if (Result == EDASentenceActivityResult::Success)
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("Infamy: %s now spends their sentence on %s"), *Key.ToString(),
			ActivityId.IsNone() ? TEXT("nothing") : *ActivityId.ToString());
	}
	return Result;
}

void UDAInfamySubsystem::FillWitnessing(FDACrimeReport& Report, const ADAPlayerState* OffenderState, const ADAPlayerState* VictimState,
	int64 VictimNpcId, const FVector& Location) const
{
	if (Report.Law.bInTown)
	{
		Report.Witnessing = EDAKillWitnessing::Witnessed;
		// Still let the NPCs see it, so it lives on in memory and rumour, but the law already knows.
	}
	if (!WitnessProvider || !OffenderState)
	{
		return;
	}
	FDACrimeWitnessRequest Request;
	Request.Killer = OffenderState;
	Request.Victim = VictimState;
	Request.Kind = Report.Kind;
	Request.VictimNpcId = VictimNpcId;
	Request.Location = Location;
	Request.Law = Report.Law;
	Request.MinConfidence = Rules.MinRumourConfidence;
	const FDACrimeWitnessReport Seen = WitnessProvider(Request);
	if (Seen.bAvailable && !Report.Law.bInTown)
	{
		Report.Witnessing = Seen.Believers >= FMath::Max(1, Rules.BelieversToReport) ? EDAKillWitnessing::Witnessed : EDAKillWitnessing::Unwitnessed;
		Report.WitnessFactId = Seen.FactId;
		Report.OffenderPersonId = Seen.KillerPersonId;
	}
}

FDACrimeResolution UDAInfamySubsystem::ApplyCrime(const FDACrimeReport& Report, const FVector& Location)
{
	const TArray<EDAJusticeArcHook> HooksBefore = GetArcHooksOf(Report.Offender);
	const FDACrimeResolution Result = Ledger.ResolveCrime(Report, Rules, Season, MakeAssociationQuery());
	if (Result.PendingCrimeId != 0)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s committed %s unseen; crime %lld (%.1f infamy) waits for a report"), *Report.Offender.ToString(),
			*UEnum::GetValueAsString(Report.Kind), Result.PendingCrimeId, Result.PendingInfamy);
	}
	if (Result.InfamyGained > 0.f)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s +%.1f (now %.1f) for %s"), *Report.Offender.ToString(), Result.InfamyGained,
			Ledger.GetInfamy(Report.Offender), *UEnum::GetValueAsString(Report.Kind));
		FDAKnownCrime Known;
		Known.Offender = Report.Offender;
		Known.Victim = Report.Victim;
		Known.Kind = Report.Kind;
		Known.Law = Report.Law;
		Known.Infamy = Result.InfamyGained;
		Known.OffenderState = FindOnlinePlayer(Report.Offender);
		Known.Location = Location;
		AnnounceKnownCrime(Known, HooksBefore);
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

FDACrimeResolution UDAInfamySubsystem::RecordCrime(const APlayerState* Offender, const APlayerState* VictimPlayer, int64 VictimNpcId, EDACrimeKind Kind,
	float Magnitude, const FVector& Location)
{
	const UWorld* World = GetWorld();
	if (!Offender || !World || !IsServerWorld())
	{
		return FDACrimeResolution();
	}
	FDACrimeReport Report;
	Report.Offender = FDAPlayerKey::FromPlayerState(Offender);
	Report.Victim = VictimPlayer ? FDAPlayerKey::FromPlayerState(VictimPlayer) : FDAPlayerKey();
	Report.Kind = Kind;
	Report.Magnitude = Magnitude;
	Report.Law = GetLawAt(Location);
	Report.Time = World->GetTimeSeconds();
	FillWitnessing(Report, Cast<ADAPlayerState>(Offender), Cast<ADAPlayerState>(VictimPlayer), VictimNpcId, Location);
	return ApplyCrime(Report, Location);
}

void UDAInfamySubsystem::NoteRemainsTaken(const APlayerState* Looter, const APlayerState* Victim, const APlayerState* Killer, const FVector& Location,
	int32 StacksTaken)
{
	if (!Looter || StacksTaken <= 0 || !Rules.Justice.bTheftFromRemainsInTown || !IsServerWorld() || Looter == Victim || Looter == Killer)
	{
		return;
	}
	if (!GetLawAt(Location).bInTown)
	{
		return;
	}
	const FDAPlayerKey LooterKey = FDAPlayerKey::FromPlayerState(Looter);
	const FDAPlayerAssociationQuery Association = MakeAssociationQuery();
	// The killer's side shares the killer's window; the victim's side is looking after their own.
	if (Association && ((Killer && Association(LooterKey, FDAPlayerKey::FromPlayerState(Killer)))
		|| (Victim && Association(LooterKey, FDAPlayerKey::FromPlayerState(Victim)))))
	{
		return;
	}
	RecordCrime(Looter, Victim, 0, EDACrimeKind::Theft, static_cast<float>(StacksTaken), Location);
}

const FName UDAInfamySubsystem::LoadedDiceItemId(TEXT("Item_LoadedDice"));

bool UDAInfamySubsystem::IsLockedUp(const APlayerState* Player) const
{
	const FDASentence* Sentence = Player ? Ledger.FindSentence(FDAPlayerKey::FromPlayerState(Player)) : nullptr;
	return Sentence && Sentence->IsLockedUp();
}

FDAPrisonScene UDAInfamySubsystem::GetPrisonScene(const APlayerState* Prisoner) const
{
	FDAPrisonScene Scene = PrisonSceneProvider ? PrisonSceneProvider(Prisoner) : FDAPrisonScene();
	const APawn* Pawn = Prisoner ? Prisoner->GetPawn() : nullptr;
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!Pawn || !GameState)
	{
		return Scene;
	}
	// Other prisoners about: players serving time nearby (the provider counts NPCs).
	constexpr double NearSq = 1500.0 * 1500.0;
	for (const APlayerState* Other : GameState->PlayerArray)
	{
		const APawn* OtherPawn = Other && Other != Prisoner ? Other->GetPawn() : nullptr;
		if (OtherPawn && IsLockedUp(Other) && FVector::DistSquared(OtherPawn->GetActorLocation(), Pawn->GetActorLocation()) <= NearSq)
		{
			++Scene.Prisoners;
		}
	}
	return Scene;
}

EDAEscapeResult UDAInfamySubsystem::AttemptEscape(ADAPlayerState* Player, EDAEscapeMethod Method)
{
	using namespace DAInfamySubsystemPrison;
	const UWorld* World = GetWorld();
	if (!Player || !Player->HasAuthority() || !World || !IsServerWorld())
	{
		return EDAEscapeResult::NotServing;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	const FDASentence* Serving = Ledger.FindSentence(Key);
	if (!Serving || !Serving->IsLockedUp())
	{
		return EDAEscapeResult::NotServing;
	}
	// A break starts from inside the walls: their jail or prison, or the town of the sentence's land.
	const FDALawContext Here = GetLawAtPlayer(Player);
	if (!IsInPlace(Player, *Serving))
	{
		return EDAEscapeResult::NotServing;
	}
	const FDAPrisonSiteInfo* Site = FindPrisonSite(Serving->SiteId);
	const FDAEscapeMethodRules* MethodRules = Rules.Justice.Escape.FindMethod(Method);
	const double Now = World->GetTimeSeconds();
	if (const double* Last = LastEscapeTry.Find(Key); !MethodRules || (Last && Now - *Last < Rules.Justice.Escape.MinSecondsBetweenTries))
	{
		return EDAEscapeResult::TooSoon;
	}
	LastEscapeTry.Add(Key, Now);

	// What the server sees of the prisoner and the yard; the ledger adds time served, alertness, record and standing.
	FDAEscapeContext Context;
	Context.Method = Method;
	Context.PrimaryLevel = SkillLevelOf(*Player, MethodRules->PrimarySkill);
	Context.SecondaryLevel = SkillLevelOf(*Player, MethodRules->SecondarySkill);
	const UDAInventoryComponent* Bags = Player->GetInventoryComponent();
	Context.bHasTool = Bags && !MethodRules->ToolItem.IsNone() && Bags->CountItem(MethodRules->ToolItem) > 0;
	Context.bCarryingContraband = CarriesContraband(*Player, UDAItemCatalogSubsystem::Get(this));
	Context.CarriedWeight = Bags ? Bags->GetTotalWeight() : 0.f;
	Context.HealthFraction = HealthFractionOf(*Player);
	Context.InfamyTier = static_cast<int32>(GetInfamyTier(Player));
	const FDAPrisonScene Scene = GetPrisonScene(Player);
	Context.Light = Scene.Light;
	Context.WeatherCover = Scene.WeatherCover;
	Context.GuardsNearby = Scene.Guards;
	Context.PrisonersNearby = Scene.Prisoners;
	Context.SiteSecurity = Site ? Site->Security : 0.f;

	const TArray<EDAJusticeArcHook> HooksBefore = GetArcHooksOf(Key);
	const FDAEscapeOutcome Outcome = Ledger.AttemptEscape(Key, Context, FMath::FRand(), Rules);
	if (Outcome.Result != EDAEscapeResult::Escaped && Outcome.Result != EDAEscapeResult::Caught && Outcome.Result != EDAEscapeResult::Aborted)
	{
		return Outcome.Result;
	}
	const FDAEscapeResolution& Resolution = Outcome.Resolution;
	UE_LOG(LogDAGameplay, Log, TEXT("Justice: %s tried %s out of %s: %s (margin %.2f, out %.0f%%, caught %.0f%%)"), *Key.ToString(),
		*UEnum::GetValueAsString(Method), *UEnum::GetValueAsString(Outcome.Sentence.Kind), *UEnum::GetValueAsString(Outcome.Result),
		Resolution.Odds.Margin, Resolution.Odds.EscapeChance * 100.f, Resolution.Odds.CaughtChance * 100.f);
	// Every try teaches the way out it leaned on; a harder break teaches more.
	Teach(*Player, FString::Printf(TEXT("Escape_%s"), *StaticEnum<EDAEscapeMethod>()->GetNameStringByValue(static_cast<int64>(Method))),
		Resolution.Odds.Challenge, Resolution.LearnWeight, Outcome.Sentence.Land);
	if (Outcome.Result == EDAEscapeResult::Aborted)
	{
		return Outcome.Result;
	}

	// The guards always know about a break, out or caught: it is a crime in that land, seen.
	const FVector Where = Player->GetPawn() ? Player->GetPawn()->GetActorLocation() : FVector::ZeroVector;
	FDACrimeReport Report;
	Report.Offender = Key;
	Report.Kind = EDACrimeKind::Escape;
	Report.Law = Here;
	Report.Law.Jurisdiction = Outcome.Sentence.Land;
	Report.Witnessing = EDAKillWitnessing::Witnessed;
	Report.Time = World->GetTimeSeconds();
	ApplyCrime(Report, Where);
	if (Resolution.bAssault)
	{
		FDACrimeReport Assault = Report;
		Assault.Kind = EDACrimeKind::Assault;
		ApplyCrime(Assault, Where);
	}
	if (Outcome.Result == EDAEscapeResult::Escaped)
	{
		// On the way out, a try at the gear lockers (where the keepers allow it to be stolen back).
		if (const FDAGearLocker* Locker = Ledger.FindLocker(Key))
		{
			FDALockerContext Grab;
			Grab.LockpickingLevel = SkillLevelOf(*Player, TEXT("Skill_Lockpicking"));
			Grab.PickpocketLevel = SkillLevelOf(*Player, TEXT("Skill_Pickpocketing"));
			Grab.GuardAlertness = Outcome.Sentence.GuardAlertness;
			Grab.InfamyTier = Context.InfamyTier;
			const float Chance = FDAJusticeOptions::LockerChance(Grab, GearPolicyFor(Locker->Land, Locker->SiteId), Rules.Gear);
			if (FMath::FRand() < Chance)
			{
				ReturnGear(*Player, Key);
			}
			else
			{
				// Left behind: it waits for them like any released prisoner's, fee and all.
				Ledger.ReleaseLocker(Key, FDAJusticeOptions::ReleaseFee(GearPolicyFor(Locker->Land, Locker->SiteId), Locker->NumStacks(),
					Outcome.Sentence.InfamyToClear, Rules.Justice.GetSeverity(Outcome.Sentence.Crime)), World->GetTimeSeconds());
			}
		}
		FDASentenceNews News;
		News.Sentence = Outcome.Sentence;
		News.Player = Player;
		News.Law = Here;
		News.Location = Where;
		OnEscapedNative.Broadcast(News);
	}
	AnnounceNewArcHooks(Key, HooksBefore);
	RefreshHindrance(*Player, Key);
	return Outcome.Result;
}

int64 UDAInfamySubsystem::PlaceWager(ADAPlayerState* Player, int64 Coins)
{
	using namespace DAInfamySubsystemPrison;
	const FDAGamblingRules& Table = Rules.Justice.Gambling;
	if (!Player || !Player->HasAuthority() || !IsServerWorld() || !CoinBank || Coins <= 0 || Coins > Table.MaxWager)
	{
		return -1;
	}
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
	const FDASentence* Serving = Ledger.FindSentence(Key);
	const FDASentenceActivity* Activity = Serving ? Rules.Justice.FindActivity(Serving->ActivityId) : nullptr;
	if (!Serving || !Serving->IsLockedUp() || !Activity || Activity->Kind != EDASentenceActivityKind::Gambling)
	{
		return -1;
	}
	if (!IsInPlace(Player, *Serving))
	{
		return -1;
	}
	FDAWagerContext Context;
	Ledger.FillWagerContext(Key, Context);
	Context.Stake = Coins;
	Context.Purse = CoinBank->GetCoins(Key);
	Context.GamblingLevel = SkillLevelOf(*Player, TEXT("Skill_Gambling"));
	Context.PickpocketLevel = SkillLevelOf(*Player, TEXT("Skill_Pickpocketing"));
	UDAInventoryComponent* Bags = Player->GetInventoryComponent();
	Context.bLoadedDice = Bags && Bags->CountItem(LoadedDiceItemId) > 0;
	Context.HealthFraction = HealthFractionOf(*Player);

	// The stake leaves first; only a stake that really left can win anything.
	if (!CoinBank->TakeCoins(Key, Coins, EDABountyCoinReason::PrisonWager))
	{
		return -1;
	}
	const FDAWagerResolution Outcome = FDAPrisonLife::ResolveWager(Context, FMath::FRand(), FMath::FRand(), Table);
	Ledger.NoteWager(Key, Outcome);
	Teach(*Player, TEXT("Gamble"), Outcome.Odds.Challenge, Outcome.LearnWeight, Serving->Land);
	if (Outcome.bSpotted && Bags)
	{
		// Caught with weighted dice: the table takes them.
		Bags->RemoveItem(LoadedDiceItemId, 1);
	}
	if (Outcome.bWon && !CoinBank->GiveCoins(Key, Outcome.Payout, EDABountyCoinReason::PrisonWinnings))
	{
		// A full purse can't take the winnings: give the stake back so nothing is lost by it.
		CoinBank->GiveCoins(Key, Coins, EDABountyCoinReason::PrisonWinnings);
		return Coins;
	}
	UE_LOG(LogDAGameplay, Verbose, TEXT("Justice: %s staked %lld at %.0f%% and %s"), *Key.ToString(), Coins, Outcome.Odds.WinChance * 100.f,
		Outcome.bSpotted ? TEXT("was caught cheating") : (Outcome.bWon ? TEXT("won") : TEXT("lost")));
	return Outcome.Payout;
}

TArray<EDAJusticeArcHook> UDAInfamySubsystem::GetArcHooksOf(const FDAPlayerKey& Player) const
{
	const FDACriminalHistory* History = Ledger.FindHistory(Player);
	return History ? History->GetArcHooks(Rules.Justice) : TArray<EDAJusticeArcHook>();
}

TArray<EDAJusticeArcHook> UDAInfamySubsystem::GetArcHooks(const APlayerState* Player) const
{
	return Player ? GetArcHooksOf(FDAPlayerKey::FromPlayerState(Player)) : TArray<EDAJusticeArcHook>();
}

void UDAInfamySubsystem::AnnounceKnownCrime(const FDAKnownCrime& Known, const TArray<EDAJusticeArcHook>& HooksBefore)
{
	OnCrimeKnownNative.Broadcast(Known);
	AnnounceNewArcHooks(Known.Offender, HooksBefore);
}

void UDAInfamySubsystem::AnnounceNewArcHooks(const FDAPlayerKey& Player, const TArray<EDAJusticeArcHook>& HooksBefore)
{
	const TArray<EDAJusticeArcHook> HooksNow = GetArcHooksOf(Player);
	const ADAPlayerState* PlayerState = nullptr;
	bool bLookedUp = false;
	for (const EDAJusticeArcHook Hook : HooksNow)
	{
		if (HooksBefore.Contains(Hook))
		{
			continue;
		}
		if (!bLookedUp)
		{
			PlayerState = FindOnlinePlayer(Player);
			bLookedUp = true;
		}
		UE_LOG(LogDAGameplay, Log, TEXT("Justice: %s opened %s"), *Player.ToString(), *UEnum::GetValueAsString(Hook));
		OnArcHookOpenedNative.Broadcast(Player, Hook, PlayerState);
	}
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
		// At their placed jail or prison when they have one; otherwise a town of the sentence's land.
		const bool bInPlace = IsInPlace(Entry.Key, *Sentence);
		// How much this stretch of work is worth, and a lesson in its skill now and then.
		float Output = 1.f;
		const FDASentenceActivity* Activity = Sentence->IsLockedUp() ? Rules.Justice.FindActivity(Sentence->ActivityId) : nullptr;
		if (Activity && bInPlace)
		{
			FDALabourContext Labour;
			Labour.SkillLevel = DAInfamySubsystemPrison::SkillLevelOf(*Entry.Key, Activity->SkillId);
			Labour.SecondsAtIt = Sentence->SecondsAtActivity;
			Labour.HealthFraction = DAInfamySubsystemPrison::HealthFractionOf(*Entry.Key);
			Labour.GuardAlertness = Sentence->GuardAlertness;
			const FDACriminalHistory* Known = Ledger.FindHistory(Entry.Value);
			Labour.UnderworldStanding = (Known ? Known->UnderworldStanding : 0.f) + Sentence->UnderworldEarned;
			Labour.bHonestWork = Activity->ExtraSecondsPerSecond > 0.f;
			Output = FDAPrisonLife::LabourOutput(Labour, Rules.Justice.Labour);
			float& SinceLesson = LabourSinceLesson.FindOrAdd(Entry.Value);
			SinceLesson += Delta;
			if (!Activity->SkillId.IsNone() && SinceLesson >= Rules.Justice.Labour.SecondsPerLesson)
			{
				SinceLesson = 0.f;
				DAInfamySubsystemPrison::Teach(*Entry.Key, Activity->Id.ToString(), -1.f, FMath::Clamp(Output, 0.1f, 1.f), Sentence->Land);
			}
		}
		const EDAInfamyTier Before = Ledger.GetTier(Entry.Value, Rules);
		bool bEnded = false;
		FDASentence Served;
		const TArray<EDAJusticeArcHook> HooksBefore = GetArcHooksOf(Entry.Value);
		const float Cleared = Ledger.ServeSentence(Entry.Value, Delta, bInPlace, Rules, &bEnded, &Served, Output);
		if (bEnded)
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Infamy: %s finished their %s sentence"), *Entry.Value.ToString(), *UEnum::GetValueAsString(Served.Kind));
			AfterRedemption(Entry.Value, Before, Cleared, TEXT("serving a sentence"));
			FDASentenceNews News;
			News.Sentence = Served;
			News.Player = Entry.Key;
			News.Law = GetLawAtPlayer(Entry.Key);
			News.Location = Entry.Key->GetPawn() ? Entry.Key->GetPawn()->GetActorLocation() : FVector::ZeroVector;
			const FDACriminalHistory* History = Ledger.FindHistory(Entry.Value);
			OnSentenceEndedNative.Broadcast(News, History ? *History : FDACriminalHistory());
			ReleaseGear(*Entry.Key, Entry.Value, Served);
			AnnounceNewArcHooks(Entry.Value, HooksBefore);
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
