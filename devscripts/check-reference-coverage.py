#!/usr/bin/env python3
"""Check that declared public names have a consumer in code.

This is the generic search-coverage guard behind the vehicle-control check.
A domain in `config/coverage/reference-domains.json` names a source of public
names (JSON keys/values, required items, or globs) and the roots that must
consume them. The checker reports every item as consumed, a known gap, or
missing. Missing items fail the process unless they are declared known gaps.

The same engine works for control actions, events, packets, commands, map
keys, or any other named contract. Add a domain instead of writing another
one-off search script.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path
from typing import Any, Iterable

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent
sys.path.insert(0, str(SCRIPT_DIR))

from jsonc import load as load_jsonc  # noqa: E402


def get_path(node: Any, path: list[str]) -> Any:
    current = node
    for part in path:
        if not isinstance(current, dict) or part not in current:
            return None
        current = current[part]
    return current


def add_name(items: dict[str, dict[str, Any]], name: str, source: str) -> None:
    name = name.strip()
    if not name:
        return
    entry = items.setdefault(
        name, {"name": name, "sources": set(), "known_gap": None, "issue": ""}
    )
    entry["sources"].add(source)


def collect_source(
    items: dict[str, dict[str, Any]],
    source: dict[str, Any],
    root: Path,
    ignore: set[str],
) -> set[str]:
    files: list[Path] = []
    if "file" in source:
        files.append(root / source["file"])
    for pattern in source.get("glob", []) if isinstance(source.get("glob"), list) else [source.get("glob")]:
        if pattern:
            files.extend(sorted(root.glob(pattern)))
    if "files" in source:
        files.extend(root / value for value in source["files"])

    source_files: set[str] = set()
    extracts = source.get("extract", ["keys"])
    if "path" not in source:
        return source_files

    for path in files:
        if not path.is_file():
            continue
        try:
            data = load_jsonc(path)
        except Exception as exc:  # noqa: BLE001 - report the manifest problem
            raise SystemExit(f"reference-coverage: cannot read {path}: {exc}")
        node = get_path(data, source["path"])
        if node is None:
            continue
        rel = str(path.relative_to(root)).replace("\\", "/")
        source_files.add(rel)

        names: list[str] = []
        if isinstance(node, dict):
            if "keys" in extracts:
                names.extend(str(key) for key in node.keys())
            if "values" in extracts:
                names.extend(str(value) for value in node.values() if isinstance(value, str))
        elif isinstance(node, list):
            for value in node:
                if isinstance(value, str):
                    names.append(value)
                elif isinstance(value, dict) and isinstance(value.get("name"), str):
                    names.append(value["name"])

        for name in names:
            if name not in ignore:
                add_name(items, name, rel)
    return source_files


def collect_required(
    items: dict[str, dict[str, Any]], required: Iterable[Any]
) -> None:
    for entry in required:
        if isinstance(entry, str):
            add_name(items, entry, "required")
            continue
        if not isinstance(entry, dict) or not isinstance(entry.get("name"), str):
            continue
        name = entry["name"].strip()
        if not name:
            continue
        add_name(items, name, "required")
        items[name]["known_gap"] = entry.get("known_gap")
        items[name]["issue"] = entry.get("issue", "")
        items[name]["proof_event"] = entry.get("proof_event", "")


def iter_files(roots: Iterable[Path], extensions: set[str]) -> Iterable[Path]:
    for root in roots:
        if root.is_file():
            if root.suffix.lower() in extensions:
                yield root
            continue
        if not root.is_dir():
            continue
        for path in root.rglob("*"):
            if path.is_file() and path.suffix.lower() in extensions:
                yield path


def load_corpus(
    roots: Iterable[Path], extensions: set[str], exclude: set[str], repo_root: Path
) -> list[tuple[str, list[str]]]:
    corpus: list[tuple[str, list[str]]] = []
    for path in iter_files(roots, extensions):
        try:
            rel = str(path.relative_to(repo_root)).replace("\\", "/")
        except ValueError:
            continue
        if rel in exclude:
            continue
        try:
            text = path.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        corpus.append((rel, text.splitlines()))
    return corpus


def compile_name(name: str) -> re.Pattern[str]:
    escaped = re.escape(name)
    return re.compile(rf'(?<![\w-])"{escaped}"(?![\w-])|(?<![\w-]){escaped}(?![\w-])')


def find_consumers(
    name: str, corpus: list[tuple[str, list[str]]], limit: int = 4
) -> tuple[list[str], int]:
    pattern = compile_name(name)
    files: list[str] = []
    lines = 0
    seen: set[str] = set()
    for rel, text_lines in corpus:
        matched = False
        for line in text_lines:
            # A plain substring check is much cheaper than the regex and
            # skips the overwhelming majority of lines.
            if name not in line:
                continue
            if pattern.search(line):
                lines += 1
                matched = True
        if matched and rel not in seen:
            seen.add(rel)
            if len(files) < limit:
                files.append(rel)
    return files, lines


def load_manifest(path: Path) -> dict[str, Any]:
    try:
        data = load_jsonc(path)
    except Exception as exc:  # noqa: BLE001
        raise SystemExit(f"reference-coverage: cannot read manifest {path}: {exc}")
    if not isinstance(data, dict) or not isinstance(data.get("domains"), list):
        raise SystemExit(f"reference-coverage: {path} must contain a domains list")
    return data


def run(args: argparse.Namespace) -> int:
    root = Path(args.root).resolve()
    manifest_path = (root / args.manifest).resolve() if not Path(args.manifest).is_absolute() else Path(args.manifest)
    manifest = load_manifest(manifest_path)
    defaults = manifest.get("defaults", {})
    default_roots = defaults.get("consumer_roots", ["src"])
    default_extensions = {value.lower() for value in defaults.get("extensions", [".cpp", ".h"])}
    default_proof_roots = defaults.get("proof_roots", ["src"])

    selected = manifest["domains"]
    if args.domain:
        wanted = set(args.domain)
        selected = [domain for domain in selected if domain.get("id") in wanted]
        if not selected:
            raise SystemExit(
                "reference-coverage: no matching domain: " + ", ".join(sorted(wanted))
            )

    if args.list_domains:
        for domain in selected:
            print(f"{domain.get('id', '?')}: {domain.get('description', '')}")
        return 0

    report: list[dict[str, Any]] = []
    exit_code = 0
    for domain in selected:
        items: dict[str, dict[str, Any]] = {}
        ignore = set(domain.get("ignore", []))
        source_files: set[str] = set()
        for source in domain.get("sources", []):
            source_files |= collect_source(items, source, root, ignore)
        collect_required(items, domain.get("required_items", []))

        consumer_roots = [root / value for value in domain.get("consumer_roots", default_roots)]
        proof_roots = [root / value for value in domain.get("proof_roots", default_proof_roots)]
        extensions = {value.lower() for value in domain.get("extensions", default_extensions)}
        corpus = load_corpus(consumer_roots, extensions, source_files, root)
        proof_corpus = (
            corpus
            if proof_roots == consumer_roots
            else load_corpus(proof_roots, extensions, source_files, root)
        )

        for name in sorted(items, key=str.lower):
            entry = items[name]
            consumers, line_hits = find_consumers(name, corpus)
            proof_event = entry.get("proof_event") or domain.get("proof_event", "")
            proof_hits = (
                find_consumers(proof_event, proof_corpus)[1] if proof_event else 0
            )

            if consumers:
                status = "consumed"
                if args.require_proof and proof_event and not proof_hits:
                    status = "no-proof"
            elif entry.get("known_gap"):
                status = "known-gap"
            else:
                status = "missing"

            if status == "missing" or (status == "no-proof" and args.strict):
                exit_code = 1
            if status == "known-gap" and args.strict:
                exit_code = 1

            report.append(
                {
                    "domain": domain.get("id", ""),
                    "item": name,
                    "status": status,
                    "consumers": consumers,
                    "line_hits": line_hits,
                    "sources": sorted(entry["sources"]),
                    "known_gap": entry.get("known_gap") or "",
                    "issue": entry.get("issue") or "",
                    "proof_event": proof_event,
                    "proof_hits": proof_hits,
                }
            )

    if args.json:
        print(json.dumps({"root": str(root), "items": report}, indent=2))
        return exit_code

    totals = {"consumed": 0, "known-gap": 0, "missing": 0, "no-proof": 0}
    for item in report:
        totals[item["status"]] = totals.get(item["status"], 0) + 1

    print(
        "Reference coverage: "
        f"{len(report)} items, "
        f"{totals.get('consumed', 0)} consumed, "
        f"{totals.get('known-gap', 0)} known gap, "
        f"{totals.get('missing', 0)} missing, "
        f"{totals.get('no-proof', 0)} no proof"
    )

    current_domain = None
    for item in report:
        if item["domain"] != current_domain:
            current_domain = item["domain"]
            print(f"\nDomain: {current_domain}")
            print(f"{'STATUS':<10} {'ITEM':<28} CONSUMERS")
        consumers = ", ".join(item["consumers"]) if item["consumers"] else "-"
        if item["status"] == "known-gap":
            consumers = f"known gap: {item['known_gap']}"
        print(f"{item['status']:<10} {item['item']:<28} {consumers}")
        if args.verbose and item["consumers"]:
            print(f"{'':10} {'':28} line hits: {item['line_hits']}")

    if exit_code:
        print("\nReference coverage failed: add a consumer or declare a known gap.")
    return exit_code


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Check that declared names have a runtime consumer."
    )
    parser.add_argument(
        "--manifest",
        default="config/coverage/reference-domains.json",
        help="coverage manifest path (default: config/coverage/reference-domains.json)",
    )
    parser.add_argument(
        "--domain",
        action="append",
        help="only check this domain (repeatable)",
    )
    parser.add_argument(
        "--root",
        default=str(REPO_ROOT),
        help="repository root (default: parent of devscripts)",
    )
    parser.add_argument("--json", action="store_true", help="emit machine-readable JSON")
    parser.add_argument("--list-domains", action="store_true", help="list domains and exit")
    parser.add_argument(
        "--require-proof",
        action="store_true",
        help="a declared proof_event must also appear in code",
    )
    parser.add_argument(
        "--strict",
        action="store_true",
        help="fail on known gaps and missing proof events",
    )
    parser.add_argument("--verbose", action="store_true", help="show line hit counts")
    return parser


def main() -> int:
    return run(build_parser().parse_args())


if __name__ == "__main__":
    raise SystemExit(main())
