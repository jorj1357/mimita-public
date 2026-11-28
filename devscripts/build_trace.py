"""Per-header compile attribution using Clang's -ftime-trace.

GCC 16's -ftime-report gives phase totals per translation unit but not per
header. Clang can emit a Chrome trace with one `Source` event per header, which
is the only way to answer "which header costs what" without guessing.

This is a diagnostic mode, not the build compiler: it compiles one TU at a time
with clang++, writes <tmp>/<name>.json, and summarizes inclusive parse time per
file. It does NOT touch the object cache, current.json, or the dev-loop.

Usage:
    # slowest TUs from the most recent build attempt
    python devscripts/build_trace.py --top 3

    # explicit sources
    python devscripts/build_trace.py --source src/network/server-gamemode.cpp

    # machine-readable
    python devscripts/build_trace.py --source src/audio/audio.cpp --json
"""

from __future__ import annotations

import argparse
import glob
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parent.parent
TMP_ROOT = ROOT / ".dev" / "tmp" / "build-trace"
TIMINGS = ROOT / ".dev" / "build-timings"

CLANG_CANDIDATES = [
    Path(r"C:\important\msys64\mingw64\bin\clang++.exe"),
    Path(r"C:\important\msys64\clang64\bin\clang++.exe"),
    Path(r"C:\Program Files\LLVM\bin\clang++.exe"),
]

# Mirrors game_build_worker.py; kept explicit so a trace never silently drifts
# from the real compile flags.
INCLUDE_DIRS = [
    "include",
    "src",
    "external/libjuice/include",
    "external/manifold-prebuilt/include",
    "external/recastnavigation/Recast/Include",
    "external/recastnavigation/Detour/Include",
    "external/recastnavigation/DetourTileCache/Include",
]
DEFINE_FLAGS = [
    "-DGLM_ENABLE_EXPERIMENTAL",
    "-DJUICE_STATIC",
    "-DMANIFOLD_PAR=-1",
    "-DMIMITA_GAME_DLL",
]


def find_clang() -> str | None:
    for candidate in CLANG_CANDIDATES:
        if candidate.is_file():
            return str(candidate)
    for name in ("clang++.exe", "clang++"):
        found = shutil.which(name)
        if found:
            return found
    return None


def slowest_sources(limit: int) -> list[str]:
    files = [p for p in glob.glob(str(TIMINGS / "game-dll-*.json"))
             if not p.endswith((".resource.json", ".context.json"))]
    files.sort(key=lambda p: os.path.getmtime(p), reverse=True)
    for path in files:
        try:
            attempt = json.loads(Path(path).read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        metrics = attempt.get("worker_metrics") or {}
        rows = [row for row in (metrics.get("slowest_compiles") or [])
                if isinstance(row, dict) and str(row.get("path", "")).endswith(".cpp")]
        if rows:
            return [str(row["path"]) for row in rows[:limit]]
    return []


def compile_with_trace(clang: str, source: str, timeout: float) -> tuple[dict, str]:
    source_path = ROOT / source
    if not source_path.is_file():
        return {"source": source, "status": "missing"}, ""
    out_dir = TMP_ROOT / source.replace("/", "_").replace("\\", "_")
    out_dir.mkdir(parents=True, exist_ok=True)
    obj = out_dir / "trace.o"
    command = [
        clang, "-std=c++17", "-c", "-w", "-ftime-trace", "-ftime-trace-granularity=100",
        *[f"-I{include}" for include in INCLUDE_DIRS],
        *DEFINE_FLAGS,
        "-o", str(obj), str(source_path),
    ]
    started = time.monotonic()
    try:
        result = subprocess.run(command, cwd=str(ROOT), capture_output=True,
                                text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return {"source": source, "status": "timeout"}, ""
    wall_ms = round((time.monotonic() - started) * 1000.0, 1)
    trace_path = obj.with_suffix(".json")
    if result.returncode != 0 or not trace_path.is_file():
        return {
            "source": source, "status": "failed", "wall_ms": wall_ms,
            "exit": result.returncode,
            "error": (result.stderr or result.stdout or "").strip().splitlines()[-1:]
        }, ""
    return {"source": source, "status": "ok", "wall_ms": wall_ms,
            "trace": str(trace_path.relative_to(ROOT))}, str(trace_path)


def aggregate(trace_path: str) -> dict:
    """Per-file self time from parse-event details.

    Clang 22 emits no duration on ``Source`` events; the parse cost lives on
    ``Parse*``/``Instantiate*`` events whose ``args.detail`` is
    ``<file>:<line>:<col>``. Summing those durations per file gives the self
    time attributable to each header, which is what a split decision needs.
    """
    try:
        payload = json.loads(Path(trace_path).read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        return {"error": str(error)}
    events = payload.get("traceEvents") or []
    pattern = re.compile(r"^(.*?\.(?:h|hpp|inl|cpp|c|cc))(?::\d+:\d+)?$")
    per_file: dict[str, float] = {}
    attributed_us = 0.0
    front_end_us = 0.0
    backend_us = 0.0
    for event in events:
        name = event.get("name")
        duration = float(event.get("dur") or 0)
        if name == "Frontend":
            front_end_us = max(front_end_us, duration)
            continue
        if name == "Backend":
            backend_us = max(backend_us, duration)
            continue
        if duration <= 0:
            continue
        detail = str((event.get("args") or {}).get("detail") or "").replace("\\", "/")
        match = pattern.match(detail)
        if not match:
            continue
        per_file[match.group(1)] = per_file.get(match.group(1), 0.0) + duration
        attributed_us += duration
    top = sorted(per_file.items(), key=lambda kv: -kv[1])[:25]
    return {
        "front_end_ms": round(front_end_us / 1000.0, 1),
        "backend_ms": round(backend_us / 1000.0, 1),
        "attributed_ms": round(attributed_us / 1000.0, 1),
        "files": [{"file": path, "self_ms": round(us / 1000.0, 1)}
                  for path, us in top],
        "file_count": len(per_file),
    }


def short(path: str) -> str:
    for prefix in (str(ROOT).replace("\\", "/") + "/",
                   "C:/important/msys64/mingw64/include/c++/16.2.0/",
                   "C:/important/msys64/mingw64/"):
        if path.startswith(prefix):
            return path[len(prefix):]
    return path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--source", action="append", default=[],
                        help="source path to trace (repeatable)")
    parser.add_argument("--top", type=int, default=0,
                        help="trace the N slowest TUs from the latest build attempt")
    parser.add_argument("--json", action="store_true", help="emit JSON")
    parser.add_argument("--out", type=Path, help="write the JSON report here")
    parser.add_argument("--timeout", type=float, default=600.0)
    parser.add_argument("--keep", action="store_true", help="keep trace JSON files")
    args = parser.parse_args()

    clang = find_clang()
    if clang is None:
        parser.error("clang++ not found; install mingw-w64-x86_64-clang")
    sources = list(args.source)
    if args.top > 0:
        sources.extend(path for path in slowest_sources(args.top)
                       if path not in sources)
    if not sources:
        parser.error("provide --source and/or --top")

    report = {"schema_version": 1, "clang": clang,
              "checked_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
              "units": []}
    for source in sources:
        entry, trace_path = compile_with_trace(clang, source, args.timeout)
        if trace_path:
            entry.update(aggregate(trace_path))
            if not args.keep:
                try:
                    Path(trace_path).unlink()
                except OSError:
                    pass
        report["units"].append(entry)

    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if args.json:
        print(json.dumps(report, indent=2))
        return 0

    for unit in report["units"]:
        print(f"\n== {unit['source']}  [{unit.get('status')}]  "
              f"wall {unit.get('wall_ms', '?')} ms  "
              f"front-end {unit.get('front_end_ms', '?')} ms  "
              f"backend {unit.get('backend_ms', '?')} ms")
        for row in (unit.get("files") or [])[:15]:
            print(f"   {row['self_ms']:8.1f} ms  {short(row['file'])}")
        if unit.get("error"):
            print(f"   error: {unit['error']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
