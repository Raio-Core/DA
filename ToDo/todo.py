#!/usr/bin/env python3
"""
Automated CLI manager & GitHub PR synchronizer for ToDo/DarkAge-Release-ToDo.md.

Supports:
  - summary: Stage-by-stage completion bars and counts (done, in_progress, blocked, pending)
  - list:    Filter items by --status, --section, or --search
  - set / done / start / pending / block: Change status of an item by index (#N), PR (#NN), or text match
  - add:     Insert a new checklist item into any matching section heading
  - edit:    Update an existing item's text (and optionally status)
  - remove:  Delete an item cleanly by exact index (or unique match)
  - sync:    Query GitHub (`gh pr list`) + latest UE verification comments to auto-update PR items
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import List, Optional

DEFAULT_TODO = Path(__file__).resolve().parent / "DarkAge-Release-ToDo.md"

CHAR_TO_STATUS = {
    " ": "pending",
    "~": "in_progress",
    "x": "done",
    "X": "done",
    "-": "blocked",
}

STATUS_TO_CHAR = {
    "pending": " ",
    "todo": " ",
    "open": " ",
    "in_progress": "~",
    "in-progress": "~",
    "active": "~",
    "wip": "~",
    "done": "x",
    "complete": "x",
    "completed": "x",
    "blocked": "-",
    "fail": "-",
    "failed": "-",
}

ITEM_RE = re.compile(r"^(\s*-\s*\[)([ ~xX\-])(\]\s+)(.+)$")
HEADING_RE = re.compile(r"^(#{2,3})\s+(.+)$")
PR_REF_RE = re.compile(r"\bPR\s*#(\d+)\b|(?<!\w)#(\d+)\b")


@dataclass
class TodoItem:
    index: int          # 1-based item index across the file
    line_no: int        # 0-based line index in file
    stage: str          # Top-level ## heading
    section: str        # Nearest ### heading (or ## if none)
    prefix: str         # e.g. "- ["
    mark: str           # " ", "~", "x", "-"
    mid: str            # "] "
    text: str           # Item body

    @property
    def status(self) -> str:
        return CHAR_TO_STATUS.get(self.mark, "pending")


def parse_todo(lines: List[str]) -> List[TodoItem]:
    items: List[TodoItem] = []
    cur_stage = "Overview"
    cur_section = "Overview"
    in_code_fence = False

    for idx, line in enumerate(lines):
        if line.strip().startswith("```"):
            in_code_fence = not in_code_fence
            continue
        if in_code_fence:
            continue

        m_head = HEADING_RE.match(line)
        if m_head:
            hashes, title = m_head.group(1), m_head.group(2).strip()
            if hashes == "##":
                cur_stage = title
                cur_section = title
            else:
                cur_section = title
            continue

        # Skip legend lines explaining checkboxes
        if line.lstrip().startswith("- `- ["):
            continue

        m_item = ITEM_RE.match(line)
        if m_item:
            items.append(
                TodoItem(
                    index=len(items) + 1,
                    line_no=idx,
                    stage=cur_stage,
                    section=cur_section,
                    prefix=m_item.group(1),
                    mark=m_item.group(2),
                    mid=m_item.group(3),
                    text=m_item.group(4),
                )
            )
    return items


def stamp_last_updated(lines: List[str]) -> None:
    today = dt.date.today().isoformat()
    for i, line in enumerate(lines[:15]):
        if line.startswith("Last updated:"):
            lines[i] = f"Last updated: {today} (automated via `python ToDo/todo.py`)."
            return


def save_todo(path: Path, lines: List[str]) -> None:
    stamp_last_updated(lines)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def resolve_target(items: List[TodoItem], query: str, allow_multi: bool = False) -> List[TodoItem]:
    q = query.strip()
    # 1. Exact item index: "14" or "item:14"
    if q.isdigit():
        n = int(q)
        exact = [it for it in items if it.index == n]
        if exact:
            return exact

    # 2. Explicit PR match: "pr:73" or "PR #73" or "#73"
    m_pr = re.fullmatch(r"(?:pr\s*:?\s*#?|#)(\d+)", q, flags=re.IGNORECASE)
    if m_pr:
        pr_num = m_pr.group(1)
        pr_matches = [
            it for it in items
            if re.search(rf"\bPR\s*#{pr_num}\b|(?<!\w)#{pr_num}\b", it.text, flags=re.IGNORECASE)
        ]
        if len(pr_matches) == 1 or (pr_matches and allow_multi):
            return pr_matches
        if len(pr_matches) > 1:
            primary = [it for it in pr_matches if re.search(rf"\*\*PR\s*#{pr_num}\*\*", it.text)]
            if len(primary) == 1:
                return primary
            raise SystemExit(
                f"Ambiguous PR #{pr_num} matched {len(pr_matches)} items: "
                + ", ".join(f"[{it.index}]" for it in pr_matches)
                + ". Pass the numeric item index instead."
            )

    # 3. Substring match
    q_low = q.lower()
    matches = [it for it in items if q_low in it.text.lower()]
    if not matches:
        raise SystemExit(f"No ToDo item matched '{query}'.")
    if len(matches) > 1 and not allow_multi:
        preview = "\n".join(f"  [{it.index}] ({it.status}) {it.text[:90]}" for it in matches[:10])
        raise SystemExit(
            f"Ambiguous query '{query}' matched {len(matches)} items:\n{preview}\n"
            "Specify the item index (e.g. `python ToDo/todo.py done 14`)."
        )
    return matches


def cmd_summary(items: List[TodoItem]) -> None:
    stages: List[str] = []
    for it in items:
        if it.stage not in stages:
            stages.append(it.stage)

    total_counts = {"done": 0, "in_progress": 0, "blocked": 0, "pending": 0}
    print(f"{'STAGE':<46} {'DONE':>5} {'WIP':>5} {'BLK':>5} {'PEND':>5} {'TOTAL':>6} {'PCT':>7}")
    print("-" * 85)
    for st in stages:
        st_items = [it for it in items if it.stage == st]
        c = {"done": 0, "in_progress": 0, "blocked": 0, "pending": 0}
        for it in st_items:
            c[it.status] += 1
            total_counts[it.status] += 1
        tot = len(st_items)
        pct = (100.0 * c["done"] / tot) if tot else 0.0
        label = st[:44] + (".." if len(st) > 44 else "")
        print(f"{label:<46} {c['done']:>5} {c['in_progress']:>5} {c['blocked']:>5} {c['pending']:>5} {tot:>6} {pct:>6.1f}%")

    print("-" * 85)
    grand = len(items)
    gpct = (100.0 * total_counts["done"] / grand) if grand else 0.0
    print(
        f"{'TOTAL':<46} {total_counts['done']:>5} {total_counts['in_progress']:>5} "
        f"{total_counts['blocked']:>5} {total_counts['pending']:>5} {grand:>6} {gpct:>6.1f}%"
    )


def cmd_list(items: List[TodoItem], status: Optional[str], section: Optional[str], search: Optional[str]) -> None:
    norm_status = None
    if status:
        if status not in STATUS_TO_CHAR:
            raise SystemExit(f"Unknown status '{status}'. Use pending, in_progress, done, or blocked.")
        norm_status = CHAR_TO_STATUS[STATUS_TO_CHAR[status]]

    shown = 0
    for it in items:
        if norm_status and it.status != norm_status:
            continue
        if section and section.lower() not in it.stage.lower() and section.lower() not in it.section.lower():
            continue
        if search and search.lower() not in it.text.lower():
            continue
        print(f"[{it.index:>3}] [{it.mark}] ({it.section}) {it.text}")
        shown += 1
    print(f"\nShowing {shown} of {len(items)} items.")


def cmd_set(path: Path, lines: List[str], items: List[TodoItem], target: str, status_name: str) -> None:
    key = status_name.lower()
    if key not in STATUS_TO_CHAR:
        raise SystemExit(f"Unknown status '{status_name}'. Use pending, in_progress, done, or blocked.")
    new_char = STATUS_TO_CHAR[key]
    matched = resolve_target(items, target)
    for it in matched:
        lines[it.line_no] = f"{it.prefix}{new_char}{it.mid}{it.text}"
        print(f"Updated [{it.index}] -> [{new_char}] ({CHAR_TO_STATUS[new_char]}): {it.text}")
    save_todo(path, lines)


def cmd_add(path: Path, lines: List[str], section_query: str, text: str, status_name: str) -> None:
    key = status_name.lower()
    if key not in STATUS_TO_CHAR:
        raise SystemExit(f"Unknown status '{status_name}'.")
    mark = STATUS_TO_CHAR[key]

    q_low = section_query.lower()
    sec_start = None
    sec_level = None
    for i, line in enumerate(lines):
        m_head = HEADING_RE.match(line)
        if m_head and q_low in m_head.group(2).lower():
            sec_start = i
            sec_level = len(m_head.group(1))
            break

    if sec_start is None:
        raise SystemExit(f"Section matching '{section_query}' not found.")

    # Find last bullet item inside this section before next heading of <= sec_level (or Gate / ---)
    insert_at = sec_start + 1
    last_item_line = None
    for j in range(sec_start + 1, len(lines)):
        line = lines[j]
        m_head = HEADING_RE.match(line)
        if m_head and len(m_head.group(1)) <= (sec_level or 3):
            insert_at = (last_item_line + 1) if last_item_line is not None else j
            break
        if line.startswith("---") or line.startswith("**Gate ") or line.startswith("**Release gate:"):
            insert_at = (last_item_line + 1) if last_item_line is not None else j
            break
        if ITEM_RE.match(line):
            last_item_line = j
            insert_at = j + 1
    else:
        insert_at = (last_item_line + 1) if last_item_line is not None else len(lines)

    clean_text = text.strip()
    if clean_text.startswith("- ["):
        clean_text = ITEM_RE.match(clean_text).group(4) if ITEM_RE.match(clean_text) else clean_text
    new_line = f"- [{mark}] {clean_text}"
    lines.insert(insert_at, new_line)
    save_todo(path, lines)
    print(f"Added under '{lines[sec_start].strip()}': {new_line}")


def cmd_edit(path: Path, lines: List[str], items: List[TodoItem], target: str, new_text: str, status_name: Optional[str]) -> None:
    it = resolve_target(items, target)[0]
    mark = STATUS_TO_CHAR[status_name.lower()] if status_name else it.mark
    lines[it.line_no] = f"{it.prefix}{mark}{it.mid}{new_text.strip()}"
    save_todo(path, lines)
    print(f"Edited [{it.index}]: - [{mark}] {new_text.strip()}")


def cmd_remove(path: Path, lines: List[str], items: List[TodoItem], target: str) -> None:
    it = resolve_target(items, target)[0]
    removed = lines.pop(it.line_no)
    save_todo(path, lines)
    print(f"Removed [{it.index}] (line {it.line_no + 1}): {removed}")


def run_gh_json(args: List[str]) -> list:
    proc = subprocess.run(["gh", *args], capture_output=True, text=True, check=False)
    if proc.returncode != 0:
        raise SystemExit(f"`gh {' '.join(args)}` failed:\n{proc.stderr.strip()}")
    return json.loads(proc.stdout)


def cmd_sync(path: Path, lines: List[str], items: List[TodoItem], dry_run: bool) -> None:
    merged_prs = run_gh_json(["pr", "list", "--state", "merged", "--limit", "100", "--json", "number,title"])
    open_prs = run_gh_json(["pr", "list", "--state", "open", "--limit", "100", "--json", "number,title,isDraft,comments"])

    merged_nums = {int(p["number"]) for p in merged_prs}
    open_map = {int(p["number"]): p for p in open_prs}

    changes = 0
    primary_pr_re = re.compile(r"^\*\*PR\s*#(\d+)\*\*")

    for it in items:
        m_primary = primary_pr_re.search(it.text)
        if m_primary:
            pr_num = int(m_primary.group(1))
            if pr_num in merged_nums and it.mark != "x":
                lines[it.line_no] = f"{it.prefix}x{it.mid}{it.text}"
                print(f"  [SYNC] [{it.index}] PR #{pr_num} merged -> [x]")
                changes += 1
            elif pr_num in open_map:
                comments = open_map[pr_num].get("comments") or []
                verdict_char = "~"
                for c in reversed(comments):
                    body = c.get("body", "")
                    if "Local UE 5.9 Verification: FAIL" in body:
                        verdict_char = "-"
                        break
                    if "Local UE 5.9 Verification: PASS" in body:
                        verdict_char = "~"
                        break
                if it.mark != verdict_char and it.mark != "x":
                    lines[it.line_no] = f"{it.prefix}{verdict_char}{it.mid}{it.text}"
                    print(f"  [SYNC] [{it.index}] PR #{pr_num} open -> [{verdict_char}]")
                    changes += 1
            continue

        # Secondary items listing one or more #PR refs: if ALL referenced PRs are merged and no open PR is referenced
        refs = [int(a or b) for a, b in PR_REF_RE.findall(it.text)]
        if refs and all(r in merged_nums for r in refs) and not any(r in open_map for r in refs):
            # Only auto-complete pure PR-stack bullets (don't auto-close bullets saying "once #N merges")
            if "once " not in it.text.lower() and "replaces old pr" not in it.text.lower() and it.mark == " ":
                lines[it.line_no] = f"{it.prefix}x{it.mid}{it.text}"
                print(f"  [SYNC] [{it.index}] All referenced PRs {refs} merged -> [x]")
                changes += 1

    # Add newly opened PRs that aren't mentioned anywhere in the ToDo yet
    full_text = "\n".join(lines)
    untracked_open = [
        p for n, p in sorted(open_map.items())
        if not re.search(rf"\bPR\s*#{n}\b|(?<!\w)#{n}\b", full_text)
    ]
    for p in untracked_open:
        n = p["number"]
        title = p["title"]
        print(f"  [SYNC] New open PR #{n} not in ToDo -> adding to Dec 20 / backlog section: {title}")
        if not dry_run:
            cmd_add(path, lines, "cloud PR batch", f"**PR #{n}**: {title}", "in_progress")
        changes += 1

    if not dry_run and changes > 0:
        save_todo(path, lines)
    print(f"GitHub sync complete ({changes} update(s){', dry-run' if dry_run else ''}).")


def main() -> None:
    parser = argparse.ArgumentParser(description="Manage ToDo/DarkAge-Release-ToDo.md")
    parser.add_argument("--file", type=Path, default=DEFAULT_TODO, help="Path to ToDo markdown file")
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("summary", help="Show stage-by-stage completion summary")

    p_list = sub.add_parser("list", help="List and filter ToDo items")
    p_list.add_argument("--status", help="Filter by status: pending, in_progress, done, blocked")
    p_list.add_argument("--section", help="Filter by stage or section title substring")
    p_list.add_argument("--search", help="Filter by item text substring")

    p_set = sub.add_parser("set", help="Set an item's status")
    p_set.add_argument("target", help="Item index (e.g. 14), PR (#73), or unique text substring")
    p_set.add_argument("status", help="pending | in_progress | done | blocked")

    for alias, mapped in [("done", "done"), ("start", "in_progress"), ("pending", "pending"), ("block", "blocked")]:
        p_alias = sub.add_parser(alias, help=f"Mark item as {mapped}")
        p_alias.add_argument("target", help="Item index, PR (#73), or unique text substring")

    p_add = sub.add_parser("add", help="Add a new item to a section")
    p_add.add_argument("section", help="Section or stage heading substring")
    p_add.add_argument("text", help="Checklist item text")
    p_add.add_argument("--status", default="pending", help="Initial status (default: pending)")

    p_edit = sub.add_parser("edit", help="Edit an existing item's text")
    p_edit.add_argument("target", help="Item index, PR (#73), or unique text substring")
    p_edit.add_argument("text", help="New item text")
    p_edit.add_argument("--status", help="Optional new status")

    p_rm = sub.add_parser("remove", help="Remove an item")
    p_rm.add_argument("target", help="Item index or unique text substring")

    p_sync = sub.add_parser("sync", help="Auto-sync item statuses with GitHub PRs and UE verification results")
    p_sync.add_argument("--dry-run", action="store_true", help="Preview changes without writing")

    args = parser.parse_args()
    lines = args.file.read_text(encoding="utf-8").splitlines()
    items = parse_todo(lines)

    if args.cmd == "summary":
        cmd_summary(items)
    elif args.cmd == "list":
        cmd_list(items, args.status, args.section, args.search)
    elif args.cmd == "set":
        cmd_set(args.file, lines, items, args.target, args.status)
    elif args.cmd in ("done", "start", "pending", "block"):
        mapped = {"done": "done", "start": "in_progress", "pending": "pending", "block": "blocked"}[args.cmd]
        cmd_set(args.file, lines, items, args.target, mapped)
    elif args.cmd == "add":
        cmd_add(args.file, lines, args.section, args.text, args.status)
    elif args.cmd == "edit":
        cmd_edit(args.file, lines, items, args.target, args.text, args.status)
    elif args.cmd == "remove":
        cmd_remove(args.file, lines, items, args.target)
    elif args.cmd == "sync":
        cmd_sync(args.file, lines, items, args.dry_run)


if __name__ == "__main__":
    main()
