// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminExtras.h"

namespace DAAdminExtrasSpecsPrivate
{
	using R = EDAAdminRole;
	constexpr bool Caller = true;
	constexpr bool Console = false;
	constexpr bool Changes = true;
	constexpr bool Reads = false;
	constexpr bool DevOnly = true;
	constexpr bool Ships = false;

	const FDAAdminExtraSpec Specs[] = {
		// Read-only views. Staff tools, so they ship (behind roles) like where and players.
		{ TEXT("stats"), TEXT("[player]"), TEXT("Attributes, tags, coin, bag, infamy, zone, guild and admin state of a player."), TEXT("Debug"), R::Moderator, Console, Reads, Ships },
		{ TEXT("zone"), TEXT("[player]"), TEXT("Zone tier and death-drop rules where a player stands."), TEXT("Debug"), R::Moderator, Console, Reads, Ships },
		{ TEXT("npc"), TEXT("<npc id>"), TEXT("One NPC's needs, action, coin, inventory, family and memories."), TEXT("Debug"), R::Moderator, Console, Reads, Ships },
		{ TEXT("npcs"), TEXT("[radius m]"), TEXT("Living NPCs near you (default 50 m)."), TEXT("Debug"), R::Moderator, Caller, Reads, Ships },
		{ TEXT("market"), TEXT("[region] [item id]"), TEXT("Market regions, a region's listings, or one item's order book."), TEXT("Debug"), R::Moderator, Console, Reads, Ships },
		{ TEXT("guilds"), TEXT(""), TEXT("Guilds, territories and sieges with their clocks."), TEXT("Debug"), R::Moderator, Console, Reads, Ships },
		{ TEXT("sim"), TEXT(""), TEXT("NPC simulation clock and counts, world time and sky."), TEXT("Debug"), R::Moderator, Console, Reads, Ships },
		{ TEXT("items"), TEXT("[filter]"), TEXT("Item IDs in the catalog, optionally only those containing filter."), TEXT("Debug"), R::Moderator, Console, Reads, Ships },

		// Moderation that ships: taking items mirrors takecoin.
		{ TEXT("take"), TEXT("<item id> [count] [player]"), TEXT("Removes items from a player's bag, all or nothing."), TEXT("Items"), R::GameMaster, Console, Changes, Ships },

		// World, rules and economy controls: development builds only.
		{ TEXT("setattr"), TEXT("<attribute> <value> [player]"), TEXT("Sets a gameplay attribute's base value (Health, MaxHealth, CritChance...)."), TEXT("Vitals"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("infamy"), TEXT("<value> [player]"), TEXT("Sets raw infamy. Posts no bounty; the next infamy pass updates nameplates."), TEXT("Rules"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("zonetier"), TEXT("<safe|partial|full|off>"), TEXT("Forces one death-drop tier everywhere on this server, or off to use the zones again."), TEXT("Rules"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("guildcoins"), TEXT("<TAG> <coins>"), TEXT("Adds coins to a guild treasury out of nothing."), TEXT("Guilds"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("siege"), TEXT("<start|end> <siege id>"), TEXT("Moves the guild clock to a siege's start or end so it runs or resolves now."), TEXT("Guilds"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("guildclock"), TEXT("<seconds>"), TEXT("Moves the guild clock forward (upkeep, protection, siege windows)."), TEXT("Guilds"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("time"), TEXT("<hour 0-24>"), TEXT("Moves the sky to an hour. Never runs the world clock backwards."), TEXT("World"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("simpause"), TEXT("[on|off]"), TEXT("Pauses or resumes the NPC simulation (the world clock follows it)."), TEXT("World"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("simratio"), TEXT("<ratio>"), TEXT("Sim seconds per real second (default 4)."), TEXT("World"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("simstep"), TEXT("<sim minutes>"), TEXT("Runs the NPC simulation forward now, up to one sim day."), TEXT("World"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("npcadd"), TEXT("<archetype id> [count]"), TEXT("Adds simulated NPCs with their home where you stand."), TEXT("World"), R::Developer, Console, Changes, DevOnly },
		{ TEXT("npckill"), TEXT("<npc id>"), TEXT("Kills a simulated NPC for good."), TEXT("World"), R::Developer, Console, Changes, DevOnly },

		// Grey-box building: development builds only.
		{ TEXT("block"), TEXT("[cube|cylinder|sphere|cone|plane] [sx] [sy] [sz]"), TEXT("Places a block where you look, snapped to your grid."), TEXT("Build"), R::Developer, Caller, Changes, DevOnly },
		{ TEXT("prefab"), TEXT("<name>"), TEXT("Places a prefab where you look: wall, doorway, floor, pillar, stairs, ramp, room, tower, or one from the prefab set."), TEXT("Build"), R::Developer, Caller, Changes, DevOnly },
		{ TEXT("blocks"), TEXT("<undo|clear|count>"), TEXT("Removes your last placement, removes every admin block, or counts them."), TEXT("Build"), R::Developer, Caller, Changes, DevOnly },
		{ TEXT("grid"), TEXT("<size cm> [yaw step degrees]"), TEXT("Sets your building grid. 0 turns snapping off."), TEXT("Build"), R::Developer, Caller, Changes, DevOnly },
	};
}

TConstArrayView<FDAAdminExtraSpec> DAAdminExtras::GetSpecs()
{
	return TConstArrayView<FDAAdminExtraSpec>(DAAdminExtrasSpecsPrivate::Specs, UE_ARRAY_COUNT(DAAdminExtrasSpecsPrivate::Specs));
}

const FDAAdminExtraSpec* DAAdminExtras::FindSpec(const FString& Name)
{
	for (const FDAAdminExtraSpec& Spec : GetSpecs())
	{
		if (Name.Equals(Spec.Name, ESearchCase::IgnoreCase))
		{
			return &Spec;
		}
	}
	return nullptr;
}
