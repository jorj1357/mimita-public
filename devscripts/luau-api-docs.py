#!/usr/bin/env python3
"""Generate Luau API documentation and editor completion from one registry.

The registry at config/luau/capabilities.json is the reviewed declaration. This
script writes a human-readable reference and a Lua completion stub; it does not
execute a script or claim runtime proof.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REGISTRY = ROOT / "config" / "luau" / "capabilities.json"
DOCS = ROOT / "docs" / "specs" / "mods" / "luau-api-reference.md"
STUB = ROOT / "config" / "luau" / "mimita-api.luau"

REQUIRED = ("name", "version", "context", "capability", "args", "result",
            "owner", "authority", "failure", "proof_event")


def load_entries() -> list[dict]:
    data = json.loads(REGISTRY.read_text(encoding="utf-8"))
    entries = data.get("entries", [])
    if not isinstance(entries, list) or not entries:
        raise SystemExit("capabilities registry has no entries")
    seen = set()
    for entry in entries:
        missing = [key for key in REQUIRED if key not in entry]
        if missing:
            raise SystemExit(f"{entry.get('name', '?')}: missing {missing}")
        name = entry["name"]
        if name in seen:
            raise SystemExit(f"duplicate capability {name}")
        seen.add(name)
    return entries


def write_docs(entries: list[dict]) -> None:
    lines = [
        "# Luau capability reference (generated)",
        "",
        "Status: generated from `config/luau/capabilities.json`. Do not edit by",
        "hand; run `python devscripts/luau-api-docs.py`. The registry is the",
        "reviewed declaration behind the Luau dispatcher, editor completion, and",
        "this reference. It does not claim runtime proof.",
        "",
        "| API | Context | Owner | Authority | Proof event |",
        "|---|---|---|---|---|",
    ]
    for entry in entries:
        lines.append(
            "| `{name}` | {context} | `{owner}` | {authority} | `{proof}` |".format(
                name=entry["name"],
                context=entry["context"],
                owner=entry["owner"],
                authority=entry["authority"],
                proof=entry["proof_event"],
            )
        )
    lines.extend(["", "## Signatures", ""])
    for entry in entries:
        args = ", ".join(entry["args"]) if entry["args"] else ""
        lines.append(f"### `{entry['name']}` (v{entry['version']})")
        lines.append("")
        lines.append(f"`{entry['name']}({args}) -> {entry['result']}`")
        lines.append("")
        lines.append(f"- Context: {entry['context']}")
        lines.append(f"- Failure: {entry['failure']}")
        lines.append("")
    DOCS.write_text("\n".join(lines) + "\n", encoding="utf-8")


def write_stub(entries: list[dict]) -> None:
    lines = [
        "-- Generated from config/luau/capabilities.json by",
        "-- devscripts/luau-api-docs.py. Completion/documentation stub only.",
        "local mimita = {}",
    ]
    for entry in entries:
        name = entry["name"]
        if "." in name:
            namespace, field = name.split(".", 1)
            lines.append(f"mimita.{namespace} = mimita.{namespace} or {{}}")
            signature = ", ".join(
                arg.split(":")[0].strip() for arg in entry["args"])
            lines.append(
                f"function mimita.{namespace}.{field}({signature}) end")
        else:
            signature = ", ".join(
                arg.split(":")[0].strip() for arg in entry["args"])
            lines.append(f"function mimita.{name}({signature}) end")
    STUB.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main() -> int:
    entries = load_entries()
    if not REGISTRY.exists():
        print(f"missing registry: {REGISTRY}", file=sys.stderr)
        return 1
    write_docs(entries)
    write_stub(entries)
    print(f"luau-api-docs: {len(entries)} entries -> {DOCS.relative_to(ROOT)}, "
          f"{STUB.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
