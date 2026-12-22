"""Copy chosen assets from a source pack project's Content folder into this project's Content, at the SAME relative path,
together with everything they reference (found by the /Game/... package names inside each file). Same paths keep the
references intact. The copies are purchased content: never commit them (the repo is public).
  python scripts/tools/migrate_assets.py "<pack>/Content" Content <root> [<root> ...] [--dry]
A root is a path under the source Content, without extension, or a folder (all assets under it)."""
import os, re, shutil, sys

args = [a for a in sys.argv[1:] if a != "--dry"]
dry = "--dry" in sys.argv
src, dst, roots = args[0], args[1], args[2:]
REF = re.compile(rb"/Game/([A-Za-z0-9_\-/ ]+)")


def files_for(rel):
    out = [rel + e for e in (".uasset", ".umap") if os.path.isfile(os.path.join(src, rel + e))]
    return out


queue, seen, copy, missing = [], set(), [], set()
for r in roots:
    d = os.path.join(src, r)
    if os.path.isdir(d):
        for base, _, names in os.walk(d):
            queue += [os.path.relpath(os.path.join(base, n), src).replace("\\", "/").rsplit(".", 1)[0]
                      for n in names if n.endswith((".uasset", ".umap"))]
    elif files_for(r):
        queue.append(r)
    else:
        print("NO SUCH ROOT", r)
while queue:
    rel = queue.pop()
    if rel in seen:
        continue
    seen.add(rel)
    found = files_for(rel)
    if not found:
        missing.add(rel)
        continue
    for f in found + [rel + e for e in (".uexp", ".ubulk") if os.path.isfile(os.path.join(src, rel + e))]:
        copy.append(f)
    for f in found:
        with open(os.path.join(src, f), "rb") as h:
            for m in REF.finditer(h.read()):
                ref = m.group(1).decode().rstrip("/ ")
                if ref not in seen:
                    queue.append(ref)
size = sum(os.path.getsize(os.path.join(src, f)) for f in copy)
new = 0
for f in copy:
    t = os.path.join(dst, f)
    if not os.path.exists(t):
        new += 1
        if not dry:
            os.makedirs(os.path.dirname(t), exist_ok=True)
            shutil.copy2(os.path.join(src, f), t)
print("%d files, %.0f MB, %d new%s; %d referenced paths not found" % (len(copy), size / 1e6, new, " (dry run)" if dry else "", len(missing)))
