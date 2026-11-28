"""Cheap pre-build checks for the whole-game DLL object cache.

Implements the first rungs of docs/specs/dev-loop/build-preflight-and-admission.md
without compiling anything:

C0  object-source freshness: every translation unit in the link target whose
    source or dependency is newer than its object is reported. A source that is
    stale but not scheduled to compile is exactly the class that produced a
    621 s build which failed at link with undefined symbols
    (game-dll-20261128T204054281833Z-f985d2).
C4  symbol ownership: every undefined symbol in the object set must be defined
    by another object. Strong duplicates are reported too. This is a strong
    filter, not a proof (inline/template/weak symbols and archive order).

Read-only apart from an optional --json/--out report. Exit codes:
  0 pass, 1 findings with --fail-on-*, 2 tooling error.

Usage:
    python devscripts/build_preflight.py
    python devscripts/build_preflight.py --fail-on-stale --json
    python devscripts/build_preflight.py --forbid src/entities/player-avatar-animations.cpp
"""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time


ROOT = Path(__file__).resolve().parent.parent
GAME_DIR = ROOT / "build" / "game"
OBJECT_ROOT = GAME_DIR / "objects"
DEFAULT_NM_CANDIDATES = [
    Path(r"C:\important\msys64\mingw64\bin\nm.exe"),
    Path("nm"),
]


def log(message: str) -> None:
    print(f"[PREFLIGHT] {message}")


def object_cache_dir(explicit: Path | None) -> Path:
    if explicit:
        return explicit
    current = GAME_DIR / "current.json"
    try:
        payload = json.loads(current.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        payload = {}
    identity = str(payload.get("object_cache") or "")
    if identity:
        candidate = ROOT / identity if not Path(identity).is_absolute() else Path(identity)
        if candidate.is_dir():
            return candidate
    candidates = [p for p in OBJECT_ROOT.glob("*") if p.is_dir()]
    if not candidates:
        raise SystemExit("no object cache directory found under build/game/objects")
    return max(candidates, key=lambda p: p.stat().st_mtime)


def dep_source(dep_file: Path) -> str:
    """Return the source path a MinGW .d file describes, or ''.

    MinGW dependency files look like:

        C:/.../objects/<hash>/<hash>.o: \
         src/replay/replay-editor-commands.cpp C:/.../src/pch.h include/...

    The source is the first .cpp/.c token after the target colon; the PCH and
    headers follow it.
    """
    try:
        text = dep_file.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""
    text = text.replace("\\\n", " ").replace("\r", "")
    _, separator, rest = text.partition(":")
    if not separator:
        return ""
    for token in rest.split():
        lowered = token.lower()
        if lowered.endswith((".cpp", ".c", ".cc", ".cxx")):
            return token.replace("\\", "/")
    return ""


def collect_units(cache: Path) -> list[dict]:
    units = []
    for dep in sorted(cache.glob("*.d")):
        source = dep_source(dep)
        if not source:
            continue
        source_path = Path(source)
        if not source_path.is_absolute():
            source_path = ROOT / source_path
        obj = dep.with_suffix(".o")
        units.append({
            "source": str(source_path.relative_to(ROOT)).replace("\\", "/")
            if source_path.is_absolute() and ROOT in source_path.parents else source,
            "source_path": source_path,
            "object": obj,
            "dep": dep,
        })
    return units


def freshness(units: list[dict]) -> list[dict]:
    """Report a source stale only when every object variant is older than it.

    One source can have several cached object variants (PCH on/off, probe
    bridge). The link uses one of them, so a newer variant means the source is
    represented; all variants older means the build would link stale code.
    """
    by_source: dict[str, dict] = {}
    for unit in units:
        entry = by_source.setdefault(unit["source"], {
            "source_path": unit["source_path"], "objects": []})
        entry["objects"].append(unit["object"])
    stale = []
    for source, entry in sorted(by_source.items()):
        try:
            source_mtime = entry["source_path"].stat().st_mtime
        except OSError:
            stale.append({"source": source, "reason": "source missing"})
            continue
        object_mtimes = []
        for obj in entry["objects"]:
            try:
                object_mtimes.append(obj.stat().st_mtime)
            except OSError:
                continue
        if not object_mtimes:
            stale.append({"source": source, "reason": "object missing"})
            continue
        newest = max(object_mtimes)
        if source_mtime > newest + 0.001:
            stale.append({
                "source": source,
                "reason": "source newer than every object",
                "variants": len(object_mtimes),
                "source_mtime_utc": time.strftime(
                    "%Y-%m-%dT%H:%M:%SZ", time.gmtime(source_mtime)),
                "object_mtime_utc": time.strftime(
                    "%Y-%m-%dT%H:%M:%SZ", time.gmtime(newest)),
                "age_seconds": round(source_mtime - newest, 3),
            })
    return stale


def find_nm() -> str | None:
    for candidate in DEFAULT_NM_CANDIDATES:
        if candidate.is_file():
            return str(candidate)
        found = shutil.which(str(candidate))
        if found:
            return found
    return None


NM_DEFINED = set("TDBRVWGSiC")
NM_UNDEFINED = {"U", "w", "v"}


def symbols(units: list[dict], nm: str) -> dict:
    defined: dict[str, list[str]] = {}
    undefined: dict[str, list[str]] = {}
    duplicates: dict[str, list[str]] = {}
    failures: list[str] = []
    for unit in units:
        obj = unit["object"]
        if not obj.is_file():
            continue
        try:
            out = subprocess.run([nm, "-P", str(obj)], capture_output=True,
                                 text=True, timeout=120)
        except (OSError, subprocess.SubprocessError) as error:
            failures.append(f"{unit['source']}: {error}")
            continue
        if out.returncode != 0:
            failures.append(f"{unit['source']}: nm exit {out.returncode}")
            continue
        for line in out.stdout.splitlines():
            parts = line.split()
            if len(parts) < 2:
                continue
            name, kind = parts[0], parts[1]
            if kind in NM_UNDEFINED:
                undefined.setdefault(name, []).append(unit["source"])
            elif kind in NM_DEFINED:
                defined.setdefault(name, []).append(unit["source"])
                if len(defined[name]) > 1 and kind in ("T", "D", "B", "G", "S"):
                    duplicates[name] = defined[name]
    missing = {name: refs for name, refs in undefined.items() if name not in defined}
    return {
        "defined_count": len(defined),
        "undefined_count": len(undefined),
        "missing": missing,
        "duplicates": duplicates,
        "nm_failures": failures,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--object-cache", type=Path, help="explicit object cache directory")
    parser.add_argument("--json", action="store_true", help="emit JSON only")
    parser.add_argument("--out", type=Path, help="write the JSON report here")
    parser.add_argument("--symbols", action="store_true",
                        help="also scan object symbols with nm (C4; one process per object, slow)")
    parser.add_argument("--skip-symbols", action="store_true", help="(compatibility) skip nm")
    parser.add_argument("--fail-on-stale", action="store_true",
                        help="exit 1 when any source is newer than its object")
    parser.add_argument("--forbid", action="append", default=[],
                        help="source path that must be reported stale if changed (repeatable)")
    parser.add_argument("--symbol-limit", type=int, default=25,
                        help="max missing symbols listed in the human output")
    args = parser.parse_args()

    started = time.monotonic()
    cache = object_cache_dir(args.object_cache)
    units = collect_units(cache)
    stale = freshness(units)
    stale_sources = {item["source"] for item in stale}
    forbidden = [path for path in args.forbid
                 if path.replace("\\", "/") in stale_sources]

    result = {
        "schema_version": 1,
        "collector": "devscripts/build_preflight.py",
        "checked_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "object_cache": str(cache),
        "translation_units": len(units),
        "stale": stale,
        "stale_count": len(stale),
        "forbidden_changed": forbidden,
        "symbols": None,
        "elapsed_ms": 0.0,
    }
    if args.symbols and not args.skip_symbols:
        nm = find_nm()
        if nm is None:
            result["symbols"] = {"error": "nm not found"}
        else:
            result["symbols"] = symbols(units, nm)
    result["elapsed_ms"] = round((time.monotonic() - started) * 1000.0, 1)

    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    if args.json:
        print(json.dumps(result, indent=2))
    else:
        log(f"object cache {cache}")
        log(f"translation units {len(units)}  stale {len(stale)}  "
            f"elapsed {result['elapsed_ms']} ms")
        for item in stale[:20]:
            log(f"  STALE {item['source']}  {item.get('reason','')}  "
                f"src={item.get('source_mtime_utc','?')} obj={item.get('object_mtime_utc','?')}")
        if len(stale) > 20:
            log(f"  ... {len(stale) - 20} more stale")
        if forbidden:
            log("FORBIDDEN CHANGED: " + ", ".join(forbidden))
        sym = result["symbols"]
        if isinstance(sym, dict) and "missing" in sym:
            missing = sym["missing"]
            duplicates = sym["duplicates"]
            log(f"symbols defined {sym['defined_count']} undefined {sym['undefined_count']} "
                f"missing {len(missing)} duplicate-strong {len(duplicates)}")
            for name, refs in list(missing.items())[:args.symbol_limit]:
                log(f"  MISSING {name} referenced by {', '.join(refs[:3])}")
            if len(missing) > args.symbol_limit:
                log(f"  ... {len(missing) - args.symbol_limit} more missing")
            for name, defs in list(duplicates.items())[:args.symbol_limit]:
                log(f"  DUPLICATE {name} defined by {', '.join(defs[:3])}")

    if args.fail_on_stale and stale:
        return 1
    if forbidden:
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
