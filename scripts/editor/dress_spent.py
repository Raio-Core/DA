"""Spent looks for DarkAge's gather nodes and treasure: a stump where a tree was felled, rubble where a rock or vein was
worked out, stubble where herbs were picked, an open chest, a dug hole where a bell came up. Picks meshes (and a one-shot
effect and sound for the moment it happens) from the packs on THIS machine, or builds simple meshes of its own in
Content/DarkAge/Art/Meshes when no pack has one. Nothing from a pack is copied, moved or committed.

The rows ship in code already, pointing at the made meshes, so after `make` everything works without any pack. Looks
only (UDASpentArtSubsystem): the actor's collision, prompt and the server are unchanged.

Run it in the editor's Output Log (Python):
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_spent.py" make
      Builds the six made meshes (SM_DA_Stump, _Rubble, _SpentVein, _Stubble, _ChestOpen, _DugHole). Enough on its own.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_spent.py" scan
      Ranks pack meshes, effects and sounds for each spent look and writes
        Saved/DarkAgeArt/spent_art_review.json   (edit "chosen" to pick another; a made mesh path is fine)
        Saved/DarkAgeArt/spent_art_review.md
      Changes nothing.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_spent.py" apply
      Builds any made meshes the review uses, then writes the rows to Config/DefaultGame.ini.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_spent.py" reset
      Puts the shipped rows back (made meshes, no effects or sounds).
Words and fits live in Data/Art/spent_art.json. Guide: Docs/TDD/25-Spent-State-Art.md.
Without Unreal:  python dress_spent.py selftest   (checks the made meshes and writes .obj previews)
"""
import math, os, sys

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
REBUILD_MADE_MESHES = False        # True rebuilds SM_DA_* spent meshes that already exist
SLOTS_FILE = art.ROOT + "/Data/Art/spent_art.json"
REVIEW_JSON = art.OUT_DIR + "/spent_art_review.json"
REVIEW_MD = art.OUT_DIR + "/spent_art_review.md"
FITS = ("None", "Footprint", "Height", "Stretch")
TAG = "spent"


# ---------------------------------------------------------------- plain Python: the made meshes

def _jitter(seed, i, spread):
    return spread * math.sin(seed * 12.9898 + i * 78.233) * 0.5


def made_stump():
    """A sawn stump 56 cm across and about 45 cm tall, rough top, with three root flares."""
    faces = art.cylinder(28.0, 0.0, 45.0, sides=12, wobble=7.0, seed=3, top_tilt=6.0)
    for i, yaw in enumerate((20.0, 140.0, 260.0)):
        root = art.box((0.0, -7.0, 0.0), (34.0, 7.0, 12.0 + 3 * i))
        faces += art.transform(root, yaw=yaw, pitch_about_x=0.0, move=(0.0, 0.0, 0.0))
    return faces


def made_rubble(seed=1, chunks=8, base=False):
    """Low broken stone about 1 m across and at most 35 cm tall; base adds a flat bed of rock (a worked-out vein)."""
    faces = []
    if base:
        faces += art.box((-45.0, -40.0, 0.0), (45.0, 40.0, 16.0))
    for i in range(chunks):
        a = 2 * math.pi * i / chunks + _jitter(seed, i, 0.6)
        r = 18.0 + 22.0 * (0.5 + _jitter(seed, i + 7, 1.0))
        size = 10.0 + 9.0 * (0.5 + _jitter(seed, i + 13, 1.0))
        cx, cy = r * math.cos(a), r * math.sin(a)
        lift = 16.0 if base else 0.0
        chunk = art.box((-size, -size * 0.8, 0.0), (size, size * 0.8, size * 1.1))
        faces += art.transform(chunk, yaw=math.degrees(a) + 25 * i, pitch_about_x=12.0 * _jitter(seed, i + 3, 2.0),
                               move=(cx, cy, lift))
    return faces


def made_stubble():
    """Picked-over ground: a low soil disc with short cut stems, 70 cm across."""
    faces = art.cylinder(35.0, 0.0, 3.0, sides=10)
    for i in range(14):
        a = 2 * math.pi * i / 14 + _jitter(5, i, 0.8)
        r = 6.0 + 24.0 * (0.5 + _jitter(5, i + 9, 1.0))
        h = 8.0 + 7.0 * (0.5 + _jitter(5, i + 4, 1.0))
        stem = art.box((-1.5, -1.5, 0.0), (1.5, 1.5, h))
        faces += art.transform(stem, yaw=i * 37.0, pitch_about_x=10.0 * _jitter(5, i + 2, 2.0), move=(r * math.cos(a), r * math.sin(a), 2.0))
    return faces


def made_chest_open():
    """A chest 100 x 60 x 40 cm, hollow with 4 cm walls, lid thrown back on its hinge (about 110 degrees)."""
    t = 4.0
    faces = art.box((-50, -30, 0), (50, 30, t))                           # floor
    faces += art.box((-50, -30, 0), (50, -30 + t, 40))                    # front
    faces += art.box((-50, 30 - t, 0), (50, 30, 40))                      # back
    faces += art.box((-50, -30 + t, 0), (-50 + t, 30 - t, 40))            # left
    faces += art.box((50 - t, -30 + t, 0), (50, 30 - t, 40))              # right
    lid = art.box((-50, -30, 40), (50, 30, 48))
    faces += art.transform(lid, pitch_about_x=-110.0, pivot=(0.0, 30.0, 40.0))
    return faces


def made_dug_hole():
    """A ring of turned earth about 1 m across round a dark sunken middle."""
    faces = art.cylinder(30.0, -3.0, 0.5, sides=12)
    for i in range(12):
        a = 2 * math.pi * i / 12
        clod = art.box((-12.0, -8.0, 0.0), (12.0, 8.0, 10.0 + 6.0 * (0.5 + _jitter(9, i, 1.0))))
        faces += art.transform(clod, yaw=math.degrees(a) + 90.0, move=(42.0 * math.cos(a), 42.0 * math.sin(a), 0.0))
    return faces


MADE = {
    "Stump": made_stump,
    "Rubble": lambda: made_rubble(seed=1),
    "SpentVein": lambda: made_rubble(seed=4, chunks=6, base=True),
    "Stubble": made_stubble,
    "ChestOpen": made_chest_open,
    "DugHole": made_dug_hole,
}


def made_path(cfg, name):
    return "%s/SM_DA_%s.SM_DA_%s" % (cfg["made_meshes"]["folder"], name, name)


def is_spent(test, text, numeric, number, spent_value):
    """Same rule as FDASpentArtRules::IsSpent, for the review and the selftest."""
    if test == "AtMostZero":
        if numeric:
            return number <= 0
        try:
            return float(str(text).strip()) <= 0
        except ValueError:
            return False
    name = str(text).strip().rsplit(":", 1)[-1]
    return any(name.lower() == w.strip().lower() for w in spent_value.split("|") if w.strip())


def review_slot(slot, cfg, meshes, effects, sounds):
    search = cfg["search"]
    min_score = float(search.get("min_score", 10))
    effect_search = dict(search, avoid_words=list(search.get("avoid_words", [])) + list(search.get("effect_avoid_words", [])))
    sound_search = dict(search, avoid_words=list(search.get("avoid_words", [])) + list(search.get("sound_avoid_words", [])))
    cands = art.rank(meshes, search, slot["words"], slot.get("avoid", []), slot.get("size_cm"))
    pick = art.choose(cands, min_score)
    fx = art.rank(effects, effect_search, slot.get("effect_words", [])) if slot.get("effect_words") else []
    snd = art.rank(sounds, sound_search, slot.get("sound_words", [])) if slot.get("sound_words") else []
    return {"slot": slot["slot"], "class": slot["class"], "match_property": slot.get("match_property", ""), "match_value": slot.get("match_value", ""),
            "state_property": slot["state_property"], "test": slot["test"], "spent_value": slot.get("spent_value", ""),
            "blueprint_event": slot.get("blueprint_event", ""),
            "chosen": pick or made_path(cfg, slot["made_mesh"]), "from_pack": bool(pick),
            # A pack pick of a stump or chest is real size; made rubble is fitted to the footprint it replaces.
            "fit": slot.get("fit", "None") if not pick or slot.get("fit") == "None" else slot.get("fit"),
            "scale": slot.get("scale", 1.0), "yaw": 0.0, "candidates": cands,
            "effect": art.choose(fx, min_score), "effect_candidates": fx, "sound": art.choose(snd, min_score), "sound_candidates": snd}


def review_md(review):
    lines = ["# Spent art review", "", "Edit `chosen`, `effect`, `sound`, `fit`, `scale` or `yaw` in spent_art_review.json, then run the script with `apply`.", "",
             "| Look | Mesh | From | Moment effect | Moment sound | Next best meshes |", "| --- | --- | --- | --- | --- | --- |"]
    for r in review["slots"]:
        nxt = ", ".join(art.short(c["path"]) for c in r["candidates"] if c["path"] != r["chosen"])[:110]
        lines.append("| %s | %s | %s | %s | %s | %s |" % (r["slot"], art.short(r["chosen"]), "pack" if r["from_pack"] else "made",
                                                         art.short(r["effect"]) if r["effect"] else "-", art.short(r["sound"]) if r["sound"] else "-", nxt or "-"))
    if review.get("notes"):
        lines += ["", "## Notes", ""] + ["- " + n for n in review["notes"]]
    return "\n".join(lines) + "\n"


def selftest():
    cfg = art.load_json(SLOTS_FILE)
    for s in cfg["slots"]:
        assert s["made_mesh"] in MADE and s["made_mesh"] in cfg["made_meshes"], s["slot"]
        assert s.get("fit", "None") in FITS and s["test"] in ("AtMostZero", "TextMatches"), s["slot"]
    expect = {"Stump": ((-35, -35, 0), (40, 40, 60)), "Rubble": ((-70, -70, -15), (70, 70, 40)), "SpentVein": ((-70, -70, -5), (70, 70, 55)),
              "Stubble": ((-40, -40, 0), (40, 40, 20)), "ChestOpen": ((-51, -31, 0), (51, 60, 100)), "DugHole": ((-60, -60, -4), (60, 60, 20))}
    out = os.path.join(art.OUT_DIR, "obj")
    for name, build in MADE.items():
        faces = build()
        lo, hi = art.bounds(faces)
        want_lo, want_hi = expect[name]
        assert all(lo[i] >= want_lo[i] and hi[i] <= want_hi[i] for i in range(3)), (name, lo, hi)
        assert lo[2] >= -5, (name, "sits on the ground")
        print("%-10s %3d faces, box %s to %s" % (name, len(faces), tuple(round(v, 1) for v in lo), tuple(round(v, 1) for v in hi)))
        art.write_obj(os.path.join(out, "SM_DA_%s.obj" % name), faces)
    assert is_spent("AtMostZero", "0", True, 0, "") and not is_spent("AtMostZero", "2", True, 2, "")
    assert is_spent("TextMatches", "EDATreasureState::Empty", False, 0, "Open|Empty") and not is_spent("TextMatches", "Opened", False, 0, "Open")
    meshes = [("/Game/ResourcePack/Meshes/SM_Tree_Stump_01.SM_Tree_Stump_01", (70.0, 70.0, 50.0)),
              ("/Game/ResourcePack/Meshes/SM_Stump_Chair.SM_Stump_Chair", (60.0, 60.0, 45.0)),
              ("/Game/ResourcePack/Meshes/SM_Chest_Closed.SM_Chest_Closed", None)]
    slots = {s["slot"]: s for s in cfg["slots"]}
    tree = review_slot(slots["SpentTree"], cfg, meshes, [], [])
    assert art.short(tree["chosen"]) == "SM_Tree_Stump_01" and tree["from_pack"], tree
    chest = review_slot(slots["OpenBarrowChest"], cfg, meshes, [], [])
    assert chest["chosen"].endswith("SM_DA_ChestOpen.SM_DA_ChestOpen") and not chest["from_pack"], chest   # a closed chest is not an open one
    assert "SM_Tree_Stump_01" in review_md({"slots": [tree, chest]})
    print("selftest ok; previews in", os.path.normpath(out))


# ---------------------------------------------------------------- Unreal

def make_meshes(cfg, only=None):
    folder = cfg["made_meshes"]["folder"]
    made = 0
    for name, build in MADE.items():
        if only is not None and name not in only:
            continue
        if art.make_mesh("%s/SM_DA_%s" % (folder, name), build(), cfg["made_meshes"][name]["material_words"], REBUILD_MADE_MESHES, TAG):
            made += 1
    art.log(TAG, "%d made mesh(es) ready in %s" % (made, folder))


def scan():
    cfg = art.load_json(SLOTS_FILE)
    search = cfg["search"]
    meshes = art.list_assets(search["mesh_classes"], search["roots"], search["skip_roots"], with_size=True)
    effects = art.list_assets(search["effect_classes"], search["roots"], search["skip_roots"])
    sounds = art.list_assets(search["sound_classes"], search["roots"], search["skip_roots"])
    art.log(TAG, "%d mesh(es), %d effect(s), %d sound(s) to choose from" % (len(meshes), len(effects), len(sounds)))
    review = {"about": "Edit 'chosen' (a mesh path; the made SM_DA_ meshes are fine), 'effect' and 'sound' (\"\" for none), 'fit', 'scale' and 'yaw', then run apply.",
              "slots": [review_slot(s, cfg, meshes, effects, sounds) for s in cfg["slots"]], "notes": []}
    for r in review["slots"]:
        if not art.class_named(r["class"]):
            review["notes"].append("%s: class %s is not built here; it will be skipped on apply." % (r["slot"], r["class"]))
    art.save_json(REVIEW_JSON, review)
    art.save_text(REVIEW_MD, review_md(review))
    art.log(TAG, "review written: %s (%d of %d looks from a pack)" % (REVIEW_MD, sum(1 for r in review["slots"] if r["from_pack"]), len(review["slots"])))


def fit_enum(name):
    return getattr(unreal.DAPlaceholderFit, (name or "None").upper(), unreal.DAPlaceholderFit.NONE)


def test_enum(name):
    return unreal.DASpentTest.TEXT_MATCHES if name == "TextMatches" else unreal.DASpentTest.AT_MOST_ZERO


def make_row(r):
    mesh = art.load(r["chosen"], unreal.StaticMesh)
    if mesh is None:
        art.warn(TAG, "%s left out: %s is not a static mesh here" % (r["slot"], r["chosen"]))
        return None
    row = unreal.DASpentArt()
    row.set_editor_property("slot", r["slot"])
    row.set_editor_property("actor_class", unreal.load_class(None, r["class"]))
    row.set_editor_property("match_property", r["match_property"] or "None")
    row.set_editor_property("match_value", r["match_value"] or "")
    row.set_editor_property("state_property", r["state_property"])
    row.set_editor_property("test", test_enum(r["test"]))
    row.set_editor_property("spent_value", r["spent_value"] or "")
    row.set_editor_property("blueprint_event", r["blueprint_event"] or "None")
    row.set_editor_property("mesh", mesh)
    row.set_editor_property("fit", fit_enum(r["fit"]))
    k = float(r.get("scale", 1.0))
    row.set_editor_property("scale", unreal.Vector(k, k, k))
    row.set_editor_property("rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=float(r.get("yaw", 0.0))))
    effect = art.load(r.get("effect", ""))
    if effect is not None:
        row.set_editor_property("spent_effect", effect)
    sound = art.load(r.get("sound", ""), unreal.SoundBase)
    if sound is not None:
        row.set_editor_property("spent_sound", sound)
    return row


def write_rows(rows, what):
    cdo = unreal.get_default_object(unreal.DASpentArtSettings)
    cdo.set_editor_property("rows", rows)
    ok = art.save_settings(cdo)
    art.log(TAG, "%s written to DefaultGame.ini%s" % (what, "" if ok else " -- FAILED, is DefaultGame.ini read-only?"))


def apply():
    cfg = art.load_json(SLOTS_FILE)
    if not os.path.exists(REVIEW_JSON):
        art.warn(TAG, "no review yet: run the script with scan first (or just make, which is enough on its own)")
        return
    review = art.load_json(REVIEW_JSON)
    folder = cfg["made_meshes"]["folder"] + "/SM_DA_"
    wanted = set(r["chosen"].split(folder, 1)[1].split(".")[0] for r in review["slots"] if folder in r["chosen"])
    if wanted:
        make_meshes(cfg, wanted)
    rows = []
    for r in review["slots"]:
        if not art.class_named(r["class"]):
            art.log(TAG, "%s left out (class not built here)" % r["slot"])
            continue
        row = make_row(r)
        if row is not None:
            rows.append(row)
    write_rows(rows, "%d spent look(s)" % len(rows))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    art.log(TAG, "done. Play in editor and fell a tree; Project Settings > Game > DarkAge Spent Art lists the rows.")


def reset():
    write_rows(unreal.DASpentArtSettings.make_default_rows(), "shipped rows")


def main():
    mode = sys.argv[1].lower() if len(sys.argv) > 1 else MODE
    if mode == "selftest" or unreal is None:
        selftest()
    elif mode == "make":
        make_meshes(art.load_json(SLOTS_FILE))
    elif mode == "scan":
        scan()
    elif mode == "apply":
        apply()
    elif mode == "reset":
        reset()
    else:
        art.warn(TAG, "unknown mode %r: use make, scan, apply or reset" % mode)


main()
