// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DAUILoopText.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"

#define LOCTEXT_NAMESPACE "DAUILoopText"

FText DAUILoopText::ItemName(const UObject* WorldContext, FName ItemId)
{
	if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(WorldContext))
	{
		if (const UDAItemDefinition* Def = Catalog->FindItemDefinition(ItemId))
		{
			if (!Def->DisplayName.IsEmpty())
			{
				return Def->DisplayName;
			}
		}
	}
	return FText::FromName(ItemId);
}

FText DAUILoopText::RecipeName(const UObject* WorldContext, FName RecipeId)
{
	if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(WorldContext))
	{
		if (const UDARecipeDefinition* Def = Catalog->FindRecipeDefinition(RecipeId))
		{
			if (!Def->DisplayName.IsEmpty())
			{
				return Def->DisplayName;
			}
		}
	}
	return FText::FromName(RecipeId);
}

FText DAUILoopText::QualityTier(EDACraftQualityTier Tier)
{
	switch (Tier)
	{
	case EDACraftQualityTier::Crude:      return LOCTEXT("QCrude", "Crude");
	case EDACraftQualityTier::Fine:       return LOCTEXT("QFine", "Fine");
	case EDACraftQualityTier::Masterwork: return LOCTEXT("QMasterwork", "Masterwork");
	case EDACraftQualityTier::Standard:
	default:                              return LOCTEXT("QStandard", "Sound");
	}
}

FText DAUILoopText::QualityRoll(const FText& Recipe, const FDACraftQualityRoll& Roll)
{
	FNumberFormattingOptions Signed;
	Signed.SetAlwaysSign(true);
	return FText::Format(LOCTEXT("QRoll", "{0}: {1} work (rolled {2} {3} against {4})"), Recipe, QualityTier(Roll.Tier),
		FText::AsNumber(Roll.NaturalRoll), FText::AsNumber(Roll.Check.Modifier, &Signed), FText::AsNumber(Roll.Check.Difficulty));
}

FText DAUILoopText::MerchantResult(EDAMerchantResult Result)
{
	switch (Result)
	{
	case EDAMerchantResult::Ok:                   return LOCTEXT("MOk", "Done.");
	case EDAMerchantResult::InvalidLine:          return LOCTEXT("MLine", "They do not deal in that.");
	case EDAMerchantResult::BadCount:             return LOCTEXT("MCount", "That amount is not valid.");
	case EDAMerchantResult::NotForSale:           return LOCTEXT("MNotSale", "They do not sell that.");
	case EDAMerchantResult::NotWanted:            return LOCTEXT("MNotWanted", "They do not buy that.");
	case EDAMerchantResult::OutOfStock:           return LOCTEXT("MStock", "They do not have that many.");
	case EDAMerchantResult::StockFull:            return LOCTEXT("MFull", "They have all of that they want.");
	case EDAMerchantResult::CannotAfford:         return LOCTEXT("MAfford", "You cannot afford that.");
	case EDAMerchantResult::MerchantCannotAfford: return LOCTEXT("MPurse", "They cannot pay that much right now.");
	case EDAMerchantResult::NoRoom:               return LOCTEXT("MRoom", "Your bags are full.");
	case EDAMerchantResult::MissingItems:         return LOCTEXT("MMissing", "You do not have that many.");
	case EDAMerchantResult::PurseFull:            return LOCTEXT("MPurseFull", "Your purse cannot hold that much.");
	case EDAMerchantResult::PriceChanged:         return LOCTEXT("MPrice", "The price changed. Look again.");
	case EDAMerchantResult::InvalidMerchant:      return LOCTEXT("MInvalid", "There is nobody to trade with.");
	case EDAMerchantResult::OutOfRange:           return LOCTEXT("MRange", "You are too far away.");
	case EDAMerchantResult::NotAlive:             return LOCTEXT("MDead", "The dead do not trade.");
	case EDAMerchantResult::TooFrequent:          return LOCTEXT("MFast", "Slow down.");
	case EDAMerchantResult::NotReady:             return LOCTEXT("MReady", "Your belongings are still loading.");
	default:                                      return LOCTEXT("MUnknown", "That did not work.");
	}
}

FText DAUILoopText::LootResult(EDALootResult Result)
{
	switch (Result)
	{
	case EDALootResult::Success:        return LOCTEXT("LOk", "Done.");
	case EDALootResult::NoContainer:    return LOCTEXT("LGone", "The remains are gone.");
	case EDALootResult::OutOfRange:     return LOCTEXT("LRange", "You are too far away.");
	case EDALootResult::LooterDead:     return LOCTEXT("LDead", "The dead cannot loot.");
	case EDALootResult::NotAllowedYet:  return LOCTEXT("LClaim", "Only the fallen and their killer may take from these yet.");
	case EDALootResult::InvalidSlot:
	case EDALootResult::EmptySlot:      return LOCTEXT("LEmpty", "Someone took that already.");
	case EDALootResult::NotEnoughSpace: return LOCTEXT("LRoom", "Your bags are full.");
	case EDALootResult::OverWeight:     return LOCTEXT("LHeavy", "That is too heavy to carry.");
	case EDALootResult::TooFrequent:    return LOCTEXT("LFast", "Slow down.");
	default:                            return LOCTEXT("LUnknown", "That did not work.");
	}
}

FText DAUILoopText::InteractResult(EDAInteractResult Result)
{
	switch (Result)
	{
	case EDAInteractResult::Ok:
	case EDAInteractResult::CheckFailed: // The dice line (UDAInteractionComponent::OnNotice) already said so.
	case EDAInteractResult::TooFrequent:        return FText::GetEmpty();
	case EDAInteractResult::InvalidTarget:      return LOCTEXT("IInvalid", "That cannot be used.");
	case EDAInteractResult::OutOfRange:         return LOCTEXT("IRange", "Move closer.");
	case EDAInteractResult::NotAlive:           return LOCTEXT("IDead", "The dead cannot do that.");
	case EDAInteractResult::NotAvailable:       return LOCTEXT("ISpent", "Nothing left here for now.");
	case EDAInteractResult::NoRoom:             return LOCTEXT("IRoom", "Your bags are full.");
	case EDAInteractResult::MissingRequirement: return LOCTEXT("ITool", "You need the right tool in hand (wear it from your bag, I).");
	case EDAInteractResult::NotSkilled:         return LOCTEXT("ISkill", "This is beyond your skill. Practise on easier work first.");
	default:                                    return LOCTEXT("IUnknown", "That did not work.");
	}
}

#undef LOCTEXT_NAMESPACE
