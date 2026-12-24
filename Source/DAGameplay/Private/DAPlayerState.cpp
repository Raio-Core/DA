// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPlayerState.h"
#include "Bank/DABankVault.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "Character/DACharacterComponent.h"
#include "Chat/DAChatComponent.h"
#include "Combat/DACombatFeedbackComponent.h"
#include "Combat/DADeathReplayComponent.h"
#include "Guilds/DAGuildComponent.h"
#include "Parties/DAPartyComponent.h"
#include "Infamy/DAInfamyComponent.h"
#include "Interaction/DAServerInteraction.h"
#include "Items/DAEquipmentComponent.h"
#include "Economy/DAWalletComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Market/DAMarketComponent.h"
#include "Loot/DALooterComponent.h"
#include "Merchant/DAShopperComponent.h"
#include "Net/UnrealNetwork.h"
#include "Skills/DASkillComponent.h"

ADAPlayerState::ADAPlayerState()
{
	// The ASC lives here, so the player state must update as often as a pawn would.
	SetNetUpdateFrequency(100.f);
	SetMinNetUpdateFrequency(30.f);

	AbilitySystemComponent = CreateDefaultSubobject<UDAAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet = CreateDefaultSubobject<UDAAttributeSet>(TEXT("AttributeSet"));

	InventoryComponent = CreateDefaultSubobject<UDAInventoryComponent>(TEXT("InventoryComponent"));
	EquipmentComponent = CreateDefaultSubobject<UDAEquipmentComponent>(TEXT("EquipmentComponent"));
	WalletComponent = CreateDefaultSubobject<UDAWalletComponent>(TEXT("WalletComponent"));
	BankComponent = CreateDefaultSubobject<UDABankComponent>(TEXT("BankComponent"));
	MarketComponent = CreateDefaultSubobject<UDAMarketComponent>(TEXT("MarketComponent"));
	LooterComponent = CreateDefaultSubobject<UDALooterComponent>(TEXT("LooterComponent"));
	InfamyComponent = CreateDefaultSubobject<UDAInfamyComponent>(TEXT("InfamyComponent"));
	GuildComponent = CreateDefaultSubobject<UDAGuildComponent>(TEXT("GuildComponent"));
	PartyComponent = CreateDefaultSubobject<UDAPartyComponent>(TEXT("PartyComponent"));
	InteractionComponent = CreateDefaultSubobject<UDAInteractionComponent>(TEXT("InteractionComponent"));
	ShopperComponent = CreateDefaultSubobject<UDAShopperComponent>(TEXT("ShopperComponent"));
	ChatComponent = CreateDefaultSubobject<UDAChatComponent>(TEXT("ChatComponent"));
	SkillComponent = CreateDefaultSubobject<UDASkillComponent>(TEXT("SkillComponent"));
	CharacterComponent = CreateDefaultSubobject<UDACharacterComponent>(TEXT("CharacterComponent"));
	CombatFeedbackComponent = CreateDefaultSubobject<UDACombatFeedbackComponent>(TEXT("CombatFeedbackComponent"));
	DeathReplayComponent = CreateDefaultSubobject<UDADeathReplayComponent>(TEXT("DeathReplayComponent"));
}

UAbilitySystemComponent* ADAPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ADAPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ADAPlayerState, LastDeathSummary, COND_OwnerOnly);
}

void ADAPlayerState::SetLastDeathSummary(const FDADeathSummary& InSummary)
{
	if (HasAuthority())
	{
		const EDARespawnTarget KeptTarget = LastDeathSummary.PreferredRespawn;
		LastDeathSummary = InSummary;
		LastDeathSummary.PreferredRespawn = KeptTarget;
		OnDeathSummaryUpdated.Broadcast(LastDeathSummary);
	}
}

void ADAPlayerState::RequestSetPreferredRespawn_Implementation(EDARespawnTarget Target)
{
	LastDeathSummary.PreferredRespawn = Target;
	OnDeathSummaryUpdated.Broadcast(LastDeathSummary);
}

void ADAPlayerState::OnRep_LastDeathSummary()
{
	OnDeathSummaryUpdated.Broadcast(LastDeathSummary);
}
