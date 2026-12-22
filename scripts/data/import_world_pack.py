#!/usr/bin/env python3
# Copyright Raioix & Raiocore. All Rights Reserved 2026.
"""
Turns the world content pack (Data/WorldPack/source/*.csv) into the JSON files the game reads at runtime
(Content/DarkAge/Data/*.json) and the site names the world-building scripts read (Data/World/site_names.json).

Run from the repository root:   python3 scripts/data/import_world_pack.py
Optional: --sites <path to sundered_reach_sites.json> to name the planned settlement sites.

Everything a designer may want to change is in the tables at the top: which pack faction maps to which faction ID,
display names, surname rules, and the keyword rules that infer item stats. Re-running is deterministic.
"""
import argparse
import csv
import json
import os
import re
from collections import OrderedDict

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SOURCE = os.path.join(ROOT, "Data", "WorldPack", "source")
RUNTIME = os.path.join(ROOT, "Content", "DarkAge", "Data")

# ---- Factions (names approved by Raioix, Dec 17 2026). Old IDs stay so saves keep working. ----
# pack name -> (faction ID, display name, title adjective, surname rule, capital)
FACTIONS = OrderedDict([
    ("Hearthcrown", ("Faction_EmberCrown", "the Hearthcrown", "Hearthcrown", "FromFather", "Kingshearth")),
    ("Barrow Clans", ("Faction_Wyrdkin", "the Barrow Clans", "Barrow", "FromFather", "Mound of the First Fire")),
    ("Order of the Ashen Bell", ("Faction_GreyCloister", "the Order of the Ashen Bell", "Ashen Bell", "Either", "Bellhouse Prime")),
    ("Saltgrass Hosts", ("Faction_SteppeHosts", "the Saltgrass Hosts", "Saltgrass", "FromFather", "The Salt Lick Camps")),
    ("Coinsworn Companies", ("Faction_FreeCompanies", "the Coinsworn Companies", "Coinsworn", "Either", "Bondwick")),
    ("Netwardens", ("Faction_Netwardens", "the Netwardens", "Netwarden", "FromFather", "Mudhaven")),
    ("Ironhold Clans", ("Faction_IronholdClans", "the Ironhold Clans", "Ironhold", "FromMother", "Gatesharn")),
    ("Rootwise", ("Faction_Rootwise", "the Rootwise", "Rootwise", "Either", "Stiltmere")),
    ("Last Ward", ("Faction_LastWard", "the Last Ward", "Last Ward", "FromFather", "Whitewall")),
    ("Wellkeepers", ("Faction_Wellkeepers", "the Wellkeepers", "Wellkeeper", "FromFather", "Firstwell")),
])

# Capital first, then towns, per the political map.
MAP_TOWNS = {
    "Hearthcrown": ["Kingshearth", "Emberford", "Oxbridge", "Lower Brant", "Port Anselm", "Stonecross", "Grainthorpe"],
    "Barrow Clans": ["Mound of the First Fire", "Barrowgate", "Coldford", "Stonemark Hollow", "High Mound", "Oxbarrow", "Last Barrow"],
    "Order of the Ashen Bell": ["Bellhouse Prime", "Saint's Rest", "The Muffled Tower", "Ashfield Hospice", "Scriptorium Wick", "Last Bell"],
    "Saltgrass Hosts": ["The Salt Lick Camps", "Horsefair Hollow", "Bittergrass Wells", "Farwater Camp", "Saltpan Edge", "The Last Water"],
    "Coinsworn Companies": ["Bondwick", "Coinford", "Oathcoin", "The Muster Field", "Paymere", "Final Bond"],
    "Netwardens": ["Mudhaven", "Eelford", "Ferrywick", "Herringstaithe"],
    "Ironhold Clans": ["Gatesharn", "Deepdelve", "Coldforge", "Orebridge"],
    "Rootwise": ["Stiltmere", "Reedhollow", "Stillwater", "Heronstand"],
    "Last Ward": ["Whitewall", "Sealgate", "Tollbridge End"],
    "Wellkeepers": ["Firstwell", "The Third Well", "Glassmarket", "Saltpan End"],
}

WORLD = OrderedDict([
    ("WorldName", "the Sundered Reach"),
    ("WorldByname", "the Broken Hundreds"),
    ("Continent", "Vesterholm"),
    ("BlightName", "the Rootrot"),
])

# Land regions and rivers from the physical map. Region IDs are what gameplay keys on; names are display only.
LAND_REGIONS = [
    ("Region_GreatMarsh", "the Great Marsh", "marsh"),
    ("Region_SaltgrassSteppe", "the Saltgrass Steppe", "steppe"),
    ("Region_RedWaste", "the Red Waste", "waste"),
    ("Region_Rootwood", "the Rootwood", "forest"),
    ("Region_CairnHills", "the Cairn Hills", "hills"),
    ("Region_IronPeaks", "the Iron Peaks", "mountains"),
    ("Region_WolfbackHills", "the Wolfback Hills", "hills"),
    ("Region_Longwater", "the River Longwater", "river"),
    ("Region_Brant", "the River Brant", "river"),
    ("Region_Keld", "the River Keld", "river"),
    ("Region_SaltCreek", "Salt Creek", "river"),
    ("Region_WidowSea", "the Widow Sea", "sea"),
]


def read_csv(name):
    with open(os.path.join(SOURCE, name), newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def pascal(text):
    return "".join(w[:1].upper() + w[1:] for w in re.split(r"[^A-Za-z0-9]+", text) if w)


def faction_id(pack_name):
    return FACTIONS[pack_name][0]


def factions_mentioned(text):
    found = []
    lower = text.lower()
    keys = {
        "Hearthcrown": ["hearthcrown", "hearthland", "crown"],
        "Barrow Clans": ["barrow clan", "barrow "],
        "Order of the Ashen Bell": ["ashen bell", "the order"],
        "Saltgrass Hosts": ["saltgrass", " host "],
        "Coinsworn Companies": ["coinsworn", "free compan"],
        "Netwardens": ["netwarden", "league"],
        "Ironhold Clans": ["ironhold", "cairn"],
        "Rootwise": ["rootwise", "eel-catcher", "marsh-dweller"],
        "Last Ward": ["last ward", "whitewall"],
        "Wellkeepers": ["wellkeeper", "well-keeper", "well-law", "suthran"],
    }
    for pack, words in keys.items():
        if any(w in lower for w in words):
            found.append(faction_id(pack))
    return found


def dedupe_texts(rows):
    seen, out = set(), []
    for row in rows:
        text = row["text"].strip()
        if text and text not in seen:
            seen.add(text)
            out.append((int(row["id"]), text))
    return out


# ---- Names ----
def build_naming(settlements):
    names = read_csv("personal_names.csv")
    surnames = [r["surname"].strip() for r in read_csv("surnames.csv")]
    profiles = []
    for pack, (fid, _display, adjective, rule, _capital) in FACTIONS.items():
        female = [r["name"] for r in names if r["faction"] == pack and r["gender"] == "female"]
        male = [r["name"] for r in names if r["faction"] == pack and r["gender"] == "male"]
        # Family names: the pack's shared trade and place bynames, plus "of <home>" from this faction's own settlements.
        own_places = ["of " + s["name"] for s in settlements if s["faction"] == pack and not s["name"].lower().startswith("the ")][:60]
        family = list(OrderedDict.fromkeys(surnames + own_places))
        profiles.append(OrderedDict([
            ("Faction", fid),
            ("FactionAdjective", adjective),
            ("FemaleNames", female),
            ("MaleNames", male),
            ("FamilyNames", family),
            ("SurnameRule", rule),
            ("JourneymanWord", "journeyman"),
            ("MasterWord", "master"),
        ]))
    return profiles


# ---- Sites ----
def build_sites(settlements, sites_path):
    if not sites_path or not os.path.exists(sites_path):
        return None
    with open(sites_path, encoding="utf-8") as f:
        plan = json.load(f)
    by_id = {v[0]: k for k, v in FACTIONS.items()}
    kind_rank = {"city": 0, "hold": 1, "town": 2, "village": 3, "hamlet": 4}
    known = {(s["name"], s["faction"]): s["known_for"] for s in settlements}
    used, out = {s["name"] for s in plan["sites"] if s.get("name")}, OrderedDict()       # a site may bring its own name
    sites = sorted(plan["sites"], key=lambda s: (s["faction"], kind_rank.get(s["kind"], 9), s["id"]))
    for site in sites:
        pack = by_id.get(site["faction"])
        if not pack:
            continue
        pool = MAP_TOWNS.get(pack, []) if kind_rank.get(site["kind"], 9) <= 2 else []
        pool = pool + [s["name"] for s in settlements if s["faction"] == pack]
        name = site.get("name") or next(n for n in pool if n not in used)
        used.add(name)
        out[site["id"]] = OrderedDict([
            ("Name", name),
            ("Region", "Region_" + pascal(name)),
            ("Faction", site["faction"]),
            ("Kind", site["kind"]),
            ("KnownFor", known.get((name, pack), "")),
        ])
    return OrderedDict(sorted(out.items()))


# ---- Items ----
def has(name, *words):
    return any(re.search(r"\b" + w, name) for w in words)


def infer_weapon(name):
    n = name.lower()
    if has(n, "bow", "crossbow"):
        return "Bow", "Pierce"
    if has(n, "staff", "quarterstaff"):
        return "Staff", "Blunt"
    if has(n, "maul", "hammer", "mace", "club", "cudgel", "flail", "morning", "sling"):
        return ("Staff" if has(n, "maul", "sling") else "Axe"), "Blunt"
    if has(n, "pick"):
        return "Axe", "Pierce"
    if has(n, "spear", "lance", "pike", "javelin", "glaive", "bill", "halberd", "fork", "partisan", "boar"):
        return "Spear", "Pierce"
    if has(n, "axe", "bearded", "dane"):
        return "Axe", "Slash"
    if has(n, "dagger", "knife", "dirk", "seax", "stiletto", "bodkin") and not has(n, "langseax"):
        return "Dagger", "Slash" if not has(n, "stiletto", "bodkin") else "Pierce"
    return "Sword", "Slash"


def weapon_scales(name, kind):
    n = name.lower()
    damage, speed, reach = 1.0, 1.0, 1.0
    if has(n, "great", "war", "two-handed", "maul", "heavy", "long", "langseax"):
        damage, speed = damage * 1.2, speed * 1.15
    if has(n, "short", "light", "hand", "throwing", "small"):
        damage, speed = damage * 0.85, speed * 0.9
    if has(n, "pattern-welded", "fine", "master", "steel"):
        damage *= 1.12
    if has(n, "bog-iron", "rusted", "crude", "fire-hardened", "ashwood", "bone"):
        damage *= 0.9
    if has(n, "lance", "pike"):
        reach *= 1.2
    return round(damage, 2), round(speed, 2), round(reach, 2)


def infer_armour(name):
    n = name.lower()
    if has(n, "shield", "buckler", "targe"):
        slot, base = "Equip.Slot.OffHand", 6.0
    elif has(n, "helm", "coif", "cap", "hood", "hat"):
        slot, base = "Equip.Slot.Head", 0.3
    elif has(n, "bracer", "gauntlet", "glove", "mitten", "arm guard", "vambrace"):
        slot, base = "Equip.Slot.Hands", 0.2
    elif has(n, "greave", "legging", "chausses", "hose", "trews"):
        slot, base = "Equip.Slot.Legs", 0.3
    elif has(n, "boot", "shoe", "turnshoe"):
        slot, base = "Equip.Slot.Feet", 0.2
    else:
        slot, base = "Equip.Slot.Chest", 1.0
    # The piece itself decides first (a "Ring-Mail Cuirass" is plate), then what it is made of.
    if has(n, "cuirass", "brigandine", "lamellar", "plate", "splint", "banded", "coat of plates"):
        cls = "Plate"
    elif has(n, "mail", "byrnie", "hauberk", "ring", "scale"):
        cls = "Mail"
    elif has(n, "helm", "iron cap", "nasal"):
        cls = "Plate"
    elif has(n, "jerkin", "leather", "hide", "boiled", "jack", "ox-hide", "goatskin"):
        cls = "Leather"
    elif has(n, "quilted", "padded", "linen", "wool", "gambeson", "felt", "aketon", "cloth"):
        cls = "Cloth"
    else:
        cls = "Leather"
    if slot == "Equip.Slot.OffHand":
        return slot, "None", base
    weight = {"Cloth": 2.0, "Leather": 5.0, "Mail": 12.0, "Plate": 16.0}[cls]
    return slot, cls, round(weight * base if slot != "Equip.Slot.Chest" else weight, 1)


FOOD = ["ham", "cheese", "honey", "hazelnut", "nut", "ale", "mead", "fish", "herring", "eel", "grain", "flour", "rye",
        "barley", "wheat", "oats", "bread", "apple", "butter", "bacon", "beef", "mutton", "pork", "wine", "beans", "peas"]
LONG_KEEPING = ["salt", "smoked", "dried", "honey", "ale", "mead", "wine", "grain", "rye", "barley", "wheat", "oats", "flour", "nut", "beans", "peas"]


def build_items():
    rows = read_csv("items.csv")
    out, seen = [], set()
    for r in rows:
        name, cat, desc = r["name"].strip(), r["category"].strip(), r["description"].strip()
        item_id = "Item_" + pascal(name)
        if item_id in seen:
            continue
        seen.add(item_id)
        n = name.lower()
        desc = desc[:1].upper() + desc[1:]
        item = OrderedDict([("Id", item_id), ("Name", name), ("Description", desc), ("Category", cat),
                            ("MaxStack", 1), ("Weight", 1.0), ("Tags", []), ("EquipSlot", ""),
                            ("WeaponKind", "Unarmed"), ("DamageType", "Blunt"), ("DamageScale", 1.0),
                            ("SpeedScale", 1.0), ("ReachScale", 1.0), ("ArmourClass", "None"), ("SpoilHours", 0.0)])
        if cat == "Weapons" and has(n, "arrow", "bolt", "quarrel"):
            item.update(Tags=["Item.Ammo"], MaxStack=100, Weight=0.05)
        elif cat == "Weapons":
            kind, dtype = infer_weapon(name)
            d, s, rch = weapon_scales(name, kind)
            item.update(WeaponKind=kind, DamageType=dtype, DamageScale=d, SpeedScale=s, ReachScale=rch,
                        EquipSlot="Equip.Slot.MainHand", Tags=["Item.Gear.Weapon"],
                        Weight={"Dagger": 1.0, "Sword": 3.0, "Axe": 4.0, "Spear": 3.5, "Bow": 1.5, "Staff": 3.0}[kind] * (1.3 if d > 1.1 else 1.0))
            item["Weight"] = round(item["Weight"], 1)
        elif cat == "Armour":
            slot, cls, weight = infer_armour(name)
            item.update(EquipSlot=slot, ArmourClass=cls, Weight=weight, Tags=["Item.Gear.Armour"])
        elif cat == "Tools":
            tags = ["Item.Tool"]
            if has(n, "felling", "axe", "hatchet") and not has(n, "pick"):
                tags.append("Item.Tool.Woodcutting")
                item.update(WeaponKind="Axe", DamageType="Slash", DamageScale=0.7, EquipSlot="Equip.Slot.MainHand")
            elif has(n, "pick", "mattock"):
                tags.append("Item.Tool.Mining")
                item.update(WeaponKind="Axe", DamageType="Pierce", DamageScale=0.65, EquipSlot="Equip.Slot.MainHand")
            heavy = has(n, "anvil", "cauldron", "bellows", "quern", "plough", "millstone", "loom")
            item.update(Tags=tags, Weight=12.0 if heavy else 2.0, MaxStack=1 if not has(n, "nail", "rope", "weight", "peg") else 10)
        elif cat == "Crafted Goods":
            item.update(MaxStack=5, Weight=0.5)
            if has(n, "cloak", "tunic", "hood", "mantle"):
                item.update(EquipSlot="Equip.Slot.Chest" if not has(n, "hood") else "Equip.Slot.Head",
                            ArmourClass="Cloth", MaxStack=1, Weight=1.5, Tags=["Item.Gear.Armour"])
            elif has(n, "ring", "brooch", "amulet", "torc", "pendant"):
                item.update(EquipSlot="Equip.Slot.Ring" if has(n, "ring") and not has(n, "arm ring") else "Equip.Slot.Neck", MaxStack=1, Weight=0.1)
        else:  # Trade Goods
            tags = []
            if any(has(n, w) for w in FOOD):
                tags = ["Item.Food"] + (["Item.Food.Meat"] if has(n, "ham", "bacon", "beef", "mutton", "pork") else [])
                item["SpoilHours"] = 24.0 * (60 if any(has(n, w) for w in LONG_KEEPING) else 7)
            elif has(n, "ingot", "iron", "tin", "copper", "lead", "bronze", "ore", "silver"):
                tags = ["Item.Material", "Item.Material.Metal"]
            elif has(n, "salt", "stone", "whetstone", "chalk", "lime"):
                tags = ["Item.Material", "Item.Material.Stone"]
            elif has(n, "timber", "plank", "log", "charcoal", "pitch", "tar"):
                tags = ["Item.Material", "Item.Material.Wood"]
            elif has(n, "pelt", "hide", "fur", "wool", "fleece", "leather", "horn", "wax", "tallow"):
                tags = ["Item.Material", "Item.Material.Animal"]
            elif has(n, "herb", "flax", "hemp", "madder", "woad", "dye"):
                tags = ["Item.Material", "Item.Material.Herb"]
            else:
                tags = ["Item.Material"]
            item.update(Tags=tags, MaxStack=20, Weight=3.0 if has(n, "bale", "bolt", "keg", "sack", "barrel", "cask") else 1.0)
        out.append(item)
    return out


# ---- Rumours and quest premises ----
def build_rumours():
    return [OrderedDict([("Id", i), ("Text", t), ("Factions", factions_mentioned(t))]) for i, t in dedupe_texts(read_csv("rumours.csv"))]


def quest_fit(text):
    t = text.lower()
    if re.search(r"\b(grain|starv|hungry|hunger|bread|food|flour|rye|seed corn)", t):
        return "Deliver", "Hunger"
    if re.search(r"\b(wolves|wolf|bandit|raider|thieves|river thieves|outlaw|beast|guard|watch kept|keep order)", t):
        return "Hunt", "Safety"
    if re.search(r"\b(stolen|robbed|beaten|killing|murder|dead at|arson|burned)", t):
        return "Hunt", "Grievance"
    return "None", "None"


def build_quests():
    out = []
    for i, t in dedupe_texts(read_csv("quests.csv")):
        kind, reason = quest_fit(t)
        out.append(OrderedDict([("Id", i), ("Text", t), ("FitsKind", kind), ("FitsReason", reason), ("Factions", factions_mentioned(t))]))
    return out


# ---- Lore ----
def build_lore_doc():
    rows = read_csv("lore.csv")
    lines = ["# Lore of the Sundered Reach", "",
             "Imported from the world content pack (Dec 17 2026), `Data/WorldPack/source/lore.csv`. Generated by "
             "`scripts/data/import_world_pack.py`; edit the CSV and re-run rather than editing this file.", ""]
    for r in rows:
        lines += ["## " + r["title"].strip(), "", r["text"].strip(), ""]
    return "\n".join(lines)


def write_json(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, ensure_ascii=False, indent=1)
        f.write("\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--sites", help="sundered_reach_sites.json to name (optional)")
    args = parser.parse_args()

    settlements = read_csv("settlements.csv")
    factions = [OrderedDict([("Id", v[0]), ("Name", v[1]), ("Adjective", v[2]), ("Capital", v[4]), ("PackName", k)])
                for k, v in FACTIONS.items()]
    regions = [OrderedDict([("Id", i), ("Name", n), ("Kind", k), ("Faction", "")]) for i, n, k in LAND_REGIONS]
    for s in settlements:
        rid = "Region_" + pascal(s["name"])
        if not any(r["Id"] == rid for r in regions):
            regions.append(OrderedDict([("Id", rid), ("Name", s["name"]), ("Kind", "settlement"), ("Faction", faction_id(s["faction"]))]))

    write_json(os.path.join(RUNTIME, "World.json"), OrderedDict(list(WORLD.items()) + [("Factions", factions), ("Regions", regions)]))
    write_json(os.path.join(RUNTIME, "Naming.json"), build_naming(settlements))
    write_json(os.path.join(RUNTIME, "Items.json"), build_items())
    write_json(os.path.join(RUNTIME, "Rumours.json"), build_rumours())
    write_json(os.path.join(RUNTIME, "QuestPremises.json"), build_quests())
    sites = build_sites(settlements, args.sites)
    if sites is not None:
        write_json(os.path.join(ROOT, "Data", "World", "site_names.json"), sites)
    with open(os.path.join(ROOT, "Docs", "Lore", "Lore.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write(build_lore_doc())
    print("World content written to", RUNTIME)


if __name__ == "__main__":
    main()
