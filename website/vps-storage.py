#!/usr/bin/env python3
"""Read-only VPS storage browser.

Run from the repository root:
    python website/vps-storage.py
    python website/vps-storage.py --path /var/log --once
    python website/vps-storage.py --path /root --all

Uses the existing OpenSSH configuration for mimita-vps. To open a normal
terminal session instead, run ssh mimita-vps.
"""

import argparse
import json
import posixpath
import re
import shlex
import subprocess
import sys

# Owner spec: docs/specs/website/vps-storage-viewer.md (R-VPS-STORAGE-VIEW-01)
# Runs on the VPS through SSH. It reads sizes and names only.
REMOTE = r"""
import json, os, shutil, subprocess, sys

path = sys.argv[1]
blocked = ("/proc", "/sys", "/dev", "/run")
def forbidden(p):
    return any(p == b or p.startswith(b + "/") for b in blocked)

try:
    if not path.startswith("/") or os.path.realpath(path) != path or forbidden(path):
        raise ValueError("Choose an absolute directory without symlinks or virtual system paths.")
    if not os.path.isdir(path):
        raise ValueError("The selected path is not a directory.")
    disk = shutil.disk_usage(path)
    with os.scandir(path) as scan:
        dirs = {e.path for e in scan if e.is_dir(follow_symlinks=False)}
    command = ["du", "-x", "-B1", "--max-depth=1", "--all", "--null",
               "--exclude=/proc", "--exclude=/sys", "--exclude=/dev", "--exclude=/run", "--", path]
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=180)
    entries, total = [], 0
    for record in result.stdout.split(b"\0"):
        if not record:
            continue
        size, name = record.split(b"\t", 1)
        name = os.fsdecode(name)
        if name == path:
            total = int(size)
        else:
            entries.append({"path": name, "bytes": int(size), "directory": name in dirs})
    entries.sort(key=lambda e: (-e["bytes"], e["path"]))
    journal = None
    if path in ("/", "/var/log"):
        try:
            j = subprocess.run(["journalctl", "--disk-usage"], capture_output=True, text=True, timeout=10)
            journal = j.stdout.strip() if j.returncode == 0 else "Journal usage unavailable."
        except (OSError, subprocess.TimeoutExpired):
            journal = "Journal usage unavailable."
    print(json.dumps({"path": path, "disk_total": disk.total, "disk_used": disk.used,
                      "disk_free": disk.free, "directory_bytes": total, "entries": entries,
                      "complete": result.returncode == 0, "journal": journal}))
except (OSError, ValueError, subprocess.TimeoutExpired) as e:
    print(json.dumps({"error": str(e)}))
"""


def size(n):
    """Format allocated bytes for a human."""
    value = float(n)
    for unit in ("B", "KiB", "MiB", "GiB", "TiB"):
        if value < 1024 or unit == "TiB":
            return f"{value:.1f} {unit}"
        value /= 1024


def safe_text(value):
    return "".join(c if c.isprintable() else f"\\x{ord(c):02x}" for c in value)


def snapshot(host, path):
    command = "python3 - " + shlex.quote(path)
    try:
        result = subprocess.run(
            ["ssh", "-T", "-o", "ConnectTimeout=10", host, command],
            input=REMOTE.encode(), stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=210,
        )
    except FileNotFoundError as e:
        raise RuntimeError("OpenSSH was not found. Install or enable the ssh command.") from e
    except subprocess.TimeoutExpired as e:
        raise RuntimeError("SSH or the disk scan timed out.") from e
    if result.returncode:
        detail = result.stderr.decode(errors="replace").strip()[:500]
        raise RuntimeError(detail or f"SSH exited with code {result.returncode}.")
    try:
        data = json.loads(result.stdout)
    except (ValueError, UnicodeError) as e:
        raise RuntimeError("The VPS did not return a valid storage report.") from e
    if "error" in data:
        raise RuntimeError(data["error"])
    return data


def show(data, show_all=False):
    total, used, free = data["disk_total"], data["disk_used"], data["disk_free"]
    print(f"\nFilesystem for {safe_text(data['path'])}")
    print(f"  Total {size(total)}   Used {size(used)}   Available {size(free)}")
    print(f"  Inspected directory {size(data['directory_bytes'])}")
    print("  Sizes use allocated blocks on this filesystem; symlinks are not followed.")
    if data.get("journal"):
        print("  " + safe_text(data["journal"]))
    if not data["complete"]:
        print("  Warning: some entries could not be read. Sizes may be incomplete.")
    entries = data["entries"]
    visible = entries if show_all else entries[:30]
    print("\n   #  Size          Type  Name")
    for i, entry in enumerate(visible, 1):
        kind = "dir " if entry["directory"] else "file"
        print(f"{i:4}  {size(entry['bytes']):>11}  {kind}  {safe_text(posixpath.basename(entry['path']))}")
    if len(visible) < len(entries):
        print(f"  Showing 30 of {len(entries)} entries. Use --all to show all.")
    return visible


def main():
    parser = argparse.ArgumentParser(description="Browse VPS disk usage over read-only SSH.")
    parser.add_argument("--host", default="mimita-vps", help="SSH host alias (default: mimita-vps)")
    parser.add_argument("--path", default="/", help="Absolute VPS directory to inspect")
    parser.add_argument("--once", action="store_true", help="Print one report and exit")
    parser.add_argument("--all", action="store_true", help="Show every immediate entry")
    args = parser.parse_args()
    if not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.@-]*", args.host):
        parser.error("Use an SSH host alias or user@hostname.")
    if not args.path.startswith("/") or "\0" in args.path:
        parser.error("--path must be an absolute VPS path.")
    path = posixpath.normpath(args.path)
    try:
        while True:
            print(f"Connecting to {args.host} and scanning {safe_text(path)} ...", flush=True)
            entries = show(snapshot(args.host, path), args.all)
            if args.once or not sys.stdin.isatty():
                return 0
            while True:
                choice = input("\nDirectory number, u = parent, q = quit: ").strip().lower()
                if choice == "q":
                    return 0
                if choice == "u":
                    path = posixpath.dirname(path) or "/"
                    break
                if choice.isdecimal() and 1 <= int(choice) <= len(entries):
                    entry = entries[int(choice) - 1]
                    if entry["directory"]:
                        path = entry["path"]
                        break
                    print("That entry is a file.")
                else:
                    print("Choose a listed number, u, or q.")
    except (RuntimeError, OSError) as e:
        print("Storage viewer:", safe_text(str(e)), file=sys.stderr)
        return 1
    except (KeyboardInterrupt, EOFError):
        print("\nStopped.")
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
