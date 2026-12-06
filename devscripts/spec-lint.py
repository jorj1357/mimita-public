#!/usr/bin/env python3
"""Lint MiMITA specifications against the rule contract in docs/specs/README.md.

Contract: `docs/specs/README.md`, section "Rule format and lint contract".

A rule is a level-3 (or deeper) heading whose text starts with `R-`, followed by
a markdown table that declares `Status`, `Applies`, `Owner`, `Supersedes`, and
`Last reviewed`.  The machine-readable body fields are `Numbers:`,
`Good events:`, `Bad events:`, `Falsifier:`, and the optional `Pending:` /
`Exception:` / `Subject:` lines.  Anything outside those fields is prose.

The linter is intentionally conservative:

* Only `active` rules are normative; `draft`, `open`, and `superseded` rules get
  no structural findings.
* A `Supersedes` value is checked only when it contains an `R-...` rule id.  A
  prose replacement note (for example "2026-11-08 payload role text") is
  accepted as history and skipped.
* The controlled-vocabulary contradiction check needs a subject on both sides.
  A subject is either an explicit `Subject:` line or a capitalized token found
  mid-sentence next to one of the vocabulary terms.  A contradiction is only
  reported when the two sentences describe nearly the same thing (content-token
  Jaccard >= 0.5) and neither rule uses both terms in the same sentence.  This
  deliberately avoids flagging boundary prose such as "stay inside X; never
  chase outside X" in two rules with different scopes.  If no subject can be
  extracted, the pair is skipped.
* `proposed: <key>` config keys are not errors and are reported as pending when
  the key is not present under `config/` yet.
* Event names are dotted lowercase tokens (`payload.npc-home`).  Names that only
  appear in prose outside `Good events:` / `Bad events:` are not checked.
* Stale review uses `git blame` over the rule's line range when the tree is a
  git checkout; otherwise it is skipped.  Uncommitted edits cannot be dated and
  are skipped.

Exit codes: 0 when there are no errors (warnings allowed), 1 when errors exist
or when `--strict` is set and warnings exist.  Pending entries are never fatal.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from datetime import date, datetime, timezone
from pathlib import Path
from typing import Iterable, Optional

RULE_ID_RE = re.compile(r"R-[A-Za-z0-9]+(?:-[A-Za-z0-9]+)*")
HEADING_RE = re.compile(r"^(#{1,6})\s+(.*)$")
RULE_HEADING_RE = re.compile(
    r"^(?P<id>R-[A-Za-z0-9]+(?:-[A-Za-z0-9]+)*)\s*(?:[-:–—]\s*(?P<title>.*))?$"
)
FIELD_LABELS = (
    "Numbers",
    "Good events",
    "Bad events",
    "Falsifier",
    "Pending",
    "Exception",
    "Subject",
)
FIELD_LINE_RE = re.compile(
    r"^\s*(Numbers|Good events|Bad events|Falsifier|Pending|Exception|Subject)\s*:\s*(.*)$"
)
EVENT_RE = re.compile(
    r"(?<![/\w.\-])([a-z][a-z0-9_-]+(?:\.[a-z0-9_-]+)+)(?![/\w.\-])"
)
FILE_EXTENSIONS = {
    ".json",
    ".jsonl",
    ".md",
    ".cpp",
    ".cc",
    ".c",
    ".h",
    ".hpp",
    ".py",
    ".txt",
    ".png",
    ".jpg",
    ".glb",
    ".gltf",
    ".toml",
    ".yaml",
    ".yml",
}
CONFIG_KEY_SPAN_RE = re.compile(r"`([^`]+)`")
BARE_ASSIGN_RE = re.compile(
    r"(?<![/\w.\-])([a-z_][a-z0-9_.-]*)\s*=\s*([^,;\s)`]+)"
)
VOCAB_PAIRS = (
    ("travel", "aim"),
    ("inside", "outside"),
    ("always", "never"),
    ("visible", "same level"),
    ("all", "some"),
)
STOPWORDS = {
    "the",
    "this",
    "that",
    "these",
    "those",
    "a",
    "an",
    "and",
    "or",
    "but",
    "if",
    "when",
    "while",
    "every",
    "each",
    "all",
    "any",
    "some",
    "no",
    "not",
    "must",
    "may",
    "can",
    "shall",
    "should",
    "will",
    "is",
    "are",
    "be",
    "it",
    "its",
    "they",
    "them",
    "their",
    "with",
    "without",
    "for",
    "from",
    "into",
    "onto",
    "to",
    "of",
    "in",
    "on",
    "at",
    "by",
    "as",
    "than",
    "then",
    "there",
    "here",
    "only",
    "also",
    "same",
    "other",
    "another",
    "more",
    "most",
    "less",
    "least",
    "numbers",
    "good",
    "bad",
    "events",
    "event",
    "falsifier",
    "pending",
    "exception",
    "subject",
}
# Capitalized words that are sentence scaffolding, not domain subjects.
SUBJECT_STOPWORDS = STOPWORDS | {
    "note",
    "prose",
    "an",
    "the",
    "this",
    "these",
    "those",
    "when",
    "while",
    "where",
    "which",
    "who",
    "what",
    "if",
    "otherwise",
    "however",
    "also",
    "still",
    "only",
    "never",
    "always",
    "inside",
    "outside",
    "visible",
    "same",
    "level",
    "travel",
    "aim",
    "all",
    "some",
    "good",
    "bad",
    "numbers",
    "falsifier",
}


@dataclass
class Finding:
    file: str
    rule: str
    code: str
    message: str

    def as_dict(self) -> dict:
        return {
            "file": self.file,
            "rule": self.rule,
            "code": self.code,
            "message": self.message,
        }


@dataclass
class Rule:
    path: Path
    rel_path: str
    line_start: int
    line_end: int
    heading_level: int
    rule_id: str
    title: str
    status: str = ""
    fields: dict[str, str] = field(default_factory=dict)
    labels: dict[str, str] = field(default_factory=dict)
    numbers: list[tuple[str, Optional[str], bool]] = field(default_factory=list)
    events: list[str] = field(default_factory=list)
    supersedes: list[str] = field(default_factory=list)
    body_text: str = ""
    has_header: bool = False


@dataclass
class Report:
    errors: list[Finding] = field(default_factory=list)
    warnings: list[Finding] = field(default_factory=list)
    pending: list[Finding] = field(default_factory=list)
    rules: list[Rule] = field(default_factory=list)


class Searcher:
    """Literal search over a root, using ripgrep when available."""

    def __init__(self) -> None:
        self._rg = shutil.which("rg")
        self._cache: dict[tuple[str, str], bool] = {}

    def exists(self, root: Path, literal: str, subdir: str) -> bool:
        base = root / subdir
        if not base.is_dir() or not literal:
            return False
        key = (str(base.resolve()), literal)
        if key in self._cache:
            return self._cache[key]
        found = self._rg_exists(base, literal)
        self._cache[key] = found
        return found

    def _rg_exists(self, base: Path, literal: str) -> bool:
        if self._rg:
            try:
                proc = subprocess.run(
                    [self._rg, "-q", "-F", "--no-messages", "--", literal, str(base)],
                    stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL,
                    timeout=30,
                )
                if proc.returncode in (0, 1):
                    return proc.returncode == 0
            except (OSError, subprocess.SubprocessError):
                pass
        return self._python_exists(base, literal)

    def _python_exists(self, base: Path, literal: str) -> bool:
        if not literal:
            return False
        needle = literal.encode("utf-8", errors="ignore")
        for dirpath, dirnames, filenames in os.walk(base):
            dirnames[:] = [
                d for d in dirnames if d not in {".git", "__pycache__", "node_modules"}
            ]
            for name in filenames:
                path = Path(dirpath) / name
                try:
                    if path.stat().st_size > 8 * 1024 * 1024:
                        continue
                    if needle in path.read_bytes():
                        return True
                except OSError:
                    continue
        return False


def strip_inline_code(text: str) -> str:
    return re.sub(r"`[^`]*`", " ", text)


def split_sentences(text: str) -> list[str]:
    cleaned = strip_inline_code(text)
    parts = re.split(r"(?<=[.!?;])\s+|\n+", cleaned)
    return [part.strip() for part in parts if part.strip()]


def normalize_cell(cell: str) -> str:
    return re.sub(r"[*_`]", "", cell).strip().lower()


def parse_table_row(line: str) -> list[str]:
    text = line.strip()
    if text.startswith("|"):
        text = text[1:]
    if text.endswith("|"):
        text = text[:-1]
    return [cell.strip() for cell in text.split("|")]


def is_separator_row(cells: Iterable[str]) -> bool:
    cells = [c.strip() for c in cells]
    return bool(cells) and all(re.fullmatch(r":?-{3,}:?", c or "") for c in cells)


def read_lines(path: Path) -> list[str]:
    try:
        text = path.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        text = path.read_text(encoding="utf-8", errors="replace")
    return text.splitlines()


def extract_field(lines: list[str], label: str) -> str:
    """Return the text of a `Label:` field, including continuation lines."""
    start = None
    for index, line in enumerate(lines):
        match = FIELD_LINE_RE.match(line)
        if match and match.group(1) == label:
            start = index
            break
    if start is None:
        return ""
    collected = [FIELD_LINE_RE.match(lines[start]).group(2)]  # type: ignore[union-attr]
    for line in lines[start + 1 :]:
        if not line.strip():
            break
        if FIELD_LINE_RE.match(line):
            break
        if HEADING_RE.match(line):
            break
        collected.append(line.strip())
    return " ".join(part for part in collected if part).strip()


def parse_rule(path: Path, rel_path: str, lines: list[str], start: int, end: int, heading: str) -> Optional[Rule]:
    heading_match = HEADING_RE.match(lines[start])
    if not heading_match:
        return None
    level = len(heading_match.group(1))
    rule_match = RULE_HEADING_RE.match(heading)
    if not rule_match:
        return None
    rule = Rule(
        path=path,
        rel_path=rel_path,
        line_start=start + 1,
        line_end=end,
        heading_level=level,
        rule_id=rule_match.group("id"),
        title=(rule_match.group("title") or "").strip(),
    )
    block = lines[start + 1 : end]
    rule.body_text = "\n".join(block)

    # Header table: a markdown table whose header row names Status.  The data
    # row is the first non-separator row after the header.
    index = 0
    while index < len(block):
        line = block[index]
        if "|" not in line:
            index += 1
            continue
        header_cells = parse_table_row(line)
        normalized = [normalize_cell(cell) for cell in header_cells]
        if "status" not in normalized:
            index += 1
            continue
        data_index = index + 1
        if data_index < len(block) and is_separator_row(parse_table_row(block[data_index])):
            data_index += 1
        if data_index >= len(block) or "|" not in block[data_index]:
            break
        data_cells = parse_table_row(block[data_index])
        if is_separator_row(data_cells):
            data_index += 1
            if data_index >= len(block):
                break
            data_cells = parse_table_row(block[data_index])
        mapped: dict[str, str] = {}
        for position, name in enumerate(normalized):
            if not name:
                continue
            value = data_cells[position].strip() if position < len(data_cells) else ""
            mapped[name] = value
        rule.fields = mapped
        rule.status = mapped.get("status", "").strip().lower()
        rule.has_header = True
        break

    for label in FIELD_LABELS:
        rule.labels[label] = extract_field(block, label)

    rule.numbers = parse_numbers(rule.labels.get("Numbers", ""))
    rule.events = parse_events(
        " ".join(
            filter(
                None,
                (rule.labels.get("Good events", ""), rule.labels.get("Bad events", "")),
            )
        )
    )
    supersedes = rule.fields.get("supersedes", "")
    rule.supersedes = RULE_ID_RE.findall(supersedes)
    return rule


def parse_numbers(text: str) -> list[tuple[str, Optional[str], bool]]:
    """Return (key, value, proposed) triples declared in a Numbers field."""
    result: list[tuple[str, Optional[str], bool]] = []
    seen: set[tuple[str, Optional[str], bool]] = set()
    spans = list(CONFIG_KEY_SPAN_RE.finditer(text))
    for span in spans:
        content = span.group(1).strip()
        proposed = False
        if content.lower().startswith("proposed:"):
            proposed = True
            content = content.split(":", 1)[1].strip()
        if not content:
            continue
        if "/" in content or "\\" in content:
            continue
        key = content
        value: Optional[str] = None
        if "=" in content:
            key, value = content.split("=", 1)
            key = key.strip()
            value = value.strip()
        else:
            # Value may follow the backticked key: `key` = 0
            after = text[span.end() :]
            assign = re.match(r"\s*=\s*`?([^`\s,;()]+)`?", after)
            if assign:
                value = assign.group(1)
        key = key.strip()
        if not is_config_key(key):
            continue
        item = (key, normalize_value(value), proposed)
        if item not in seen:
            seen.add(item)
            result.append(item)

    # Bare (non-backticked) assignments, kept conservative.
    for match in BARE_ASSIGN_RE.finditer(text):
        key = match.group(1)
        if not is_config_key(key):
            continue
        provided = match.group(2).strip()
        item = (key, normalize_value(provided), False)
        if item not in seen:
            seen.add(item)
            result.append(item)
    return result


def is_config_key(key: str) -> bool:
    if not key or "/" in key or "\\" in key:
        return False
    if Path(key).suffix.lower() in FILE_EXTENSIONS:
        return False
    if key.lower() in {"true", "false"}:
        return False
    if key.lower().startswith(("npc.", "payload.", "log.", "skateboard.")):
        return False
    return bool(re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.-]*", key))


def normalize_value(value: Optional[str]) -> Optional[str]:
    if value is None:
        return None
    value = value.strip().strip("`").strip("\"'").rstrip(").,;")
    if not value:
        return None
    lowered = value.lower()
    if lowered in {"true", "false"}:
        return lowered
    try:
        number = float(value)
    except ValueError:
        return value
    return repr(number)


def parse_events(text: str) -> list[str]:
    events: list[str] = []
    seen: set[str] = set()
    for match in EVENT_RE.finditer(text):
        event = match.group(1)
        if Path(event).suffix.lower() in FILE_EXTENSIONS:
            continue
        if event in seen:
            continue
        seen.add(event)
        events.append(event)
    return events


def discover_specs(root: Path) -> list[Path]:
    specs_root = root / "docs" / "specs"
    if not specs_root.is_dir():
        return []
    return sorted(path for path in specs_root.rglob("*.md") if path.is_file())


def changed_specs(root: Path) -> Optional[set[Path]]:
    """Return changed/untracked spec paths, or None when git is unavailable."""
    specs_dir = "docs/specs"
    try:
        top = subprocess.run(
            ["git", "-C", str(root), "rev-parse", "--show-toplevel"],
            capture_output=True,
            text=True,
            timeout=15,
        )
        if top.returncode != 0:
            return None
        paths: set[Path] = set()
        commands = (
            ["git", "-C", str(root), "diff", "--name-only", "HEAD", "--", specs_dir],
            ["git", "-C", str(root), "ls-files", "--others", "--exclude-standard", "--", specs_dir],
        )
        for command in commands:
            proc = subprocess.run(command, capture_output=True, text=True, timeout=30)
            if proc.returncode not in (0, 128):
                return None
            for line in proc.stdout.splitlines():
                line = line.strip()
                if line and line.lower().endswith(".md"):
                    candidate = (root / line).resolve()
                    if candidate.is_file():
                        paths.add(candidate)
        return paths
    except (OSError, subprocess.SubprocessError):
        return None


def scan_headings(lines: list[str]) -> list[tuple[int, int, str]]:
    """Collect ATX headings outside fenced code blocks."""
    headings: list[tuple[int, int, str]] = []
    fence: Optional[str] = None
    for index, line in enumerate(lines):
        stripped = line.strip()
        if fence is None:
            if stripped.startswith("```") or stripped.startswith("~~~"):
                fence = stripped[:3]
                continue
        else:
            if stripped.startswith(fence):
                fence = None
            continue
        match = HEADING_RE.match(line)
        if match:
            headings.append((index, len(match.group(1)), match.group(2).strip()))
    return headings


def parse_spec(path: Path, root: Path) -> list[Rule]:
    lines = read_lines(path)
    rel_path = path.resolve().relative_to(root.resolve()).as_posix()
    headings = scan_headings(lines)
    rules: list[Rule] = []
    for position, (index, level, text) in enumerate(headings):
        if level != 3:
            continue
        rule_match = RULE_HEADING_RE.match(text)
        if not rule_match:
            continue
        end = len(lines)
        for later_index, later_level, _ in headings[position + 1 :]:
            if later_level <= level:
                end = later_index
                break
        rule = parse_rule(path, rel_path, lines, index, end, text)
        if rule is not None:
            rules.append(rule)
    return rules


def format_finding(finding: Finding) -> str:
    return f"{finding.file}:{finding.rule} [{finding.code}] {finding.message}"


def blame_date(root: Path, rule: Rule) -> Optional[date]:
    """Last committer date for the rule's line range, or None if unavailable."""
    if not (root / ".git").exists():
        return None
    try:
        proc = subprocess.run(
            [
                "git",
                "-C",
                str(root),
                "blame",
                "--line-porcelain",
                "-L",
                f"{rule.line_start},{rule.line_end}",
                "--",
                rule.rel_path,
            ],
            capture_output=True,
            text=True,
            timeout=30,
            errors="replace",
        )
        if proc.returncode != 0:
            return None
        timestamps = [
            int(line.split(" ", 1)[1])
            for line in proc.stdout.splitlines()
            if line.startswith("committer-time ")
        ]
        if not timestamps:
            return None
        return datetime.fromtimestamp(max(timestamps), timezone.utc).date()
    except (OSError, ValueError, subprocess.SubprocessError):
        return None


def parse_date(text: str) -> Optional[date]:
    match = re.match(r"\s*(\d{4}-\d{2}-\d{2})", text or "")
    if not match:
        return None
    try:
        return date.fromisoformat(match.group(1))
    except ValueError:
        return None


def sentences_with(text: str, term: str) -> list[str]:
    pattern = re.compile(rf"\b{re.escape(term)}\b", re.IGNORECASE)
    return [sentence for sentence in split_sentences(text) if pattern.search(sentence)]


def explicit_subject(rule: Rule) -> Optional[str]:
    value = rule.labels.get("Subject", "").strip()
    if not value:
        return None
    return value.lower()


def capitalized_subjects(sentence: str, terms: tuple[str, str]) -> set[str]:
    words = re.findall(r"\b[A-Z][A-Za-z0-9_'-]*", strip_inline_code(sentence))
    banned = {term.lower() for term in terms}
    result: set[str] = set()
    for index, word in enumerate(words):
        normalized = word.lower().replace("'s", "")
        if index == 0:
            # Sentence-initial capitalization is not evidence of a subject.
            continue
        if normalized in banned or normalized in SUBJECT_STOPWORDS:
            continue
        if len(normalized) < 2:
            continue
        result.add(normalized)
    return result


def content_tokens(text: str, terms: tuple[str, str]) -> set[str]:
    cleaned = strip_inline_code(text).lower()
    cleaned = re.sub(rf"\b{re.escape(terms[0])}\b|\b{re.escape(terms[1])}\b", " ", cleaned)
    tokens = re.findall(r"[a-z][a-z0-9_-]+", cleaned)
    return {token for token in tokens if token not in STOPWORDS and len(token) > 1}


def contradiction_pair(rule_a: Rule, rule_b: Rule) -> Optional[str]:
    for first, second in VOCAB_PAIRS:
        for term_a, term_b in ((first, second), (second, first)):
            a_sentences = sentences_with(rule_a.body_text, term_a)
            b_sentences = sentences_with(rule_b.body_text, term_b)
            if not a_sentences or not b_sentences:
                continue
            both = re.compile(
                rf"\b{re.escape(term_a)}\b.*\b{re.escape(term_b)}\b|"
                rf"\b{re.escape(term_b)}\b.*\b{re.escape(term_a)}\b",
                re.IGNORECASE,
            )
            subject_a = explicit_subject(rule_a)
            subject_b = explicit_subject(rule_b)
            for sentence_a in a_sentences:
                if both.search(sentence_a):
                    continue
                for sentence_b in b_sentences:
                    if both.search(sentence_b):
                        continue
                    if subject_a is not None or subject_b is not None:
                        if subject_a is None or subject_b is None:
                            continue
                        if subject_a != subject_b:
                            continue
                        shared_subject = subject_a
                    else:
                        shared = capitalized_subjects(sentence_a, (first, second)) & capitalized_subjects(
                            sentence_b, (first, second)
                        )
                        if not shared:
                            continue
                        shared_subject = sorted(shared)[0]
                    tokens_a = content_tokens(sentence_a, (first, second))
                    tokens_b = content_tokens(sentence_b, (first, second))
                    if not tokens_a or not tokens_b:
                        continue
                    jaccard = len(tokens_a & tokens_b) / len(tokens_a | tokens_b)
                    if jaccard < 0.5:
                        continue
                    return (
                        f"'{term_a}' in {rule_a.rule_id} contradicts '{term_b}' in "
                        f"{rule_b.rule_id} for subject '{shared_subject}'"
                    )
    return None


def lint(root: Path, selected: Optional[set[Path]] = None, check_stale: bool = True) -> Report:
    searcher = Searcher()
    report = Report()
    all_rules: list[Rule] = []
    for path in discover_specs(root):
        all_rules.extend(parse_spec(path, root))

    if selected is not None:
        selected_resolved = {path.resolve() for path in selected}
        active_rules = [rule for rule in all_rules if rule.path.resolve() in selected_resolved]
    else:
        active_rules = all_rules
    report.rules = active_rules

    active_ids: dict[str, list[Rule]] = {}
    for rule in all_rules:
        if rule.status == "active":
            active_ids.setdefault(rule.rule_id, []).append(rule)

    all_rule_ids = {rule.rule_id: rule for rule in all_rules}

    selected_ids = {rule.rule_id for rule in active_rules}
    for rule in active_rules:
        rel = rule.rel_path
        if not rule.has_header:
            continue
        structural: list[Finding] = []
        if rule.status == "active":
            if not rule.fields.get("owner", "").strip() or rule.fields.get("owner", "").strip() in {"-", "—"}:
                structural.append(Finding(rel, rule.rule_id, "missing-owner", "active rule has no Owner"))
            if not rule.labels.get("Numbers", "").strip():
                structural.append(Finding(rel, rule.rule_id, "missing-numbers", "active rule has no Numbers field"))
            if not rule.labels.get("Good events", "").strip():
                structural.append(Finding(rel, rule.rule_id, "missing-good-events", "active rule has no Good events field"))
            if not rule.labels.get("Bad events", "").strip():
                structural.append(Finding(rel, rule.rule_id, "missing-bad-events", "active rule has no Bad events field"))
            if not rule.labels.get("Falsifier", "").strip():
                structural.append(Finding(rel, rule.rule_id, "missing-falsifier", "active rule has no Falsifier field"))

        exception = rule.labels.get("Exception", "").strip()
        if exception:
            report.pending.append(
                Finding(rel, rule.rule_id, "exception", f"exception accepted: {exception}")
            )
        else:
            report.errors.extend(structural)

        # Duplicate active ids across the whole specification set.
        if rule.status == "active" and len(active_ids.get(rule.rule_id, [])) > 1:
            others = [other for other in active_ids[rule.rule_id] if other is not rule]
            if others:
                locations = ", ".join(sorted({other.rel_path for other in others}))
                report.errors.append(
                    Finding(
                        rel,
                        rule.rule_id,
                        "duplicate-rule-id",
                        f"active rule id also declared in {locations}",
                    )
                )

        # Supersedes targets must exist and be superseded.
        if rule.supersedes:
            for target_id in rule.supersedes:
                target = all_rule_ids.get(target_id)
                if target is None:
                    report.errors.append(
                        Finding(
                            rel,
                            rule.rule_id,
                            "missing-superseded-rule",
                            f"Supersedes target '{target_id}' does not exist",
                        )
                    )
                elif target.status != "superseded":
                    report.errors.append(
                        Finding(
                            rel,
                            rule.rule_id,
                            "supersedes-not-superseded",
                            f"Supersedes target '{target_id}' has status "
                            f"'{target.status or 'unknown'}', not 'superseded'",
                        )
                    )

        pending = rule.labels.get("Pending", "").strip()
        if pending:
            report.pending.append(
                Finding(rel, rule.rule_id, "pending", f"pending: {pending}")
            )

        # Event existence.
        missing_events: list[str] = []
        for event in rule.events:
            if not searcher.exists(root, event, "src"):
                missing_events.append(event)
        # Config key existence and declared values.
        for key, value, proposed in rule.numbers:
            if proposed:
                if not (searcher.exists(root, key, "config") or searcher.exists(root, key.rsplit(".", 1)[-1], "config")):
                    report.pending.append(
                        Finding(
                            rel,
                            rule.rule_id,
                            "proposed-key",
                            f"proposed config key '{key}' is not under config/ yet",
                        )
                    )
                continue
            leaf = key.rsplit(".", 1)[-1]
            if not (searcher.exists(root, key, "config") or searcher.exists(root, leaf, "config")):
                message = f"config key '{key}' not found under config/"
                if pending:
                    report.pending.append(
                        Finding(rel, rule.rule_id, "pending-suppressed", f"{message} (suppressed by Pending)")
                    )
                else:
                    report.warnings.append(Finding(rel, rule.rule_id, "missing-config", message))

        for event in missing_events:
            message = f"event '{event}' not found under src/"
            if pending:
                report.pending.append(
                    Finding(rel, rule.rule_id, "pending-suppressed", f"{message} (suppressed by Pending)")
                )
            else:
                report.warnings.append(Finding(rel, rule.rule_id, "missing-event", message))

        # Stale review.
        if check_stale and rule.status in {"active", "superseded"}:
            reviewed = parse_date(rule.fields.get("last reviewed", ""))
            touched = blame_date(root, rule)
            if reviewed and touched and touched > reviewed:
                report.warnings.append(
                    Finding(
                        rel,
                        rule.rule_id,
                        "stale-review",
                        f"rule last changed {touched.isoformat()} after Last reviewed "
                        f"{reviewed.isoformat()}",
                    )
                )

    # Duplicate config values across active rules (proposed keys excluded).
    declared: dict[str, list[tuple[str, str, Optional[str]]]] = {}
    for rule in all_rules:
        if rule.status != "active" or rule.labels.get("Exception"):
            continue
        for key, value, proposed in rule.numbers:
            if proposed or value is None:
                continue
            declared.setdefault(key, []).append((rule.rel_path, rule.rule_id, value))
    seen_pairs: set[tuple[str, str, str]] = set()
    for key, entries in declared.items():
        values = {value for _, _, value in entries}
        if len(values) < 2:
            continue
        for rel, rule_id, value in entries:
            if rule_id not in selected_ids:
                continue
            other = next(
                (
                    (other_rel, other_id, other_value)
                    for other_rel, other_id, other_value in entries
                    if other_id != rule_id and other_value != value
                ),
                None,
            )
            if other is None:
                continue
            signature = (rule_id, other[1], key)
            if signature in seen_pairs:
                continue
            seen_pairs.add(signature)
            report.errors.append(
                Finding(
                    rel,
                    rule_id,
                    "duplicate-config-value",
                    f"config key '{key}' = {value} differs from {other[1]} "
                    f"({other[0]}) = {other[2]}",
                )
            )

    # Controlled-vocabulary contradictions, conservative by design (see module
    # docstring): same subject plus near-identical content.
    checked_pairs: set[tuple[str, str]] = set()
    normative = [rule for rule in all_rules if rule.status == "active" and not rule.labels.get("Exception")]
    for index, rule_a in enumerate(normative):
        for rule_b in normative[index + 1 :]:
            pair_key = tuple(sorted((rule_a.rule_id, rule_b.rule_id)))
            if pair_key in checked_pairs:
                continue
            message = contradiction_pair(rule_a, rule_b)
            if not message:
                continue
            checked_pairs.add(pair_key)  # type: ignore[arg-type]
            target = rule_a if rule_a.rule_id in selected_ids else rule_b
            if target.rule_id not in selected_ids:
                continue
            report.errors.append(
                Finding(target.rel_path, target.rule_id, "vocabulary-contradiction", message)
            )

    report.errors.sort(key=lambda item: (item.file, item.rule, item.code, item.message))
    report.warnings.sort(key=lambda item: (item.file, item.rule, item.code, item.message))
    report.pending.sort(key=lambda item: (item.file, item.rule, item.code, item.message))
    report.rules.sort(key=lambda rule: (rule.rel_path, rule.line_start))
    return report


def write_report(report: Report, as_json: bool) -> None:
    if as_json:
        payload = {
            "errors": [finding.as_dict() for finding in report.errors],
            "warnings": [finding.as_dict() for finding in report.warnings],
            "pending": [finding.as_dict() for finding in report.pending],
            "rules": [
                {
                    "file": rule.rel_path,
                    "rule": rule.rule_id,
                    "title": rule.title,
                    "status": rule.status,
                    "applies": rule.fields.get("applies", ""),
                    "owner": rule.fields.get("owner", ""),
                    "supersedes": rule.fields.get("supersedes", ""),
                    "last_reviewed": rule.fields.get("last reviewed", ""),
                    "exception": rule.labels.get("Exception", ""),
                    "pending": rule.labels.get("Pending", ""),
                }
                for rule in report.rules
            ],
        }
        print(json.dumps(payload, indent=2, ensure_ascii=False))
        return

    for group in (report.errors, report.warnings, report.pending):
        for finding in group:
            print(format_finding(finding))
    print(
        f"spec-lint: {len(report.errors)} error(s), "
        f"{len(report.warnings)} warning(s), {len(report.pending)} pending, "
        f"{len(report.rules)} rule(s)"
    )


def run_self_test() -> int:
    """Run against a self-contained temporary fixture, not the repository."""
    with tempfile.TemporaryDirectory(prefix="spec-lint-selftest-") as temp:
        root = Path(temp)
        (root / "config").mkdir()
        (root / "src").mkdir()
        (root / "docs" / "specs").mkdir(parents=True)
        (root / "config" / "fixture.json").write_text(
            '{"fixture_value": 1, "fixture_good_value": 1}\n', encoding="utf-8"
        )
        (root / "src" / "fixture.cpp").write_text(
            'emit("fixture.good");\nemit("fixture.other");\n', encoding="utf-8"
        )
        fixture = """# Fixture spec

### R-TEST-GOOD-01 - Good rule

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | fixture | fixture; `src/fixture.cpp` | - | 2026-12-06 |

Fixture prose, unrelated to the repository.

Numbers: `fixture_good_value` = 1 (`config/fixture.json`).

Good events: `fixture.good` with `ok=true`.
Bad events: `fixture.other` with `ok=false`.
Falsifier: the fixture event never fires.

### R-TEST-MISSING-02 - Missing bad event

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | fixture | fixture; `src/fixture.cpp` | - | 2026-12-06 |

Numbers: `fixture_value` = 1.

Good events: `fixture.good`.
Bad events: `fixture.absent`.
Falsifier: the absent event never fires.

### R-TEST-SUPERSEDES-03 - Supersedes target is still active

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | fixture | fixture; `src/fixture.cpp` | R-TEST-GOOD-01 | 2026-12-06 |

Numbers: `fixture_value` = 2.

Good events: `fixture.good`.
Bad events: `fixture.other`.
Falsifier: the fixture value never changes.
"""
        (root / "docs" / "specs" / "fixture.md").write_text(fixture, encoding="utf-8")

        report = lint(root, check_stale=False)
        codes = {finding.code for finding in report.errors}
        warning_codes = {finding.code for finding in report.warnings}

        failures: list[str] = []
        if "supersedes-not-superseded" not in codes:
            failures.append("expected supersedes-not-superseded error")
        if "duplicate-config-value" not in codes:
            failures.append("expected duplicate-config-value error")
        if "missing-event" not in warning_codes:
            failures.append("expected missing-event warning for fixture.absent")
        if any(code.startswith("missing-") and code != "missing-event" for code in codes):
            failures.append("good rule produced an unexpected structural error")
        if any(finding.rule == "R-TEST-GOOD-01" for finding in report.errors):
            failures.append("good rule produced an error")
        if any(
            finding.rule == "R-TEST-MISSING-02" and finding.code != "missing-event"
            for finding in report.warnings
        ):
            failures.append("missing-event rule produced an unexpected warning")

        if failures:
            print("FAIL: " + "; ".join(failures))
            for group in (report.errors, report.warnings, report.pending):
                for finding in group:
                    print(format_finding(finding))
            return 1
        print("PASS")
        return 0


def main(argv: Optional[list[str]] = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--changed", action="store_true", help="scan only specs changed vs HEAD plus untracked specs")
    parser.add_argument("--strict", action="store_true", help="treat warnings as fatal")
    parser.add_argument("--json", action="store_true", help="emit JSON")
    parser.add_argument("--self-test", action="store_true", help="run the built-in temporary-fixture self-test")
    args = parser.parse_args(argv)

    if args.self_test:
        return run_self_test()

    root = Path(__file__).resolve().parent.parent
    selected: Optional[set[Path]] = None
    if args.changed:
        selected = changed_specs(root)
        if selected is None:
            print("spec-lint: not a git checkout; scanning all specs", file=sys.stderr)
    report = lint(root, selected=selected)
    write_report(report, args.json)
    if report.errors:
        return 1
    if args.strict and report.warnings:
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
