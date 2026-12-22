"""Shapes the starting town's valley, river and overlook into the terrain file, and puts the town into the site plan.
Plain Python, no editor needed. Run from the repository, after shape_world.py (and after any other terrain change):
  python scripts/editor/stamp_start_town.py
Changes Saved/Terrain/sundered_reach.r16 inside the circles of start_town_layout.ZONES only. The file as it was is kept as
sundered_reach_before_town.r16, so running this again starts from the untouched ground; if something else has rewritten the
terrain since, that new file becomes the untouched ground. Then run build_start_town.py in the editor.
"""
import hashlib, json, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import start_town_layout as town

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TERRAIN = os.path.join(ROOT, "Saved", "Terrain")
R16, BEFORE = os.path.join(TERRAIN, "sundered_reach.r16"), os.path.join(TERRAIN, "sundered_reach_before_town.r16")
MARK = os.path.join(TERRAIN, "start_town_stamp.txt")            # hash of the last file this script wrote
DATA = os.path.join(ROOT, "Data", "World")


def digest(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def main():
    if not os.path.exists(R16):
        sys.exit("Missing %s: run python scripts/editor/shape_world.py first." % R16)
    ours = os.path.exists(MARK) and os.path.exists(BEFORE) and open(MARK).read().strip() == digest(R16)
    raw = town.load_raw(BEFORE if ours else R16)
    if not ours:
        with open(BEFORE, "wb") as f:
            raw.tofile(f)
    stamped = town.Terrain(raw).stamp()
    with open(R16, "wb") as f:
        stamped.tofile(f)
    with open(MARK, "w") as f:
        f.write(digest(R16))
    print("terrain: changed %d of %d heights" % (sum(a != b for a, b in zip(raw, stamped)), len(raw)))
    for name, change in (("sundered_reach_sites.json", town.add_to_plan), ("site_names.json", town.add_name)):
        path = os.path.join(DATA, name)
        with open(path, encoding="utf-8") as f:
            text = f.read()
        new = json.dumps(change(json.loads(text)), indent=1, ensure_ascii=False)
        new = re.sub(r"\[\s+(-?\d+),\s+(-?\d+)\s+\]", r"[\1, \2]", new)              # one road point per line, as shape_world.py writes them
        if new.strip() != text.strip():
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(new + ("\n" if text.endswith("\n") else ""))
            print("wrote", path)


if __name__ == "__main__":
    main()
