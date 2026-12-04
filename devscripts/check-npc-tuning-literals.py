#!/usr/bin/env python3
"""Guard the NPC tuning rule: decision logic is C++, numbers are JSON.

The baseline records the gameplay numeric literals that are not migrated yet.
A new literal (or a higher count of an existing literal) fails the check. The
baseline is expected to shrink as values move to config/behavior-profiles.json
or config/npc-difficulty.json. Run with --update-baseline only when a reviewed
change intentionally adds an allowed Phase 2 literal.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASELINE = ROOT / "config" / "coverage" / "npc-tuning-literals.json"
FILES = [
    "src/npc/npc.cpp",
    "src/npc/npc-traversal.cpp",
    "src/npc/npc-combat.cpp",
    "src/npc/npc-utility.cpp",
    "src/npc/npc-behavior.cpp",
    "src/npc/npc-behavior-module.cpp",
    "src/npc/npc-navigator.cpp",
]

# Structural/math tokens. Everything else is a tuning candidate.
STRUCTURAL = {
    "0", "1", "-1", "2", "0.0", "1.0", "2.0", "60.0", "1e-6", "1e18",
}

NUMBER = re.compile(r"(?<![\w.])-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?[fF]?")


def strip_comments_and_strings(text: str) -> str:
    out = []
    index = 0
    in_string = False
    escaped = False
    in_line_comment = False
    in_block_comment = False
    while index < len(text):
        char = text[index]
        nxt = text[index + 1] if index + 1 < len(text) else ""
        if in_line_comment:
            if char in "\r\n":
                in_line_comment = False
                out.append(char)
            index += 1
            continue
        if in_block_comment:
            if char == "*" and nxt == "/":
                in_block_comment = False
                index += 2
                continue
            if char in "\r\n":
                out.append(char)
            index += 1
            continue
        if in_string:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == '"':
                in_string = False
            out.append(" ")
            index += 1
            continue
        if char == '"':
            in_string = True
            out.append(" ")
            index += 1
            continue
        if char == "/" and nxt == "/":
            in_line_comment = True
            index += 2
            continue
        if char == "/" and nxt == "*":
            in_block_comment = True
            index += 2
            continue
        out.append(char)
        index += 1
    return "".join(out)


def scan(path: Path) -> Counter:
    text = path.read_text(encoding="utf-8", errors="replace")
    cleaned = strip_comments_and_strings(text)
    counts = Counter()
    for match in NUMBER.finditer(cleaned):
        token = match.group(0).rstrip("fF")
        if token in STRUCTURAL:
            continue
        counts[token] += 1
    return counts


def current() -> dict:
    return {relative: dict(sorted(scan(ROOT / relative).items()))
            for relative in FILES}


def load_baseline() -> dict:
    if not BASELINE.exists():
        raise SystemExit(
            f"missing baseline {BASELINE}; run --update-baseline after review")
    return json.loads(BASELINE.read_text(encoding="utf-8"))


def diff(actual: dict, baseline: dict) -> list[str]:
    problems = []
    for relative in FILES:
        have = actual.get(relative, {})
        allowed = baseline.get("files", {}).get(relative, {})
        for token, count in sorted(have.items()):
            limit = int(allowed.get(token, 0))
            if count > limit:
                problems.append(
                    f"{relative}: '{token}' appears {count}x, baseline allows {limit}x")
    for relative in baseline.get("files", {}):
        if relative not in actual:
            problems.append(f"{relative}: baseline file no longer exists")
    return problems


def update_baseline() -> int:
    payload = {
        "schema": 1,
        "purpose": "Phase 1 baseline for NPC decision literals. Remove entries as values migrate. Never add without a review note and issue id.",
        "files": current(),
    }
    BASELINE.parent.mkdir(parents=True, exist_ok=True)
    BASELINE.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n",
                        encoding="utf-8")
    print(f"wrote {BASELINE}")
    return 0


def self_test() -> int:
    sample = """
    // 0.75 is a comment and must not count
    const char* s = "1.25";
    float a = 3.5f;
    float b = 3.5f;
    int x = 0;
    """
    counts = Counter()
    for match in NUMBER.finditer(strip_comments_and_strings(sample)):
        token = match.group(0).rstrip("fF")
        if token not in STRUCTURAL:
            counts[token] += 1
    if counts.get("3.5") != 2:
        print(f"FAIL: expected two 3.5 literals, got {dict(counts)}")
        return 1
    if "0.75" in counts or "1.25" in counts:
        print(f"FAIL: comment/string literal counted: {dict(counts)}")
        return 1
    print("PASS")
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update-baseline", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)
    if args.self_test:
        return self_test()
    if args.update_baseline:
        return update_baseline()
    problems = diff(current(), load_baseline())
    if not problems:
        print(f"ok: no new NPC decision literals in {len(FILES)} files")
        return 0
    print("NPC tuning literal gate failed:", file=sys.stderr)
    for problem in problems:
        print(f"  {problem}", file=sys.stderr)
    print("Move the value into config/behavior-profiles.json or "
          "config/npc-difficulty.json, or update the baseline after review.",
          file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
