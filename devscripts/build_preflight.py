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
    Parsed nm output is cached per object (mtime+size) in the object cache, so a
    warm scan is a stat pass instead of one nm process per object. A stored
    baseline records the expected external (libc/libstdc++) missing symbols; the
    gate then fails only on *new* missing symbols, which is the repository
    undefined-reference class that wasted a 621 s build.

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
STRONG_DEFINED = {"T", "D", "B", "G", "S"}
SYMBOL_INDEX_NAME = ".symbol-index.json"
SYMBOL_BASELINE_NAME = ".symbol-baseline.json"
SYMBOL_INDEX_SCHEMA = 1


def read_json_quiet(path: Path):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None


def write_json_atomic(path: Path, payload: dict) -> None:
    temporary = path.with_name(f"{path.name}.{os.getpid()}.tmp")
    temporary.write_text(json.dumps(payload, separators=(",", ":")),
                         encoding="utf-8")
    os.replace(temporary, path)


def parse_nm_stdout(stdout: str) -> tuple[list[list[str]], list[str]]:
    defined: list[list[str]] = []
    undefined: list[str] = []
    for line in stdout.splitlines():
        parts = line.split()
        if len(parts) < 2:
            continue
        name, kind = parts[0], parts[1]
        if kind in NM_UNDEFINED:
            undefined.append(name)
        elif kind in NM_DEFINED:
            defined.append([name, kind])
    return defined, undefined


def symbols(units: list[dict], nm: str, cache: Path) -> dict:
    index_path = cache / SYMBOL_INDEX_NAME
    stored = read_json_quiet(index_path)
    objects = stored.get("objects") if isinstance(stored, dict) else None
    if not isinstance(objects, dict):
        objects = {}
    defined_owner: dict[str, list[str]] = {}
    undefined_refs: dict[str, list[str]] = {}
    duplicates: dict[str, list[str]] = {}
    failures: list[str] = []
    refreshed: dict[str, dict] = {}
    reused = 0
    scanned = 0
    scan_started = time.monotonic()
    for unit in units:
        obj = unit["object"]
        if not obj.is_file():
            continue
        try:
            stat = obj.stat()
            key = str(obj.relative_to(cache)).replace("\\", "/")
        except (OSError, ValueError):
            continue
        entry = objects.get(key)
        if (isinstance(entry, dict)
                and entry.get("size") == stat.st_size
                and entry.get("mtime_ns") == stat.st_mtime_ns
                and isinstance(entry.get("defined"), list)
                and isinstance(entry.get("undefined"), list)):
            defined_pairs = entry["defined"]
            undefined_names = entry["undefined"]
            reused += 1
        else:
            try:
                out = subprocess.run([nm, "-P", str(obj)], capture_output=True,
                                     text=True, timeout=120)
            except (OSError, subprocess.SubprocessError) as error:
                failures.append(f"{unit['source']}: {error}")
                continue
            if out.returncode != 0:
                failures.append(f"{unit['source']}: nm exit {out.returncode}")
                continue
            defined_pairs, undefined_names = parse_nm_stdout(out.stdout)
            scanned += 1
        refreshed[key] = {
            "size": stat.st_size,
            "mtime_ns": stat.st_mtime_ns,
            "defined": defined_pairs,
            "undefined": undefined_names,
        }
        source = unit["source"]
        for pair in defined_pairs:
            name = pair[0]
            kind = pair[1] if len(pair) > 1 else ""
            defined_owner.setdefault(name, []).append(source)
            if len(defined_owner[name]) > 1 and kind in STRONG_DEFINED:
                duplicates[name] = defined_owner[name]
        for name in undefined_names:
            undefined_refs.setdefault(name, []).append(source)
    scan_ms = round((time.monotonic() - scan_started) * 1000.0, 1)
    if scanned or not index_path.is_file():
        try:
            index_path.parent.mkdir(parents=True, exist_ok=True)
            write_json_atomic(index_path, {
                "schema": SYMBOL_INDEX_SCHEMA,
                "tool": "devscripts/build_preflight.py",
                "objects": refreshed,
            })
            index_state = "written"
        except OSError as error:
            index_state = f"write-failed: {error}"
    else:
        index_state = "reused"
    missing = {name: refs for name, refs in undefined_refs.items()
               if name not in defined_owner}
    return {
        "defined_count": len(defined_owner),
        "undefined_count": len(undefined_refs),
        "missing": missing,
        "duplicates": duplicates,
        "nm_failures": failures,
        "cache": {
            "objects": len(refreshed),
            "reused": reused,
            "scanned": scanned,
            "scan_ms": scan_ms,
            "index_path": str(index_path),
            "index": index_state,
        },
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
    parser.add_argument("--baseline", type=Path,
                        help="symbol-missing baseline (default: <cache>/"
                             f"{SYMBOL_BASELINE_NAME})")
    parser.add_argument("--accept-baseline", action="store_true",
                        help="record the current missing set as the external baseline")
    parser.add_argument("--fail-on-missing-symbols", action="store_true",
                        help="exit 1 on any missing symbol (includes libc/libstdc++ noise)")
    parser.add_argument("--fail-on-new-missing-symbols", action="store_true",
                        help="exit 1 only on missing symbols absent from the baseline")
    args = parser.parse_args()

    started = time.monotonic()
    cache = object_cache_dir(args.object_cache)
    units = collect_units(cache)
    stale = freshness(units)
    stale_sources = {item["source"] for item in stale}
    forbidden = [path for path in args.forbid
                 if path.replace("\\", "/") in stale_sources]

    result = {
        "schema_version": 2,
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
    baseline_path = args.baseline or (cache / SYMBOL_BASELINE_NAME)
    new_missing: dict[str, list[str]] = {}
    baseline_loaded = False
    if args.symbols and not args.skip_symbols:
        nm = find_nm()
        if nm is None:
            result["symbols"] = {"error": "nm not found"}
        else:
            sym = symbols(units, nm, cache)
            missing = sym["missing"]
            baseline_payload = read_json_quiet(baseline_path)
            baseline = (set(baseline_payload.get("missing", []))
                        if isinstance(baseline_payload, dict)
                        and isinstance(baseline_payload.get("missing"), list)
                        else None)
            baseline_loaded = baseline is not None
            new_missing = {name: refs for name, refs in missing.items()
                           if baseline is None or name not in baseline}
            sym["missing_count"] = len(missing)
            sym["new_missing"] = new_missing
            sym["new_missing_count"] = len(new_missing)
            sym["baseline_path"] = str(baseline_path)
            sym["baseline_loaded"] = baseline_loaded
            if args.accept_baseline:
                try:
                    write_json_atomic(baseline_path, {
                        "schema": 1,
                        "tool": "devscripts/build_preflight.py",
                        "missing": sorted(missing),
                        "accepted_utc": time.strftime(
                            "%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
                    })
                    sym["baseline_accepted"] = True
                except OSError as error:
                    sym["baseline_accepted"] = f"failed: {error}"
            result["symbols"] = sym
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
            cache_stats = sym.get("cache", {})
            log(f"symbols defined {sym['defined_count']} undefined {sym['undefined_count']} "
                f"missing {len(missing)} duplicate-strong {len(duplicates)} "
                f"(reused {cache_stats.get('reused', 0)} scanned "
                f"{cache_stats.get('scanned', 0)} in {cache_stats.get('scan_ms', 0)} ms; "
                f"index {cache_stats.get('index', '?')})")
            if sym.get("baseline_loaded"):
                log(f"new-missing vs baseline {sym.get('new_missing_count', 0)}")
            for name, refs in list(new_missing.items())[:args.symbol_limit]:
                log(f"  NEW-MISSING {name} referenced by {', '.join(refs[:3])}")
            if len(new_missing) > args.symbol_limit:
                log(f"  ... {len(new_missing) - args.symbol_limit} more new-missing")
            for name, defs in list(duplicates.items())[:args.symbol_limit]:
                log(f"  DUPLICATE {name} defined by {', '.join(defs[:3])}")

    if args.fail_on_stale and stale:
        return 1
    if forbidden:
        return 1
    sym = result["symbols"]
    if args.fail_on_missing_symbols and isinstance(sym, dict) and sym.get("missing"):
        return 1
    if (args.fail_on_new_missing_symbols and isinstance(sym, dict)
            and sym.get("baseline_loaded") and sym.get("new_missing")):
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
