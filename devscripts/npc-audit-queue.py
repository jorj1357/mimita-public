"""Turn the NPC lexical inventory into small, read-only review batches."""

import argparse
import collections
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT = ROOT / "docs/handoffs/2026-12-15-npc-luau-branch-inventory.md"
HEADER = re.compile(r"^### (NPC-\d+) — (.+):(\d+)$", re.M)


def suggest_review_type(source):
    """Suggest a review category without certifying behavior or reachability."""
    if re.search(r"version|structSize|ABI_VERSION", source):
        return "validation_candidate"
    if re.search(r"LOG|log|Logger|Perf::|chrono", source):
        return "telemetry_candidate"
    if re.search(r"Cooldown|Timer|timer|Ticks|random|Random|rng", source):
        return "timing_or_policy_candidate"
    if re.search(r"target|Target|goal|Goal|weapon|Weapon|dash|Dash|jump|Jump", source):
        return "policy_or_execution_candidate"
    return "manual_classification"


def read_queue(inventory, radius):
    text = inventory.read_text(encoding="utf-8-sig")
    matches = list(HEADER.finditer(text))
    if not matches:
        raise ValueError("No inventory rows found")
    cache = {}
    groups = collections.OrderedDict()
    for index, match in enumerate(matches):
        row_id, path, line_text = match.groups()
        line = int(line_text)
        block = text[match.end():matches[index + 1].start()
                     if index + 1 < len(matches) else len(text)]
        label = next((s.strip() for s in block.splitlines() if s.strip()), "")
        symbol, _, domain = label.partition(" | ")
        if domain:
            _, _, domain = domain.partition(" | ")
        if path not in cache:
            source = (ROOT / path).resolve()
            if not source.is_relative_to(ROOT):
                raise ValueError(f"Path outside checkout: {path}")
            try:
                cache[path] = source.read_text(encoding="utf-8-sig").splitlines()
            except (OSError, UnicodeError):
                cache[path] = []
        lines = cache[path]
        excerpt = block.partition("Source excerpt")[2].split("\n\n")[1:2]
        recorded = excerpt[0].strip() if excerpt else ""
        current = " ".join(s.strip() for s in lines[line - 1:line + 2])[:260]
        state = ("missing" if not lines or line > len(lines) else
                 "matches_excerpt" if current == recorded else "check_source")
        key = (path, symbol, domain)
        if key not in groups:
            group_id = hashlib.sha256("\0".join(key).encode()).hexdigest()[:12]
            groups[key] = dict(group_id=group_id, path=path,
                               symbol_hint=symbol, domain_hint=domain, rows=[])
        groups[key]["rows"].append(dict(
            id=row_id, line=line, source_status=state,
            review_type_hint=suggest_review_type(current),
            context=[f"{n + 1}: {lines[n]}" for n in
                     range(max(0, line - 1 - radius), min(len(lines), line + radius))],
            review="unreviewed"))
    return list(groups.values())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inventory", type=Path, default=DEFAULT)
    parser.add_argument("--file", default="", help="Path substring filter")
    parser.add_argument("--offset", type=int, default=0, help="Groups to skip")
    parser.add_argument("--limit", type=int, default=5, help="Maximum groups to print")
    parser.add_argument("--context", type=int, default=3, help="Source lines on each side")
    parser.add_argument("--rows", type=int, default=8, help="Rows per group to print")
    parser.add_argument("--row-offset", type=int, default=0, help="Rows to skip per group")
    parser.add_argument("--summary", action="store_true")
    args = parser.parse_args()
    if min(args.offset, args.limit, args.context, args.rows, args.row_offset) < 0:
        parser.error("offset, limit, context, rows and row-offset must be nonnegative")
    try:
        groups = read_queue(args.inventory, args.context)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    groups = [g for g in groups if args.file.lower() in g["path"].lower()]
    counts = collections.Counter(r["source_status"] for g in groups for r in g["rows"])
    print(json.dumps(dict(groups=len(groups), rows=sum(counts.values()),
                          source_status=dict(counts),
                          warning="Grouping and symbol hints are heuristic; review required")),
          file=sys.stdout if args.summary else sys.stderr)
    if not args.summary:
        for group in groups[args.offset:args.offset + args.limit]:
            page = dict(group, total_rows=len(group["rows"]),
                        rows=group["rows"][args.row_offset:args.row_offset + args.rows])
            print(json.dumps(page, ensure_ascii=True))


if __name__ == "__main__":
    main()
