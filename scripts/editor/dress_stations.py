"""Brings DarkAge's crafting stations to life with effects and sounds from the packs on THIS machine: flames and embers
in the forge and hearth, chimney smoke, a crackle loop, an anvil ringing now and then, flies over the tannery. Nothing
from a pack is copied, moved or committed; only the chosen asset paths go into Config/DefaultGame.ini.

The flickering forge and hearth lights need no asset and already ship in code (Project Settings > Game > DarkAge
Living Stations). This script adds the rest, and finds the station material's glow parameter so it breathes with the
light. Looks and sound only (UDAStationLifeSubsystem): nothing about crafting, prompts or the server changes.

Run it in the editor's Output Log (Python):
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_stations.py" scan
      Ranks every Niagara system, particle system and sound under /Game for each station and writes
        Saved/DarkAgeArt/station_life_review.json   (edit "chosen" to pick another, "" to leave a part out)
        Saved/DarkAgeArt/station_life_review.md
      Changes nothing. Run dress_placeholders.py scan first if you can: the glow is looked up on the station mesh it picked.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_stations.py" apply
      Writes the stations (lights, effects, sounds, glow) to Config/DefaultGame.ini. Play in editor to see and hear them.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_stations.py" reset
      Puts the shipped defaults back (the two lights, no assets).
Words, anchors and timings live in Data/Art/station_life.json. Guide: Docs/TDD/24-Living-Stations.md.
Without Unreal:  python dress_stations.py selftest
"""
import os, sys

try:
    _HERE = os.path.dirname(os.path.abspath(__file__))
except NameError:                  # some editor versions run the file without __file__
    import unreal as _u
    _HERE = _u.Paths.convert_relative_path_to_full(_u.Paths.project_dir()).rstrip("/") + "/scripts/editor"
if _HERE not in sys.path:
    sys.path.insert(0, _HERE)
import da_art_common as art        # noqa: E402

unreal = art.unreal
MODE = "scan"
SLOTS_FILE = art.ROOT + "/Data/Art/station_life.json"
REVIEW_JSON = art.OUT_DIR + "/station_life_review.json"
REVIEW_MD = art.OUT_DIR + "/station_life_review.md"
ANCHORS = ("Origin", "Floor", "Middle", "Top")
TAG = "stations"


# ---------------------------------------------------------------- plain Python

def review_slot(slot, search, effects, sounds):
    """One slot of the review: the light as configured, and the best effect and sound for each role."""
    min_score = float(search.get("min_score", 10))
    effect_search = dict(search, avoid_words=list(search.get("avoid_words", [])) + list(search.get("effect_avoid_words", [])))
    sound_search = dict(search, avoid_words=list(search.get("avoid_words", [])) + list(search.get("sound_avoid_words", [])))
    out = {"slot": slot["slot"], "class": slot["class"], "match_property": slot.get("match_property", ""),
           "match_value": slot.get("match_value", ""), "light": slot.get("light", {"enabled": False}), "effects": [], "sounds": []}
    for e in slot.get("effects", []):
        cands = art.rank(effects, effect_search, e["words"], e.get("avoid", []))
        out["effects"].append({"role": e["role"], "chosen": art.choose(cands, min_score), "anchor": e.get("anchor", "Middle"),
                               "offset": e.get("offset", [0, 0, 0]), "scale": e.get("scale", 1.0), "candidates": cands})
    for s in slot.get("sounds", []):
        cands = art.rank(sounds, sound_search, s["words"], s.get("avoid", []), bonus_words=s.get("bonus", []))
        out["sounds"].append({"role": s["role"], "chosen": art.choose(cands, min_score), "volume": s.get("volume", 1.0),
                              "falloff_cm": s.get("falloff_cm", 1500), "every": s.get("every", [0, 0]), "anchor": s.get("anchor", "Middle"),
                              "offset": s.get("offset", [0, 0, 0]), "candidates": cands})
    out["glow"] = {"parameter": "", "strength": 1.0, "found_on": ""}
    return out


def review_md(review):
    lines = ["# Living stations review", "", "Edit `chosen` in station_life_review.json (\"\" leaves a part out), then run the script with `apply`.", ""]
    for r in review["slots"]:
        light = r["light"]
        lines += ["## %s" % r["slot"], "",
                  "- Light: %s" % ("%s cd, radius %s cm, flicker %s" % (light.get("intensity"), light.get("attenuation_radius"), light.get("flicker"))
                                   if light.get("enabled") else "none"),
                  "- Glow: %s" % ("`%s` x %s on %s" % (r["glow"]["parameter"], r["glow"]["strength"], art.short(r["glow"]["found_on"]))
                                  if r["glow"]["parameter"] else "none found (needs a scalar parameter like EmissiveStrength on the station mesh)")]
        for kind in ("effects", "sounds"):
            for part in r[kind]:
                nxt = ", ".join(art.short(c["path"]) for c in part["candidates"] if c["path"] != part["chosen"])[:140]
                top = next((c["score"] for c in part["candidates"] if c["path"] == part["chosen"]), "")
                when = ""
                if kind == "sounds":
                    when = " (loop)" if not any(part["every"]) else " (every %s to %s s)" % tuple(part["every"])
                lines.append("- %s %s%s: **%s** %s; next best: %s" % (kind[:-1].capitalize(), part["role"], when,
                                                                       art.short(part["chosen"]), top, nxt or "none"))
        lines.append("")
    if review.get("notes"):
        lines += ["## Notes", ""] + ["- " + n for n in review["notes"]]
    return "\n".join(lines) + "\n"


def selftest():
    cfg = art.load_json(SLOTS_FILE)
    search = cfg["search"]
    for s in cfg["slots"]:
        assert s["class"].startswith("/Script/") and s.get("match_value"), s["slot"]
        for part in s.get("effects", []) + s.get("sounds", []):
            assert part.get("anchor", "Middle") in ANCHORS, (s["slot"], part)
        for part in s.get("sounds", []):
            assert len(part.get("every", [0, 0])) == 2
    effects = [("/Game/ResourcePack/FX/NS_Campfire_Loop.NS_Campfire_Loop", None),
               ("/Game/MagicPack/FX/NS_Fire_Explosion.NS_Fire_Explosion", None),
               ("/Game/DarkMedieval/FX/P_Smoke_Chimney.P_Smoke_Chimney", None),
               ("/Game/DarkMedieval/FX/NS_Torch_Fire.NS_Torch_Fire", None)]
    sounds = [("/Game/ResourcePack/Audio/SC_Anvil_Hit_03.SC_Anvil_Hit_03", None),
              ("/Game/ResourcePack/Audio/SW_Fire_Crackle_Loop.SW_Fire_Crackle_Loop", None),
              ("/Game/ResourcePack/Audio/SW_Fire_Crackle_01.SW_Fire_Crackle_01", None),
              ("/Game/Footsteps/SC_Footstep_Stone.SC_Footstep_Stone", None)]
    hearth = review_slot(next(s for s in cfg["slots"] if s["slot"] == "Hearth"), search, effects, sounds)
    fire = next(e for e in hearth["effects"] if e["role"] == "fire")
    assert art.short(fire["chosen"]) == "NS_Campfire_Loop", fire
    assert all("Explosion" not in c["path"] or c["score"] < fire["candidates"][0]["score"] for c in fire["candidates"])
    smoke = next(e for e in hearth["effects"] if e["role"] == "smoke")
    assert art.short(smoke["chosen"]) == "P_Smoke_Chimney", smoke
    loop = next(s for s in hearth["sounds"] if s["role"] == "loop")
    assert art.short(loop["chosen"]) == "SW_Fire_Crackle_Loop", loop          # 'loop' in the name wins the tie
    forge = review_slot(next(s for s in cfg["slots"] if s["slot"] == "Forge"), search, effects, sounds)
    anvil = next(s for s in forge["sounds"] if s["role"] == "accent")
    assert art.short(anvil["chosen"]) == "SC_Anvil_Hit_03", anvil
    workbench = review_slot(next(s for s in cfg["slots"] if s["slot"] == "Workbench"), search, effects, sounds)
    assert all(not s["chosen"] for s in workbench["sounds"]), workbench        # nothing fits: left out, not guessed
    text = review_md({"slots": [hearth, forge, workbench]})
    assert "NS_Campfire_Loop" in text and "## Workbench" in text
    print("selftest ok")


# ---------------------------------------------------------------- Unreal

def glow_for(slot_name, words):
    """A scalar parameter with a glow word on the station mesh dress_placeholders.py picked, and its current value."""
    mesh = art.load(art.placeholder_pick(slot_name), unreal.StaticMesh)
    if mesh is None:
        return "", 1.0, ""
    mel = unreal.MaterialEditingLibrary
    for sm in mesh.get_editor_property("static_materials"):
        material = sm.get_editor_property("material_interface")
        if material is None:
            continue
        try:
            names = [str(n) for n in mel.get_scalar_parameter_names(material)]
        except Exception:
            continue
        for name in names:
            if any(w in name.lower() for w in words):
                try:
                    if isinstance(material, unreal.MaterialInstance):
                        value = mel.get_material_instance_scalar_parameter_value(material, name)
                    else:
                        value = mel.get_material_default_scalar_parameter_value(material, name)
                except Exception:
                    value = 1.0
                return name, float(value) if value else 1.0, material.get_path_name()
    return "", 1.0, ""


def scan():
    cfg = art.load_json(SLOTS_FILE)
    search = cfg["search"]
    effects = art.list_assets(search["effect_classes"], search["roots"], search["skip_roots"])
    sounds = art.list_assets(search["sound_classes"], search["roots"], search["skip_roots"])
    art.log(TAG, "%d effect(s) and %d sound(s) to choose from" % (len(effects), len(sounds)))
    review = {"about": "Edit 'chosen' (an asset path, or \"\" to leave a part out), anchors, offsets, scale, volume and every, then run apply.",
              "slots": [], "notes": []}
    if not effects:
        review["notes"].append("No Niagara or particle systems found under /Game: stations get lights and sound only.")
    if not os.path.exists(art.PLACEHOLDER_REVIEW):
        review["notes"].append("dress_placeholders.py has not been scanned here, so no glow parameter was looked for.")
    for slot in cfg["slots"]:
        r = review_slot(slot, search, effects, sounds)
        if slot.get("glow_words"):
            name, strength, found_on = glow_for(slot["slot"], slot["glow_words"])
            r["glow"] = {"parameter": name, "strength": strength, "found_on": found_on}
        if not art.class_named(slot["class"]):
            review["notes"].append("%s: class %s is not built here; it will be skipped on apply." % (slot["slot"], slot["class"]))
        review["slots"].append(r)
    art.save_json(REVIEW_JSON, review)
    art.save_text(REVIEW_MD, review_md(review))
    picked = sum(1 for r in review["slots"] for p in r["effects"] + r["sounds"] if p["chosen"])
    art.log(TAG, "review written: %s (%d effect or sound pick(s))" % (REVIEW_MD, picked))


def anchor_enum(name):
    return getattr(unreal.DAStationAnchor, (name or "Middle").upper(), unreal.DAStationAnchor.MIDDLE)


def vector(v, default=(0.0, 0.0, 0.0)):
    v = v if v is not None else default
    if isinstance(v, (int, float)):
        return unreal.Vector(float(v), float(v), float(v))
    return unreal.Vector(float(v[0]), float(v[1]), float(v[2]))


def make_light(cfg_light):
    light = unreal.DAStationLight()
    light.set_editor_property("enabled", bool(cfg_light.get("enabled", False)))
    if not cfg_light.get("enabled"):
        return light
    c = cfg_light.get("color", [1.0, 0.5, 0.2])
    light.set_editor_property("color", unreal.LinearColor(float(c[0]), float(c[1]), float(c[2]), 1.0))
    light.set_editor_property("intensity", float(cfg_light.get("intensity", 40)))
    light.set_editor_property("attenuation_radius", float(cfg_light.get("attenuation_radius", 900)))
    light.set_editor_property("source_radius", float(cfg_light.get("source_radius", 20)))
    light.set_editor_property("flicker", float(cfg_light.get("flicker", 0.3)))
    light.set_editor_property("flicker_speed", float(cfg_light.get("flicker_speed", 6)))
    light.set_editor_property("anchor", anchor_enum(cfg_light.get("anchor")))
    light.set_editor_property("offset", vector(cfg_light.get("offset")))
    return light


def make_row(r):
    row = unreal.DAStationLife()
    row.set_editor_property("slot", r["slot"])
    row.set_editor_property("actor_class", unreal.load_class(None, r["class"]))
    row.set_editor_property("match_property", r["match_property"] or "None")
    row.set_editor_property("match_value", r["match_value"] or "")
    row.set_editor_property("light", make_light(r["light"]))
    effects, sounds = [], []
    for e in r["effects"]:
        asset = art.load(e["chosen"])
        if asset is None:
            continue
        fx = unreal.DAStationEffect()
        fx.set_editor_property("role", e["role"])
        fx.set_editor_property("effect", asset)
        fx.set_editor_property("anchor", anchor_enum(e.get("anchor")))
        fx.set_editor_property("offset", vector(e.get("offset")))
        fx.set_editor_property("scale", vector(e.get("scale", 1.0), (1.0, 1.0, 1.0)))
        effects.append(fx)
    for s in r["sounds"]:
        asset = art.load(s["chosen"], unreal.SoundBase)
        if asset is None:
            continue
        snd = unreal.DAStationSound()
        snd.set_editor_property("role", s["role"])
        snd.set_editor_property("sound", asset)
        snd.set_editor_property("volume", float(s.get("volume", 1.0)))
        snd.set_editor_property("falloff_distance", float(s.get("falloff_cm", 1500)))
        every = s.get("every", [0, 0])
        snd.set_editor_property("every_seconds", unreal.Vector2D(float(every[0]), float(every[1])))
        snd.set_editor_property("anchor", anchor_enum(s.get("anchor")))
        snd.set_editor_property("offset", vector(s.get("offset")))
        sounds.append(snd)
    row.set_editor_property("effects", effects)
    row.set_editor_property("sounds", sounds)
    if r["glow"]["parameter"]:
        glow = unreal.DAStationGlow()
        glow.set_editor_property("parameter", r["glow"]["parameter"])
        glow.set_editor_property("strength", float(r["glow"]["strength"]))
        row.set_editor_property("glow", glow)
    parts = len(effects) + len(sounds) + (1 if r["light"].get("enabled") else 0) + (1 if r["glow"]["parameter"] else 0)
    return row, parts


def write_rows(rows, what):
    cdo = unreal.get_default_object(unreal.DAStationLifeSettings)
    cdo.set_editor_property("stations", rows)
    ok = art.save_settings(cdo)
    art.log(TAG, "%s written to DefaultGame.ini%s" % (what, "" if ok else " -- FAILED, is DefaultGame.ini read-only?"))


def apply():
    if not os.path.exists(REVIEW_JSON):
        art.warn(TAG, "no review yet: run the script with scan first")
        return
    review = art.load_json(REVIEW_JSON)
    rows, total = [], 0
    for r in review["slots"]:
        if not art.class_named(r["class"]):
            art.log(TAG, "%s left out (class not built here)" % r["slot"])
            continue
        row, parts = make_row(r)
        if parts:
            rows.append(row)
            total += parts
    write_rows(rows, "%d station kind(s), %d part(s)" % (len(rows), total))
    art.log(TAG, "done. Play in editor and stand by a forge; Project Settings > Game > DarkAge Living Stations lists them.")


def reset():
    write_rows(unreal.DAStationLifeSettings.make_default_stations(), "shipped defaults")


def main():
    mode = sys.argv[1].lower() if len(sys.argv) > 1 else MODE
    if mode == "selftest" or unreal is None:
        selftest()
    elif mode == "scan":
        scan()
    elif mode == "apply":
        apply()
    elif mode == "reset":
        reset()
    else:
        art.warn(TAG, "unknown mode %r: use scan, apply or reset" % mode)


main()
