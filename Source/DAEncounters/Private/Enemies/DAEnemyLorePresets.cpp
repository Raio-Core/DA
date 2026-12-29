// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Enemies drawn from the world pack. The lore they rest on (Docs/Lore/Lore.md, Docs/Lore/WorldPack.md):
//  - The Rootrot is the severed graft-stock of the One Root, the thorn the old kings planted along every survey line,
//    road verge, drain and well-ring. Cut at the graft-stones in the breaking, its runners ran blind toward water, rich
//    soil and graves, and they are growing back toward each other. Salt holds it a season; fire drives it down.
//  - Beasts that graze blighted ground go grey-veined and bitter; dogs will not eat the meat. People who work the roots
//    longest turn root-touched, and villages that drove their touched into the hills saw what came back in spring.
//  - Root-cutters, the root-reeves' grandsons, hook roots out for pay behind the blight's edge and die young of it.
//  - The old kings' barrows stand under ban along the ridge. Twice men opened them for treasure, and twice the villages below
//    sickened within the year. The treasure keeps its owners.
//  - Ten powers share the Reach. Each sheds outlaws and deserters in its own fashion.
//
// All numbers are first-pass tuning in the same scale as the starter presets (bandit: level 2, 80 health, 12 a swing).
// Every attack keeps a windup of at least 0.6s, so dodge i-frames beat all of them.

#include "Enemies/DAEnemyLorePresets.h"
#include "Boss/DABossDefinition.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresetBuilders.h"
#include "Enemies/DAEnemyPresets.h"
#include "Enemies/DASpawnTable.h"
#include "UObject/Package.h"

namespace DAEnemyLorePresetsPrivate
{
	using namespace DAEnemyPresetBuilders;
	using Shape = EDAAttackShapeKind;

	// ---- Rootrot ----
	const FName RootrotWolf(TEXT("Enemy_Rootrot_Wolf"));
	const FName RootrotBoar(TEXT("Enemy_Rootrot_Boar"));
	const FName RootrotStag(TEXT("Enemy_Rootrot_Stag"));
	const FName RootrotBear(TEXT("Enemy_Rootrot_Bear"));
	const FName RootrotCur(TEXT("Enemy_Rootrot_Cur"));
	const FName RootrotWretch(TEXT("Enemy_Rootrot_Wretch"));
	const FName RootrotHusk(TEXT("Enemy_Rootrot_Husk"));
	const FName RootrotRunner(TEXT("Enemy_Rootrot_Runner"));
	const FName RootrotRejoined(TEXT("Enemy_Rootrot_Rejoined"));

	// ---- The barrows ----
	const FName BarrowWarrior(TEXT("Enemy_Barrow_Warrior"));
	const FName BarrowGhoul(TEXT("Enemy_Barrow_Ghoul"));

	// ---- Bosses ----
	const FName Warlord(TEXT("Boss_Warlord"));
	const FName GraftKnot(TEXT("Boss_GraftKnot"));
	const FName SealEater(TEXT("Boss_SealEater"));
	const FName PyreWarden(TEXT("Boss_PyreWarden"));
	const FName HillReturned(TEXT("Boss_HillReturned"));
	const FName BarrowWight(TEXT("Boss_BarrowWight"));

	// ---- Items these presets drop (all exist as DAItem code presets or world-pack data items) ----
	const TCHAR* const PaleRoot = TEXT("Item_PaleRoot");
	const TCHAR* const GreySap = TEXT("Item_GreySap");
	const TCHAR* const BlightedMeat = TEXT("Item_BlightedMeat");
	const TCHAR* const BlightedHide = TEXT("Item_BlightedHide");
	const TCHAR* const BarrowAlloy = TEXT("Item_BarrowAlloy");
	const TCHAR* const GhoulTalon = TEXT("Item_GhoulTalon");

	TArray<FName> RootrotIds()
	{
		return { RootrotCur, RootrotWretch, RootrotWolf, RootrotBoar, RootrotRunner, RootrotStag, RootrotHusk, RootrotRejoined, RootrotBear };
	}

	TArray<FName> BarrowIds()
	{
		return { BarrowWarrior, BarrowGhoul };
	}

	TArray<FName> LoreBossIds()
	{
		return { GraftKnot, SealEater, PyreWarden, HillReturned, BarrowWight };
	}

	// ---- Outlaws and deserters ----

	/** How an outlaw fights; each style is a fixed pair of telegraphed attacks. */
	enum class EStyle : uint8
	{
		Knife, Spear, Bow, Crossbow, Axe, Hammer, Rider, Hook, Flail, Sword, Sling,
	};

	struct FOutlawSpec
	{
		const TCHAR* Power;       // faction ID suffix: Faction_<Power>
		bool bDeserter;
		const TCHAR* Name;
		EStyle Style;
		int32 Level;
		float Health;
		float Reduction;
		EDAArmourClass Armour;
		float Speed;
		int32 MinCoins;
		int32 MaxCoins;
		TArray<FDALootEntry> Loot;
		const TCHAR* Description;
	};

	FName OutlawId(const TCHAR* Power, bool bDeserter)
	{
		return FName(*FString::Printf(TEXT("Enemy_%s_%s"), bDeserter ? TEXT("Deserter") : TEXT("Outlaw"), Power));
	}

	FName PowerFaction(const TCHAR* Power)
	{
		return FName(*FString::Printf(TEXT("Faction_%s"), Power));
	}

	const TArray<FOutlawSpec>& Outlaws()
	{
		using A = EDAArmourClass;
		static const TArray<FOutlawSpec> Specs = {
			// ---- The Hearthcrown: the king's peace has a price, and the poor pay it first ----
			{TEXT("EmberCrown"), false, TEXT("Hearthcrown Poacher"), EStyle::Bow, 2, 70.f, 0.f, A::None, 460.f, 6, 30,
				{Yield(TEXT("Item_Arrow"), 3, 8, 6000), Yield(TEXT("Item_RawMeat"), 1, 2, 4000), Yield(TEXT("Item_SackOfRyeGrain"), 1, 1, 1000), Yield(TEXT("Item_YewHuntingBow"), 1, 1, 300)},
				TEXT("A freeholder's son who shot the king's deer in the year of thin bread and could not go home after.")},
			{TEXT("EmberCrown"), true, TEXT("Hearthcrown Levy Deserter"), EStyle::Spear, 3, 110.f, 5.f, A::Leather, 450.f, 10, 40,
				{Yield(TEXT("Item_KegOfAle"), 1, 1, 800), Yield(TEXT("Item_AshwoodSpear"), 1, 1, 400), Yield(TEXT("Item_StuddedLeatherJerkin"), 1, 1, 250), Yield(TEXT("Item_IronLangseax"), 1, 1, 150)},
				TEXT("Called up for a lord's feud, he kept the spear and left the war. A levy coat with the badge cut off.")},

			// ---- The Barrow Clans: an oath broken is a man unmade ----
			{TEXT("Wyrdkin"), false, TEXT("Barrow Oathbreaker"), EStyle::Axe, 3, 100.f, 0.f, A::Leather, 470.f, 4, 24,
				{Yield(TEXT("Item_HighlandSmokedHam"), 1, 1, 1000), Yield(TEXT("Item_FurLinedMittens"), 1, 1, 500), Yield(TEXT("Item_AntlerHandledKnife"), 1, 1, 400), Yield(TEXT("Item_OakHaftedWarAxe"), 1, 1, 200)},
				TEXT("Driven from the open door for a broken oath and an unpaid blood-price. No hall will take him; every road will.")},
			{TEXT("Wyrdkin"), true, TEXT("Barrow Feud-Runner"), EStyle::Bow, 3, 85.f, 0.f, A::Leather, 480.f, 4, 24,
				{Yield(TEXT("Item_Arrow"), 3, 8, 6000), Yield(TEXT("Item_BundleOfShedAntlers"), 1, 1, 800), Yield(TEXT("Item_ShortBowOfElm"), 1, 1, 300)},
				TEXT("A clan bowman who ran from a feud-host before the shooting started. He shoots well enough now.")},

			// ---- The Order of the Ashen Bell: the land is healed by sacrifice or not at all ----
			{TEXT("GreyCloister"), false, TEXT("Ashen Zealot"), EStyle::Flail, 3, 100.f, 0.f, A::Cloth, 450.f, 0, 10,
				{Yield(TEXT("Item_Salt"), 1, 2, 3000), Yield(TEXT("Item_CarvedPrayerBeads"), 1, 1, 2500), Yield(TEXT("Item_CakeOfBeeswax"), 1, 1, 1500), Yield(TEXT("Item_BeeswaxTorch"), 1, 1, 1500)},
				TEXT("Cast out of the Order for burning a village that had not asked to be cleansed. He still rings his bell before he strikes.")},
			{TEXT("GreyCloister"), true, TEXT("Fled Root-Cutter"), EStyle::Hook, 3, 95.f, 0.f, A::Leather, 430.f, 8, 30,
				{Yield(PaleRoot, 1, 2, 5000), Yield(GreySap, 1, 1, 1500), Yield(TEXT("Item_IronShodSpade"), 1, 1, 300), Yield(TEXT("Item_RootHook"), 1, 1, 200)},
				TEXT("Three of every ten root-cutters cough blood before forty. This one took his pay and his hook and ran before his turn came.")},

			// ---- The Saltgrass Hosts: break the guest-law and the grass itself turns you out ----
			{TEXT("SteppeHosts"), false, TEXT("Saltgrass Guest-Breaker"), EStyle::Rider, 3, 90.f, 0.f, A::Leather, 560.f, 8, 34,
				{Yield(TEXT("Item_Salt"), 1, 3, 3000), Yield(TEXT("Item_SackOfSeaSalt"), 1, 1, 1200), Yield(TEXT("Item_BoneDice"), 1, 1, 600), Yield(TEXT("Item_HorsemanSPick"), 1, 1, 300)},
				TEXT("Struck a man under his own tent-roof and was put afoot on the grass. Fast, and with nothing left to lose.")},
			{TEXT("SteppeHosts"), true, TEXT("Saltgrass Outrider"), EStyle::Bow, 4, 110.f, 5.f, A::Leather, 540.f, 10, 40,
				{Yield(TEXT("Item_Arrow"), 3, 8, 6000), Yield(TEXT("Item_SteppeHorseBow"), 1, 1, 300), Yield(TEXT("Item_HornLamellar"), 1, 1, 120)},
				TEXT("Rode ahead of the host when it came down early, and never rode back. Shoots from a run.")},

			// ---- The Coinsworn Companies: the written word binds, until the pay stops ----
			{TEXT("FreeCompanies"), false, TEXT("Unpaid Sellsword"), EStyle::Sword, 3, 115.f, 5.f, A::Mail, 450.f, 20, 70,
				{Yield(TEXT("Item_BoneDice"), 1, 1, 1500), Yield(TEXT("Item_SealedWaxTablet"), 1, 1, 800), Yield(TEXT("Item_RivetedShortSword"), 1, 1, 350), Yield(TEXT("Item_RivetedMailShirt"), 1, 1, 150)},
				TEXT("His company's contract lapsed in winter and nobody paid the last quarter. He is collecting it from travellers.")},
			{TEXT("FreeCompanies"), true, TEXT("Coinsworn Contract-Breaker"), EStyle::Crossbow, 4, 120.f, 10.f, A::Mail, 440.f, 30, 90,
				{Yield(TEXT("Item_VellumLedger"), 1, 1, 600), Yield(TEXT("Item_SilverArmRing"), 1, 1, 400), Yield(TEXT("Item_HornAndSinewCrossbow"), 1, 1, 250), Yield(TEXT("Item_RivetedBrigandCoat"), 1, 1, 150)},
				TEXT("Broke a sealed contract mid-campaign. The Companies have posted his name at every hiring fair.")},

			// ---- The Netwardens: the river league, its tolls and its wreckers ----
			{TEXT("Netwardens"), false, TEXT("Netwarden Wrecker"), EStyle::Hook, 2, 85.f, 0.f, A::None, 460.f, 8, 36,
				{Yield(TEXT("Item_IronFishHooks"), 1, 1, 1500), Yield(TEXT("Item_CaskOfSaltedHerring"), 1, 1, 1000), Yield(TEXT("Item_TwineFishingNet"), 1, 1, 600), Yield(TEXT("Item_BarrelOfTrainOil"), 1, 1, 400)},
				TEXT("Hangs false lanterns over the shallows and gaffs whatever washes in, cargo or crew.")},
			{TEXT("Netwardens"), true, TEXT("Netwarden Toll-Guard Deserter"), EStyle::Spear, 3, 110.f, 5.f, A::Leather, 450.f, 14, 50,
				{Yield(TEXT("Item_CrateOfStockfish"), 1, 1, 900), Yield(TEXT("Item_RiverIronSpear"), 1, 1, 350), Yield(TEXT("Item_RiverPortAmberBeadString"), 1, 1, 300), Yield(TEXT("Item_RiverIronSeax"), 1, 1, 250)},
				TEXT("Kept a toll-chain for the League until he worked out he could keep the tolls as well.")},

			// ---- The Ironhold Clans: what is below is the mountain's ----
			{TEXT("IronholdClans"), false, TEXT("Ironhold Claim-Jumper"), EStyle::Axe, 3, 110.f, 5.f, A::Leather, 420.f, 10, 40,
				{Yield(TEXT("Item_IronOre"), 1, 3, 5000), Yield(TEXT("Item_IngotOfBogIron"), 1, 1, 600), Yield(TEXT("Item_Pickaxe"), 1, 1, 300)},
				TEXT("Dug a seam the clans had sworn to another and was barred from the gates. Still digs. Still swings the pick.")},
			{TEXT("IronholdClans"), true, TEXT("Ironhold Gate-Warden Deserter"), EStyle::Hammer, 5, 170.f, 15.f, A::Plate, 400.f, 20, 70,
				{Yield(TEXT("Item_IronIngot"), 1, 2, 3000), Yield(TEXT("Item_WarHammer"), 1, 1, 250), Yield(TEXT("Item_IronMaul"), 1, 1, 200), Yield(TEXT("Item_IronGreaves"), 1, 1, 150)},
				TEXT("Walked off the gate at Gatesharn in mountain steel. Slow, armoured head to foot, and very hard to stop.")},

			// ---- The Rootwise: the fen-folk who drown the taken ground ----
			{TEXT("Rootwise"), false, TEXT("Rootwise Mire-Raider"), EStyle::Spear, 2, 80.f, 0.f, A::None, 470.f, 4, 22,
				{Yield(TEXT("Item_Herbs"), 1, 3, 4000), Yield(TEXT("Item_LowlandDriedFishBundle"), 1, 1, 1000), Yield(TEXT("Item_WillowBasket"), 1, 1, 600), Yield(TEXT("Item_BogIronSpear"), 1, 1, 300)},
				TEXT("Lost a drowned year's stores and would not wait out the hunger after. Poles in from the reeds with a fish-spear.")},
			{TEXT("Rootwise"), true, TEXT("Rootwise Sluice-Breaker"), EStyle::Sling, 3, 85.f, 0.f, A::Leather, 470.f, 6, 26,
				{Yield(PaleRoot, 1, 1, 2000), Yield(TEXT("Item_SlingOfBraidedWool"), 1, 1, 400), Yield(TEXT("Item_BogIronSeax"), 1, 1, 250)},
				TEXT("Opened the sluices on his neighbours' clean ground for a lowland lord's coin. The marsh wants him drowned.")},

			// ---- The Last Ward: the old order's remnant city, and its rolls ----
			{TEXT("LastWard"), false, TEXT("Ward Rolls-Thief"), EStyle::Knife, 3, 75.f, 0.f, A::Cloth, 500.f, 20, 60,
				{Yield(TEXT("Item_VellumLedger"), 1, 1, 1500), Yield(TEXT("Item_SealedWaxTablet"), 1, 1, 1500), Yield(TEXT("Item_IronDagger"), 1, 1, 300), Yield(TEXT("Item_RootWardensTally"), 1, 1, 300)},
				TEXT("A clerk who copied pages of the master survey and sold them. Every power wants the rolls; he wants to live.")},
			{TEXT("LastWard"), true, TEXT("Last Ward Crossbow Deserter"), EStyle::Crossbow, 4, 120.f, 10.f, A::Mail, 440.f, 20, 60,
				{Yield(TEXT("Item_IronRimmedHelm"), 1, 1, 200), Yield(TEXT("Item_HornAndSinewCrossbow"), 1, 1, 300), Yield(TEXT("Item_Spangenhelm"), 1, 1, 150), Yield(TEXT("Item_MailCoif"), 1, 1, 150)},
				TEXT("Stood the wall at Whitewall and saw what the clerks water in the pit beneath the First Stone. He did not stay.")},

			// ---- The Wellkeepers: southern caravans, and what a clean well is worth ----
			{TEXT("Wellkeepers"), false, TEXT("Wellkeeper Dry-Road Raider"), EStyle::Sling, 2, 80.f, 0.f, A::Cloth, 500.f, 10, 40,
				{Yield(TEXT("Item_LeatherWaterskin"), 1, 1, 2000), Yield(TEXT("Item_BorderSaltCake"), 1, 1, 800), Yield(TEXT("Item_InlandHoneyPot"), 1, 1, 500), Yield(TEXT("Item_SlingOfBraidedWool"), 1, 1, 300)},
				TEXT("Holds a dry road between two wells and charges for the water in coin or in blood.")},
			{TEXT("Wellkeepers"), true, TEXT("Wellkeeper Caravan Deserter"), EStyle::Sword, 3, 110.f, 5.f, A::Leather, 460.f, 16, 56,
				{Yield(TEXT("Item_EmbroideredBelt"), 1, 1, 600), Yield(TEXT("Item_BorderAmberBeadString"), 1, 1, 400), Yield(TEXT("Item_LongKnife"), 1, 1, 350), Yield(TEXT("Item_BoiledLeatherCuirass"), 1, 1, 200)},
				TEXT("Hired to guard a caravan; left it in the dunes with the water-mules. Knows every well on the road.")},
		};
		return Specs;
	}

	const FOutlawSpec* FindOutlaw(FName Id)
	{
		return Outlaws().FindByPredicate([Id](const FOutlawSpec& Spec) { return OutlawId(Spec.Power, Spec.bDeserter) == Id; });
	}

	/** Each style's two attacks. Scale multiplies damage (deserters hit a little harder: they were trained). */
	void AddStyleAttacks(UDAEnemyDefinition& Def, EStyle Style, float Scale)
	{
		auto Add = [&Def, Scale](FDAEnemyAttack Attack)
		{
			Attack.Damage *= Scale;
			Def.Attacks.Add(Attack);
		};
		switch (Style)
		{
		case EStyle::Knife:
			Add(MakeAttack(TEXT("Stab"), Shape::Cone, 160.f, 9.f, 0.6f, 0.6f, 1.0f, 150.f, 0.f, 60.f));
			Add(MakeAttack(TEXT("Gut Cut"), Shape::Cone, 180.f, 15.f, 0.8f, 0.9f, 4.f, 170.f, 0.f, 80.f));
			break;
		case EStyle::Spear:
			Add(MakeAttack(TEXT("Thrust"), Shape::Line, 320.f, 13.f, 0.8f, 0.9f, 1.6f, 300.f, 0.f, 90.f, 110.f));
			Add(MakeAttack(TEXT("Sweep"), Shape::Cone, 260.f, 10.f, 0.9f, 1.0f, 4.f, 230.f, 0.f, 120.f));
			break;
		case EStyle::Bow:
			Add(MakeAttack(TEXT("Loose"), Shape::Line, 1600.f, 12.f, 1.0f, 0.8f, 2.5f, 1500.f, 400.f, 90.f, 90.f));
			Add(MakeAttack(TEXT("Knife"), Shape::Cone, 150.f, 7.f, 0.6f, 0.6f, 1.2f, 140.f, 0.f, 70.f));
			break;
		case EStyle::Crossbow:
			Add(MakeAttack(TEXT("Bolt"), Shape::Line, 1800.f, 20.f, 1.3f, 1.4f, 5.f, 1700.f, 400.f, 90.f, 80.f));
			Add(MakeAttack(TEXT("Butt Stroke"), Shape::Cone, 170.f, 8.f, 0.7f, 0.7f, 1.5f, 160.f, 0.f, 80.f));
			break;
		case EStyle::Axe:
			Add(MakeAttack(TEXT("Hack"), Shape::Cone, 230.f, 15.f, 0.8f, 1.0f, 1.6f, 210.f, 0.f, 100.f));
			Add(MakeAttack(TEXT("Overhead"), Shape::Line, 260.f, 24.f, 1.1f, 1.3f, 5.f, 240.f, 0.f, 90.f, 120.f));
			break;
		case EStyle::Hammer:
			Add(MakeAttack(TEXT("Hammer Blow"), Shape::Cone, 230.f, 17.f, 0.9f, 1.0f, 1.8f, 210.f, 0.f, 90.f));
			Add(MakeAttack(TEXT("Anvil Slam"), Shape::Circle, 300.f, 26.f, 1.2f, 1.4f, 6.f, 260.f));
			break;
		case EStyle::Rider:
			Add(MakeAttack(TEXT("Pick Strike"), Shape::Cone, 210.f, 13.f, 0.7f, 0.8f, 1.4f, 190.f, 0.f, 90.f));
			Add(MakeAttack(TEXT("Rush"), Shape::Line, 650.f, 16.f, 0.9f, 1.1f, 6.f, 650.f, 250.f, 90.f, 150.f));
			break;
		case EStyle::Hook:
			Add(MakeAttack(TEXT("Gaff"), Shape::Line, 380.f, 11.f, 0.8f, 0.9f, 2.f, 360.f, 0.f, 90.f, 100.f));
			Add(MakeAttack(TEXT("Cudgel"), Shape::Cone, 200.f, 12.f, 0.8f, 0.9f, 1.6f, 180.f, 0.f, 100.f));
			break;
		case EStyle::Flail:
			Add(MakeAttack(TEXT("Scourge"), Shape::Cone, 240.f, 12.f, 0.8f, 0.9f, 1.5f, 220.f, 0.f, 120.f));
			Add(MakeAttack(TEXT("Censer Ring"), Shape::Circle, 280.f, 16.f, 1.0f, 1.2f, 6.f, 240.f));
			break;
		case EStyle::Sword:
			Add(MakeAttack(TEXT("Cut"), Shape::Cone, 220.f, 14.f, 0.7f, 0.8f, 1.4f, 200.f, 0.f, 100.f));
			Add(MakeAttack(TEXT("Thrust"), Shape::Line, 300.f, 16.f, 0.8f, 0.9f, 3.f, 280.f, 0.f, 90.f, 120.f));
			break;
		case EStyle::Sling:
			Add(MakeAttack(TEXT("Sling Stone"), Shape::Line, 1200.f, 9.f, 0.9f, 0.8f, 2.f, 1100.f, 350.f, 90.f, 80.f));
			Add(MakeAttack(TEXT("Club"), Shape::Cone, 190.f, 10.f, 0.7f, 0.8f, 1.5f, 170.f, 0.f, 90.f));
			break;
		}
	}

	void BuildOutlaw(UDAEnemyDefinition& Def, const FOutlawSpec& Spec)
	{
		Fill(Def, Spec.Name, DAEnemyPresets::OutlawFaction, Spec.Level, Spec.Health, Spec.Reduction, Spec.Speed, Spec.MinCoins, Spec.MaxCoins);
		Def.OriginFaction = PowerFaction(Spec.Power);
		Def.ArmourClass = Spec.Armour;
		Def.Description = FText::FromString(Spec.Description);
		Def.Loot.Entries = Spec.Loot;
		if (Spec.bDeserter)
		{
			// Trained men: they notice you sooner and chase you further than a hungry outlaw does.
			Def.Aggro.AggroRadius = 1600.f;
			Def.Aggro.LeashRadius = 3600.f;
		}
		const bool bRanged = Spec.Style == EStyle::Bow || Spec.Style == EStyle::Crossbow || Spec.Style == EStyle::Sling;
		if (bRanged)
		{
			// Archers must notice you from further than they shoot, or they walk into knife range first.
			Def.Aggro.AggroRadius = 1900.f;
			Def.Aggro.LeashRadius = 4000.f;
		}
		AddStyleAttacks(Def, Spec.Style, Spec.bDeserter ? 1.15f : 1.f);
	}

	// ---- Rootrot ----

	/** Roots, not flesh: an axe into it sounds like an axe into a tree. */
	void SoundsLikeWood(UDAEnemyDefinition& Def)
	{
		Def.bOverrideHitMaterial = true;
		Def.HitMaterial = EDAImpactMaterial::Wood;
	}

	void MarkRootrot(UDAEnemyDefinition& Def, const TCHAR* Description)
	{
		Def.bRootrotTouched = true;
		Def.Description = FText::FromString(Description);
	}

	bool BuildRootrot(UDAEnemyDefinition& Def, FName Id)
	{
		const FName Rot = DAEnemyPresets::RootrotFaction;
		if (Id == RootrotCur)
		{
			Fill(Def, TEXT("Root-Fed Cur"), Rot, 2, 35.f, 0.f, 680.f, 0, 0);
			Def.Aggro.AggroRadius = 1600.f;
			Def.Attacks.Add(MakeAttack(TEXT("Snap"), Shape::Cone, 150.f, 6.f, 0.6f, 0.5f, 1.0f, 140.f, 0.f, 70.f));
			Def.Attacks.Add(MakeAttack(TEXT("Leap"), Shape::Line, 400.f, 9.f, 0.7f, 0.9f, 4.f, 400.f, 200.f, 90.f, 140.f));
			MakeAnimal(Def, EDAAnimalTemperament::Aggressive, EDAArmourClass::None,
				{Yield(BlightedMeat, 1, 1), Yield(BlightedHide, 1, 1, 5000), Yield(TEXT("Item_Bone"), 1, 1)});
			// A pack: the alarm runs through every cur in range.
			Def.Animal.HerdRadius = 1500.f;
			MarkRootrot(Def, TEXT("The dogs of a withered village, left behind when the people went. They ate what the people would not, and it changed them."));
			return true;
		}
		if (Id == RootrotWolf)
		{
			Fill(Def, TEXT("Grey-Veined Wolf"), Rot, 3, 70.f, 0.f, 660.f, 0, 0);
			Def.Aggro.AggroRadius = 1700.f;
			Def.Attacks.Add(MakeAttack(TEXT("Bite"), Shape::Cone, 170.f, 10.f, 0.6f, 0.6f, 1.2f, 160.f, 0.f, 70.f));
			Def.Attacks.Add(MakeAttack(TEXT("Lunge"), Shape::Line, 480.f, 13.f, 0.8f, 0.9f, 4.f, 480.f, 220.f, 90.f, 160.f));
			Def.Attacks.Add(MakeAttack(TEXT("Grey Retch"), Shape::Cone, 260.f, 9.f, 1.0f, 1.0f, 8.f, 240.f, 0.f, 60.f));
			MakeAnimal(Def, EDAAnimalTemperament::Aggressive, EDAArmourClass::Leather,
				{Yield(BlightedMeat, 1, 2), Yield(BlightedHide, 1, 1), Yield(TEXT("Item_Bone"), 1, 2), Yield(PaleRoot, 1, 1, 2500)});
			Def.Animal.HerdRadius = 0.f;
			MarkRootrot(Def, TEXT("A wolf that hunted blighted ground too long. Its fur comes out in tufts and its blood runs grey."));
			return true;
		}
		if (Id == RootrotBoar)
		{
			// A healthy boar is defensive; a rootsick one has stopped waiting to be hurt.
			Fill(Def, TEXT("Rootsick Boar"), Rot, 3, 120.f, 0.f, 540.f, 0, 0);
			Def.Aggro.GiveUpSeconds = 10.f;
			Def.Attacks.Add(MakeAttack(TEXT("Gore"), Shape::Cone, 180.f, 14.f, 0.7f, 0.8f, 1.8f, 170.f, 0.f, 80.f));
			Def.Attacks.Add(MakeAttack(TEXT("Charge"), Shape::Line, 650.f, 18.f, 0.9f, 1.2f, 6.f, 650.f, 250.f, 90.f, 140.f));
			MakeAnimal(Def, EDAAnimalTemperament::Aggressive, EDAArmourClass::Leather,
				{Yield(BlightedMeat, 2, 3), Yield(BlightedHide, 1, 1), Yield(TEXT("Item_Bone"), 1, 2), Yield(PaleRoot, 1, 1, 2500)});
			Def.Animal.HerdRadius = 0.f;
			MarkRootrot(Def, TEXT("Rooted in a yellowing field until the field rooted in it. Charges anything that moves."));
			return true;
		}
		if (Id == RootrotStag)
		{
			Fill(Def, TEXT("Black-Leaf Stag"), Rot, 4, 140.f, 0.f, 600.f, 0, 0);
			Def.Aggro.AggroRadius = 1500.f;
			Def.Attacks.Add(MakeAttack(TEXT("Antler Rake"), Shape::Cone, 220.f, 15.f, 0.8f, 0.9f, 1.8f, 200.f, 0.f, 110.f));
			Def.Attacks.Add(MakeAttack(TEXT("Charge"), Shape::Line, 700.f, 20.f, 1.0f, 1.2f, 7.f, 700.f, 300.f, 90.f, 160.f));
			Def.Attacks.Add(MakeAttack(TEXT("Stamp"), Shape::Circle, 220.f, 12.f, 0.8f, 1.0f, 5.f, 200.f));
			MakeAnimal(Def, EDAAnimalTemperament::Aggressive, EDAArmourClass::Leather,
				{Yield(BlightedMeat, 2, 4), Yield(BlightedHide, 1, 2), Yield(TEXT("Item_Antler"), 1, 2), Yield(PaleRoot, 1, 1, 4000)});
			Def.Animal.HerdRadius = 0.f;
			MarkRootrot(Def, TEXT("Its antlers have put out black leaves. Deer flee from it, and so should you."));
			return true;
		}
		if (Id == RootrotBear)
		{
			Fill(Def, TEXT("Root-Gnawed Bear"), Rot, 7, 420.f, 10.f, 560.f, 0, 0);
			Def.Aggro.GiveUpSeconds = 16.f;
			Def.Aggro.LeashRadius = 4000.f;
			Def.Attacks.Add(MakeAttack(TEXT("Maul"), Shape::Cone, 230.f, 26.f, 0.8f, 1.0f, 2.f, 210.f, 0.f, 100.f));
			Def.Attacks.Add(MakeAttack(TEXT("Rear and Slam"), Shape::Circle, 320.f, 34.f, 1.2f, 1.4f, 7.f, 280.f));
			Def.Attacks.Add(MakeAttack(TEXT("Grey Retch"), Shape::Cone, 380.f, 18.f, 1.1f, 1.2f, 9.f, 340.f, 0.f, 70.f));
			MakeAnimal(Def, EDAAnimalTemperament::Aggressive, EDAArmourClass::Mail,
				{Yield(BlightedMeat, 4, 6), Yield(BlightedHide, 1, 2), Yield(TEXT("Item_Bone"), 2, 3), Yield(PaleRoot, 1, 2), Yield(GreySap, 1, 1, 5000)});
			Def.Animal.HerdRadius = 0.f;
			Def.Animal.CarcassSeconds = 240.f;
			MarkRootrot(Def, TEXT("Woke from its winter sleep with roots through its den and roots through its side. It has not slept since."));
			return true;
		}
		if (Id == RootrotWretch)
		{
			Fill(Def, TEXT("Root-Touched Wretch"), Rot, 2, 70.f, 0.f, 400.f, 0, 6);
			Def.ArmourClass = EDAArmourClass::Cloth;
			Def.Attacks.Add(MakeAttack(TEXT("Claw"), Shape::Cone, 170.f, 9.f, 0.7f, 0.8f, 1.4f, 160.f, 0.f, 90.f));
			Def.Attacks.Add(MakeAttack(TEXT("Grey Cough"), Shape::Cone, 240.f, 7.f, 0.9f, 1.0f, 6.f, 220.f, 0.f, 70.f));
			Def.Loot.Entries = {Yield(PaleRoot, 1, 1, 3000), Yield(GreySap, 1, 1, 2000), Yield(TEXT("Item_UndyedGreyLinenShirt"), 1, 1, 500)};
			MarkRootrot(Def, TEXT("Pale, coughing, soil under nails that never dug. A village drove them past the salt-line; they did not go far."));
			return true;
		}
		if (Id == RootrotHusk)
		{
			Fill(Def, TEXT("Root-Taken Husk"), Rot, 4, 160.f, 10.f, 340.f, 0, 10);
			Def.BodySurface = EDABodySurface::Wood;
			Def.ArmourClass = EDAArmourClass::Leather;
			Def.Aggro.GiveUpSeconds = 14.f;
			Def.Attacks.Add(MakeAttack(TEXT("Root Fist"), Shape::Cone, 220.f, 16.f, 0.9f, 1.0f, 1.8f, 200.f, 0.f, 100.f));
			Def.Attacks.Add(MakeAttack(TEXT("Tendril Lash"), Shape::Line, 450.f, 14.f, 0.9f, 1.0f, 4.f, 430.f, 150.f, 90.f, 110.f));
			Def.Attacks.Add(MakeAttack(TEXT("Burst"), Shape::Circle, 280.f, 20.f, 1.2f, 1.4f, 7.f, 240.f));
			Def.Loot.Entries = {Yield(PaleRoot, 1, 2, 6000), Yield(GreySap, 1, 1, 4000), Yield(TEXT("Item_RootWardensTally"), 1, 1, 200)};
			SoundsLikeWood(Def);
			MarkRootrot(Def, TEXT("Root-taken, the fearful say, and here they are right. More root than man now, and it walks toward the wells."));
			return true;
		}
		if (Id == RootrotRunner)
		{
			// A severed length of the One Root, creeping back toward its graft-stone. Slow, but it reaches.
			Fill(Def, TEXT("Severed Runner"), Rot, 3, 110.f, 5.f, 260.f, 0, 0);
			Def.BodySurface = EDABodySurface::Wood;
			Def.ArmourClass = EDAArmourClass::Leather;
			Def.Aggro.AggroRadius = 900.f;
			Def.Aggro.LeashRadius = 1800.f;
			Def.Attacks.Add(MakeAttack(TEXT("Lash"), Shape::Line, 500.f, 12.f, 0.9f, 1.0f, 2.f, 480.f, 0.f, 90.f, 100.f));
			Def.Attacks.Add(MakeAttack(TEXT("Snare"), Shape::Circle, 220.f, 10.f, 1.0f, 1.1f, 5.f, 200.f));
			Def.Loot.Entries = {Yield(PaleRoot, 1, 3), Yield(GreySap, 1, 1, 5000)};
			SoundsLikeWood(Def);
			MarkRootrot(Def, TEXT("Hack a root apart and the pieces creep toward each other through the mud. This is one of the pieces."));
			return true;
		}
		if (Id == RootrotRejoined)
		{
			Fill(Def, TEXT("Rejoined Root"), Rot, 6, 380.f, 15.f, 200.f, 0, 0);
			Def.BodySurface = EDABodySurface::Wood;
			Def.ArmourClass = EDAArmourClass::Mail;
			Def.Aggro.AggroRadius = 1200.f;
			Def.Aggro.LeashRadius = 2200.f;
			Def.Aggro.GiveUpSeconds = 18.f;
			Def.Attacks.Add(MakeAttack(TEXT("Thorn Sweep"), Shape::Cone, 300.f, 18.f, 0.9f, 1.0f, 2.f, 280.f, 0.f, 160.f));
			Def.Attacks.Add(MakeAttack(TEXT("Upheaval"), Shape::Circle, 380.f, 26.f, 1.3f, 1.5f, 7.f, 340.f));
			Def.Attacks.Add(MakeAttack(TEXT("Runner Strike"), Shape::Line, 900.f, 22.f, 1.1f, 1.3f, 6.f, 850.f, 300.f, 90.f, 140.f));
			Def.Loot.Entries = {Yield(PaleRoot, 2, 4), Yield(GreySap, 1, 2), Yield(TEXT("Item_GraftHeartwood"), 1, 1, 1500)};
			Def.CorpseSeconds = 20.f;
			SoundsLikeWood(Def);
			MarkRootrot(Def, TEXT("Where two severed runs touch, they graft, and the join thickens past a man's thigh. The lines are closing."));
			return true;
		}
		return false;
	}

	// ---- The barrows ----

	/** Close quarters: they notice late, and follow through a few rooms before they turn back to what they guard. */
	void BarrowAggro(UDAEnemyDefinition& Def, float Notice)
	{
		Def.Aggro.AggroRadius = Notice;
		Def.Aggro.LeashRadius = 4000.f;
		Def.Aggro.GiveUpSeconds = 12.f;
	}

	/** The dead carry no coin and no whole gear: bone, and now and then something a crafter can use. */
	bool BuildBarrow(UDAEnemyDefinition& Def, FName Id)
	{
		const FName Undead = DAEnemyPresets::UndeadFaction;
		if (Id == BarrowWarrior)
		{
			Fill(Def, TEXT("Skeletal Warrior"), Undead, 4, 110.f, 10.f, 390.f, 0, 0);
			Def.BodySurface = EDABodySurface::Bone;
			Def.ArmourClass = EDAArmourClass::Mail;
			BarrowAggro(Def, 1000.f);
			Def.Attacks.Add(MakeAttack(TEXT("Slash"), Shape::Cone, 230.f, 14.f, 0.8f, 0.9f, 1.7f, 210.f, 0.f, 120.f));
			Def.Attacks.Add(MakeAttack(TEXT("Overhead"), Shape::Line, 260.f, 24.f, 1.1f, 1.3f, 6.f, 240.f, 0.f, 90.f, 120.f));
			Def.Loot.Entries = {Yield(TEXT("Item_Bone"), 1, 3, 6000), Yield(BarrowAlloy, 1, 1, 400)};
			Def.Description = FText::FromString(TEXT("One of the servants the oldest kings took into the ground with them. The mail has rusted to the bone, and the oath has not."));
			return true;
		}
		if (Id == BarrowGhoul)
		{
			Fill(Def, TEXT("Crypt Ghoul"), Undead, 3, 75.f, 0.f, 560.f, 0, 0);
			BarrowAggro(Def, 1200.f);
			Def.Attacks.Add(MakeAttack(TEXT("Rake"), Shape::Cone, 170.f, 11.f, 0.6f, 0.7f, 1.2f, 160.f, 0.f, 90.f));
			Def.Attacks.Add(MakeAttack(TEXT("Pounce"), Shape::Line, 450.f, 15.f, 0.9f, 1.1f, 5.f, 450.f, 220.f, 90.f, 140.f));
			Def.Loot.Entries = {Yield(TEXT("Item_Bone"), 1, 2, 4000), Yield(GhoulTalon, 1, 1, 600)};
			Def.Description = FText::FromString(TEXT("Treasure hunters, by the look of the boots. They got in. They grew hungry. Nobody rolled the stone back for them."));
			return true;
		}
		return false;
	}

	// ---- Bosses ----

	void AddTrophy(UDABossDefinition& Boss, const TCHAR* ItemId)
	{
		Boss.Loot.Entries.Insert(Yield(ItemId, 1, 1), 0);
	}

	void BossDefaults(UDABossDefinition& Boss)
	{
		Boss.CorpseSeconds = 30.f;
		Boss.LootExclusiveSeconds = 30.f;
		Boss.MinContributionShare = 0.05f;
		Boss.Aggro.GiveUpSeconds = 20.f;
	}

	bool BuildBoss(UDAEnemyDefinition& Def, FName Id)
	{
		UDABossDefinition* Boss = Cast<UDABossDefinition>(&Def);
		if (!Boss || !LoreBossIds().Contains(Id))
		{
			return false;
		}
		BossDefaults(*Boss);
		if (Id == GraftKnot)
		{
			// Barely moves: the fight is about its reach. Stay out of the rings, close in after the long strikes.
			Fill(*Boss, TEXT("The Knot at the Graft-Stone"), DAEnemyPresets::RootrotFaction, 10, 1400.f, 20.f, 120.f, 0, 0);
			Boss->BodySurface = EDABodySurface::Wood;
			Boss->bRootrotTouched = true;
			SoundsLikeWood(*Boss);
			Boss->ArmourClass = EDAArmourClass::Mail;
			Boss->Aggro.AggroRadius = 2000.f;
			Boss->Aggro.LeashRadius = 2600.f;
			Boss->Attacks.Add(MakeAttack(TEXT("Root Lash"), Shape::Cone, 380.f, 26.f, 0.9f, 1.0f, 2.f, 350.f, 0.f, 120.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Upheaval"), Shape::Circle, 500.f, 34.f, 1.3f, 1.5f, 6.f, 450.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Runner Strike"), Shape::Line, 1400.f, 30.f, 1.1f, 1.4f, 7.f, 1300.f, 450.f, 90.f, 180.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Grey Flood"), Shape::Cone, 600.f, 22.f, 1.2f, 1.3f, 8.f, 550.f, 0.f, 70.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Thorn Ring"), Shape::Circle, 700.f, 28.f, 1.6f, 1.8f, 12.f, 650.f));
			Boss->Phases = {
				MakePhase(100.f, {0, 1}),
				MakePhase(65.f, {0, 1, 2}, 1.1f),
				MakePhase(35.f, {0, 1, 2, 3, 4}, 1.25f, 1.f, 0.8f),
			};
			Boss->Loot.Entries = {Yield(PaleRoot, 4, 8), Yield(GreySap, 2, 4), Yield(TEXT("Item_GraftingKnife"), 1, 1, 2500), Yield(TEXT("Item_RootWardensTally"), 1, 1, 2000)};
			AddTrophy(*Boss, TEXT("Item_GraftHeartwood"));
			Boss->Description = FText::FromString(TEXT("At the graft-stone where two hundreds met, the severed runs have found each other again. The join is the size of a hall, and it is still growing."));
			return true;
		}
		if (Id == SealEater)
		{
			Fill(*Boss, TEXT("The Seal-Eater"), DAEnemyPresets::OutlawFaction, 9, 950.f, 15.f, 490.f, 800, 1800);
			Boss->OriginFaction = TEXT("Faction_FreeCompanies");
			Boss->ArmourClass = EDAArmourClass::Mail;
			Boss->Aggro.AggroRadius = 2200.f;
			Boss->Aggro.LeashRadius = 4500.f;
			Boss->Attacks.Add(MakeAttack(TEXT("Cut"), Shape::Cone, 260.f, 22.f, 0.7f, 0.8f, 1.6f, 240.f, 0.f, 110.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Lunge"), Shape::Line, 500.f, 26.f, 0.9f, 1.0f, 4.f, 480.f, 200.f, 90.f, 140.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Call the Crossbows"), Shape::Line, 1600.f, 24.f, 1.4f, 1.2f, 8.f, 1500.f, 500.f, 90.f, 260.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Shield Bash"), Shape::Cone, 180.f, 16.f, 0.6f, 0.8f, 5.f, 170.f, 0.f, 80.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Captain's Whirl"), Shape::Circle, 360.f, 22.f, 0.9f, 1.3f, 7.f, 330.f));
			Boss->Phases = {
				MakePhase(100.f, {0, 1}),
				MakePhase(60.f, {0, 1, 2, 3}, 1.1f, 1.05f),
				MakePhase(30.f, {0, 1, 2, 3, 4}, 1.25f, 1.15f, 0.8f),
			};
			Boss->Loot.Entries = {Yield(TEXT("Item_PatternWeldedSword"), 1, 1, 2000), Yield(TEXT("Item_RivetedMailShirt"), 1, 1, 1500),
				Yield(TEXT("Item_VellumLedger"), 1, 1, 5000), Yield(TEXT("Item_SilverArmRing"), 1, 2, 5000)};
			AddTrophy(*Boss, TEXT("Item_CompanySeal"));
			Boss->Description = FText::FromString(TEXT("A Coinsworn captain who broke a sealed contract and, so the hiring fairs say, ate the seal rather than hand it back. His company followed him into outlawry."));
			return true;
		}
		if (Id == PyreWarden)
		{
			Fill(*Boss, TEXT("The Pyre-Warden"), DAEnemyPresets::OutlawFaction, 9, 1000.f, 10.f, 460.f, 200, 600);
			Boss->OriginFaction = TEXT("Faction_GreyCloister");
			Boss->ArmourClass = EDAArmourClass::Leather;
			Boss->Aggro.AggroRadius = 2200.f;
			Boss->Aggro.LeashRadius = 4200.f;
			Boss->Attacks.Add(MakeAttack(TEXT("Scourge"), Shape::Cone, 280.f, 22.f, 0.8f, 0.9f, 1.6f, 260.f, 0.f, 120.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Censer Ring"), Shape::Circle, 340.f, 26.f, 1.0f, 1.2f, 6.f, 300.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Torch Sweep"), Shape::Cone, 320.f, 24.f, 1.0f, 1.1f, 5.f, 300.f, 0.f, 170.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Firebreak"), Shape::Line, 1100.f, 28.f, 1.2f, 1.4f, 8.f, 1000.f, 300.f, 90.f, 220.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Burn It Standing"), Shape::Circle, 650.f, 36.f, 1.8f, 2.0f, 14.f, 600.f));
			Boss->Phases = {
				MakePhase(100.f, {0, 1}),
				MakePhase(70.f, {0, 1, 2}, 1.1f),
				MakePhase(40.f, {0, 1, 2, 3}, 1.2f, 1.1f),
				MakePhase(15.f, {0, 1, 2, 3, 4}, 1.3f, 1.1f, 0.75f),
			};
			Boss->Loot.Entries = {Yield(TEXT("Item_Salt"), 3, 6), Yield(TEXT("Item_CarvedPrayerBeads"), 1, 1, 5000), Yield(TEXT("Item_CakeOfBeeswax"), 1, 2, 5000),
				Yield(TEXT("Item_Staff"), 1, 1, 2000)};
			AddTrophy(*Boss, TEXT("Item_PyreBell"));
			Boss->Description = FText::FromString(TEXT("The Order burned the low fields standing, three weeks before harvest, and called it mercy. He never stopped. Every field he passes is cleansed, whether or not the Rootrot was in it."));
			return true;
		}
		if (Id == HillReturned)
		{
			Fill(*Boss, TEXT("The One the Hills Gave Back"), DAEnemyPresets::RootrotFaction, 11, 1200.f, 15.f, 430.f, 0, 0);
			Boss->OriginFaction = TEXT("Faction_Wyrdkin");
			Boss->bRootrotTouched = true;
			Boss->ArmourClass = EDAArmourClass::Mail;
			Boss->Aggro.AggroRadius = 2000.f;
			Boss->Aggro.LeashRadius = 4000.f;
			Boss->Attacks.Add(MakeAttack(TEXT("Clan Axe"), Shape::Cone, 300.f, 26.f, 0.8f, 1.0f, 1.8f, 280.f, 0.f, 110.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Root Grasp"), Shape::Circle, 420.f, 24.f, 1.1f, 1.3f, 6.f, 380.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Barrow Howl"), Shape::Cone, 520.f, 18.f, 1.0f, 1.2f, 8.f, 480.f, 0.f, 150.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Tendril Charge"), Shape::Line, 1000.f, 32.f, 1.1f, 1.5f, 8.f, 950.f, 350.f, 90.f, 200.f));
			Boss->Phases = {
				MakePhase(100.f, {0, 1}),
				MakePhase(55.f, {0, 1, 2, 3}, 1.15f, 1.1f),
				MakePhase(25.f, {0, 1, 2, 3}, 1.3f, 1.2f, 0.8f),
			};
			Boss->Loot.Entries = {Yield(PaleRoot, 3, 6), Yield(GreySap, 1, 3), Yield(TEXT("Item_AntlerHandledKnife"), 1, 1, 3000), Yield(TEXT("Item_SilverArmRing"), 1, 1, 4000)};
			AddTrophy(*Boss, TEXT("Item_RootBoundTorc"));
			Boss->Description = FText::FromString(TEXT("A Barrow chieftain who took the root-sickness, and whose own clan drove him into the hills in winter. In spring the hills gave him back."));
			return true;
		}
		if (Id == BarrowWight)
		{
			// Fought in a chamber 20 m across with pillars to stand behind.
			Fill(*Boss, TEXT("The Barrow-Wight"), DAEnemyPresets::UndeadFaction, 10, 1100.f, 15.f, 420.f, 0, 0);
			Boss->ArmourClass = EDAArmourClass::Mail;
			Boss->Aggro.AggroRadius = 1400.f;
			Boss->Aggro.LeashRadius = 3500.f;
			Boss->Attacks.Add(MakeAttack(TEXT("Grave Cleave"), Shape::Cone, 300.f, 25.f, 0.8f, 1.0f, 1.8f, 280.f, 0.f, 120.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Ground Slam"), Shape::Circle, 400.f, 32.f, 1.3f, 1.5f, 7.f, 360.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Cold Grasp"), Shape::Line, 800.f, 24.f, 1.0f, 1.2f, 6.f, 750.f, 300.f, 90.f, 180.f));
			Boss->Attacks.Add(MakeAttack(TEXT("Barrow Wail"), Shape::Circle, 650.f, 22.f, 1.5f, 1.6f, 12.f, 600.f));
			Boss->Phases = {
				MakePhase(100.f, {0, 1}),
				MakePhase(65.f, {0, 1, 2}, 1.1f, 1.05f),
				MakePhase(30.f, {0, 1, 2, 3}, 1.25f, 1.15f, 0.8f),
			};
			Boss->Loot.Entries = {Yield(BarrowAlloy, 1, 2), Yield(GhoulTalon, 1, 1, 3000), Yield(TEXT("Item_Bone"), 3, 6)};
			AddTrophy(*Boss, TEXT("Item_WightCrown"));
			Boss->Description = FText::FromString(TEXT("A king from before the old order, buried with his horses, his gold and his household. He has not missed any of them, and he counts them every night."));
			return true;
		}
		return false;
	}
}

TArray<FName> DAEnemyLorePresets::GetIds()
{
	using namespace DAEnemyLorePresetsPrivate;
	TArray<FName> Ids = RootrotIds();
	for (const FOutlawSpec& Spec : Outlaws())
	{
		Ids.Add(OutlawId(Spec.Power, Spec.bDeserter));
	}
	Ids.Append(BarrowIds());
	Ids.Append(LoreBossIds());
	return Ids;
}

bool DAEnemyLorePresets::IsBoss(FName Id)
{
	return DAEnemyLorePresetsPrivate::LoreBossIds().Contains(Id);
}

bool DAEnemyLorePresets::Build(UDAEnemyDefinition& Def, FName Id)
{
	using namespace DAEnemyLorePresetsPrivate;
	if (const FOutlawSpec* Spec = FindOutlaw(Id))
	{
		BuildOutlaw(Def, *Spec);
		return true;
	}
	return BuildRootrot(Def, Id) || BuildBarrow(Def, Id) || BuildBoss(Def, Id);
}

// ---- Public lookups and spawn tables (declared in DAEnemyPresets.h) ----

namespace DAEnemyPresets
{
	namespace Lore = DAEnemyLorePresetsPrivate;

	const FName RootrotFaction(TEXT("Rootrot"));
	const FName OutlawFaction(TEXT("Bandits"));
	const FName UndeadFaction(TEXT("Undead"));

	namespace
	{
		void AddSpawn(UDASpawnTable& Table, FName Id, int32 Min, int32 Max, float Respawn)
		{
			FDASpawnEntry Entry;
			Entry.Enemy = FPrimaryAssetId(UDAEnemyDefinition::AssetType, Id);
			Entry.MinCount = Min;
			Entry.MaxCount = Max;
			Entry.RespawnSeconds = Respawn;
			Table.Entries.Add(Entry);
		}

		UDASpawnTable* NewTable(UObject* Outer, const FString& Name)
		{
			const FName TableName(*Name);
			return NewObject<UDASpawnTable>(DAEnemyPresetBuilders::OuterForPreset(Outer, TableName), TableName, RF_Transient);
		}
	}

	const TArray<FName>& GetPowerFactionIds()
	{
		static const TArray<FName> Ids = {
			TEXT("Faction_EmberCrown"), TEXT("Faction_Wyrdkin"), TEXT("Faction_GreyCloister"), TEXT("Faction_SteppeHosts"), TEXT("Faction_FreeCompanies"),
			TEXT("Faction_Netwardens"), TEXT("Faction_IronholdClans"), TEXT("Faction_Rootwise"), TEXT("Faction_LastWard"), TEXT("Faction_Wellkeepers"),
		};
		return Ids;
	}

	TArray<FName> GetRootrotIds()
	{
		return DAEnemyLorePresetsPrivate::RootrotIds();
	}

	TArray<FName> GetBarrowIds()
	{
		return DAEnemyLorePresetsPrivate::BarrowIds();
	}

	TArray<FName> GetOutlawIds(FName OriginFaction)
	{
		TArray<FName> Outlaw, Deserter;
		for (const Lore::FOutlawSpec& Spec : Lore::Outlaws())
		{
			if (Lore::PowerFaction(Spec.Power) == OriginFaction)
			{
				(Spec.bDeserter ? Deserter : Outlaw).Add(Lore::OutlawId(Spec.Power, Spec.bDeserter));
			}
		}
		Outlaw.Append(Deserter);
		return Outlaw;
	}

	TArray<FName> GetBossIds()
	{
		TArray<FName> Ids = { DAEnemyLorePresetsPrivate::Warlord };
		Ids.Append(DAEnemyLorePresetsPrivate::LoreBossIds());
		return Ids;
	}

	FName GetTrophyItemId(FName BossId)
	{
		if (BossId == Lore::Warlord) { return BossTrophyItemId; }
		if (BossId == Lore::GraftKnot) { return TEXT("Item_GraftHeartwood"); }
		if (BossId == Lore::SealEater) { return TEXT("Item_CompanySeal"); }
		if (BossId == Lore::PyreWarden) { return TEXT("Item_PyreBell"); }
		if (BossId == Lore::HillReturned) { return TEXT("Item_RootBoundTorc"); }
		if (BossId == Lore::BarrowWight) { return TEXT("Item_WightCrown"); }
		return NAME_None;
	}

	UDASpawnTable* CreateRootrotTable(UObject* Outer)
	{
		UDASpawnTable* Table = NewTable(Outer, TEXT("SpawnTable_Rootrot"));
		AddSpawn(*Table, Lore::RootrotWretch, 2, 3, 120.f);
		AddSpawn(*Table, Lore::RootrotCur, 2, 4, 90.f);
		AddSpawn(*Table, Lore::RootrotWolf, 1, 2, 150.f);
		AddSpawn(*Table, Lore::RootrotBoar, 0, 2, 200.f);
		AddSpawn(*Table, Lore::RootrotRunner, 1, 2, 180.f);
		AddSpawn(*Table, Lore::RootrotStag, 0, 1, 300.f);
		AddSpawn(*Table, Lore::RootrotHusk, 0, 1, 300.f);
		AddSpawn(*Table, Lore::RootrotRejoined, 0, 1, 600.f);
		AddSpawn(*Table, Lore::RootrotBear, 0, 1, 900.f);
		return Table;
	}

	UDASpawnTable* CreateOutlawCampTable(FName OriginFaction, UObject* Outer)
	{
		const TArray<FName> Ids = GetOutlawIds(OriginFaction);
		if (Ids.Num() < 2)
		{
			return nullptr;
		}
		UDASpawnTable* Table = NewTable(Outer, FString::Printf(TEXT("SpawnTable_OutlawCamp_%s"), *OriginFaction.ToString()));
		AddSpawn(*Table, Ids[0], 2, 4, 120.f);
		AddSpawn(*Table, Ids[1], 1, 2, 180.f);
		AddSpawn(*Table, TEXT("Enemy_Bandit"), 0, 2, 120.f);
		return Table;
	}

	UDASpawnTable* CreateBossLairTable(FName BossId, UObject* Outer)
	{
		if (!GetBossIds().Contains(BossId))
		{
			return nullptr;
		}
		UDASpawnTable* Table = NewTable(Outer, FString::Printf(TEXT("SpawnTable_Lair_%s"), *BossId.ToString()));
		// Exactly one boss, on a long respawn, so a lair is an event and not a farm.
		AddSpawn(*Table, BossId, 1, 1, 1800.f);
		if (BossId == Lore::Warlord)
		{
			AddSpawn(*Table, TEXT("Enemy_Bandit"), 2, 4, 180.f);
			AddSpawn(*Table, TEXT("Enemy_Brute"), 0, 1, 300.f);
		}
		else if (BossId == Lore::GraftKnot)
		{
			AddSpawn(*Table, Lore::RootrotRunner, 2, 3, 120.f);
			AddSpawn(*Table, Lore::RootrotRejoined, 0, 1, 600.f);
		}
		else if (BossId == Lore::SealEater)
		{
			const TArray<FName> Company = GetOutlawIds(TEXT("Faction_FreeCompanies"));
			AddSpawn(*Table, Company[0], 2, 3, 180.f);
			AddSpawn(*Table, Company[1], 1, 2, 240.f);
		}
		else if (BossId == Lore::PyreWarden)
		{
			const TArray<FName> Order = GetOutlawIds(TEXT("Faction_GreyCloister"));
			AddSpawn(*Table, Order[0], 2, 4, 180.f);
		}
		else if (BossId == Lore::HillReturned)
		{
			AddSpawn(*Table, Lore::RootrotWretch, 2, 3, 150.f);
			AddSpawn(*Table, Lore::RootrotHusk, 1, 2, 240.f);
		}
		else if (BossId == Lore::BarrowWight)
		{
			AddSpawn(*Table, Lore::BarrowWarrior, 2, 3, 180.f);
			AddSpawn(*Table, Lore::BarrowGhoul, 1, 3, 150.f);
		}
		Table->MinSpacing = 500.f;
		return Table;
	}
}
