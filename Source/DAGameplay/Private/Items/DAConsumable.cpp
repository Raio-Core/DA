// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAConsumable.h"
#include "AbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "Effects/DAGameplayEffects.h"
#include "Items/DAItemTags.h"

FDAOnConsumedNative FDAConsumables::OnConsumedNative;

namespace DAConsumablePrivate
{
	constexpr float RemedyCooldown = 20.f;
	constexpr float FoodCooldown = 10.f;

	/** Food heavier than this is bulk stock (a cask, a sack), not a meal. */
	constexpr float HeaviestMeal = 2.f;

	FDAConsumableStats Remedy(float Heal, std::initializer_list<FGameplayTag> Cures)
	{
		FDAConsumableStats Stats;
		Stats.Kind = EDAConsumableKind::Remedy;
		Stats.Heal = Heal;
		Stats.CooldownSeconds = RemedyCooldown;
		for (const FGameplayTag& Tag : Cures)
		{
			Stats.Cures.AddTag(Tag);
		}
		return Stats;
	}

	FDAConsumableStats Food(float Stamina, float BuffSeconds = 0.f, float MaxHealth = 0.f, float StaminaRegen = 0.f, float MaxStamina = 0.f)
	{
		FDAConsumableStats Stats;
		Stats.Kind = EDAConsumableKind::Food;
		Stats.Stamina = Stamina;
		Stats.CooldownSeconds = FoodCooldown;
		Stats.BuffSeconds = BuffSeconds;
		Stats.BuffMaxHealth = MaxHealth;
		Stats.BuffStaminaRegen = StaminaRegen;
		Stats.BuffMaxStamina = MaxStamina;
		return Stats;
	}

	/** The same meal, served hot. */
	FDAConsumableStats Hot(FDAConsumableStats Stats, float WarmSeconds)
	{
		Stats.WarmSeconds = WarmSeconds;
		return Stats;
	}

	/** First-pass tuning. Meat gives health, bread gives wind, and the better the cooking the longer it lasts. */
	const TMap<FName, FDAConsumableStats>& Presets()
	{
		using namespace DAGameplayTags;
		static const TMap<FName, FDAConsumableStats> Map = {
			{FName(TEXT("Item_Bandage")), Remedy(15.f, {State_Ailment_Bleeding})},
			{FName(TEXT("Item_HealingPoultice")), Remedy(35.f, {State_Ailment_Bleeding, State_Ailment_Burning, State_Ailment_Poisoned})},
			{FName(TEXT("Item_MoonwortSalve")), Remedy(60.f, {State_Ailment_Bleeding, State_Ailment_Burning, State_Ailment_Poisoned})},

			{FName(TEXT("Item_Bread")), Food(25.f, 180.f, 0.f, 1.5f)},
			{FName(TEXT("Item_CookedMeat")), Hot(Food(25.f, 180.f, 5.f), 300.f)},
			{FName(TEXT("Item_SaltedMeat")), Food(20.f, 120.f, 5.f)},
			{FName(TEXT("Item_RoastFish")), Hot(Food(22.f, 180.f, 0.f, 1.f), 300.f)},
			{FName(TEXT("Item_SmokedFish")), Food(18.f, 150.f, 0.f, 1.f)},
			{FName(TEXT("Item_RaisedPie")), Hot(Food(40.f, 300.f, 10.f, 1.5f), 480.f)},
			{FName(TEXT("Item_FeastPlatter")), Hot(Food(60.f, 600.f, 15.f, 3.f, 15.f), 900.f)},

			// Tagged as food for the economy, but needs a hearth first.
			{FName(TEXT("Item_RawMeat")), FDAConsumableStats()},
			{FName(TEXT("Item_RawFish")), FDAConsumableStats()},
			{FName(TEXT("Item_Grain")), FDAConsumableStats()},
		};
		return Map;
	}

	/** Raises Current by up to Amount without passing Max. Moves the base value, so temporary modifiers stay intact. */
	void Restore(UAbilitySystemComponent& ASC, const FGameplayAttribute& Current, const FGameplayAttribute& Max, float Amount)
	{
		const float Gain = FMath::Min(Amount, ASC.GetNumericAttribute(Max) - ASC.GetNumericAttribute(Current));
		if (Gain > 0.f)
		{
			ASC.SetNumericAttributeBase(Current, ASC.GetNumericAttributeBase(Current) + Gain);
		}
	}

	bool WouldRestore(const UAbilitySystemComponent& ASC, const FGameplayAttribute& Current, const FGameplayAttribute& Max, float Amount)
	{
		return Amount > 0.f && ASC.GetNumericAttribute(Current) < ASC.GetNumericAttribute(Max);
	}
}

FDAConsumableStats FDAConsumables::MakePreset(FName ItemId, const FGameplayTagContainer& ItemTags, float Weight)
{
	if (const FDAConsumableStats* Preset = DAConsumablePrivate::Presets().Find(ItemId))
	{
		return *Preset;
	}
	if (ItemTags.HasTag(DAItemTags::Item_Food) && Weight <= DAConsumablePrivate::HeaviestMeal)
	{
		return DAConsumablePrivate::Food(15.f);
	}
	return FDAConsumableStats();
}

EDAInventoryResult FDAConsumables::CanUse(const UAbilitySystemComponent& ASC, const FDAConsumableStats& Stats)
{
	using namespace DAGameplayTags;
	if (!Stats.IsUsable())
	{
		return EDAInventoryResult::NotUsable;
	}
	if (!ASC.GetSet<UDAAttributeSet>())
	{
		return EDAInventoryResult::CannotUseNow;
	}
	for (const FGameplayTag& Tag : {State_Dead.GetTag(), State_Downed.GetTag(), State_PostureBroken.GetTag(), State_Attacking.GetTag(),
		State_Dodging.GetTag(), State_Blocking.GetTag()})
	{
		if (ASC.HasMatchingGameplayTag(Tag))
		{
			return EDAInventoryResult::CannotUseNow;
		}
	}
	const bool bHelps = Stats.HasBuff() || Stats.WarmSeconds > 0.f
		|| DAConsumablePrivate::WouldRestore(ASC, UDAAttributeSet::GetHealthAttribute(), UDAAttributeSet::GetMaxHealthAttribute(), Stats.Heal)
		|| DAConsumablePrivate::WouldRestore(ASC, UDAAttributeSet::GetStaminaAttribute(), UDAAttributeSet::GetMaxStaminaAttribute(), Stats.Stamina)
		|| ASC.HasAnyMatchingGameplayTags(Stats.Cures);
	return bHelps ? EDAInventoryResult::Success : EDAInventoryResult::NoEffect;
}

void FDAConsumables::ServerApply(UAbilitySystemComponent& ASC, const FDAConsumableStats& Stats)
{
	using namespace DAGameplayTags;
	if (!ASC.IsOwnerActorAuthoritative())
	{
		return;
	}

	if (!Stats.Cures.IsEmpty())
	{
		ASC.RemoveActiveEffectsWithGrantedTags(Stats.Cures);
	}

	// The buff goes on before the restore, so a meal that raises a maximum also helps to fill it.
	if (Stats.HasBuff())
	{
		const FGameplayTagContainer WellFed(State_WellFed);
		ASC.RemoveActiveEffectsWithGrantedTags(WellFed);
		const FGameplayEffectSpecHandle Spec = ASC.MakeOutgoingSpec(UDAGE_FoodBuff::StaticClass(), 1.f, ASC.MakeEffectContext());
		if (Spec.IsValid())
		{
			Spec.Data->DynamicGrantedTags.AddTag(State_WellFed);
			Spec.Data->SetSetByCallerMagnitude(Data_Duration, Stats.BuffSeconds);
			Spec.Data->SetSetByCallerMagnitude(Data_Buff_MaxHealth, Stats.BuffMaxHealth);
			Spec.Data->SetSetByCallerMagnitude(Data_Buff_MaxStamina, Stats.BuffMaxStamina);
			Spec.Data->SetSetByCallerMagnitude(Data_Buff_StaminaRegen, Stats.BuffStaminaRegen);
			ASC.ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		}
	}

	// Its own effect, so bread after a hot pie replaces the pie's buff but not its warmth.
	if (Stats.WarmSeconds > 0.f)
	{
		ASC.RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Status_Weather_HotFood));
		const FGameplayEffectSpecHandle Spec = ASC.MakeOutgoingSpec(UDAGE_HotMeal::StaticClass(), 1.f, ASC.MakeEffectContext());
		if (Spec.IsValid())
		{
			Spec.Data->DynamicGrantedTags.AddTag(Status_Weather_HotFood);
			Spec.Data->SetSetByCallerMagnitude(Data_Duration, Stats.WarmSeconds);
			ASC.ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		}
	}

	DAConsumablePrivate::Restore(ASC, UDAAttributeSet::GetHealthAttribute(), UDAAttributeSet::GetMaxHealthAttribute(), Stats.Heal);
	DAConsumablePrivate::Restore(ASC, UDAAttributeSet::GetStaminaAttribute(), UDAAttributeSet::GetMaxStaminaAttribute(), Stats.Stamina);
	OnConsumedNative.Broadcast(ASC, Stats);
}
