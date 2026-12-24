// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIBuildLogic.h"
#include "DAUIFormat.h"

#define LOCTEXT_NAMESPACE "DAUIBuild"

FText DAUIBuildLogic::Result(EDABuildResult Result)
{
	switch (Result)
	{
	case EDABuildResult::Ok: return FText::GetEmpty();
	case EDABuildResult::Disabled: return LOCTEXT("Disabled", "Building is not open to players here.");
	case EDABuildResult::TooFrequent: return LOCTEXT("TooFrequent", "Not so fast.");
	case EDABuildResult::NotAlive: return LOCTEXT("NotAlive", "You are in no state to build.");
	case EDABuildResult::NotReady: return LOCTEXT("NotReady", "The world is still loading. Try again in a moment.");
	case EDABuildResult::NotSaved: return LOCTEXT("NotSaved", "Your character is not saved on this server, so your home would not be either.");
	case EDABuildResult::NotYours: return LOCTEXT("NotYours", "This is not your plot.");
	case EDABuildResult::TooFar: return LOCTEXT("TooFar", "Too far away.");
	case EDABuildResult::TooManyPlots: return LOCTEXT("TooManyPlots", "You cannot hold another plot of this kind.");
	case EDABuildResult::CannotAfford: return LOCTEXT("CannotAfford", "You do not have the coin.");
	case EDABuildResult::NotClear: return LOCTEXT("NotClear", "Another plot, a road or a field is in the way.");
	case EDABuildResult::TooClose: return LOCTEXT("TooClose", "Too close to a settlement, shrine or resource.");
	case EDABuildResult::WrongZone: return LOCTEXT("WrongZone", "You cannot settle in this zone.");
	case EDABuildResult::GuildLand: return LOCTEXT("GuildLand", "This is guild land.");
	case EDABuildResult::NoGround: return LOCTEXT("NoGround", "There is no ground here.");
	case EDABuildResult::TooSteep: return LOCTEXT("TooSteep", "The ground is too uneven.");
	case EDABuildResult::TooWet: return LOCTEXT("TooWet", "The ground floods here.");
	case EDABuildResult::BadPiece: return LOCTEXT("BadPiece", "That piece cannot go there.");
	case EDABuildResult::OutsidePlot: return LOCTEXT("OutsidePlot", "Outside your plot.");
	case EDABuildResult::Taken: return LOCTEXT("Taken", "Something is already built there.");
	case EDABuildResult::NoSupport: return LOCTEXT("NoSupport", "Nothing holds it up.");
	case EDABuildResult::HoldsOthers: return LOCTEXT("HoldsOthers", "Other pieces rest on it. Take those down first.");
	case EDABuildResult::NoSuchPiece: return LOCTEXT("NoSuchPiece", "There is no piece there.");
	case EDABuildResult::InTheWay: return LOCTEXT("InTheWay", "Something stands in the way.");
	case EDABuildResult::GroundTooHigh: return LOCTEXT("GroundTooHigh", "The ground is too high here.");
	case EDABuildResult::GroundTooLow: return LOCTEXT("GroundTooLow", "The ground drops away here. Lay a foundation first.");
	case EDABuildResult::NotEnoughMaterials: return LOCTEXT("NotEnoughMaterials", "You do not have the materials.");
	case EDABuildResult::NoRoomInBags: return LOCTEXT("NoRoomInBags", "Your bags have no room for the materials.");
	case EDABuildResult::PieceLimit: return LOCTEXT("PieceLimit", "No more pieces fit here.");
	case EDABuildResult::Abandoned: return LOCTEXT("Abandoned", "Upkeep went unpaid. Pay what is owed first; a ruin can only be given up.");
	case EDABuildResult::NothingToPay: return LOCTEXT("NothingToPay", "There is nothing to pay for now.");
	case EDABuildResult::NotEmpty: return LOCTEXT("NotEmpty", "Take the building down before giving up the plot.");
	case EDABuildResult::NoGuild: return LOCTEXT("NoGuild", "Only a guild can raise a Keep.");
	case EDABuildResult::RankTooLow: return LOCTEXT("RankTooLow", "Your rank in the guild does not allow that.");
	case EDABuildResult::NotGuildLand: return LOCTEXT("NotGuildLand", "A Keep must stand wholly inside a region that guilds can claim.");
	case EDABuildResult::OthersRegion: return LOCTEXT("OthersRegion", "Another guild holds this region. Lay siege to it first.");
	case EDABuildResult::HasKeep: return LOCTEXT("HasKeep", "This region already has a Keep.");
	case EDABuildResult::KeepNeeded: return LOCTEXT("KeepNeeded", "Your guild holds this region with this Keep. It cannot be made any smaller.");
	case EDABuildResult::UnderSiege: return LOCTEXT("UnderSiege", "Not while the region is under siege.");
	case EDABuildResult::NothingToRepair: return LOCTEXT("NothingToRepair", "There is nothing to repair.");
	case EDABuildResult::RepairTooSoon: return LOCTEXT("RepairTooSoon", "Catch your breath before the next repair.");
	default: return LOCTEXT("Refused", "That cannot be done right now.");
	}
}

FText DAUIBuildLogic::KindName(EDAPartKind Kind)
{
	switch (Kind)
	{
	case EDAPartKind::Foundation: return LOCTEXT("Foundation", "foundation");
	case EDAPartKind::Floor: return LOCTEXT("Floor", "floor");
	case EDAPartKind::Wall: return LOCTEXT("Wall", "wall");
	case EDAPartKind::Window: return LOCTEXT("Window", "wall with window");
	case EDAPartKind::Doorway: return LOCTEXT("Doorway", "wall with door");
	case EDAPartKind::Fence: return LOCTEXT("Fence", "fence");
	case EDAPartKind::Battlement: return LOCTEXT("Battlement", "battlement");
	case EDAPartKind::Pillar: return LOCTEXT("Pillar", "pillar");
	case EDAPartKind::Stairs: return LOCTEXT("Stairs", "stairs");
	case EDAPartKind::Roof: return LOCTEXT("Roof", "roof");
	default: return FText::GetEmpty();
	}
}

FText DAUIBuildLogic::MaterialName(EDAPartMaterial Material)
{
	switch (Material)
	{
	case EDAPartMaterial::Thatch: return LOCTEXT("Thatch", "Thatch");
	case EDAPartMaterial::Timber: return LOCTEXT("Timber", "Timber");
	case EDAPartMaterial::Stone: return LOCTEXT("Stone", "Stone");
	default: return FText::GetEmpty();
	}
}

int32 DAUIBuildLogic::StepKind(const TArray<FDAPaletteEntry>& Palette, int32 Index, int32 Step)
{
	if (Palette.Num() == 0)
	{
		return INDEX_NONE;
	}
	if (!Palette.IsValidIndex(Index))
	{
		return 0;
	}
	TArray<EDAPartKind> Kinds;
	for (const FDAPaletteEntry& Entry : Palette)
	{
		Kinds.AddUnique(Entry.Kind);
	}
	const int32 At = Kinds.IndexOfByKey(Palette[Index].Kind) + Step;
	const EDAPartKind Kind = Kinds[((At % Kinds.Num()) + Kinds.Num()) % Kinds.Num()];
	const EDAPartMaterial Material = Palette[Index].Material;
	const int32 Same = Palette.IndexOfByPredicate([Kind, Material](const FDAPaletteEntry& Entry) { return Entry.Kind == Kind && Entry.Material == Material; });
	return Same != INDEX_NONE ? Same : Palette.IndexOfByPredicate([Kind](const FDAPaletteEntry& Entry) { return Entry.Kind == Kind; });
}

int32 DAUIBuildLogic::StepMaterial(const TArray<FDAPaletteEntry>& Palette, int32 Index)
{
	if (!Palette.IsValidIndex(Index))
	{
		return Palette.Num() > 0 ? 0 : INDEX_NONE;
	}
	for (int32 Ahead = 1; Ahead < Palette.Num(); ++Ahead)
	{
		const int32 Next = (Index + Ahead) % Palette.Num();
		if (Palette[Next].Kind == Palette[Index].Kind)
		{
			return Next;
		}
	}
	return Index;
}

FText DAUIBuildLogic::Upkeep(const FDAPlotView& Plot, int64 WeeklyUpkeep, int64 UtcNow)
{
	if (Plot.PaidUntil <= 0 || WeeklyUpkeep <= 0)
	{
		return FText::GetEmpty();
	}
	if (Plot.WeeksOwed > 0)
	{
		return FText::Format(LOCTEXT("Owed", "Upkeep owed: {0}"), DAUIFormat::Coins(WeeklyUpkeep * Plot.WeeksOwed));
	}
	const int64 Hours = FMath::Max<int64>(0, Plot.PaidUntil - UtcNow) / 3600;
	return Hours >= 48
		? FText::Format(LOCTEXT("PaidDays", "Upkeep paid for {0} more days ({1} a week)"), FText::AsNumber(Hours / 24), DAUIFormat::Coins(WeeklyUpkeep))
		: FText::Format(LOCTEXT("PaidHours", "Upkeep paid for {0} more {0}|plural(one=hour,other=hours) ({1} a week)"), Hours, DAUIFormat::Coins(WeeklyUpkeep));
}

FText DAUIBuildLogic::Keep(const FDAPlotView& Plot, int32 Health, int32 FullHealth, int64 UtcNow)
{
	const FText Walls = FullHealth > 0
		? FText::Format(LOCTEXT("KeepHealth", "Walls {0} of {1}"), FText::AsNumber(Health), FText::AsNumber(FullHealth)) : FText::GetEmpty();
	if (Plot.ClaimBy <= 0)
	{
		return Walls;
	}
	// Rounded up, so it never says 0 while there is time.
	const int64 Hours = (FMath::Max<int64>(0, Plot.ClaimBy - UtcNow) + 3599) / 3600;
	const FText Deadline = Plot.State == EDAStructureState::Ruined
		? FText::Format(LOCTEXT("RuinHours", "The ruin is cleared in {0} {0}|plural(one=hour,other=hours)"), Hours)
		: FText::Format(LOCTEXT("ClaimHours", "Claim the region within {0} {0}|plural(one=hour,other=hours) or it falls in"), Hours);
	return Walls.IsEmpty() ? Deadline : FText::Format(LOCTEXT("KeepLine", "{0}.  {1}"), Walls, Deadline);
}

#undef LOCTEXT_NAMESPACE
