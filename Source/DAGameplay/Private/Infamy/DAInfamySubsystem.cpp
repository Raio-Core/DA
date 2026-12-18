// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAInfamySubsystem.h"
#include "DAAttributeSet.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletBountyBank.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Infamy/DAInfamyComponent.h"
#include "Infamy/DAPowerRating.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAInfamySubsystemPrivate
{
	/** Coins * BasisPoints / 10000 without overflowing int64. */
	int64 ApplyBasisPoints(int64 Coins, int32 BasisPoints)
	{
		if (Coins <= 0 || BasisPoints <= 0)
		{
			return 0;
		}
		const int64 Bps = FMath::Min(BasisPoints, 10000);
		return (Coins / 10000) * Bps + ((Coins % 10000) * Bps) / 10000;
	}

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
}

UDAInfamySubsystem* UDAInfamySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAInfamySubsystem>() : nullptr;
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
			Zone->SetPowerRatingProvider([](const ADAPlayerState& PlayerState) -> float
			{
				const FDAItemCatalog* Catalog = UDAItemCatalogSubsystem::Get(&PlayerState);
				const UDAEquipmentComponent* Equipment = PlayerState.GetEquipmentComponent();
				return (Catalog && Equipment) ? FDAPowerRating::GearScore(*Catalog, Equipment->GetLayout(), Equipment->GetEquipment()) : 0.f;
			});
		}
	}
	else
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Infamy: no zone risk subsystem, so no deaths will be seen"));
	}
	DamageHandle = UDAAttributeSet::OnAnyDamageTakenNative.AddUObject(this, &UDAInfamySubsystem::HandleDamageTaken);

	LastTickTime = InWorld.GetTimeSeconds();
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
	int64 Total = 0;
	for (const FOwedPayment& Payment : Owed)
	{
		Total += Payment.Player == Player ? Payment.Amount : 0;
	}
	return Total;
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
	PayOwed();
}

EDAPostBountyResult UDAInfamySubsystem::PostPlayerBounty(ADAPlayerState* Funder, const FDAPlayerKey& Target, int64 Coins)
{
	if (!IsServerWorld() || !Funder || !Funder->HasAuthority())
	{
		return EDAPostBountyResult::NoAuthority;
	}
	const FDAPlayerKey FunderKey = FDAPlayerKey::FromPlayerState(Funder);
	const EDAPostBountyResult Check = Ledger.CanPostPlayerBounty(FunderKey, Target, Coins, Rules);
	if (Check != EDAPostBountyResult::Success)
	{
		return Check;
	}
	if (!CoinBank)
	{
		return EDAPostBountyResult::NoCoinBank;
	}
	// Escrow first: the bounty goes up only once the coins have really left the funder.
	if (!CoinBank->TakeCoins(FunderKey, Coins, EDABountyCoinReason::PlayerBountyEscrow))
	{
		return EDAPostBountyResult::NotEnoughCoins;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const int64 BountyId = Ledger.AddPlayerBounty(FunderKey, Target, Coins, Now, Rules);
	if (BountyId == 0)
	{
		Pay(FunderKey, Coins, EDABountyCoinReason::PlayerBountyRefund);
		return EDAPostBountyResult::InvalidPlayer;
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

	const FDAKillResolution Result = Ledger.ResolveKill(Report, Rules, Season, MakeAssociationQuery());
	if (Result.bSanctionedWar)
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("Infamy: %s killed %s in a siege; no infamy"), *Report.Killer.ToString(), *Report.Victim.ToString());
	}

	// Pay the claims. A kill has one hunter, so the forfeit goes with the first automatic bounty claimed.
	bool bForfeitDone = Result.TargetForfeitBasisPoints <= 0;
	for (const FDABountyClaim& Claim : Result.Claims)
	{
		int64 Paid = 0;
		if (Claim.Bounty.EscrowedCoins > 0)
		{
			Pay(Claim.Hunter, Claim.Bounty.EscrowedCoins, EDABountyCoinReason::BountyRewardEscrow);
			Paid += Claim.Bounty.EscrowedCoins;
		}
		if (Claim.Bounty.MintedReward > 0)
		{
			Pay(Claim.Hunter, Claim.Bounty.MintedReward, EDABountyCoinReason::BountyRewardMinted);
			Paid += Claim.Bounty.MintedReward;
		}
		if (!bForfeitDone && Claim.Bounty.Source == EDABountySource::System)
		{
			bForfeitDone = true;
			if (CoinBank)
			{
				const int64 Forfeit = DAInfamySubsystemPrivate::ApplyBasisPoints(CoinBank->GetCoins(Report.Victim), Result.TargetForfeitBasisPoints);
				if (Forfeit > 0 && CoinBank->TakeCoins(Report.Victim, Forfeit, EDABountyCoinReason::TargetForfeit))
				{
					Pay(Claim.Hunter, Forfeit, EDABountyCoinReason::TargetForfeit);
					Paid += Forfeit;
				}
			}
		}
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

	TArray<FDABounty> Expired;
	Ledger.Expire(Now, Rules, Expired);
	for (const FDABounty& Bounty : Expired)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Bounty %lld on %s expired; refunding %lld coins to %s"), Bounty.BountyId, *Bounty.Target.ToString(),
			Bounty.EscrowedCoins, *Bounty.Funder.ToString());
		if (Bounty.EscrowedCoins > 0 && Bounty.Funder.IsValid())
		{
			Pay(Bounty.Funder, Bounty.EscrowedCoins, EDABountyCoinReason::PlayerBountyRefund);
		}
	}

	PayOwed();

	for (const TPair<ADAPlayerState*, FDAPlayerKey>& Entry : Online)
	{
		RefreshNameplate(*Entry.Key, Entry.Value);
	}
}

void UDAInfamySubsystem::Pay(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason)
{
	if (Amount <= 0 || !Player.IsValid())
	{
		return;
	}
	if (CoinBank && CoinBank->GiveCoins(Player, Amount, Reason))
	{
		return;
	}
	FOwedPayment& Payment = Owed.AddDefaulted_GetRef();
	Payment.Player = Player;
	Payment.Amount = Amount;
	Payment.Reason = Reason;
	UE_LOG(LogDAGameplay, Warning, TEXT("Infamy: %lld coins to %s kept owed (%s)"), Amount, *Player.ToString(),
		CoinBank ? TEXT("bank refused") : TEXT("no coin bank yet"));
}

void UDAInfamySubsystem::PayOwed()
{
	if (!CoinBank || Owed.IsEmpty())
	{
		return;
	}
	Owed.RemoveAll([this](const FOwedPayment& Payment)
	{
		return CoinBank->GiveCoins(Payment.Player, Payment.Amount, Payment.Reason);
	});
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
