"""Builds the GitHub wiki from the documents in this repository.

Usage: python scripts/build_wiki.py <output folder>

Docs/Wiki is copied as it is. Every other document (design, technical,
decisions, lore, guides and the root .md files) becomes a page of its own, with
links rewritten so they work inside the wiki. Python standard library only.
"""
import collections
import re
import shutil
import sys
from pathlib import Path
from posixpath import dirname, join, normpath

ROOT = Path(__file__).resolve().parent.parent
REPO = "https://github.com/Raio-Core/DA"
RAW = "https://raw.githubusercontent.com/Raio-Core/DA/master"
MAX_PAGE = 200_000  # Bytes. GitHub does not render very large pages.

# Section title, what it holds, page-name prefix, files.
SECTIONS = [
    ("Guides", "Building, hosting and working on the interface.", "Guide-",
     ["Docs/Compiling-on-Windows.md", "Docs/Dedicated-Server.md", "Docs/Minimap.md",
      "Docs/UI-Screens.md", "Docs/UI-Build-Checklist.md", "Docs/UI-Asset-Wishlist.md"]),
    ("Game design (GDD)", "Early design documents. Some predate the current design; "
     "[Vision and Design Pillars](Vision-and-Design-Pillars) says which.", "GDD-", ["Docs/GDD/*.md"]),
    ("Technical design (TDD)", "How each system was planned and why it works the way it does.", "TDD-", ["Docs/TDD/*.md"]),
    ("Architecture decisions (ADR)", "The main technical choices and the reasons behind them.", "ADR-", ["Docs/ADR/*.md"]),
    ("Lore", "The peoples, places and names of the Sundered Reach.", "Lore-", ["Docs/Lore/*.md"]),
    ("Project files", "Rules for contributors, security reports and the full change list.", "Project-",
     ["CONTRIBUTING.md", "SECURITY.md", "CHANGELOG.md"]),
]
SPECIAL = {"Docs/Lore/Lore.md": "Lore-of-the-Sundered-Reach", "Docs/Lore/WorldPack.md": "Lore-World-Pack",
           "Docs/ADR/Index.md": "ADR-Index", "CHANGELOG.md": "Project-Changelog",
           "CONTRIBUTING.md": "Project-Contributing", "SECURITY.md": "Project-Security"}
TITLES = {"Docs/Lore/WorldPack.md": "World pack: names, settlements, lore and maps",
          "Docs/UI-Build-Checklist.md": "Interface: what to check after a build"}
# Working notes, not documentation.
LEFT_OUT = {"Docs/HANDOFF-2026-12-17.md"}

FENCE = re.compile(r"^(```|~~~)[^\n]*\n.*?^\1[^\n]*$", re.S | re.M)
LINK = re.compile(r"(\]\()<?([^)\s>]+)>?((?:\s+\"[^\"]*\")?\))")


def outside_code(text, change):
    """Applies change() to everything that is not a fenced or inline code span."""
    out, last = [], 0
    for m in re.finditer(FENCE.pattern + r"|`[^`\n]+`", text, re.S | re.M):
        # Link text may hold inline code, so only fences and lone spans split the text.
        if m.group(0).startswith("`") and not m.group(0).startswith("```"):
            continue
        out += [change(text[last:m.start()]), m.group(0)]
        last = m.end()
    return "".join(out + [change(text[last:])])


def anchors(text):
    seen, found = collections.Counter(), set()
    for h in re.findall(r"^#{1,6}\s+(.+?)\s*#*$", FENCE.sub("", text), re.M):
        h = re.sub(r"\[([^\]]+)\]\([^)]*\)", r"\1", h).replace("`", "").replace("*", "").lower()
        a = re.sub(r"[^\w\- ]", "", h).replace(" ", "-")
        found.add(f"{a}-{seen[a]}" if seen[a] else a)
        seen[a] += 1
    return found


def split(text):
    """Cuts a long document at its ## headings into pages of at most MAX_PAGE bytes."""
    if len(text.encode()) <= MAX_PAGE:
        return [text]
    pages = [""]
    for part in re.split(r"(?m)^(?=## )", text):
        if pages[-1] and len((pages[-1] + part).encode()) > MAX_PAGE:
            pages.append("")
        pages[-1] += part
    return pages


def main(out):
    out.mkdir(parents=True, exist_ok=True)
    pages, listing = {}, []   # source path -> [(page name, text)]
    for title, about, prefix, patterns in SECTIONS:
        files = [f.relative_to(ROOT).as_posix() for p in patterns for f in sorted(ROOT.glob(p))]
        entries = []
        for src in (f for f in files if f not in LEFT_OUT):
            text = (ROOT / src).read_text(encoding="utf-8-sig").replace("\r\n", "\n")
            name = SPECIAL.get(src, prefix + Path(src).stem)
            parts = split(text)
            pages[src] = [(name if i == 0 else f"{name}-Part-{i + 1}", t) for i, t in enumerate(parts)]
            head = re.search(r"^# (.+)$", FENCE.sub("", text), re.M)
            label = TITLES.get(src) or (head.group(1).strip() if head else Path(src).stem)
            # "Game Design Document — Overview" and "14 · Skills" read better as "Overview" and "Skills" in a list.
            entries.append((src, re.sub(r"^\W*(?:(?:Game|Technical) Design Document|\d+)\s*[—·.]\s*", "", label)))
        listing.append((title, about, entries))
    missing = {f.relative_to(ROOT).as_posix() for f in (ROOT / "Docs").rglob("*.md")
               if "Wiki" not in f.parts} - set(pages) - LEFT_OUT
    if missing:
        sys.exit(f"Not in any wiki section, add them to SECTIONS: {sorted(missing)}")

    wiki = {f.name for f in (ROOT / "Docs/Wiki").iterdir()}

    def rewrite(src, own):
        def fix(m):
            link = m.group(2)
            if re.match(r"[a-z][a-z0-9+.-]*:", link, re.I):
                return m.group(0)
            path, _, frag = link.partition("#")
            frag = f"#{frag}" if frag else ""
            target = normpath(join(dirname(src), path)) if path else src
            if target in pages:
                name = next((n for n, t in pages[target] if frag[1:] in anchors(t)), pages[target][0][0])
                new = frag if name == own and frag else name + frag
            elif target.startswith("Docs/Wiki/") and target.endswith(".md"):
                new = Path(target).stem + frag
            elif target == "Docs/Wiki":
                new = "Home"
            elif target.endswith((".svg", ".png", ".jpg")):
                new = f"{RAW}/{target}"
            else:
                new = f"{REPO}/{'tree' if (ROOT / target).is_dir() or '.' not in Path(target).name else 'blob'}/master/{target}{frag}"
            return m.group(1) + new + m.group(3)
        return lambda t: LINK.sub(fix, t)

    for f in (ROOT / "Docs/Wiki").iterdir():
        shutil.copy2(f, out / f.name)
    for src, parts in pages.items():
        for i, (name, text) in enumerate(parts):
            if f"{name}.md" in wiki:
                sys.exit(f"Two pages are called {name}")
            note = f"> Published from [`{src}`]({REPO}/blob/master/{src}). See [all documents](All-Documents).\n"
            if len(parts) > 1:
                around = [f"[Part {j + 1}]({n})" if j != i else f"**Part {j + 1}**" for j, (n, _) in enumerate(parts)]
                note += f">\n> {' · '.join(around)}\n"
            (out / f"{name}.md").write_text(note + "\n" + outside_code(text, rewrite(src, name)), encoding="utf-8", newline="\n")

    index = ["# All Documents\n", "Every design, technical and lore document in the project, as wiki pages. "
             "For how the game works today, start with the system pages on the [Home](Home) page: they are written from the code. "
             "The documents here also record plans and earlier ideas.\n"]
    for title, about, entries in listing:
        index += [f"## {title}\n", about + "\n"]
        for src, head in entries:
            line = f"- [{head}]({pages[src][0][0]})"
            if len(pages[src]) > 1:
                line += " (" + ", ".join(f"[part {i + 2}]({n})" for i, (n, _) in enumerate(pages[src][1:])) + ")"
            index.append(line)
        index.append("")
    (out / "All-Documents.md").write_text("\n".join(index), encoding="utf-8", newline="\n")
    print(f"{len(list(out.glob('*.md')))} wiki pages written to {out}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(Path(sys.argv[1]))
