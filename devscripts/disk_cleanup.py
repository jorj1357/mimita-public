"""Permanently clean checkout logs and trim hot-swap rollback backups.

Dry-run by default. Pass --execute to delete eligible entries.
"""
from __future__ import annotations

import argparse
import csv
import ctypes
import json
import os
import shutil
import stat
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ROLLBACK_LIMIT = 2_500_000_000


def _linked(path: Path) -> bool:
    try:
        info = path.lstat()
        return stat.S_ISLNK(info.st_mode) or bool(
            getattr(info, "st_file_attributes", 0) & 0x400)
    except OSError:
        return True


def _alive(pid: int) -> bool:
    if pid <= 0:
        return False
    if os.name == "nt":
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.OpenProcess.restype = ctypes.c_void_p
        handle = kernel.OpenProcess(0x1000, False, pid)
        if not handle:
            return ctypes.get_last_error() == 5
        try:
            code = ctypes.c_ulong()
            return bool(kernel.GetExitCodeProcess(ctypes.c_void_p(handle),
                                                  ctypes.byref(code))) and code.value == 259
        finally:
            kernel.CloseHandle(ctypes.c_void_p(handle))
    try:
        os.kill(pid, 0)
        return True
    except ProcessLookupError:
        return False
    except PermissionError:
        return True


def _game_running() -> bool:
    if os.name != "nt":
        return True
    try:
        output = subprocess.check_output(
            ["tasklist", "/FO", "CSV", "/NH"], text=True, errors="replace",
            creationflags=subprocess.CREATE_NO_WINDOW)
        return any(row and row[0].lower() in {"mimita.exe", "mimita-server.exe"}
                   for row in csv.reader(output.splitlines()))
    except (OSError, subprocess.SubprocessError):
        return True


def _tree(path: Path) -> tuple[int, bool]:
    """Count logical bytes without following links."""
    if _linked(path):
        return 0, False
    try:
        if path.is_file():
            return path.stat().st_size, True
        total = 0
        for child in path.iterdir():
            size, safe = _tree(child)
            if not safe:
                return total, False
            total += size
        return total, True
    except OSError:
        return 0, False


def _live_run(path: Path) -> bool | None:
    manifest = path / "run.json"
    if not manifest.is_file():
        return None
    try:
        data = json.loads(manifest.read_text(encoding="utf-8"))
        pids = [int(item["pid"]) for item in data.get("instances", []) if item.get("pid")]
        return any(_alive(pid) for pid in pids) if pids else None
    except (OSError, ValueError, TypeError, KeyError):
        return None


def cleanup(root: Path = ROOT, *, purge_logs: bool = True,
            execute: bool = False, limit: int = ROLLBACK_LIMIT) -> dict:
    root = root.resolve()
    report = {"execute": execute, "logs_removed": [], "rollback_removed": [],
              "skipped": [], "errors": [], "rollback_bytes": 0,
              "rollback_remaining_bytes": 0, "bytes_removed": 0}
    logs = root / "logs"
    rollback = root / ".dev" / "hotswap-rollback"
    for folder in (root / ".dev", logs, rollback):
        if folder.exists() and (folder.resolve() != folder or _linked(folder)):
            report["errors"].append(f"Unsafe directory: {folder}")
            return report

    # The daemon may still be writing its journal after game instances stop.
    protected = set()
    try:
        state = json.loads((root / ".dev" / "state.json").read_text(encoding="utf-8"))
        if state.get("run_dir"):
            protected.add(Path(state["run_dir"]).resolve())
    except (OSError, ValueError, TypeError):
        pass

    def remove(path: Path, category: str, size: int) -> bool:
        try:
            if execute:
                if path.is_dir():
                    shutil.rmtree(path)
                else:
                    path.unlink()
            report[category + "_removed"].append(str(path.relative_to(root)))
            report["bytes_removed"] += size
            return True
        except OSError as error:
            report["errors"].append(f"{path}: {error}")
            return False

    if purge_logs and logs.is_dir():
        running = _game_running()
        now = time.time()

        def consider(path: Path) -> None:
            if path.resolve() in protected:
                report["skipped"].append(f"current dev-loop run: {path}")
                return
            size, safe = _tree(path)
            if not safe:
                report["skipped"].append(f"linked or inaccessible: {path}")
                return
            state = _live_run(path) if path.is_dir() else None
            if state is True or (state is None and running and
                                 now - path.stat().st_mtime < 86400):
                report["skipped"].append(f"active or recent unclassified log: {path}")
                return
            remove(path, "logs", size)

        for entry in sorted(logs.iterdir()):
            if _linked(entry):
                report["skipped"].append(f"linked: {entry}")
                continue
            if entry.is_dir() and len(entry.name) == 10 and entry.name[4:5] == "-":
                for run in sorted(entry.iterdir()):
                    consider(run)
                if execute:
                    try:
                        entry.rmdir()
                    except OSError:
                        pass
            else:
                consider(entry)

    if rollback.is_dir():
        entries = []
        for path in rollback.iterdir():
            size, safe = _tree(path)
            if not safe:
                report["skipped"].append(f"linked or inaccessible: {path}")
            else:
                entries.append((path.stat().st_mtime_ns, path.name, path, size))
        entries.sort()
        total = sum(item[3] for item in entries)
        report["rollback_bytes"] = total
        for _, _, path, size in entries:
            if total <= limit:
                break
            if remove(path, "rollback", size):
                total -= size
        report["rollback_remaining_bytes"] = total
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--execute", action="store_true", help="permanently delete eligible entries")
    parser.add_argument("--rollback-only", action="store_true", help="leave logs untouched")
    args = parser.parse_args()
    report = cleanup(purge_logs=not args.rollback_only, execute=args.execute)
    print(json.dumps(report, indent=2))
    return int(bool(report["errors"]))


if __name__ == "__main__":
    raise SystemExit(main())
