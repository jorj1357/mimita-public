#!/usr/bin/env python3
"""Symbolize MiMITA crash-report module offsets using GNU ld map files.

Usage:
  python devscripts/symbolize_crash.py .dev/crashes/<run>/crash-*.txt

Maps produced by this wave:
  build/mimita-exe.map
  build/game/generation-<N>/game-g<N>.map
"""
from __future__ import annotations

import argparse
import bisect
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STACK_RE = re.compile(r"^\s*\d+\s+([^\s+]+)\+0x([0-9a-fA-F]+)")
MAP_SYM_RE = re.compile(r"^\s+0x([0-9a-fA-F]+)\s+([A-Za-z_.$][^\s]*)\s*$")


def pe_image_base(path: Path) -> int:
    try:
        data = path.read_bytes()[:4096]
        if data[:2] != b"MZ":
            return 0
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            return 0
        opt = pe + 24
        magic = struct.unpack_from("<H", data, opt)[0]
        if magic == 0x20B:  # PE32+
            return struct.unpack_from("<Q", data, opt + 24)[0]
        if magic == 0x10B:
            return struct.unpack_from("<I", data, opt + 28)[0]
    except OSError:
        pass
    return 0


def load_map(path: Path) -> tuple[list[int], list[str]]:
    addrs: list[int] = []
    names: list[str] = []
    if not path.is_file():
        return addrs, names
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        addr = None
        name = None
        m = MAP_SYM_RE.match(line)
        if m:
            addr = int(m.group(1), 16)
            name = m.group(2)
        else:
            # lld --map format: "ADDR SIZE ALIGN   Symbol" or "... file.o:(.text)"
            parts = line.split(None, 3)
            if len(parts) >= 4 and re.fullmatch(r"[0-9a-fA-F]{4,16}", parts[0]) and \
               re.fullmatch(r"[0-9a-fA-F]{4,16}", parts[1]) and \
               re.fullmatch(r"[0-9]+", parts[2]):
                candidate = parts[3].strip()
                if candidate and ":(" not in candidate and not candidate.startswith("."):
                    addr = int(parts[0], 16)
                    name = candidate
        if addr is None or not name:
            continue
        if addrs and addr == addrs[-1]:
            # Keep the most specific/last symbol at an identical address.
            names[-1] = name
            continue
        if addrs and addr < addrs[-1]:
            continue
        addrs.append(addr)
        names.append(name)
    return addrs, names


def resolve(addrs: list[int], names: list[str], offset: int, image_base: int,
            is_exe: bool) -> str:
    targets = [offset]
    if is_exe and image_base:
        targets.append(image_base + offset)
    for target in targets:
        idx = bisect.bisect_right(addrs, target) - 1
        if idx >= 0:
            delta = target - addrs[idx]
            if delta < 0x400000:
                return f"{names[idx]}+0x{delta:x} (map 0x{addrs[idx]:x})"
    return "unresolved"


def symbolize(report: Path) -> list[str]:
    lines = report.read_text(encoding="utf-8", errors="replace").splitlines()
    out = [f"# symbolized {report}"]
    for line in lines:
        if line.startswith(("Timestamp", "Process ID", "Exception:", "Location:")):
            out.append(line)
        m = STACK_RE.match(line)
        if not m:
            continue
        module = m.group(1)
        off = int(m.group(2), 16)
        low = module.lower()
        if low == "mimita.exe":
            map_path = ROOT / "build" / "mimita-exe.map"
            exe = ROOT / ".dev" / "current" / "mimita.exe"
            addrs, names = load_map(map_path)
            sym = resolve(addrs, names, off, pe_image_base(exe), True)
            out.append(f"  {module}+0x{off:x} -> {sym}")
        else:
            gm = re.match(r"game-g(\d+)\.dll", low)
            if gm:
                gen = gm.group(1)
                map_path = ROOT / "build" / "game" / f"generation-{gen}" / f"game-g{gen}.map"
                dll = ROOT / "build" / "game" / f"generation-{gen}" / f"game-g{gen}.dll"
                addrs, names = load_map(map_path)
                sym = resolve(addrs, names, off, pe_image_base(dll), False)
                out.append(f"  {module}+0x{off:x} -> {sym}")
    return out


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("reports", nargs="+")
    args = parser.parse_args()
    for item in args.reports:
        for line in symbolize(Path(item)):
            print(line)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
