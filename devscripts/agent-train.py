#!/usr/bin/env python3
"""Coordination-only build train: open, join, ready, resolve, seal, status.

This is the P0 train layer from docs/specs/dev-loop/agent-build-queue.md. It
coordinates N agents onto one build request and records the sealed manifest.
It does not compile, touch the dev-loop daemon, or bypass build approval.

State: .dev/agent-coord/trains/<train-id>.json
"""

from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import sys
import uuid
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TRAINS = ROOT / ".dev" / "agent-coord" / "trains"


def now_utc() -> str:
    return datetime.now(timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def train_path(train_id: str) -> Path:
    return TRAINS / f"{train_id}.json"


def load(train_id: str) -> dict:
    path = train_path(train_id)
    if not path.is_file():
        raise SystemExit(f"train not found: {train_id}")
    return json.loads(path.read_text(encoding="utf-8"))


def save(train: dict) -> None:
    TRAINS.mkdir(parents=True, exist_ok=True)
    path = train_path(str(train["train_id"]))
    tmp = path.with_suffix(".json.tmp")
    tmp.write_text(json.dumps(train, indent=2, sort_keys=True) + "\n",
                   encoding="utf-8")
    tmp.replace(path)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def open_train(args: argparse.Namespace) -> dict:
    train_id = args.train or f"train-{uuid.uuid4().hex[:12]}"
    train = {
        "train_id": train_id,
        "issue_id": args.issue or "",
        "purpose": args.purpose or "",
        "state": "open",
        "created_utc": now_utc(),
        "participants": [],
        "conflicts": {},
        "seal": {},
        "build_request_id": "",
    }
    save(train)
    return train


def join(train: dict, agent: str, paths: list[str]) -> dict:
    if train["state"] not in ("open", "joined"):
        raise SystemExit(f"train is {train['state']}; cannot join")
    participants = {row["agent"]: row for row in train["participants"]}
    row = participants.get(agent)
    if row is None:
        row = {"agent": agent, "paths": [], "ready": False,
               "joined_utc": now_utc(), "ready_utc": ""}
        train["participants"].append(row)
    for path in paths:
        if path not in row["paths"]:
            row["paths"].append(path)
        for other in train["participants"]:
            if other["agent"] != agent and path in other["paths"]:
                train["conflicts"].setdefault(path, {
                    "path": path, "agents": sorted({agent, other["agent"]}),
                    "state": "open", "resolution": "",
                })
    train["state"] = "joined"
    save(train)
    return train


def mark_ready(train: dict, agent: str) -> dict:
    for row in train["participants"]:
        if row["agent"] == agent:
            row["ready"] = True
            row["ready_utc"] = now_utc()
            break
    else:
        raise SystemExit(f"agent not joined: {agent}")
    if train["participants"] and all(row["ready"] for row in train["participants"]):
        train["state"] = "ready"
    save(train)
    return train


def resolve(train: dict, path: str, option: str, note: str, agent: str) -> dict:
    if option not in ("A", "B", "combine", "revert", "split"):
        raise SystemExit("option must be A, B, combine, revert, or split")
    conflict = train["conflicts"].get(path)
    if conflict is None:
        conflict = {"path": path, "agents": [agent], "state": "open"}
        train["conflicts"][path] = conflict
    conflict["state"] = "resolved"
    conflict["resolution"] = {"option": option, "note": note,
                              "by": agent, "resolved_utc": now_utc()}
    save(train)
    return train


def seal(train: dict, agent: str) -> dict:
    if train["state"] == "sealed" and train.get("build_request_id"):
        return train
    if not train["participants"]:
        raise SystemExit("no participants")
    not_ready = [row["agent"] for row in train["participants"]
                 if not row["ready"]]
    if not_ready:
        raise SystemExit("not ready: " + ", ".join(not_ready))
    open_conflicts = [path for path, row in train["conflicts"].items()
                      if row.get("state") != "resolved"]
    if open_conflicts:
        raise SystemExit("unresolved conflicts: " + ", ".join(open_conflicts))
    paths = sorted({path for row in train["participants"]
                    for path in row["paths"]})
    manifest = {}
    for path in paths:
        target = ROOT / path
        if not target.is_file():
            raise SystemExit(f"sealed path missing: {path}")
        manifest[path] = {"sha256": sha256(target),
                          "byte_length": target.stat().st_size}
    train["state"] = "sealed"
    train["sealed_utc"] = now_utc()
    train["sealed_by"] = agent
    train["manifest"] = manifest
    command = [
        sys.executable, str(ROOT / "devscripts" / "agent-coord.py"),
        "build", "request", "--agent", agent, "--auto",
        "--kind", "integration",
        "--why", f"train {train['train_id']}: {train['purpose']}",
        "--issue", train.get("issue_id") or "issue-141261659b8e",
        "--paths", *paths,
    ]
    try:
        result = subprocess.run(command, cwd=ROOT, capture_output=True,
                                text=True, timeout=120)
        payload = json.loads(result.stdout) if result.stdout.strip() else {}
        train["build_request_id"] = str(payload.get("request") or "")
        train["build_request_status"] = str(
            (payload.get("auto") or {}).get("status")
            or (payload.get("created") or {}).get("status") or "")
    except (OSError, subprocess.SubprocessError, json.JSONDecodeError) as error:
        train["build_request_error"] = str(error)
    save(train)
    return train


def status(train: dict) -> str:
    lines = [
        f"train {train['train_id']} state={train['state']} "
        f"issue={train.get('issue_id') or '-'}",
        f"purpose: {train.get('purpose') or '-'}",
        f"build_request: {train.get('build_request_id') or '-'} "
        f"({train.get('build_request_status') or '-'})",
        "participants:",
    ]
    for row in train["participants"]:
        lines.append(
            f"  {row['agent']} ready={row['ready']} paths={len(row['paths'])}")
    if train["conflicts"]:
        lines.append("conflicts:")
        for path, row in sorted(train["conflicts"].items()):
            lines.append(f"  {path} state={row.get('state')} "
                         f"agents={','.join(row.get('agents') or [])}")
    sealed = train.get("manifest") or {}
    if sealed:
        lines.append(f"sealed paths: {len(sealed)}")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("open")
    p.add_argument("--agent", required=True)
    p.add_argument("--issue", default="")
    p.add_argument("--purpose", default="")
    p.add_argument("--train", default="")

    p = sub.add_parser("join")
    p.add_argument("train")
    p.add_argument("--agent", required=True)
    p.add_argument("--path", action="append", default=[])

    p = sub.add_parser("ready")
    p.add_argument("train")
    p.add_argument("--agent", required=True)

    p = sub.add_parser("resolve")
    p.add_argument("train")
    p.add_argument("--agent", required=True)
    p.add_argument("--path", required=True)
    p.add_argument("--option", required=True)
    p.add_argument("--note", default="")

    p = sub.add_parser("seal")
    p.add_argument("train")
    p.add_argument("--agent", required=True)

    p = sub.add_parser("status")
    p.add_argument("train")

    p = sub.add_parser("list")
    args = parser.parse_args()

    if args.command == "open":
        train = open_train(args)
        print(status(train))
        return 0
    if args.command == "list":
        TRAINS.mkdir(parents=True, exist_ok=True)
        for path in sorted(TRAINS.glob("*.json")):
            train = json.loads(path.read_text(encoding="utf-8"))
            print(status(train))
            print()
        return 0
    train = load(args.train)
    if args.command == "join":
        train = join(train, args.agent, args.path)
    elif args.command == "ready":
        train = mark_ready(train, args.agent)
    elif args.command == "resolve":
        train = resolve(train, args.path, args.option, args.note, args.agent)
    elif args.command == "seal":
        train = seal(train, args.agent)
    print(status(train))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
