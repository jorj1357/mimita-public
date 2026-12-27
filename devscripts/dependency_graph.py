#!/usr/bin/env python3
"""Report compiler-derived source and header dependencies for one checkout."""

from __future__ import annotations

import argparse
import json
import posixpath
import re
import sys
from collections import Counter, defaultdict
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANIFEST_PATH = ROOT / "build" / "source-manifest.json"
DEFAULT_REPORT = ROOT / "build" / "reports" / "dependency-graph.json"
DEFAULT_FANOUT_ALLOWLIST = ROOT / "config" / "header-fanout-allowlist.json"
SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx"}
HEADER_SUFFIXES = {".h", ".hh", ".hpp", ".hxx", ".inl", ".ipp"}
COLD_OWNERS = {"resident", "bootstrap", "launcher"}
REPO_PREFIXES = ("src/",)
ALL_REPO_PREFIXES = ("src/", "include/", "external/", "tools/", "tests/")


def iso_mtime(path: Path) -> str:
    return datetime.fromtimestamp(path.stat().st_mtime, tz=timezone.utc).isoformat()


def relative(path: Path) -> str:
    root = ROOT.as_posix().rstrip("/")
    text = path.as_posix()
    if text.lower().startswith(root.lower() + "/"):
        return text[len(root) + 1 :].replace("//", "/")
    return ""


def normalize_token(token: str) -> str:
    return token.replace("\\", "/").strip()


def repo_relative_token(token: str) -> str:
    token = normalize_token(token)
    root = ROOT.as_posix().rstrip("/")
    if token.lower().startswith(root.lower() + "/"):
        token = token[len(root) + 1 :]
    elif token.startswith("/") or (len(token) > 2 and token[1] == ":" and token[2] == "/"):
        return ""
    return posixpath.normpath(token.lstrip("./")).replace("//", "/")


def parse_depfile(path: Path, prefixes: tuple[str, ...] = REPO_PREFIXES) -> tuple[str, list[str]] | None:
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    text = re.sub(r"\\\r?\n", " ", text)
    match = re.match(r"^.*?\.o\s*:\s*(.*)$", text, re.S)
    if not match:
        return None
    target = ""
    dependencies: list[str] = []
    for token in match.group(1).split():
        normalized = repo_relative_token(token)
        if not normalized or normalized.endswith(":") or normalized.endswith("pch.h.gch"):
            continue
        if not normalized.startswith(prefixes):
            continue
        dependencies.append(normalized)
    return target, dependencies


def resolve_attempt_path(value: str) -> Path:
    raw = Path(value)
    if raw.is_file():
        return raw
    if not raw.is_absolute():
        candidate = ROOT / raw
        if candidate.is_file():
            return candidate
    directory = ROOT / ".dev" / "build-timings"
    if value.lower() == "latest" and directory.is_dir():
        candidates = [
            path for path in directory.glob("game-dll-*.jsonl")
            if not path.name.endswith(".resource.jsonl")
        ]
        if candidates:
            return max(candidates, key=lambda path: path.stat().st_mtime)
    if directory.is_dir():
        exact = directory / f"{value}.jsonl"
        if exact.is_file():
            return exact
        matches = [
            path for path in directory.glob(f"*{value}*.jsonl")
            if not path.name.endswith(".resource.jsonl")
        ]
        if len(matches) == 1:
            return matches[0]
    raise FileNotFoundError(f"attempt JSONL not found: {value}")


def load_attempt_depfiles(path: Path) -> tuple[list[Path], dict]:
    """Resolve exact compiler depfiles from translation_unit.completed rows."""
    rows = 0
    depfiles: list[Path] = []
    missing: list[str] = []
    unmapped_rows = 0
    attempt_id = ""
    with path.open("r", encoding="utf-8", errors="replace") as stream:
        for line in stream:
            try:
                event = json.loads(line)
            except json.JSONDecodeError:
                continue
            if event.get("event") != "translation_unit.completed":
                continue
            rows += 1
            if not attempt_id:
                attempt_id = str(event.get("build_attempt_id", ""))
            object_path = str(event.get("object_path", ""))
            source_path = str(event.get("path", ""))
            if not object_path:
                unmapped_rows += 1
                continue
            obj = Path(object_path)
            if not obj.is_absolute():
                obj = ROOT / obj
            depfile = obj.with_suffix(".d")
            if depfile.is_file():
                depfiles.append(depfile)
            else:
                missing.append(source_path or str(obj))
    unique = sorted(set(depfiles))
    info = {
        "path": relative(path) or str(path),
        "build_attempt_id": attempt_id,
        "rows": rows,
        "depfiles": len(unique),
        "duplicate_depfile_rows": len(depfiles) - len(unique),
        "missing_depfiles": len(missing),
        "missing_examples": missing[:5],
        "unmapped_rows": unmapped_rows,
    }
    return unique, info


def discover_depfiles(paths: list[str], scan_all: bool = False) -> list[Path]:
    if paths:
        result = []
        for value in paths:
            path = Path(value)
            if not path.is_absolute():
                path = ROOT / path
            if path.is_file():
                result.append(path)
            elif path.is_dir():
                result.extend(path.rglob("*.d"))
        return sorted(set(result))
    if scan_all:
        return sorted((ROOT / "build").rglob("*.d"))
    result: list[Path] = []
    game_objects = ROOT / "build" / "game" / "objects"
    if game_objects.is_dir():
        generations = [path for path in game_objects.iterdir() if path.is_dir()]
        if generations:
            newest = max(generations, key=lambda path: path.stat().st_mtime)
            result.extend(newest.glob("*.d"))
    for name in ("obj-debug", "obj-release"):
        directory = ROOT / "build" / name
        if directory.is_dir():
            result.extend(directory.glob("*.d"))
    return sorted(set(result))


def load_owners() -> dict[str, str]:
    try:
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    return {
        str(row.get("path", "")).replace("\\", "/"): str(row.get("owner", ""))
        for row in manifest.get("sources", [])
        if isinstance(row, dict)
    }


def load_revision() -> str:
    try:
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
        return str(manifest.get("revision", ""))
    except (OSError, json.JSONDecodeError):
        return ""


def classify_dependency(path: str, owners: dict[str, str]) -> tuple[str, bool]:
    owner = owners.get(path)
    if owner:
        return owner, False
    if path.startswith("src/host/abi/"):
        return "cold_abi", False
    if path.startswith("external/") or path.startswith("include/"):
        return "vendor", False
    stem = path.rsplit(".", 1)[0]
    for suffix in (".cpp", ".c", ".cc", ".cxx"):
        candidate = stem + suffix
        if candidate in owners:
            return owners[candidate], False
    if path.startswith("src/"):
        return "game", True
    return "unknown", True


def build_graph(depfiles: list[Path], owners: dict[str, str], prefixes: tuple[str, ...] = REPO_PREFIXES) -> dict:
    by_source: dict[str, dict] = {}
    for depfile in depfiles:
        parsed = parse_depfile(depfile, prefixes)
        if not parsed:
            continue
        _, dependencies = parsed
        source = next(
            (dep for dep in dependencies if Path(dep).suffix.lower() in SOURCE_SUFFIXES),
            "",
        )
        if not source:
            continue
        try:
            depfile_mtime = depfile.stat().st_mtime
        except OSError:
            continue
        current = by_source.get(source)
        if current and current["depfile_mtime"] >= depfile_mtime:
            continue
        by_source[source] = {
            "source": source,
            "owner": owners.get(source, "unknown"),
            "depfile": relative(depfile),
            "depfile_mtime": depfile_mtime,
            "depfile_time_utc": iso_mtime(depfile),
            "dependencies": sorted(set(dependencies)),
        }

    reverse: dict[str, set[str]] = defaultdict(set)
    for source, entry in by_source.items():
        for dependency in entry["dependencies"]:
            reverse[dependency].add(source)

    hot_cold_edges = []
    for source, entry in by_source.items():
        if entry["owner"] != "game" or not source.startswith("src/"):
            continue
        for dependency in entry["dependencies"]:
            owner, inferred = classify_dependency(dependency, owners)
            if owner in COLD_OWNERS or owner in {"cold_abi", "vendor"}:
                hot_cold_edges.append(
                    {
                        "source": source,
                        "source_owner": entry["owner"],
                        "dependency": dependency,
                        "dependency_owner": owner,
                        "owner_inferred": inferred,
                    }
                )

    stale = []
    for source, entry in by_source.items():
        source_path = ROOT / source
        try:
            if source_path.stat().st_mtime > entry["depfile_mtime"]:
                stale.append(source)
        except OSError:
            stale.append(source)

    fan_in = [
        {"path": path, "dependents": len(dependents)}
        for path, dependents in reverse.items()
        if Path(path).suffix.lower() in HEADER_SUFFIXES
    ]
    fan_in.sort(key=lambda row: (-row["dependents"], row["path"]))

    return {
        "revision": load_revision(),
        "depfiles": [relative(path) for path in depfiles],
        "sources": by_source,
        "reverse": {path: sorted(sources) for path, sources in reverse.items()},
        "hot_to_cold_edges": sorted(
            hot_cold_edges, key=lambda row: (row["source"], row["dependency"])
        ),
        "fan_in": fan_in,
        "stale_sources": sorted(stale),
        "counts": {
            "depfiles": len(depfiles),
            "sources": len(by_source),
            "headers": sum(
                1 for path in reverse if Path(path).suffix.lower() in HEADER_SUFFIXES
            ),
            "hot_to_cold_edges": len(hot_cold_edges),
            "stale_sources": len(stale),
            "by_owner": dict(Counter(entry["owner"] for entry in by_source.values())),
        },
    }


def transitive_dependents(graph: dict, target: str) -> list[str]:
    reverse = graph["reverse"]
    seen: set[str] = set()
    pending = [target]
    while pending:
        current = pending.pop()
        for dependent in reverse.get(current, []):
            if dependent not in seen:
                seen.add(dependent)
                pending.append(dependent)
    return sorted(seen)


def transitive_dependencies(graph: dict, source: str) -> set[str]:
    entries = graph["sources"]
    seen: set[str] = set()
    pending = [source]
    while pending:
        current = pending.pop()
        entry = entries.get(current)
        if not entry:
            continue
        for dependency in entry["dependencies"]:
            if dependency not in seen:
                seen.add(dependency)
                pending.append(dependency)
    return seen


def without_comments(text: str) -> str:
    """Remove comments while retaining line numbers and quoted strings."""
    pattern = r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\''

    def replace(match: re.Match) -> str:
        value = match.group()
        if value.startswith(("//", "/*")):
            return re.sub(r"[^\n]", " ", value)
        return value

    return re.sub(pattern, replace, text)


def scan_include_usage(targets: set[str]) -> dict:
    """Index direct includes and lexical identifiers in one project scan."""
    inventory = defaultdict(list)
    for candidate in sorted((ROOT / "src").rglob("*")):
        if candidate.suffix.lower() not in SOURCE_SUFFIXES | HEADER_SUFFIXES:
            continue
        relative_path = relative(candidate)
        try:
            content = without_comments(candidate.read_text(encoding="utf-8", errors="replace"))
        except OSError:
            continue
        includes = defaultdict(list)
        for match in re.finditer(r'^[ \t]*#[ \t]*include[ \t]*[<"]([^>"]+)[>"]',
                                 content, re.MULTILINE):
            name = match.group(1).replace("\\", "/")
            resolved = {
                posixpath.normpath(posixpath.join(posixpath.dirname(relative_path), name)),
                posixpath.normpath(posixpath.join("src", name)),
            }
            for target in resolved & targets:
                if target != relative_path:
                    includes[target].append(content.count("\n", 0, match.start()) + 1)
        if not includes:
            continue
        # Exclude directives and literals from identifier matches. This is a
        # lexical hint and cannot resolve aliases, macros or inferred types.
        code = re.sub(r'^\s*#.*$', "", content, flags=re.MULTILINE)
        code = re.sub(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', " ", code)
        identifiers = set(re.findall(r"\b[A-Za-z_]\w*\b", code))
        row = {
            "path": relative_path,
            "kind": "source" if candidate.suffix.lower() in SOURCE_SUFFIXES else "header",
            "identifiers": identifiers,
        }
        for target, lines in includes.items():
            inventory[target].append({**row, "include_lines": lines})
    return inventory


def header_usage(graph: dict, target: str, inventory: dict | None = None) -> dict:
    """Find lexical declaration mentions in direct include consumers."""
    target = posixpath.normpath(target.replace("\\", "/"))
    if not target.startswith("src/") or ".." in target.split("/"):
        raise ValueError("usage target must be a project header under src/")
    path = ROOT / target
    if path.suffix.lower() not in HEADER_SUFFIXES:
        raise ValueError("usage target must be a header")
    text = without_comments(path.read_text(encoding="utf-8", errors="replace"))
    declarations = {}
    pattern = (r"^(?:class|struct|enum(?:\s+class|\s+struct)?)\s+"
               r"([A-Za-z_]\w*)\s*(?::[^;{]*)?\{")
    for match in re.finditer(pattern, text, re.MULTILINE):
        declarations[match.group(1)] = text.count("\n", 0, match.start()) + 1
    if inventory is None:
        inventory = scan_include_usage({target})
    consumers = [
        {"path": row["path"], "kind": row["kind"], "include_lines": row["include_lines"],
         "mentioned_declarations": sorted(row["identifiers"] & declarations.keys())}
        for row in inventory.get(target, [])
    ]
    mentions = Counter(name for row in consumers for name in row["mentioned_declarations"])
    affected = transitive_dependents(graph, target)
    return {
        "target": target,
        "revision": graph["revision"],
        "affected_sources": len(affected),
        "stale_sources_in_graph": len(graph["stale_sources"]),
        "direct_source_consumers": sum(row["kind"] == "source" for row in consumers),
        "direct_header_consumers": sum(row["kind"] == "header" for row in consumers),
        "declarations": [
            {"name": name, "line": line, "consumer_mentions": mentions[name]}
            for name, line in sorted(declarations.items(), key=lambda item: item[1])
        ],
        "consumers": consumers,
        "limits": "Lexical hints only. Macros, aliases and inferred types require semantic review.",
    }


def print_header_usage(report: dict) -> None:
    print(f"[HEADER USAGE] {report['target']} affected_sources={report['affected_sources']} "
          f"direct_sources={report['direct_source_consumers']} "
          f"direct_headers={report['direct_header_consumers']} "
          f"stale_graph_sources={report['stale_sources_in_graph']}")
    for row in report["declarations"]:
        print(f"  {row['line']:4d} {row['name']}: {row['consumer_mentions']} direct consumers")
    print(f"[HEADER USAGE] {report['limits']}")


def write_report(graph: dict, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(graph, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def print_summary(graph: dict, top: int) -> None:
    counts = graph["counts"]
    attempt = graph.get("attempt")
    if attempt:
        print(
            "[DEPENDENCY GRAPH] canonical_attempt="
            f"{attempt.get('build_attempt_id') or attempt.get('path')} "
            f"rows={attempt.get('rows', 0)} "
            f"missing_depfiles={attempt.get('missing_depfiles', 0)} "
            f"duplicate_rows={attempt.get('duplicate_depfile_rows', 0)}"
        )
    print(
        f"[DEPENDENCY GRAPH] revision={graph['revision'] or 'unknown'} "
        f"depfiles={counts['depfiles']} sources={counts['sources']} "
        f"headers={counts['headers']} stale_sources={counts['stale_sources']}"
    )
    owners = ", ".join(
        f"{owner}={count}" for owner, count in sorted(counts["by_owner"].items())
    )
    print(f"[DEPENDENCY GRAPH] owners={owners}")
    if graph["stale_sources"]:
        print("[DEPENDENCY GRAPH] stale source list:")
        for source in graph["stale_sources"][:top]:
            print(f"  {source}")
    print(f"[DEPENDENCY GRAPH] top {top} headers by fan-in:")
    for row in graph["fan_in"][:top]:
        print(f"  {row['dependents']:4d} {row['path']}")
    print(f"[DEPENDENCY GRAPH] hot-to-cold direct edges={counts['hot_to_cold_edges']}:")
    for edge in graph["hot_to_cold_edges"][:top]:
        inferred = " inferred" if edge["owner_inferred"] else ""
        print(
            f"  {edge['source']} -> {edge['dependency']} "
            f"[{edge['dependency_owner']}{inferred}]"
        )
    if counts["hot_to_cold_edges"] > top:
        print(f"  ... {counts['hot_to_cold_edges'] - top} more")


def load_allowlist(path: Path) -> dict:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {"version": 1, "limit": 100, "allow": []}
    if not isinstance(data, dict):
        return {"version": 1, "limit": 100, "allow": []}
    return data


def evaluate_fanout(graph: dict, *, limit: int,
                    allowlist: dict | None = None) -> dict:
    allowed = {
        str(row.get("path", "")).replace("\\", "/"): row
        for row in (allowlist or {}).get("allow", [])
        if isinstance(row, dict)
    }
    rows = []
    violations = []
    for row in graph.get("fan_in", []):
        path = str(row.get("path", "")).replace("\\", "/")
        dependents = int(row.get("dependents", 0))
        rule = allowed.get(path)
        max_allowed = int(rule.get("max", limit)) if rule else limit
        status = "ok"
        if rule and dependents > max_allowed:
            status = "growth"
            violations.append({
                "path": path, "dependents": dependents,
                "max": max_allowed,
                "reason": "fan-out exceeds allowlist maximum",
            })
        elif not rule and dependents > limit:
            status = "unlisted"
            violations.append({
                "path": path, "dependents": dependents, "max": limit,
                "reason": "fan-out exceeds limit without allowlist entry",
            })
        elif rule and dependents <= limit:
            status = "stale"
        rows.append({
            "path": path, "dependents": dependents, "limit": limit,
            "max": max_allowed, "status": status,
            "reason": str((rule or {}).get("reason", "")),
        })
    return {
        "limit": limit,
        "allowlist": str(DEFAULT_FANOUT_ALLOWLIST.relative_to(ROOT)),
        "rows": rows,
        "violations": violations,
        "ok": not violations,
    }


def print_fanout_gate(result: dict, top: int = 20) -> None:
    print(f"[HEADER FAN-OUT] limit={result['limit']} "
          f"ok={str(result['ok']).lower()} "
          f"violations={len(result['violations'])}")
    for row in result["rows"][:max(1, top)]:
        if row["status"] == "ok":
            continue
        print(f"  {row['status']:8s} {row['dependents']:4d} "
              f"max={row['max']:4d} {row['path']}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="*", help="dependency .d files or directories")
    parser.add_argument("--focus", default="", help="show direct dependents of a path")
    parser.add_argument("--dependents", default="", help="show transitive dependents of a path")
    parser.add_argument("--affected", default="", help="show sources affected by a changed path")
    parser.add_argument("--usage", default="", help="report lexical usage of a project header")
    parser.add_argument("--usage-top", type=int, default=None,
                        help="summarize N highest-fan-out project headers, or 0 for all")
    parser.add_argument("--usage-json", action="store_true",
                        help="print detailed header usage as JSON")
    parser.add_argument("--top", type=int, default=20, help="number of rows to print")
    parser.add_argument("--all", action="store_true",
                        help="scan every build .d file and include external/header dependencies")
    parser.add_argument("--attempt", default="",
                        help="use exact depfiles from an attempt JSONL, attempt id, or 'latest'")
    parser.add_argument("--json", default="", help="write the report to a custom path")
    parser.add_argument("--write", action="store_true", help="write the default JSON report")
    parser.add_argument("--gate", action="store_true",
                        help="fail when a header exceeds the fan-out limit without an allowlist entry")
    parser.add_argument("--limit", type=int, default=100,
                        help="maximum dependents before an allowlist entry is required")
    parser.add_argument("--allowlist", default=str(DEFAULT_FANOUT_ALLOWLIST),
                        help="header fan-out allowlist JSON")
    args = parser.parse_args(argv)

    if args.usage_top is not None and (args.usage or args.usage_top < 0):
        parser.error("--usage-top must be nonnegative and cannot be combined with --usage")
    if args.usage_json and not (args.usage or args.usage_top is not None):
        parser.error("--usage-json requires --usage or --usage-top")

    attempt_info = None
    if args.attempt:
        if args.paths:
            parser.error("--attempt cannot be combined with explicit .d paths")
        try:
            attempt_path = resolve_attempt_path(args.attempt)
            depfiles, attempt_info = load_attempt_depfiles(attempt_path)
        except (OSError, ValueError) as error:
            print(f"[DEPENDENCY GRAPH] {error}", file=sys.stderr)
            return 1
    else:
        depfiles = discover_depfiles(args.paths, args.all)
    if not depfiles:
        print("[DEPENDENCY GRAPH] no .d files found; compile first", file=sys.stderr)
        return 1

    graph = build_graph(depfiles, load_owners(), ALL_REPO_PREFIXES if args.all else REPO_PREFIXES)
    if attempt_info is not None:
        graph["attempt"] = attempt_info

    if args.usage_top is not None:
        targets = [row["path"] for row in graph["fan_in"]
                   if row["path"].startswith("src/") and (ROOT / row["path"]).is_file()]
        if args.usage_top:
            targets = targets[:args.usage_top]
        inventory = scan_include_usage(set(targets))
        reports = [header_usage(graph, target, inventory) for target in targets]
        if args.usage_json:
            print(json.dumps(reports, indent=2))
        else:
            for report in reports:
                print(f"{report['affected_sources']:4d} affected  "
                      f"{report['direct_source_consumers']:4d} direct sources  "
                      f"{report['direct_header_consumers']:3d} direct headers  "
                      f"{report['target']}")
            print(f"[HEADER USAGE] {len(reports)} headers, "
                  f"{len(graph['stale_sources'])} stale source records in graph")
        return 0

    if args.usage:
        try:
            report = header_usage(graph, args.usage)
        except (OSError, ValueError) as error:
            print(f"[HEADER USAGE] {error}", file=sys.stderr)
            return 1
        if args.usage_json:
            print(json.dumps(report, indent=2))
        else:
            print_header_usage(report)
        return 0

    if args.focus:
        dependents = graph["reverse"].get(args.focus.replace("\\", "/"), [])
        print(f"[DEPENDENCY GRAPH] direct dependents of {args.focus}: {len(dependents)}")
        for source in dependents:
            print(f"  {source}")
        return 0

    if args.dependents:
        target = args.dependents.replace("\\", "/")
        dependents = transitive_dependents(graph, target)
        print(f"[DEPENDENCY GRAPH] transitive dependents of {target}: {len(dependents)}")
        for source in dependents:
            print(f"  {source}")
        return 0

    if args.affected:
        target = args.affected.replace("\\", "/")
        sources = transitive_dependents(graph, target)
        if target in graph["sources"]:
            sources = sorted(set(sources) | {target})
        print(f"[DEPENDENCY GRAPH] affected sources for {target}: {len(sources)}")
        for source in sources:
            print(f"  {source}")
        return 0

    fanout = None
    if args.gate:
        allowlist_path = Path(args.allowlist)
        if not allowlist_path.is_absolute():
            allowlist_path = ROOT / allowlist_path
        fanout = evaluate_fanout(
            graph, limit=max(1, args.limit),
            allowlist=load_allowlist(allowlist_path))
        graph["fanout_gate"] = fanout
        print_fanout_gate(fanout, max(1, args.top))

    print_summary(graph, max(1, args.top))
    output = Path(args.json) if args.json else (DEFAULT_REPORT if args.write else None)
    if output:
        if not output.is_absolute():
            output = ROOT / output
        write_report(graph, output)
        print(f"[DEPENDENCY GRAPH] report={relative(output)}")
    if fanout is not None and not fanout["ok"]:
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
