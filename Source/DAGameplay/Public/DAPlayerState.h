// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "Combat/DADeathSummary.h"
#include "DAPlayerState.generated.h"

class UDAAbilitySystemComponent;
class UDAAttributeSet;
class UDAInventoryComponent;
class UDAEquipmentComponent;
class UDAMarketComponent;
class UDAWalletComponent;
class UDALooterComponent;
class UDAInfamyComponent;
class UDAGuildComponent;
class UDAPartyComponent;
class UDAInteractionComponent;
class UDAShopperComponent;
class UDAChatComponent;
class UDASkillComponent;
class UDABankComponent;
class UDACharacterComponent;
class UDACombatFeedbackComponent;
class UDADeathReplayComponent;

/**
 * Owns the player's Ability System Component so abilities, effects and attributes survive pawn death and respawn.
 * Replication mode is Mixed: full effect info to the owner, minimal to everyone else.
 * Also owns the player's inventory (owner only) and equipment (owner full, others see visible gear).
 * Also owns the player's inventory, coin wallet and market access, each replicated to the owner only.
 * Also carries the infamy nameplate state (tier and bounty flag, seen by everyone)
 * and the guild view (name and tag seen by everyone, roster and treasury owner only),
 * and the party view (party id seen by everyone, members and invites owner only).
 * Also sends and receives the player's chat (ignore list owner only).
 * Also owns the player's use-based skills (owner only).
 * Also carries the created character: name, homeland and look (seen by everyone).
 */
UCLASS()
class DAGAMEPLAY_API ADAPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ADAPlayerState();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category = "Abilities")
	UDAAbilitySystemComponent* GetDAAbilitySystemComponent() const { return AbilitySystemComponent; }

	UFUNCTION(BlueprintPure, Category = "Abilities")
	UDAAttributeSet* GetAttributeSet() const { return AttributeSet; }

	UFUNCTION(BlueprintPure, Category = "Inventory")
	UDAInventoryComponent* GetInventoryComponent() const { return InventoryComponent; }

	UFUNCTION(BlueprintPure, Category = "Equipment")
	UDAEquipmentComponent* GetEquipmentComponent() const { return EquipmentComponent; }
	UFUNCTION(BlueprintPure, Category = "Coin")
	UDAWalletComponent* GetWalletComponent() const { return WalletComponent; }

	UFUNCTION(BlueprintPure, Category = "Market")
	UDAMarketComponent* GetMarketComponent() const { return MarketComponent; }

	UFUNCTION(BlueprintPure, Category = "Loot")
	UDALooterComponent* GetLooterComponent() const { return LooterComponent; }

	UFUNCTION(BlueprintPure, Category = "Infamy")
	UDAInfamyComponent* GetInfamyComponent() const { return InfamyComponent; }

	UFUNCTION(BlueprintPure, Category = "Guild")
	UDAGuildComponent* GetGuildComponent() const { return GuildComponent; }

	UFUNCTION(BlueprintPure, Category = "Party")
	UDAPartyComponent* GetPartyComponent() const { return PartyComponent; }

	UDAInteractionComponent* GetInteractionComponent() const { return InteractionComponent; }

	UFUNCTION(BlueprintPure, Category = "Merchant")
	UDAShopperComponent* GetShopperComponent() const { return ShopperComponent; }

	UFUNCTION(BlueprintPure, Category = "Chat")
	UDAChatComponent* GetChatComponent() const { return ChatComponent; }

	UFUNCTION(BlueprintPure, Category = "Skills")
	UDASkillComponent* GetSkillComponent() const { return SkillComponent; }

	UFUNCTION(BlueprintPure, Category = "Bank")
	UDABankComponent* GetBankComponent() const { return BankComponent; }

	UFUNCTION(BlueprintPure, Category = "Character")
	UDACharacterComponent* GetCharacterComponent() const { return CharacterComponent; }

	UDACombatFeedbackComponent* GetCombatFeedbackComponent() const { return CombatFeedbackComponent; }

	UDADeathReplayComponent* GetDeathReplayComponent() const { return DeathReplayComponent; }

	UFUNCTION(BlueprintPure, Category = "Death")
	const FDADeathSummary& GetLastDeathSummary() const { return LastDeathSummary; }

	UFUNCTION(BlueprintPure, Category = "Death")
	EDARespawnTarget GetPreferredRespawn() const { return LastDeathSummary.PreferredRespawn; }

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Death")
	void RequestSetPreferredRespawn(EDARespawnTarget Target);

	void SetLastDeathSummary(const FDADeathSummary& InSummary);

	DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnDeathSummaryUpdated, const FDADeathSummary&);
	FDAOnDeathSummaryUpdated OnDeathSummaryUpdated;

private:
	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UDAAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UDAAttributeSet> AttributeSet;

	/** On the player state, like the ASC, so the inventory survives death and respawn. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAInventoryComponent> InventoryComponent;

	/** Next to the inventory and the ASC, so worn gear and its stats survive respawn until a drop rule takes them. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAEquipmentComponent> EquipmentComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Coin", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAWalletComponent> WalletComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bank", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDABankComponent> BankComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAMarketComponent> MarketComponent;

	/** Sends this player's validated loot requests; on the player state because the client owns it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Loot", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDALooterComponent> LooterComponent;

	/** Infamy tier and bounty flag for nameplates; written only by the server's infamy subsystem. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAInfamyComponent> InfamyComponent;

	/** Sends guild and territory requests and shows the guild; written only by the server's guild subsystem. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAGuildComponent> GuildComponent;

	/** Sends party requests and shows the party; written only by the server's party subsystem. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Party", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAPartyComponent> PartyComponent;

	/** Server-checked use of world actors: carcasses, gathering nodes, job boards, war banners. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAInteractionComponent> InteractionComponent;

	/** Sends this player's validated buy and sell requests to merchants. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAShopperComponent> ShopperComponent;

	/** Sends chat requests and receives delivered lines; the server's chat subsystem decides who hears what. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDAChatComponent> ChatComponent;

	/** Classless, use-based skills; changed only by the server from uses it saw happen. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skills", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDASkillComponent> SkillComponent;

	/** Name, homeland and look; set only by the server's character subsystem. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDACharacterComponent> CharacterComponent;

	/** Receives the hits this player can see; the server chooses them. */
	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UDACombatFeedbackComponent> CombatFeedbackComponent;

	/** Receives the last seconds before this player went down, once they are dead. */
	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UDADeathReplayComponent> DeathReplayComponent;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_LastDeathSummary();

	UPROPERTY(ReplicatedUsing = OnRep_LastDeathSummary)
	FDADeathSummary LastDeathSummary;
};
