// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPlayerState.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "Economy/DAWalletComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Market/DAMarketComponent.h"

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
	WalletComponent = CreateDefaultSubobject<UDAWalletComponent>(TEXT("WalletComponent"));
	MarketComponent = CreateDefaultSubobject<UDAMarketComponent>(TEXT("MarketComponent"));
}

UAbilitySystemComponent* ADAPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}
