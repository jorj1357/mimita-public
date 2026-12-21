#!/usr/bin/env python3
"""Collect verified source leads for an agent's issue research packet.

Collection is deliberately separate from agent conclusions: matches are
unverified leads with repository identity, file/line hashes, enclosing-function
heuristics, per-file dirty status, and UTC collection time. Agents inspect the
sources and submit structured findings through agent-coord.py.
"""
from __future__ import annotations

import argparse
import datetime
import hashlib
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

try:
    from agent_coord import find_enclosing_function
except ModuleNotFoundError:
    from devscripts.agent_coord import find_enclosing_function

DEFAULT_PATHS = ("src", "config", "docs", "devscripts", "tests")


def run(*args: str):
    return subprocess.run(args, cwd=ROOT, capture_output=True, text=True,
                          encoding="utf-8", errors="replace")


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def file_info(path_text: str, cache: dict[str, dict]) -> dict:
    if path_text in cache:
        return cache[path_text]
    path = ROOT / path_text
    info = {"path": path_text, "file_sha256": "", "lines": [], "dirty": False}
    try:
        raw = path.read_bytes()
        info["file_sha256"] = sha256_bytes(raw)
        info["lines"] = raw.decode("utf-8", errors="replace").splitlines()
    except OSError:
        pass
    status = run("git", "status", "--porcelain", "--", path_text)
    info["dirty"] = bool(status.stdout.strip()) if status.returncode == 0 else False
    cache[path_text] = info
    return info


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--quote-file", type=Path, required=True)
    parser.add_argument("--term", action="append", required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--json-out", type=Path, default=None)
    parser.add_argument("--limit", type=int, default=100)
    parser.add_argument("--paths", nargs="+", default=list(DEFAULT_PATHS))
    args = parser.parse_args()
    if args.limit < 1:
        parser.error("--limit must be positive")
    try:
        quote = args.quote_file.read_bytes().decode("utf-8-sig")
    except OSError as error:
        parser.error(f"cannot read quote file: {error}")
    commit = run("git", "rev-parse", "HEAD")
    if commit.returncode:
        parser.error(commit.stderr.strip() or "git rev-parse HEAD failed")
    commit_text = commit.stdout.strip()
    status = run("git", "status", "--porcelain")
    if status.returncode:
        parser.error(status.stderr.strip() or "git status failed")
    now = datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")
    existing_paths = [item for item in args.paths if (ROOT / item).exists()]
    if not existing_paths:
        parser.error("none of the requested search paths exist")
    info_cache: dict[str, dict] = {}
    searches: list[dict] = []
    related_docs: list[str] = []
    for term in args.term:
        result = run("rg", "--json", "-F", "-e", term, *existing_paths)
        if result.returncode not in (0, 1):
            parser.error(result.stderr.strip() or f"rg failed for {term!r}")
        matches = []
        for line in result.stdout.splitlines():
            try:
                record = json.loads(line)
            except json.JSONDecodeError:
                continue
            if record.get("type") != "match":
                continue
            data = record["data"]
            path_text = data["path"].get("text", "").replace("\\", "/")
            if path_text.startswith("docs/issues/") and path_text not in related_docs:
                related_docs.append(path_text)
            line_number = int(data.get("line_number") or 0)
            text = str(data.get("lines", {}).get("text", "")).rstrip("\r\n")
            info = file_info(path_text, info_cache)
            line_text = (info["lines"][line_number - 1].strip()
                         if 0 < line_number <= len(info["lines"]) else "")
            matches.append({
                "path": path_text,
                "line": line_number,
                "text": text,
                "line_text": line_text,
                "line_sha256": sha256_bytes(line_text.encode("utf-8")),
                "function": find_enclosing_function(
                    info["lines"], line_number),
                "purpose": "unverified lead; inspect the function and callers",
                "call_chain": "unverified; inspect callers before concluding",
                "commit": commit_text,
                "collected_utc": now,
                "file_sha256": info["file_sha256"],
                "dirty": info["dirty"],
            })
        searches.append({
            "term": term,
            "match_count": len(matches),
            "matches": matches[:args.limit],
            "omitted": max(0, len(matches) - args.limit),
        })
    parts = [
        "# Issue research packet",
        "",
        "## Original human report",
        "",
        quote.rstrip("\n"),
        "",
        "## Collection identity",
        "",
        f"Commit: {commit_text}  ",
        f"UTC: {now}  ",
        f"Working tree: {'dirty' if status.stdout.strip() else 'clean'}  ",
        f"Search paths: {', '.join(existing_paths)}",
        "",
        "Collected matches are unverified leads. Inspect the current source, "
        "verify paths/lines/functions, and record conclusions separately.",
        "",
        "## Collected leads (unverified)",
    ]
    for search in searches:
        parts += [
            "",
            f"### {search['term']} ({search['match_count']} matching lines)",
            "",
        ]
        if not search["matches"]:
            parts.append("No matches in the searched paths.")
        for match in search["matches"]:
            parts.append(
                f"- `{match['path']}:{match['line']}` "
                f"function=`{match['function'] or '(not detected)'}` "
                f"file_sha256=`{match['file_sha256'][:16]}` "
                f"line_sha256=`{match['line_sha256'][:16]}` "
                f"dirty={'yes' if match['dirty'] else 'no'} "
                f"collected={match['collected_utc']} — {match['text']}")
        if search["omitted"]:
            parts.append(
                f"{search['omitted']} matches omitted. Narrow the term or "
                "increase --limit.")
    parts += ["", "## Related issue documents found by search", ""]
    if related_docs:
        parts += [f"- `{path}`" for path in related_docs]
    else:
        parts.append("No matching issue documents found; record related issues manually.")
    pending_sections = [
        ("Title", "Confirm the issue title and whether this is a new issue or a link to an existing issue."),
        ("Parent and related issues", "Record parent/related issue IDs, reuse findings, and whether this report belongs to an existing issue."),
        ("Interpretation", "Quote relevant passages and explain the intended behavior separately from the original words."),
        ("User-visible outcome and first-person walkthrough", "Describe what the user sees and wants, including a first-person walkthrough of the desired experience."),
        ("Reproduction", "Record exact steps, build/run identity, expected versus observed behavior, and the first missing step."),
        ("Current code and owners", "Record path, line, function, purpose, call chain, commit, collection time, dirty status, and confirmed versus hypothesized causes."),
        ("Missing capabilities", "List absent or partial owners/capabilities and what must be reused or added."),
        ("Hypotheses", "For each cause, record whether it is confirmed or hypothesized and one discriminating check that could disprove it."),
        ("Alternatives", "Record implementation alternatives, ownership, dependencies, risks, rollback, and why rejected options were rejected."),
        ("Events and observability", "Map requirements to existing structured events/logging sites, expected and unexpected values, run identity, debug controls, reused events, and missing observability."),
        ("External references", "When useful, record URL, pinned commit, file, lines, function, UTC access time, license, and comparison; otherwise record why none is needed."),
        ("Implementation", "List changes by owner, dependencies, risks, rollback, and progress across agents."),
        ("Tests", "Map existing and new tests to exact paths and lines, expected outcomes, affected behavior, headless versus visible evidence, and useful mutation/negative checks."),
        ("Gate 1", "Review technical evidence: evidence, coverage, duplication, regressions, efficiency, and unresolved gaps."),
        ("Gate 2", "Record explicit human review of the actual pinned experience when performed; never infer human approval."),
        ("Open questions", "List unresolved questions and decisions that require the user or another owner."),
    ]
    for heading, prompt in pending_sections:
        parts.extend(["", f"## {heading}", "", f"Pending. {prompt}"])
    packet = "\n".join(parts).rstrip() + "\n"
    try:
        with args.out.open("x", encoding="utf-8", newline="") as output:
            output.write(packet)
    except FileExistsError:
        parser.error(f"refusing to overwrite existing packet: {args.out}")
    if args.json_out is not None:
        payload = {
            "quote": quote,
            "commit": commit_text,
            "collected_utc": now,
            "working_tree_dirty": bool(status.stdout.strip()),
            "search_paths": existing_paths,
            "searches": searches,
            "related_issue_docs": related_docs,
            "note": "Collected leads are unverified; agent conclusions are separate.",
        }
        try:
            with args.json_out.open("x", encoding="utf-8", newline="") as output:
                json.dump(payload, output, indent=2, sort_keys=True)
                output.write("\n")
        except FileExistsError:
            parser.error(f"refusing to overwrite existing JSON packet: {args.json_out}")
    print(args.out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
