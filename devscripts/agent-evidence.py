#!/usr/bin/env python3
"""Extract a bounded action evidence packet from a dev-loop run.

Examples:
  python devscripts/agent-evidence.py 20261231_012402
  python devscripts/agent-evidence.py --run-dir logs/2026-12-31/20261231_012402 --out .dev/evidence/demo
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts.dev_loop.evidence_packet import build_packet, render_markdown


def resolve_run(value: str) -> Path:
    candidate = Path(value)
    if candidate.is_dir() and (candidate / "run.json").is_file():
        return candidate.resolve()
    logs = ROOT / "logs"
    matches = sorted(logs.glob(f"*/{value}")) if logs.is_dir() else []
    matches = [path for path in matches if path.is_dir() and (path / "run.json").is_file()]
    if matches:
        return matches[-1].resolve()
    raise SystemExit(f"run not found: {value}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", nargs="?", help="run id or run directory")
    parser.add_argument("--run-dir", help="explicit run directory")
    parser.add_argument("--spec", help="JSON step specification file")
    parser.add_argument("--out", help="output directory (default: <run>/evidence)")
    parser.add_argument("--json", action="store_true", help="print packet JSON only")
    args = parser.parse_args()
    if not args.run and not args.run_dir:
        parser.error("run or --run-dir is required")
    run_dir = Path(args.run_dir).resolve() if args.run_dir else resolve_run(args.run)
    specs = None
    if args.spec:
        raw = json.loads(Path(args.spec).read_text(encoding="utf-8"))
        specs = raw.get("steps", raw) if isinstance(raw, dict) else raw
    packet = build_packet(run_dir, specs)
    out_dir = Path(args.out).resolve() if args.out else run_dir / "evidence"
    out_dir.mkdir(parents=True, exist_ok=True)
    json_path = out_dir / "packet.json"
    md_path = out_dir / "packet.md"
    json_path.write_text(json.dumps(packet, indent=2), encoding="utf-8")
    md = render_markdown(packet)
    md_path.write_text(md + "\n", encoding="utf-8")
    if args.json:
        print(json.dumps(packet, indent=2))
    else:
        print(md)
        print(f"Packet: {json_path}")
    return 0 if packet["summary"]["failed"] == 0 else 2


if __name__ == "__main__":
    raise SystemExit(main())
