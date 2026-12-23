// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIFormat.h"

#include "DAGameplayTags.h"

#define LOCTEXT_NAMESPACE "DAUIFormat"

namespace DAUIFormat
{
	namespace
	{
		const TCHAR PoundSign = TCHAR(0x00A3);
	}

	FText Coins(int64 Pence)
	{
		const bool bNegative = Pence < 0;
		// Avoid -INT64_MIN overflow: clamp first. Real balances are capped far below this.
		const uint64 Abs = bNegative ? static_cast<uint64>(-(Pence + 1)) + 1u : static_cast<uint64>(Pence);

		const uint64 PerPound = static_cast<uint64>(PencePerShilling * ShillingsPerPound);
		const uint64 Pounds = Abs / PerPound;
		const uint64 Shillings = (Abs % PerPound) / static_cast<uint64>(PencePerShilling);
		const uint64 Pennies = Abs % static_cast<uint64>(PencePerShilling);

		FString Out = bNegative ? TEXT("-") : TEXT("");
		if (Pounds > 0)
		{
			Out += FString::Printf(TEXT("%c%llu"), PoundSign, Pounds);
		}
		if (Shillings > 0)
		{
			Out += FString::Printf(TEXT("%s%llus"), Out.Len() > (bNegative ? 1 : 0) ? TEXT(" ") : TEXT(""), Shillings);
		}
		if (Pennies > 0 || (Pounds == 0 && Shillings == 0))
		{
			Out += FString::Printf(TEXT("%s%llud"), Out.Len() > (bNegative ? 1 : 0) ? TEXT(" ") : TEXT(""), Pennies);
		}
		return FText::FromString(Out);
	}

	bool ParseCoins(const FString& Text, int64& OutPence)
	{
		OutPence = 0;

		// ParseIntoArray takes one delimiter string, not a set, so commas become spaces first.
		TArray<FString> Tokens;
		Text.Replace(TEXT(","), TEXT(" ")).ParseIntoArray(Tokens, TEXT(" "), true);
		if (Tokens.IsEmpty())
		{
			return false;
		}

		constexpr int64 Limit = 1000000000000000LL; // FDACoinPurse::MaxCoins; nothing larger can exist.
		int64 Total = 0;

		for (const FString& Token : Tokens)
		{
			int32 Begin = 0;
			int32 End = Token.Len();
			int64 Multiplier = 0; // 0 = not decided yet

			// A pound sign in front, as in the output of Coins().
			if (End > 0 && Token[0] == PoundSign)
			{
				Multiplier = PencePerShilling * ShillingsPerPound;
				Begin = 1;
			}
			// "3s": unit letter at the end.
			if (End > Begin)
			{
				const TCHAR Last = FChar::ToLower(Token[End - 1]);
				int64 Unit = 0;
				if (Last == TEXT('l') || Token[End - 1] == PoundSign)
				{
					Unit = PencePerShilling * ShillingsPerPound;
				}
				else if (Last == TEXT('s'))
				{
					Unit = PencePerShilling;
				}
				else if (Last == TEXT('d') || Last == TEXT('p'))
				{
					Unit = 1;
				}
				if (Unit != 0)
				{
					if (Multiplier != 0)
					{
						return false; // both a prefix and a suffix
					}
					Multiplier = Unit;
					--End;
				}
			}
			if (Multiplier == 0)
			{
				// A bare number is pence, but only when it is the only token.
				if (Tokens.Num() != 1)
				{
					return false;
				}
				Multiplier = 1;
			}
			if (End <= Begin)
			{
				return false;
			}

			int64 Number = 0;
			for (int32 i = Begin; i < End; ++i)
			{
				if (!FChar::IsDigit(Token[i]))
				{
					return false;
				}
				Number = Number * 10 + (Token[i] - TEXT('0'));
				if (Number > Limit)
				{
					return false;
				}
			}
			if (Number > Limit / Multiplier)
			{
				return false;
			}
			Total += Number * Multiplier;
			if (Total > Limit)
			{
				return false;
			}
		}

		OutPence = Total;
		return true;
	}

	FText InventoryResult(EDAInventoryResult Result)
	{
		switch (Result)
		{
		case EDAInventoryResult::Success:        return LOCTEXT("InvOk", "Done.");
		case EDAInventoryResult::UnknownItem:    return LOCTEXT("InvUnknownItem", "That item is not known.");
		case EDAInventoryResult::InvalidCount:   return LOCTEXT("InvBadCount", "That amount is not valid.");
		case EDAInventoryResult::InvalidSlot:    return LOCTEXT("InvBadSlot", "That slot is not valid.");
		case EDAInventoryResult::NotEnoughSpace: return LOCTEXT("InvNoSpace", "There is no room for that.");
		case EDAInventoryResult::OverWeight:     return LOCTEXT("InvOverWeight", "That is too heavy to carry.");
		case EDAInventoryResult::NotEnoughItems: return LOCTEXT("InvNotEnough", "You do not have enough of that.");
		case EDAInventoryResult::SlotOccupied:   return LOCTEXT("InvOccupied", "That slot holds something else.");
		case EDAInventoryResult::UnknownRecipe:  return LOCTEXT("InvUnknownRecipe", "That recipe is not known.");
		case EDAInventoryResult::Busy:           return LOCTEXT("InvBusy", "You are already crafting.");
		case EDAInventoryResult::NoAuthority:    return LOCTEXT("InvNoAuth", "That cannot be done here.");
		case EDAInventoryResult::MissingStation: return LOCTEXT("InvNoStation", "You need to be at the right crafting station.");
		case EDAInventoryResult::NotSkilled:     return LOCTEXT("InvNotSkilled", "This is beyond your skill. Practise on easier work first.");
		case EDAInventoryResult::NotUsable:      return LOCTEXT("InvNotUsable", "That cannot be eaten or applied.");
		case EDAInventoryResult::NoEffect:       return LOCTEXT("InvNoEffect", "You do not need that right now.");
		case EDAInventoryResult::OnCooldown:     return LOCTEXT("InvCooldown", "Too soon after the last one.");
		case EDAInventoryResult::CannotUseNow:   return LOCTEXT("InvCannotUse", "You cannot do that right now.");
		default:                                 return LOCTEXT("InvUnknown", "That did not work.");
		}
	}

	FText Consumable(const FDAConsumableStats& Stats)
	{
		TArray<FText> Parts;
		if (!Stats.IsUsable())
		{
			return FText::GetEmpty();
		}
		if (Stats.Heal > 0.f)
		{
			Parts.Add(FText::Format(LOCTEXT("UseHeal", "Heals {0}."), FText::AsNumber(Stats.Heal)));
		}
		if (Stats.Stamina > 0.f)
		{
			Parts.Add(FText::Format(LOCTEXT("UseStamina", "Restores {0} stamina."), FText::AsNumber(Stats.Stamina)));
		}
		TArray<FText> Cures;
		if (Stats.Cures.HasTag(DAGameplayTags::State_Ailment_Bleeding)) { Cures.Add(LOCTEXT("CureBleed", "bleeding")); }
		if (Stats.Cures.HasTag(DAGameplayTags::State_Ailment_Burning)) { Cures.Add(LOCTEXT("CureBurn", "burns")); }
		if (Stats.Cures.HasTag(DAGameplayTags::State_Ailment_Poisoned)) { Cures.Add(LOCTEXT("CurePoison", "poison")); }
		if (!Cures.IsEmpty())
		{
			Parts.Add(FText::Format(LOCTEXT("UseCures", "Treats {0}."), FText::Join(LOCTEXT("CureSeparator", ", "), Cures)));
		}
		if (Stats.HasBuff())
		{
			TArray<FText> Bonuses;
			if (Stats.BuffMaxHealth > 0.f) { Bonuses.Add(FText::Format(LOCTEXT("BuffHealth", "+{0} max health"), FText::AsNumber(Stats.BuffMaxHealth))); }
			if (Stats.BuffMaxStamina > 0.f) { Bonuses.Add(FText::Format(LOCTEXT("BuffStamina", "+{0} max stamina"), FText::AsNumber(Stats.BuffMaxStamina))); }
			if (Stats.BuffStaminaRegen > 0.f) { Bonuses.Add(FText::Format(LOCTEXT("BuffRegen", "+{0} stamina a second"), FText::AsNumber(Stats.BuffStaminaRegen))); }
			Parts.Add(FText::Format(LOCTEXT("UseBuff", "{0} for {1} min."), FText::Join(LOCTEXT("BuffSeparator", ", "), Bonuses), FText::AsNumber(Stats.BuffSeconds / 60.f)));
		}
		if (Stats.WarmSeconds > 0.f)
		{
			Parts.Add(FText::Format(LOCTEXT("UseWarm", "Drives out the cold and keeps you warm for {0} min."), FText::AsNumber(Stats.WarmSeconds / 60.f)));
		}
		return FText::Join(LOCTEXT("UseSeparator", " "), Parts);
	}

	FText EquipmentResult(EDAEquipmentResult Result)
	{
		switch (Result)
		{
		case EDAEquipmentResult::Success:             return LOCTEXT("EqOk", "Done.");
		case EDAEquipmentResult::InvalidSlot:         return LOCTEXT("EqBadSlot", "That gear slot is not valid.");
		case EDAEquipmentResult::InvalidInventorySlot:return LOCTEXT("EqBadInvSlot", "That bag slot is not valid.");
		case EDAEquipmentResult::EmptySlot:           return LOCTEXT("EqEmpty", "There is nothing there.");
		case EDAEquipmentResult::UnknownItem:         return LOCTEXT("EqUnknownItem", "That item is not known.");
		case EDAEquipmentResult::NotEquippable:       return LOCTEXT("EqNotEquippable", "That cannot be worn.");
		case EDAEquipmentResult::WrongSlotType:       return LOCTEXT("EqWrongSlot", "That does not go in that slot.");
		case EDAEquipmentResult::NotTetherEligible:   return LOCTEXT("EqNotTether", "That cannot be tethered.");
		case EDAEquipmentResult::NotEnoughSpace:      return LOCTEXT("EqNoSpace", "Your bags are full.");
		case EDAEquipmentResult::OverWeight:          return LOCTEXT("EqOverWeight", "That is too heavy to carry.");
		case EDAEquipmentResult::SlotOccupied:        return LOCTEXT("EqOccupied", "That bag slot holds something else.");
		case EDAEquipmentResult::Protected:           return LOCTEXT("EqProtected", "That slot is protected.");
		case EDAEquipmentResult::NoAuthority:         return LOCTEXT("EqNoAuth", "That cannot be done here.");
		default:                                      return LOCTEXT("EqUnknown", "That did not work.");
		}
	}

	FText RepairResult(EDARepairResult Result)
	{
		switch (Result)
		{
		case EDARepairResult::Success:          return LOCTEXT("RpOk", "Done.");
		case EDARepairResult::Disabled:         return LOCTEXT("RpDisabled", "Gear cannot be repaired.");
		case EDARepairResult::NothingToRepair:  return LOCTEXT("RpNothing", "That does not need mending.");
		case EDARepairResult::NotRepairable:    return LOCTEXT("RpNever", "That cannot be mended.");
		case EDARepairResult::MissingStation:   return LOCTEXT("RpStation", "You need to be at the right station to mend that.");
		case EDARepairResult::SkillTooLow:      return LOCTEXT("RpSkill", "You are not skilled enough to mend that.");
		case EDARepairResult::MissingMaterials: return LOCTEXT("RpMaterials", "You do not have the materials to mend that.");
		case EDARepairResult::Busy:             return LOCTEXT("RpBusy", "Your hands are already busy.");
		case EDARepairResult::Interrupted:      return LOCTEXT("RpInterrupted", "The work was interrupted. Nothing was spent.");
		default:                                return LOCTEXT("RpUnknown", "That did not work.");
		}
	}

	FText MarketResult(EDAMarketResult Result)
	{
		switch (Result)
		{
		case EDAMarketResult::Success:         return LOCTEXT("MkOk", "Done.");
		case EDAMarketResult::UnknownRegion:   return LOCTEXT("MkUnknownRegion", "There is no market here.");
		case EDAMarketResult::WrongRegion:     return LOCTEXT("MkWrongRegion", "You must stand in that market to trade.");
		case EDAMarketResult::UnknownItem:     return LOCTEXT("MkUnknownItem", "That item is not known.");
		case EDAMarketResult::InvalidPrice:    return LOCTEXT("MkBadPrice", "That price is not allowed.");
		case EDAMarketResult::InvalidQuantity: return LOCTEXT("MkBadQty", "That quantity is not allowed.");
		case EDAMarketResult::NotEnoughItems:  return LOCTEXT("MkNotEnoughItems", "You do not have enough of that to sell.");
		case EDAMarketResult::NotEnoughCoins:  return LOCTEXT("MkNotEnoughCoins", "You cannot afford that, including the listing fee.");
		case EDAMarketResult::TooManyOrders:   return LOCTEXT("MkTooMany", "You have too many open orders here.");
		case EDAMarketResult::UnknownOrder:    return LOCTEXT("MkUnknownOrder", "That order no longer exists.");
		case EDAMarketResult::NotOrderOwner:   return LOCTEXT("MkNotOwner", "That order is not yours.");
		case EDAMarketResult::SelfTrade:       return LOCTEXT("MkSelfTrade", "That would trade against your own order.");
		case EDAMarketResult::InvalidTrader:   return LOCTEXT("MkBadTrader", "Your trader record is not ready.");
		case EDAMarketResult::NothingToCollect:return LOCTEXT("MkNothing", "Nothing is waiting for you.");
		case EDAMarketResult::RateLimited:     return LOCTEXT("MkRate", "Slow down a moment.");
		case EDAMarketResult::NoAuthority:     return LOCTEXT("MkNoAuth", "That cannot be done here.");
		case EDAMarketResult::MarketClosed:    return LOCTEXT("MkClosed", "The market is closed for now.");
		default:                               return LOCTEXT("MkUnknown", "That did not work.");
		}
	}

	FText InfamyTier(EDAInfamyTier Tier)
	{
		switch (Tier)
		{
		case EDAInfamyTier::Clean:     return LOCTEXT("TierClean", "Clean");
		case EDAInfamyTier::Wanted:    return LOCTEXT("TierWanted", "Wanted");
		case EDAInfamyTier::Notorious: return LOCTEXT("TierNotorious", "Notorious");
		case EDAInfamyTier::Infamous:  return LOCTEXT("TierInfamous", "Infamous");
		default:                       return LOCTEXT("TierUnknown", "Unknown");
		}
	}

	FText PostBountyResult(EDAPostBountyResult Result)
	{
		switch (Result)
		{
		case EDAPostBountyResult::Success:               return LOCTEXT("BtOk", "Bounty posted.");
		case EDAPostBountyResult::InvalidPlayer:         return LOCTEXT("BtInvalid", "That player cannot be marked.");
		case EDAPostBountyResult::FunderIsTarget:        return LOCTEXT("BtSelf", "You cannot put a bounty on yourself.");
		case EDAPostBountyResult::BelowMinimum:          return LOCTEXT("BtMin", "That is below the smallest bounty allowed.");
		case EDAPostBountyResult::TooManyActiveBounties: return LOCTEXT("BtTooMany", "You already have too many bounties posted.");
		case EDAPostBountyResult::NoCoinBank:            return LOCTEXT("BtNoBank", "Bounties are not open yet.");
		case EDAPostBountyResult::NotEnoughCoins:        return LOCTEXT("BtBroke", "You cannot afford that.");
		case EDAPostBountyResult::NoAuthority:           return LOCTEXT("BtNoAuth", "That cannot be done here.");
		default:                                         return LOCTEXT("BtUnknown", "That did not work.");
		}
	}
}

#undef LOCTEXT_NAMESPACE
