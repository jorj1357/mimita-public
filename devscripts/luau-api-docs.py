#!/usr/bin/env python3
"""Generate Luau API documentation and editor completion from one registry.

The registry at config/luau/capabilities.json is the reviewed declaration. This
script validates the registry schema, binding coverage, source locations and
emitted proof events, then writes a human-readable reference and a Lua
completion stub. It does not execute a script or claim runtime proof.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REGISTRY = ROOT / "config" / "luau" / "capabilities.json"
DOCS = ROOT / "docs" / "specs" / "mods" / "luau-api-reference.md"
STUB = ROOT / "config" / "luau" / "mimita-api.luau"
SOURCE_HOST = ROOT / "src" / "luau" / "luau-script-host.cpp"

REQUIRED = (
    "name", "version", "namespace", "kind", "context", "contexts",
    "capability", "permission", "args", "result", "source_location",
    "owner", "description", "side_effects", "reversibility",
    "persistent_state", "emitted_events", "example", "remote_safe",
)
FORBIDDEN_NAMESPACES = {
    "os", "io", "fs", "filesystem", "file", "process", "shell", "native",
    "debug", "require", "package", "exec", "system",
}


def _strings_in_source(root: Path) -> str:
    parts: list[str] = []
    src = root / "src"
    if src.is_dir():
        for path in src.rglob("*"):
            if path.suffix.lower() in {".cpp", ".cc", ".c", ".h", ".hpp", ".inl"}:
                try:
                    parts.append(path.read_text(encoding="utf-8", errors="ignore"))
                except OSError:
                    continue
    return "\n".join(parts)


def scan_lua_bindings(root: Path) -> set[str]:
    host = root / "src" / "luau" / "luau-script-host.cpp"
    if not host.is_file():
        return set()
    text = host.read_text(encoding="utf-8", errors="ignore")
    bindings: set[str] = set()
    for match in re.finditer(
            r'\{\s*"([^"]*)"\s*,\s*"([^"]+)"\s*,\s*api_[A-Za-z0-9_]+\s*\}', text):
        namespace, name = match.group(1), match.group(2)
        bindings.add(f"{namespace}.{name}" if namespace else name)
    if re.search(r'lua_pushcfunction\(L,\s*api_wait,\s*"wait"\)', text):
        bindings.add("wait")
    return bindings


def validate_registry_data(data: dict, root: Path = ROOT) -> list[str]:
    issues: list[str] = []
    if not isinstance(data, dict):
        return ["registry root must be an object"]
    if data.get("schema_version") != 2:
        issues.append("registry schema_version must be 2")
    entries = data.get("entries")
    if not isinstance(entries, list) or not entries:
        return issues + ["capabilities registry has no entries"]
    seen: set[str] = set()
    lua_entries: set[str] = set()
    source_text: str | None = None
    for entry in entries:
        if not isinstance(entry, dict):
            issues.append("registry entry must be an object")
            continue
        name = str(entry.get("name") or "?")
        missing = [key for key in REQUIRED if key not in entry]
        if missing:
            issues.append(f"{name}: missing required fields {missing}")
        if name in seen:
            issues.append(f"{name}: duplicate capability name")
        seen.add(name)
        kind = entry.get("kind")
        if kind not in {"lua", "console"}:
            issues.append(f"{name}: kind must be lua or console")
        namespace = str(entry.get("namespace") or "")
        if not namespace:
            issues.append(f"{name}: missing namespace")
        if namespace.lower() in FORBIDDEN_NAMESPACES:
            issues.append(f"{name}: forbidden native/OS/filesystem namespace {namespace!r}")
        if name.lower().split(".")[0] in FORBIDDEN_NAMESPACES:
            issues.append(f"{name}: forbidden native/OS/filesystem capability name")
        if not str(entry.get("owner") or "").strip():
            issues.append(f"{name}: missing owner")
        source_location = str(entry.get("source_location") or "").strip()
        if not source_location:
            issues.append(f"{name}: missing source_location")
        else:
            path_part = source_location.split(":", 1)[0]
            if not (root / path_part).exists():
                issues.append(f"{name}: source_location does not exist: {path_part}")
        for field in ("description", "permission", "side_effects",
                      "reversibility", "example"):
            if not str(entry.get(field) or "").strip():
                issues.append(f"{name}: missing {field}")
        if "result" not in entry and "returns" not in entry:
            issues.append(f"{name}: missing result/returns")
        if str(entry.get("result") or entry.get("returns") or "").strip() == "":
            issues.append(f"{name}: missing result/returns")
        if not isinstance(entry.get("persistent_state"), bool):
            issues.append(f"{name}: persistent_state must be boolean")
        if not isinstance(entry.get("remote_safe"), bool):
            issues.append(f"{name}: remote_safe must be boolean")
        elif entry.get("remote_safe"):
            # A remote-safe capability must be a read-only, non-persistent
            # query. Mutating capabilities stay local unless a future owner
            # contract adds an explicit policy carrier.
            if entry.get("reversibility") != "read-only":
                issues.append(
                    f"{name}: remote_safe capability must be read-only "
                    f"(reversibility={entry.get('reversibility')!r})")
            if entry.get("persistent_state") is not False:
                issues.append(
                    f"{name}: remote_safe capability must not change persistent state")
        contexts = entry.get("contexts")
        if not isinstance(contexts, list) or not contexts or not all(
                isinstance(value, str) and value for value in contexts):
            issues.append(f"{name}: contexts must be a non-empty string list")
        args = entry.get("args")
        if not isinstance(args, list):
            issues.append(f"{name}: args must be a list")
        else:
            for index, arg in enumerate(args):
                if not isinstance(arg, dict):
                    issues.append(f"{name}: args[{index}] must be an object")
                    continue
                for field in ("name", "type"):
                    if not str(arg.get(field) or "").strip():
                        issues.append(f"{name}: args[{index}] missing {field}")
                if "required" not in arg or not isinstance(arg["required"], bool):
                    issues.append(f"{name}: args[{index}] missing boolean required")
                if "default" not in arg:
                    issues.append(f"{name}: args[{index}] missing default")
        events = entry.get("emitted_events")
        if not isinstance(events, list) or not events:
            issues.append(f"{name}: emitted_events must be a non-empty list")
        else:
            if source_text is None:
                source_text = _strings_in_source(root)
            for event in events:
                if not isinstance(event, str) or not event.strip():
                    issues.append(f"{name}: invalid emitted event entry")
                    continue
                if f'"{event}"' not in source_text:
                    issues.append(
                        f"{name}: emitted event has no source emitter literal: {event}")
        if kind == "lua":
            lua_entries.add(name)

    declared_lua = {str(entry.get("name")) for entry in entries
                    if isinstance(entry, dict) and entry.get("kind") == "lua"}
    bindings = scan_lua_bindings(root)
    if bindings:
        for bound in sorted(bindings - declared_lua):
            issues.append(f"undocumented binding: {bound}")
        for entry in sorted(declared_lua - bindings):
            issues.append(f"registry entry without binding: {entry}")
    return issues


def load_entries(registry_path: Path = REGISTRY,
                 root: Path = ROOT) -> tuple[list[dict], list[str]]:
    if not registry_path.is_file():
        raise SystemExit(f"missing registry: {registry_path}")
    data = json.loads(registry_path.read_text(encoding="utf-8"))
    issues = validate_registry_data(data, root)
    return data.get("entries", []), issues


def render_docs(entries: list[dict]) -> str:
    lines = [
        "# Luau capability reference (generated)",
        "",
        "Status: generated from `config/luau/capabilities.json` (schema v2). Do",
        "not edit by hand; run `python devscripts/luau-api-docs.py`. The registry",
        "is the reviewed declaration behind the Luau dispatcher, the console",
        "`functions` commands, editor completion, and this reference. It does not",
        "claim runtime proof.",
        "",
        "## Registry summary",
        "",
        "| API | Namespace | Kind | Context | Permission | Remote-safe | Emitted events |",
        "|---|---|---|---|---|---|---|",
    ]
    for entry in entries:
        events = ", ".join(f"`{value}`" for value in entry["emitted_events"])
        lines.append(
            "| `{name}` | {namespace} | {kind} | {context} | `{permission}` | "
            "{remote} | {events} |".format(
                name=entry["name"],
                namespace=entry["namespace"],
                kind=entry["kind"],
                context="+".join(entry["contexts"]),
                permission=entry["permission"],
                remote="yes" if entry["remote_safe"] else "no",
                events=events,
            ))
    lines.extend(["", "## Descriptions and signatures", ""])
    for entry in entries:
        lines.append(f"### `{entry['name']}` (v{entry['version']})")
        lines.append("")
        lines.append(entry["description"])
        lines.append("")
        arg_text = ", ".join(
            "{name}: {type}{opt}{default}".format(
                name=arg["name"],
                type=arg["type"],
                opt="?" if not arg["required"] else "",
                default=("" if arg.get("default") is None else f" = {arg['default']}"),
            ) for arg in entry["args"]
        )
        lines.append(f"`{entry['name']}({arg_text}) -> {entry['result']}`")
        lines.append("")
        lines.append(f"- Namespace: `{entry['namespace']}`")
        lines.append(f"- Kind: {entry['kind']}")
        lines.append(f"- Context: {'+'.join(entry['contexts'])}")
        lines.append(f"- Source: `{entry['source_location']}`")
        lines.append(f"- Owner: `{entry['owner']}`")
        lines.append(f"- Permission: `{entry['permission']}`")
        lines.append(f"- Remote-safe: {'yes' if entry['remote_safe'] else 'no'}")
        lines.append(f"- Side effects: {entry['side_effects']}")
        lines.append(f"- Reversibility: {entry['reversibility']}")
        lines.append(
            f"- Persistent state: {'yes' if entry['persistent_state'] else 'no'}")
        lines.append("- Emitted events: " + ", ".join(
            f"`{value}`" for value in entry["emitted_events"]))
        lines.append(f"- Example: `{entry['example']}`")
        if entry.get("failure"):
            lines.append(f"- Failure: {entry['failure']}")
        if entry["args"]:
            lines.append("")
            lines.append("| Arg | Type | Required | Default | Description |")
            lines.append("|---|---|---|---|---|")
            for arg in entry["args"]:
                default = "" if arg.get("default") is None else str(arg["default"])
                lines.append(
                    f"| `{arg['name']}` | `{arg['type']}` | "
                    f"{'yes' if arg['required'] else 'no'} | `{default}` | "
                    f"{arg.get('description', '')} |"
                )
        lines.append("")
    return "\n".join(lines) + "\n"


def render_stub(entries: list[dict]) -> str:
    lines = [
        "-- Generated from config/luau/capabilities.json by",
        "-- devscripts/luau-api-docs.py. Completion/documentation stub only.",
        "-- Registry schema v2; remote_safe and permission metadata live in JSON.",
        "local mimita = {}",
    ]
    namespaces: set[str] = set()
    for entry in entries:
        name = entry["name"]
        if "." in name:
            namespace, field = name.split(".", 1)
            if namespace not in namespaces:
                lines.append(f"mimita.{namespace} = mimita.{namespace} or {{}}")
                namespaces.add(namespace)
            signature = ", ".join(
                arg["name"] for arg in entry["args"]
                if arg["name"] != "..." and not arg["name"].startswith("options"))
            lines.append(f"function mimita.{namespace}.{field}({signature}) end")
        else:
            signature = ", ".join(
                arg["name"] for arg in entry["args"]
                if arg["name"] != "..." and not arg["name"].startswith("options"))
            target = "" if name == "wait" else "mimita."
            lines.append(f"function {target}{name}({signature}) end")
    return "\n".join(lines) + "\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default=str(ROOT))
    parser.add_argument("--registry", default=None)
    parser.add_argument("--docs", default=None)
    parser.add_argument("--stub", default=None)
    parser.add_argument("--check", action="store_true",
                        help="fail when generated docs/stub differ from the registry")
    args = parser.parse_args(argv)

    root = Path(args.root).resolve()
    registry_path = Path(args.registry) if args.registry else root / "config/luau/capabilities.json"
    docs_path = Path(args.docs) if args.docs else root / "docs/specs/mods/luau-api-reference.md"
    stub_path = Path(args.stub) if args.stub else root / "config/luau/mimita-api.luau"

    entries, issues = load_entries(registry_path, root)
    if issues:
        print("luau-api-docs: registry validation failed:", file=sys.stderr)
        for issue in issues:
            print(f"  - {issue}", file=sys.stderr)
        return 1
    docs_text = render_docs(entries)
    stub_text = render_stub(entries)
    if args.check:
        stale: list[str] = []
        if not docs_path.is_file() or docs_path.read_text(encoding="utf-8") != docs_text:
            stale.append(str(docs_path))
        if not stub_path.is_file() or stub_path.read_text(encoding="utf-8") != stub_text:
            stale.append(str(stub_path))
        if stale:
            print("luau-api-docs: stale generated files: " + ", ".join(stale),
                  file=sys.stderr)
            return 1
        print(f"luau-api-docs: {len(entries)} entries valid and generated files current")
        return 0
    docs_path.parent.mkdir(parents=True, exist_ok=True)
    stub_path.parent.mkdir(parents=True, exist_ok=True)
    docs_path.write_text(docs_text, encoding="utf-8")
    stub_path.write_text(stub_text, encoding="utf-8")
    print(f"luau-api-docs: {len(entries)} entries -> {docs_path}, {stub_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
