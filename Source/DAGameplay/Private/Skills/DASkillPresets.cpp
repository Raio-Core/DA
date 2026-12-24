// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Skills/DASkillPresets.h"
#include "Skills/DASkillLogic.h"

namespace DASkillPresetsPrivate
{
	FDASkillSpec Make(const TCHAR* Id, const TCHAR* Name, const TCHAR* Description, EDASkillCategory Category)
	{
		FDASkillSpec Spec;
		Spec.SkillId = FName(Id);
		Spec.DisplayName = FText::FromString(FString(Name));
		Spec.Description = FText::FromString(FString(Description));
		Spec.Category = Category;
		return Spec;
	}

	void AddActivity(FDASkillSpec& Spec, const TCHAR* Prefix, const TCHAR* Name, float XpPerUse = 100.f, float Challenge = -1.f)
	{
		FDASkillActivity& Activity = Spec.Activities.AddDefaulted_GetRef();
		Activity.ActivityKey = FDASkillLogic::MakeActivity(Prefix, FString(Name));
		Activity.XpPerUse = XpPerUse;
		Activity.Challenge = Challenge;
	}

	void AddEffect(FDASkillSpec& Spec, EDASkillEffect Effect, float AtMastery)
	{
		FDASkillEffectSpec& E = Spec.Effects.AddDefaulted_GetRef();
		E.Effect = Effect;
		E.AtMastery = AtMastery;
	}

	FDASkillSpec Weapon(const TCHAR* Id, const TCHAR* Name, const TCHAR* Kind, const TCHAR* Description)
	{
		FDASkillSpec Spec = Make(Id, Name, Description, EDASkillCategory::Combat);
		// Challenge comes from the target, so a master learns nothing from hares.
		AddActivity(Spec, DASkillPresets::WeaponPrefix, Kind, 60.f);
		AddEffect(Spec, EDASkillEffect::Damage, 0.5f);
		AddEffect(Spec, EDASkillEffect::StaminaCost, -0.25f);
		return Spec;
	}

	FDASkillSpec Crafting(const TCHAR* Id, const TCHAR* Name, const TCHAR* Description, std::initializer_list<const TCHAR*> Recipes)
	{
		FDASkillSpec Spec = Make(Id, Name, Description, EDASkillCategory::Crafting);
		for (const TCHAR* Recipe : Recipes)
		{
			// Challenge comes from the craft time: forging plate teaches more than roasting meat.
			AddActivity(Spec, DASkillPresets::RecipePrefix, Recipe, 100.f);
		}
		AddEffect(Spec, EDASkillEffect::CraftTime, -0.4f);
		return Spec;
	}
}

TArray<FDASkillSpec> DASkillPresets::MakeAll()
{
	using namespace DASkillPresetsPrivate;

	TArray<FDASkillSpec> All;
	All.Add(Weapon(TEXT("Skill_Brawling"), TEXT("Brawling"), TEXT("Unarmed"), TEXT("Fists, feet and elbows. Trained by landing unarmed blows.")));
	All.Add(Weapon(TEXT("Skill_Daggers"), TEXT("Daggers"), TEXT("Dagger"), TEXT("Short blades. Trained by landing hits with a dagger.")));
	All.Add(Weapon(TEXT("Skill_Swords"), TEXT("Swords"), TEXT("Sword"), TEXT("Arming swords and their kin. Trained by landing hits with a sword.")));
	All.Add(Weapon(TEXT("Skill_Axes"), TEXT("Axes"), TEXT("Axe"), TEXT("War and bearded axes. Trained by landing hits with an axe.")));
	All.Add(Weapon(TEXT("Skill_Spears"), TEXT("Spears"), TEXT("Spear"), TEXT("Spears and polearms. Trained by landing hits with a spear.")));
	All.Add(Weapon(TEXT("Skill_Archery"), TEXT("Archery"), TEXT("Bow"), TEXT("Bows. Trained by arrows that find their mark.")));
	All.Add(Weapon(TEXT("Skill_Staves"), TEXT("Staves"), TEXT("Staff"), TEXT("Quarterstaves. Trained by landing hits with a staff.")));

	{
		FDASkillSpec Spec = Make(TEXT("Skill_Woodcutting"), TEXT("Woodcutting"), TEXT("Felling trees for logs."), EDASkillCategory::Gathering);
		AddActivity(Spec, GatherPrefix, TEXT("Tree"), 80.f, 10.f);
		AddActivity(Spec, GatherPrefix, TEXT("BlackOak"), 150.f, 50.f);
		AddActivity(Spec, GatherPrefix, TEXT("BarrowYew"), 240.f, 100.f);
		AddEffect(Spec, EDASkillEffect::GatherYield, 1.f);
		All.Add(Spec);
	}
	{
		FDASkillSpec Spec = Make(TEXT("Skill_Mining"), TEXT("Mining"), TEXT("Breaking rock for stone, ore and salt."), EDASkillCategory::Gathering);
		AddActivity(Spec, GatherPrefix, TEXT("Rock"), 80.f, 10.f);
		AddActivity(Spec, GatherPrefix, TEXT("SaltDeposit"), 90.f, 20.f);
		AddActivity(Spec, GatherPrefix, TEXT("IronVein"), 110.f, 35.f);
		AddActivity(Spec, GatherPrefix, TEXT("DeepVein"), 160.f, 65.f);
		AddActivity(Spec, GatherPrefix, TEXT("PaleVein"), 240.f, 100.f);
		AddActivity(Spec, CheckPrefix, TEXT("Dowse"), 40.f);
		AddEffect(Spec, EDASkillEffect::GatherYield, 1.f);
		All.Add(Spec);
	}
	{
		FDASkillSpec Spec = Make(TEXT("Skill_Herbalism"), TEXT("Herbalism"), TEXT("Finding and picking wild herbs."), EDASkillCategory::Gathering);
		AddActivity(Spec, GatherPrefix, TEXT("HerbPatch"), 80.f, 10.f);
		AddActivity(Spec, GatherPrefix, TEXT("MoonwortPatch"), 150.f, 50.f);
		AddActivity(Spec, GatherPrefix, TEXT("MandrakePatch"), 240.f, 100.f);
		AddActivity(Spec, CheckPrefix, TEXT("Medicine"), 40.f);
		AddEffect(Spec, EDASkillEffect::GatherYield, 1.f);
		All.Add(Spec);
	}

	{
		FDASkillSpec Spec = Make(TEXT("Skill_Fishing"), TEXT("Fishing"), TEXT("Knowing where fish lie and when to strike. Trained by landing them."), EDASkillCategory::Gathering);
		AddActivity(Spec, GatherPrefix, TEXT("FishSmall"), 80.f, 10.f);
		AddActivity(Spec, GatherPrefix, TEXT("FishGood"), 150.f, 50.f);
		AddActivity(Spec, GatherPrefix, TEXT("FishPrize"), 240.f, 100.f);
		AddEffect(Spec, EDASkillEffect::GatherYield, 1.f);
		All.Add(Spec);
	}

	{
		// Challenge comes from the lock itself; the level adds to the d20 rather than scaling anything.
		FDASkillSpec Spec = Make(TEXT("Skill_Lockpicking"), TEXT("Lockpicking"), TEXT("Feeling out old locks. Trained by trying them, open or not."), EDASkillCategory::Other);
		AddActivity(Spec, CheckPrefix, TEXT("Lockpick"), 90.f);
		All.Add(Spec);
	}
	{
		// Challenge comes from how hard the site was to read (age, weather, ground, traffic, light, the killer).
		FDASkillSpec Spec = Make(TEXT("Skill_Tracking"), TEXT("Tracking"),
			TEXT("Reading remains, graves and ground: how long ago, by what, and which way they went. Trained by inspecting death sites, fresh and hard ones most."),
			EDASkillCategory::Other);
		AddActivity(Spec, CheckPrefix, TEXT("Track"), 70.f);
		All.Add(Spec);
	}
	{
		// Challenge comes from the mark: a dozing labourer teaches little, a soldier on watch teaches a lot.
		FDASkillSpec Spec = Make(TEXT("Skill_Pickpocketing"), TEXT("Pickpocketing"),
			TEXT("Lifting purses unseen. Trained by trying, clean, fumbled or caught; harder marks teach more."), EDASkillCategory::Other);
		AddActivity(Spec, CheckPrefix, TEXT("Pickpocket"), 90.f);
		All.Add(Spec);
	}
	{
		FDASkillSpec Spec = Make(TEXT("Skill_Haggling"), TEXT("Haggling"), TEXT("Talking a shopkeeper round. Trained by trying, won or lost."), EDASkillCategory::Other);
		AddActivity(Spec, CheckPrefix, TEXT("Haggle"), 90.f);
		All.Add(Spec);
	}

	All.Add(Crafting(TEXT("Skill_Smithing"), TEXT("Smithing"), TEXT("Smelting iron and forging blades, tools and armour."),
		{TEXT("Recipe_SmeltIron"), TEXT("Recipe_SmeltBrokenWeapons"), TEXT("Recipe_SmeltSplitMail"), TEXT("Recipe_Dagger"), TEXT("Recipe_Sword"), TEXT("Recipe_Axe"), TEXT("Recipe_Pickaxe"),
		 TEXT("Recipe_MailShirt"), TEXT("Recipe_PlateCuirass"), TEXT("Recipe_IronShield"), TEXT("Recipe_Greataxe"),
		 TEXT("Recipe_SteelSword"), TEXT("Recipe_SteelPlate"),
		 TEXT("Recipe_FineSteel"), TEXT("Recipe_FineSteelSword"), TEXT("Recipe_PaleIngot"), TEXT("Recipe_PaleSword"), TEXT("Recipe_PalePlate")}));
	All.Add(Crafting(TEXT("Skill_Leatherworking"), TEXT("Leatherworking"), TEXT("Tanning hides and stitching leather."),
		{TEXT("Recipe_TanHide"), TEXT("Recipe_TanBlightedHide"), TEXT("Recipe_RetanLeathers"), TEXT("Recipe_LeatherJerkin"),
		 TEXT("Recipe_OakTanHide"), TEXT("Recipe_OakTannedCoat"), TEXT("Recipe_BoilLeather"), TEXT("Recipe_BoiledHarness")}));
	All.Add(Crafting(TEXT("Skill_Woodworking"), TEXT("Woodworking"), TEXT("Sawing planks and making bows, shields, spears, staves and arrows."),
		{TEXT("Recipe_SawPlanks"), TEXT("Recipe_FletchArrows"), TEXT("Recipe_Spear"), TEXT("Recipe_Bow"), TEXT("Recipe_WarBow"),
		 TEXT("Recipe_WoodShield"), TEXT("Recipe_Staff"), TEXT("Recipe_FishingRod"),
		 TEXT("Recipe_BlackOakPlanks"), TEXT("Recipe_BlackOakShield"), TEXT("Recipe_BlackOakSpear"), TEXT("Recipe_YewStaves"), TEXT("Recipe_MasterLongbow"),
		 TEXT("Recipe_PrisonShiv"), TEXT("Recipe_LoadedDice"), TEXT("Recipe_BonePick")}));
	All.Add(Crafting(TEXT("Skill_Cooking"), TEXT("Cooking"), TEXT("Roasting and salting meat, baking bread, and preparing field remedies."),
		{TEXT("Recipe_CookMeat"), TEXT("Recipe_SaltMeat"), TEXT("Recipe_RoastFish"), TEXT("Recipe_SmokeFish"), TEXT("Recipe_BakeBread"), TEXT("Recipe_Bandage"), TEXT("Recipe_HealingPoultice"),
		 TEXT("Recipe_RaisedPie"), TEXT("Recipe_MoonwortSalve"), TEXT("Recipe_FeastPlatter"), TEXT("Recipe_MandrakeDraught")}));
	{
		// Ruling sheets trains it like any craft; each survey from a cairn trains it too.
		FDASkillSpec Spec = Crafting(TEXT("Skill_Cartography"), TEXT("Cartography"),
			TEXT("Ruling survey sheets and mapping the land from a vantage point. Higher skill marks more, and more exactly."),
			{TEXT("Recipe_SurveySheet")});
		AddActivity(Spec, TEXT("Survey"), TEXT("Cairn"), 120.f, 20.f);
		All.Add(Spec);
	}
	{
		FDASkillSpec Spec = Make(TEXT("Skill_Acrobatics"), TEXT("Acrobatics"),
			TEXT("Vaulting, mantling obstacles, and agile footwork. Higher skill speeds up vaults and increases mantle reach."),
			EDASkillCategory::Other);
		// How hard a vault or mantle is comes from how high it is (FDASkillLogic::ClimbChallenge).
		AddActivity(Spec, MovementPrefix, TEXT("Vault"), 75.f);
		AddActivity(Spec, MovementPrefix, TEXT("Mantle"), 90.f);
		AddActivity(Spec, MovementPrefix, TEXT("Dash"), 45.f, 10.f);
		AddEffect(Spec, EDASkillEffect::StaminaCost, -0.35f);
		All.Add(Spec);
	}

	// Mending gear is smith's work too (FDARepairTuning::RepairSkill). Challenge comes from how long the repair is.
	if (FDASkillSpec* Smithing = All.FindByPredicate([](const FDASkillSpec& Spec) { return Spec.SkillId == FName(TEXT("Skill_Smithing")); }))
	{
		AddActivity(*Smithing, RepairPrefix, TEXT("Gear"), 100.f);
	}
	{
		// Challenge comes from the table: drunks in the cells teach little, card sharps in prison a lot.
		FDASkillSpec Spec = Make(TEXT("Skill_Gambling"), TEXT("Gambling"),
			TEXT("Dice and cards: reading the odds and the players. Trained at the tables, won or lost."), EDASkillCategory::Other);
		AddActivity(Spec, CheckPrefix, TEXT("Gamble"), 60.f);
		All.Add(Spec);
	}

	// Life inside trains the skills it leans on: each way out, and each prison activity (DAJusticeTypes, DAPrisonLife).
	const auto AddTo = [&All](const TCHAR* SkillId, const TCHAR* Name, float XpPerUse)
	{
		if (FDASkillSpec* Spec = All.FindByPredicate([SkillId](const FDASkillSpec& Each) { return Each.SkillId == FName(SkillId); }))
		{
			AddActivity(*Spec, CheckPrefix, Name, XpPerUse);
		}
	};
	AddTo(TEXT("Skill_Lockpicking"), TEXT("Escape_Locks"), 120.f);
	AddTo(TEXT("Skill_Acrobatics"), TEXT("Escape_Wall"), 120.f);
	AddTo(TEXT("Skill_Pickpocketing"), TEXT("Escape_Keys"), 120.f);
	AddTo(TEXT("Skill_Brawling"), TEXT("Escape_Force"), 120.f);
	AddTo(TEXT("Skill_Cooking"), TEXT("Jail_Chores"), 25.f);
	AddTo(TEXT("Skill_Gambling"), TEXT("Jail_Dice"), 25.f);
	AddTo(TEXT("Skill_Mining"), TEXT("Prison_Quarry"), 30.f);
	AddTo(TEXT("Skill_Woodworking"), TEXT("Prison_Workshop"), 30.f);
	AddTo(TEXT("Skill_Gambling"), TEXT("Prison_Cards"), 30.f);
	AddTo(TEXT("Skill_Brawling"), TEXT("Prison_YardFights"), 30.f);
	AddTo(TEXT("Skill_Pickpocketing"), TEXT("Prison_Smuggling"), 30.f);
	AddTo(TEXT("Skill_Haggling"), TEXT("Prison_Contacts"), 30.f);
	return All;
}
