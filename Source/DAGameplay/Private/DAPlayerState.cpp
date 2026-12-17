// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPlayerState.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "Guilds/DAGuildComponent.h"
#include "Infamy/DAInfamyComponent.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Loot/DALooterComponent.h"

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
	LooterComponent = CreateDefaultSubobject<UDALooterComponent>(TEXT("LooterComponent"));
	InfamyComponent = CreateDefaultSubobject<UDAInfamyComponent>(TEXT("InfamyComponent"));
	GuildComponent = CreateDefaultSubobject<UDAGuildComponent>(TEXT("GuildComponent"));
}

UAbilitySystemComponent* ADAPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}
