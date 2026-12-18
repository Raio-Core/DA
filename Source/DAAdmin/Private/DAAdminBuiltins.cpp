// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminBuiltins.h"

namespace DAAdminBuiltinsPrivate
{
	FDAAdminCommandSpec Make(const TCHAR* Name, EDAAdminRole Role, int32 MinArgs, int32 MaxArgs, const TCHAR* Usage, const TCHAR* Help,
		bool bMutates, bool bWatchable = false)
	{
		FDAAdminCommandSpec Spec;
		Spec.Name = Name;
		Spec.RequiredRole = Role;
		Spec.MinArgs = MinArgs;
		Spec.MaxArgs = MaxArgs;
		Spec.Usage = Usage;
		Spec.Help = Help;
		Spec.bMutates = bMutates;
		Spec.bWatchable = bWatchable;
		return Spec;
	}

	TArray<FDAAdminCommandSpec> Build()
	{
		using R = EDAAdminRole;
		constexpr bool Changes = true;
		constexpr bool Reads = false;
		constexpr bool Watch = true;
		TArray<FDAAdminCommandSpec> S;

		// General
		S.Add(Make(TEXT("help"), R::None, 0, 1, TEXT("help [command]"), TEXT("Lists the commands your role can run, or explains one."), Reads));
		S.Add(Make(TEXT("whoami"), R::None, 0, 0, TEXT("whoami"), TEXT("Shows your player ID and admin role on this server."), Reads));
		S.Add(Make(TEXT("players"), R::Observer, 0, 0, TEXT("players"), TEXT("Lists connected players with their number, ID, role and position."), Reads, Watch));
		S.Add(Make(TEXT("watch"), R::Observer, 1, 3, TEXT("watch <view> [args] | watch off"), TEXT("Repeats a read-only view every second (stats, zone, sim, npcs, players...)."), Reads));
		S.Add(Make(TEXT("audit"), R::Moderator, 0, 1, TEXT("audit [count]"), TEXT("Shows the latest admin actions on this server."), Reads));
		S.Add(Make(TEXT("grant"), R::GameMaster, 2, 2, TEXT("grant <player> <none|observer|moderator|gamemaster|developer>"), TEXT("Sets a player's role until they leave. Never above your own."), Changes));

		// Movement
		S.Add(Make(TEXT("tp"), R::Moderator, 1, 3, TEXT("tp <x> <y> <z> | tp <player>"), TEXT("Teleports you to a location (cm) or to a player."), Changes));
		S.Add(Make(TEXT("tpaim"), R::Moderator, 0, 0, TEXT("tpaim"), TEXT("Teleports you to the spot you are looking at (traced on the server)."), Changes));
		S.Add(Make(TEXT("bring"), R::Moderator, 1, 1, TEXT("bring <player>"), TEXT("Teleports a player next to you."), Changes));
		S.Add(Make(TEXT("fly"), R::GameMaster, 0, 1, TEXT("fly [on|off]"), TEXT("Flying movement. Respawning turns it off."), Changes));
		S.Add(Make(TEXT("noclip"), R::GameMaster, 0, 1, TEXT("noclip [on|off]"), TEXT("Flying with collision off. Respawning turns it off."), Changes));
		S.Add(Make(TEXT("walk"), R::GameMaster, 0, 0, TEXT("walk"), TEXT("Back to normal movement and speed."), Changes));
		S.Add(Make(TEXT("speed"), R::GameMaster, 1, 1, TEXT("speed <multiplier 0.1-10>"), TEXT("Scales your walk and fly speed. 1 is normal."), Changes));

		// Vitals
		S.Add(Make(TEXT("god"), R::GameMaster, 0, 2, TEXT("god [on|off] [player]"), TEXT("Ignores all incoming damage. Lasts through respawn until turned off."), Changes));
		S.Add(Make(TEXT("heal"), R::Moderator, 0, 1, TEXT("heal [player]"), TEXT("Fills health, shield, stamina and mana. Does not revive the dead."), Changes));
		S.Add(Make(TEXT("kill"), R::GameMaster, 0, 1, TEXT("kill [player]"), TEXT("Kills through the normal death path (zone drops apply, no killer)."), Changes));
		S.Add(Make(TEXT("setattr"), R::Developer, 2, 3, TEXT("setattr <attribute> <value> [player]"), TEXT("Sets a gameplay attribute's base value (Health, MaxHealth, CritChance...)."), Changes));

		// Items and coin
		S.Add(Make(TEXT("give"), R::GameMaster, 1, 3, TEXT("give <ItemId> [count] [player]"), TEXT("Adds catalog items to an inventory. All or nothing."), Changes));
		S.Add(Make(TEXT("take"), R::GameMaster, 1, 3, TEXT("take <ItemId> [count] [player]"), TEXT("Removes items from an inventory. All or nothing."), Changes));
		S.Add(Make(TEXT("items"), R::Observer, 0, 1, TEXT("items [filter]"), TEXT("Lists item IDs in the catalog, optionally only those containing filter."), Reads));
		S.Add(Make(TEXT("coins"), R::GameMaster, 1, 2, TEXT("coins <amount> [player]"), TEXT("Sets a player's coin to amount."), Changes));

		// Infamy and zones
		S.Add(Make(TEXT("infamy"), R::GameMaster, 1, 2, TEXT("infamy <value> [player]"), TEXT("Sets raw infamy. Does not post bounties; the next infamy pass updates nameplates."), Changes));
		S.Add(Make(TEXT("zonetier"), R::GameMaster, 1, 1, TEXT("zonetier <safe|partial|full|off>"), TEXT("Forces one death-drop tier everywhere on the server, or off to use the zones."), Changes));
		S.Add(Make(TEXT("zone"), R::Observer, 0, 1, TEXT("zone [player]"), TEXT("Shows the zone tier and drop rules where a player stands."), Reads, Watch));

		// Guilds
		S.Add(Make(TEXT("guilds"), R::Observer, 0, 0, TEXT("guilds"), TEXT("Lists guilds, territories and sieges."), Reads, Watch));
		S.Add(Make(TEXT("guildcoins"), R::GameMaster, 2, 2, TEXT("guildcoins <TAG> <coins>"), TEXT("Adds coins to a guild treasury out of nothing."), Changes));
		S.Add(Make(TEXT("siege"), R::GameMaster, 2, 2, TEXT("siege <start|end> <SiegeId>"), TEXT("Moves the guild clock to a siege's start or end so it runs or resolves now."), Changes));
		S.Add(Make(TEXT("guildclock"), R::GameMaster, 1, 1, TEXT("guildclock <seconds>"), TEXT("Moves the guild clock forward (upkeep, protection, siege windows)."), Changes));

		// Time and simulation
		S.Add(Make(TEXT("time"), R::GameMaster, 1, 1, TEXT("time <hour 0-24>"), TEXT("Moves the sky to an hour. Never runs the clock backwards."), Changes));
		S.Add(Make(TEXT("simpause"), R::GameMaster, 0, 1, TEXT("simpause [on|off]"), TEXT("Pauses or resumes the NPC simulation (and the world clock that follows it)."), Changes));
		S.Add(Make(TEXT("simratio"), R::GameMaster, 1, 1, TEXT("simratio <ratio>"), TEXT("Sets sim seconds per real second (default 4)."), Changes));
		S.Add(Make(TEXT("simstep"), R::GameMaster, 1, 1, TEXT("simstep <sim minutes>"), TEXT("Runs the NPC simulation forward now, up to one sim day."), Changes));
		S.Add(Make(TEXT("sim"), R::Observer, 0, 0, TEXT("sim"), TEXT("Shows the simulation clock, NPC counts and world time."), Reads, Watch));

		// NPCs
		S.Add(Make(TEXT("npc"), R::Observer, 1, 1, TEXT("npc <NpcId>"), TEXT("Shows one NPC's needs, action, coin, inventory, family and memories."), Reads, Watch));
		S.Add(Make(TEXT("npcs"), R::Observer, 0, 1, TEXT("npcs [radius m]"), TEXT("Lists living NPCs near you (default 50 m)."), Reads, Watch));
		S.Add(Make(TEXT("npcadd"), R::GameMaster, 1, 2, TEXT("npcadd <ArchetypeId> [count]"), TEXT("Adds NPCs to the simulation near you."), Changes));
		S.Add(Make(TEXT("npckill"), R::GameMaster, 1, 1, TEXT("npckill <NpcId>"), TEXT("Kills a simulated NPC for good."), Changes));

		// Markets and stats
		S.Add(Make(TEXT("market"), R::Observer, 0, 2, TEXT("market [region] [ItemId]"), TEXT("Lists regions, a region's listings, or one item's order book."), Reads, Watch));
		S.Add(Make(TEXT("stats"), R::Observer, 0, 1, TEXT("stats [player]"), TEXT("Shows attributes, tags, coin, infamy, zone and guild for a player."), Reads, Watch));

		// Building blocks
		S.Add(Make(TEXT("block"), R::Developer, 0, 4, TEXT("block [cube|cylinder|sphere|cone|plane] [sx] [sy] [sz]"), TEXT("Places a block where you look, snapped to the grid."), Changes));
		S.Add(Make(TEXT("prefab"), R::Developer, 1, 1, TEXT("prefab <name>"), TEXT("Places a prefab from the admin prefab set where you look."), Changes));
		S.Add(Make(TEXT("blocks"), R::Developer, 1, 1, TEXT("blocks <undo|clear|count>"), TEXT("Removes your last block, removes every admin block, or counts them."), Changes));
		S.Add(Make(TEXT("grid"), R::Developer, 1, 2, TEXT("grid <size cm> [yaw step degrees]"), TEXT("Sets your building grid. 0 turns snapping off."), Changes));
		return S;
	}
}

const TArray<FDAAdminCommandSpec>& DAAdminBuiltins::GetSpecs()
{
	static const TArray<FDAAdminCommandSpec> Specs = DAAdminBuiltinsPrivate::Build();
	return Specs;
}

const FDAAdminCommandSpec* DAAdminBuiltins::FindSpec(const FString& Name)
{
	const FString Lower = FDAAdminCommandLine::ToLowerAscii(Name);
	for (const FDAAdminCommandSpec& Spec : GetSpecs())
	{
		if (Spec.Name == Lower)
		{
			return &Spec;
		}
	}
	return nullptr;
}
