#!/usr/bin/env python
"""Fail-closed animation regression gate.

Checks that every assertion listed in
`config/coverage/animation-regression-gate.json` has a PASSING scenario report
pinned to the candidate's own game-DLL generation. A missing report, a report
from another generation, a failed assertion, or a missing assertion entry all
block. Exit 0 only on a complete pass.

Read-only: this tool opens the manifest and scenario result JSON files and
writes nothing. It never builds, launches, or mutates a report.

Spec: docs/specs/dev-loop/animation-regression-auto-gate.md
Issue: issue-7c963343e9bf
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "config" / "coverage" / "animation-regression-gate.json"
RESULT_GLOBS = (
    "logs/*/*/scenario-results/*.json",
    ".dev/scenario-results/*.json",
)
STATUS_PASS = "PASS"
STATUS_FAIL = "FAIL"
STATUS_NOT_TESTED = "NOT TESTED"


def load_manifest(path: Path) -> dict:
    with path.open(encoding="utf-8") as handle:
        data = json.load(handle)
    if not isinstance(data, dict):
        raise ValueError(f"{path} is not a JSON object")
    if not isinstance(data.get("required"), list) or not data["required"]:
        raise ValueError(f"{path} has no required assertions")
    return data


def iter_results() -> list[Path]:
    seen: list[Path] = []
    for pattern in RESULT_GLOBS:
        for path in sorted(ROOT.glob(pattern)):
            if path.is_file() and path not in seen:
                seen.append(path)
    return seen


def load_result(path: Path) -> dict | None:
    try:
        with path.open(encoding="utf-8") as handle:
            data = json.load(handle)
    except (OSError, json.JSONDecodeError):
        return None
    return data if isinstance(data, dict) else None


def result_generation(result: dict) -> int | None:
    value = (result.get("game_dll_identity") or {}).get("generation")
    if isinstance(value, int):
        return value
    value = result.get("game_generation")
    return value if isinstance(value, int) else None


def assertion_by_id(result: dict, assertion_id: str) -> dict | None:
    observed = result.get("observed")
    rows = observed.get("assertions") if isinstance(observed, dict) else None
    if not isinstance(rows, list):
        return None
    for row in rows:
        if isinstance(row, dict) and row.get("assertion_id") == assertion_id:
            return row
    return None


def find_report(results: list[dict], scenario: str, generation: int) -> dict | None:
    """Newest report for `scenario` that is pinned to `generation`."""
    matches = [r for r in results
               if r.get("test_id") == scenario and result_generation(r) == generation]
    if not matches:
        return None
    matches.sort(key=lambda r: str(r.get("run_id") or ""))
    return matches[-1]


def evaluate(manifest: dict, generation: int, results: list[dict]) -> list[dict]:
    rows: list[dict] = []
    for requirement in manifest["required"]:
        scenario = str(requirement.get("scenario") or "")
        assertion_id = str(requirement.get("assertion") or "")
        row = {"scenario": scenario, "assertion": assertion_id,
               "row": requirement.get("row", ""), "generation": generation}
        report = find_report(results, scenario, generation)
        if report is None:
            row["status"] = STATUS_NOT_TESTED
            row["reason"] = "no scenario report pinned to this generation"
            rows.append(row)
            continue
        entry = assertion_by_id(report, assertion_id)
        if entry is None:
            row["status"] = STATUS_NOT_TESTED
            row["reason"] = "report has no assertion with this id"
            row["result_path"] = report.get("result_path") or report.get("request_id")
            rows.append(row)
            continue
        passed = bool(entry.get("passed"))
        row["status"] = STATUS_PASS if passed else STATUS_FAIL
        row["actual"] = entry.get("actual")
        row["run_id"] = report.get("run_id")
        row["dll_sha256"] = (report.get("game_dll_identity") or {}).get("sha256", "")
        rows.append(row)
    return rows


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generation", type=int, required=True,
                        help="game-DLL generation the candidate built")
    parser.add_argument("--manifest", default=str(MANIFEST))
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)

    try:
        manifest = load_manifest(Path(args.manifest))
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"[ANIM GATE] manifest error, blocking: {error}", file=sys.stderr)
        return 2

    results = [r for r in (load_result(p) for p in iter_results()) if r]
    rows = evaluate(manifest, args.generation, results)
    blocked = [r for r in rows if r["status"] != STATUS_PASS]

    if args.json:
        print(json.dumps({"generation": args.generation,
                          "verdict": STATUS_FAIL if blocked else STATUS_PASS,
                          "rows": rows}, indent=2))
    else:
        for row in rows:
            detail = row.get("reason") or ""
            actual = row.get("actual")
            count = actual.get("count") if isinstance(actual, dict) else None
            if count is not None:
                detail = f"count={count}"
            print(f"[ANIM GATE] {row['status']:<10} {row['assertion']:<24} "
                  f"{row['scenario']} {detail}".rstrip())
        if blocked:
            print(f"[ANIM GATE] BLOCKED: {len(blocked)} of {len(rows)} required "
                  f"assertions are not passing on generation {args.generation}")
        else:
            print(f"[ANIM GATE] PASS: all {len(rows)} required assertions passed on "
                  f"generation {args.generation}")
    return 1 if blocked else 0


if __name__ == "__main__":
    raise SystemExit(main())
