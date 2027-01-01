#!/usr/bin/env python3
# 2026-11-19
# Rule: R-COORD-TASK-OWNER-01 — expiring, versioned issue/task ownership.
"""Shared persistent coordination brain for concurrent MiMITA agents.

The brain owns tasks, user directives, append-only notes, decisions, messages,
short edit leases, shared-file regions, freezes, and the global agent halt.
Rules: R-DEVLOOP-BUILD-DEDUPE-01.
It is deliberately independent of builds, gameplay, and the dev-loop daemon.

Agents are named workers. The brain is the shared source of truth.
"""

from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import sqlite3
import subprocess
import sys
import time
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts import wake_state  # noqa: E402
from devscripts.path_containment import resolve_within  # noqa: E402

DEFAULT_TTL_MINUTES = 15
DEFAULT_OWNER_CLAIM_TTL_MINUTES = 30
DEFAULT_QUESTION_MINUTES = 5
LONG_QUESTION_MINUTES = 15
LEASE_CHECK_MINUTES = 10
EVENT_LEVEL = "IMPORTANT"
PROCESS_INSTANCE_ID = uuid.uuid4().hex


def hidden_subprocess_kwargs() -> dict:
    """Keep child Python helpers invisible when the host has no console."""
    if os.name != "nt":
        return {}
    startupinfo = subprocess.STARTUPINFO()
    startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startupinfo.wShowWindow = subprocess.SW_HIDE
    return {
        "creationflags": getattr(subprocess, "CREATE_NO_WINDOW", 0),
        "startupinfo": startupinfo,
    }
PROTECTED_PREFIXES = (".git/", ".dev/", "build/", "logs/")
DECISION_DOC_ROOT = ROOT / "docs" / "coordination" / "decisions"
ISSUE_DOC_ROOT = ROOT / "docs" / "issues"


class CoordError(RuntimeError):
    def __init__(self, message: str, code: int = 2):
        super().__init__(message)
        self.code = code


def utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def utc_after(minutes: float) -> str:
    value = datetime.datetime.now(datetime.timezone.utc) + datetime.timedelta(
        minutes=minutes)
    return value.isoformat(timespec="milliseconds").replace("+00:00", "Z")


def _utc_after_timestamp(timestamp: str, minutes: float) -> str:
    value = datetime.datetime.fromisoformat(
        str(timestamp).replace("Z", "+00:00"))
    value = value + datetime.timedelta(minutes=minutes)
    return value.astimezone(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def new_id(prefix: str) -> str:
    return f"{prefix}-{uuid.uuid4().hex[:12]}"


def parse_utc(text: str) -> datetime.datetime | None:
    try:
        value = datetime.datetime.fromisoformat(str(text).replace("Z", "+00:00"))
    except (TypeError, ValueError):
        return None
    if value.tzinfo is None:
        value = value.replace(tzinfo=datetime.timezone.utc)
    return value


def age_minutes(text: str, now: datetime.datetime | None = None) -> float:
    stamp = parse_utc(text)
    if stamp is None:
        return 1.0e9
    now = now or datetime.datetime.now(datetime.timezone.utc)
    return (now - stamp).total_seconds() / 60.0


def until_minutes(text: str, now: datetime.datetime | None = None) -> float:
    stamp = parse_utc(text)
    if stamp is None:
        return -1.0
    now = now or datetime.datetime.now(datetime.timezone.utc)
    return (stamp - now).total_seconds() / 60.0


def paths_overlap(left: str, right: str) -> bool:
    first = str(left).replace("\\", "/").strip().rstrip("/")
    second = str(right).replace("\\", "/").strip().rstrip("/")
    if not first or not second:
        return False
    return (first == second or first.startswith(second + "/")
            or second.startswith(first + "/"))


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    try:
        with path.open("rb") as handle:
            for block in iter(lambda: handle.read(1024 * 1024), b""):
                digest.update(block)
    except OSError:
        return ""
    return digest.hexdigest()


def find_enclosing_function(lines: list[str], line_number: int) -> str:
    """Best-effort lead for the enclosing function; agents must verify it."""
    if not lines or line_number < 1:
        return ""
    index = min(int(line_number), len(lines)) - 1
    control = ("if", "for", "while", "switch", "catch", "return", "else",
               "case", "sizeof", "decltype")
    for cursor in range(index, max(-1, index - 400), -1):
        text = lines[cursor].strip()
        if not text or text.startswith(("//", "#", "*", "/*")):
            continue
        match = re.match(r"(?:def|class)\s+([A-Za-z_]\w*)", text)
        if match:
            return match.group(1)
        match = re.search(
            r"([A-Za-z_~][A-Za-z0-9_:~]*)\s*\([^;{}]*\)\s*(?:const\s*)?"
            r"(?:noexcept\s*)?(?:\{|$)", text)
        if match:
            name = match.group(1)
            if name.split("::")[0] in control:
                continue
            # Avoid obvious call sites without a following block opener.
            tail = lines[cursor + 1].strip() if cursor + 1 < len(lines) else ""
            if "{" in text or tail.startswith("{"):
                return name.split("::")[-1]
    return ""


class FileLock:
    """Short-lived cross-platform advisory lock for the audit stream."""

    def __init__(self, path: Path):
        self.path = path
        self.handle = None
        self.platform = "windows" if os.name == "nt" else "posix"

    def __enter__(self) -> "FileLock":
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self.handle = self.path.open("a+b")
        self.handle.seek(0, os.SEEK_END)
        if self.handle.tell() == 0:
            self.handle.write(b"\0")
            self.handle.flush()
        self.handle.seek(0)
        for _ in range(100):
            try:
                if self.platform == "windows":
                    import msvcrt
                    msvcrt.locking(self.handle.fileno(), msvcrt.LK_NBLCK, 1)
                else:
                    import fcntl
                    fcntl.flock(self.handle.fileno(),
                                fcntl.LOCK_EX | fcntl.LOCK_NB)
                return self
            except OSError:
                time.sleep(0.02)
        raise CoordError("coordination audit lock is busy", 4)

    def __exit__(self, *_exc) -> None:
        if self.handle is None:
            return
        try:
            self.handle.seek(0)
            if self.platform == "windows":
                import msvcrt
                msvcrt.locking(self.handle.fileno(), msvcrt.LK_UNLCK, 1)
            else:
                import fcntl
                fcntl.flock(self.handle.fileno(), fcntl.LOCK_UN)
        except OSError:
            pass
        finally:
            self.handle.close()
            self.handle = None


# One contract for issue creation, readiness, and the agent brief. Keep these
# in sync; the 2026-11-22 review found readiness/brief/add disagreeing.
ISSUE_REQUIRED_FIELDS = (
    "title",
    "human_quote",
    "summary",
    "reproduction",
    "expected_behavior",
    "acceptance",
    "paths",
    "evidence",
    "proof_expectation",
    "risk",
)

# Free-text fields must not contain C0 control characters or DEL. A legacy
# issue carried 0x07 inside its reproduction and no validator noticed.
ISSUE_TEXT_FIELDS = (
    "title",
    "human_quote",
    "summary",
    "reproduction",
    "expected_behavior",
    "acceptance",
    "risk",
    "proof_expectation",
)

# Workflow stages are opt-in for the structured issue workflow. Legacy issues
# keep workflow_stage='' and retain the original Definition-of-Ready behavior.
WORKFLOW_STAGES = (
    "intake",
    "research",
    "implementation",
    "gate1",
    "gate2",
    "closed",
)

FINDING_SECTIONS = (
    "question",
    "interpretation",
    "user_experience",
    "related_issue",
    "current_code",
    "missing_capability",
    "hypothesis",
    "alternative",
    "event",
    "external_reference",
    "implementation",
    "test",
    "technical_review",
    "human_review",
)

RESEARCH_REQUIRED_SECTIONS = (
    "interpretation",
    "user_experience",
    "related_issue",
    "current_code",
    "missing_capability",
    "hypothesis",
    "alternative",
    "event",
    "external_reference",
    "implementation",
    "test",
)

SOURCE_FINDING_SECTIONS = ("current_code", "event", "test")
GATE1_CHECKS = ("evidence", "coverage", "duplication", "regressions",
                "efficiency")


def has_control_chars(value: object) -> bool:
    return any(
        (ord(char) < 32 and char not in "\n\t\r") or ord(char) == 127
        for char in str(value or ""))


def clean_control_chars(value: object) -> str:
    return "".join(
        char for char in str(value or "")
        if (ord(char) >= 32 or char in "\n\t\r") and ord(char) != 127)


class CoordStore:
    def __init__(self, root: Path | None = None, *, publish_docs: bool = True,
                 docs_root: Path | None = None,
                 issue_docs_root: Path | None = None,
                 repo_root: Path | None = None):
        configured = os.environ.get("MIMITA_COORD_ROOT", "").strip()
        candidate = Path(configured) if configured else (root or ROOT / ".dev" / "agent-coord")
        self.root = resolve_within(ROOT, candidate, label="coordination root")
        self.repo_root = Path(repo_root).resolve() if repo_root else None
        self.root.mkdir(parents=True, exist_ok=True)
        (self.root / "proposals").mkdir(parents=True, exist_ok=True)
        (self.root / "reviews").mkdir(parents=True, exist_ok=True)
        self.publish_docs = publish_docs
        default_root = (ROOT / ".dev" / "agent-coord").resolve()
        isolated_root = self.root.resolve() != default_root
        self.docs_root = docs_root or (
            self.root / "decisions" if isolated_root else DECISION_DOC_ROOT)
        self.issue_docs_root = issue_docs_root or (
            self.root / "issues" if isolated_root else ISSUE_DOC_ROOT)
        self.conn = sqlite3.connect(self.root / "brain.db", timeout=10.0)
        self.conn.row_factory = sqlite3.Row
        self.conn.execute("PRAGMA journal_mode=WAL")
        self.conn.execute("PRAGMA synchronous=NORMAL")
        self._schema()

    def close(self) -> None:
        self.conn.close()

    def _schema(self) -> None:
        self.conn.executescript(
            """
            CREATE TABLE IF NOT EXISTS agents (
                agent TEXT PRIMARY KEY,
                task TEXT NOT NULL DEFAULT '',
                status TEXT NOT NULL DEFAULT 'active',
                pid INTEGER NOT NULL DEFAULT 0,
                session TEXT NOT NULL DEFAULT '',
                started_utc TEXT NOT NULL,
                last_seen_utc TEXT NOT NULL,
                cursor INTEGER NOT NULL DEFAULT 0
            );
            CREATE TABLE IF NOT EXISTS tasks (
                id TEXT PRIMARY KEY,
                title TEXT NOT NULL DEFAULT '',
                state TEXT NOT NULL DEFAULT 'open',
                owner TEXT NOT NULL DEFAULT '',
                method TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                updated_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS task_deps (
                task_id TEXT NOT NULL,
                before_id TEXT NOT NULL,
                PRIMARY KEY (task_id, before_id)
            );
            CREATE TABLE IF NOT EXISTS directives (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                agent TEXT NOT NULL,
                source TEXT NOT NULL,
                via_agent TEXT NOT NULL DEFAULT '',
                task_id TEXT NOT NULL DEFAULT '',
                text TEXT NOT NULL,
                method TEXT NOT NULL DEFAULT '',
                priority TEXT NOT NULL DEFAULT 'normal',
                status TEXT NOT NULL DEFAULT 'active',
                supersedes INTEGER NOT NULL DEFAULT 0,
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS notes (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                agent TEXT NOT NULL,
                task_id TEXT NOT NULL DEFAULT '',
                body TEXT NOT NULL,
                tags TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS messages (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                msg_id TEXT NOT NULL UNIQUE,
                thread TEXT NOT NULL,
                sender TEXT NOT NULL,
                recipient TEXT NOT NULL,
                kind TEXT NOT NULL,
                subject TEXT NOT NULL DEFAULT '',
                body TEXT NOT NULL DEFAULT '',
                paths TEXT NOT NULL DEFAULT '[]',
                requires_response INTEGER NOT NULL DEFAULT 0,
                due_utc TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                read_at TEXT NOT NULL DEFAULT '',
                answered_at TEXT NOT NULL DEFAULT '',
                reply_to TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS message_receipts (
                msg_id TEXT NOT NULL,
                agent TEXT NOT NULL,
                read_at TEXT NOT NULL,
                PRIMARY KEY (msg_id, agent)
            );
            CREATE TABLE IF NOT EXISTS leases (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                lease_id TEXT NOT NULL UNIQUE,
                path TEXT NOT NULL,
                region TEXT NOT NULL DEFAULT '',
                holder TEXT NOT NULL,
                participants TEXT NOT NULL DEFAULT '[]',
                base_hash TEXT NOT NULL DEFAULT '',
                state TEXT NOT NULL DEFAULT 'active',
                created_utc TEXT NOT NULL,
                expires_utc TEXT NOT NULL,
                released_utc TEXT NOT NULL DEFAULT '',
                released_reason TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS shared_files (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                shared_id TEXT NOT NULL UNIQUE,
                path TEXT NOT NULL,
                participants TEXT NOT NULL,
                regions TEXT NOT NULL,
                state TEXT NOT NULL DEFAULT 'pending',
                created_utc TEXT NOT NULL,
                ended_utc TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS conflicts (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                conflict_id TEXT NOT NULL UNIQUE,
                task_id TEXT NOT NULL DEFAULT '',
                kind TEXT NOT NULL,
                summary TEXT NOT NULL,
                state TEXT NOT NULL DEFAULT 'open',
                created_utc TEXT NOT NULL,
                resolved_decision TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS options (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                option_id TEXT NOT NULL UNIQUE,
                conflict_id TEXT NOT NULL,
                title TEXT NOT NULL,
                tradeoffs TEXT NOT NULL DEFAULT '',
                patch TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS votes (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                conflict_id TEXT NOT NULL,
                option_id TEXT NOT NULL,
                agent TEXT NOT NULL,
                rationale TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                UNIQUE(conflict_id, agent)
            );
            CREATE TABLE IF NOT EXISTS decisions (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                decision_id TEXT NOT NULL UNIQUE,
                task_id TEXT NOT NULL DEFAULT '',
                conflict_id TEXT NOT NULL DEFAULT '',
                inputs TEXT NOT NULL DEFAULT '[]',
                chosen TEXT NOT NULL,
                rejected TEXT NOT NULL DEFAULT '[]',
                rationale TEXT NOT NULL DEFAULT '',
                tradeoffs TEXT NOT NULL DEFAULT '',
                affected_paths TEXT NOT NULL DEFAULT '[]',
                dissent TEXT NOT NULL DEFAULT '[]',
                status TEXT NOT NULL DEFAULT 'active',
                document TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                supersedes TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS proposals (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                proposal_id TEXT NOT NULL UNIQUE,
                path TEXT NOT NULL,
                sender TEXT NOT NULL,
                recipient TEXT NOT NULL,
                patch_path TEXT NOT NULL,
                patch_sha TEXT NOT NULL,
                state TEXT NOT NULL DEFAULT 'open',
                created_utc TEXT NOT NULL,
                applied_utc TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS freezes (
                path TEXT PRIMARY KEY,
                reason TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                released_utc TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS build_windows (
                id TEXT PRIMARY KEY,
                reason TEXT NOT NULL DEFAULT '',
                paths TEXT NOT NULL DEFAULT '[]',
                request_id TEXT NOT NULL DEFAULT '',
                opened_by TEXT NOT NULL DEFAULT '',
                opened_utc TEXT NOT NULL,
                closed_utc TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS halt (
                id INTEGER PRIMARY KEY CHECK (id = 1),
                active INTEGER NOT NULL DEFAULT 0,
                reason TEXT NOT NULL DEFAULT '',
                by_agent TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                released_utc TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS events (
                seq INTEGER PRIMARY KEY AUTOINCREMENT,
                event TEXT NOT NULL,
                agent TEXT NOT NULL DEFAULT '',
                fields TEXT NOT NULL DEFAULT '{}',
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS user_context (
                context_id TEXT PRIMARY KEY,
                quote TEXT NOT NULL,
                quote_hash TEXT NOT NULL,
                source TEXT NOT NULL DEFAULT 'user',
                source_agent TEXT NOT NULL DEFAULT '',
                source_session TEXT NOT NULL DEFAULT '',
                source_ref TEXT NOT NULL DEFAULT '',
                priority TEXT NOT NULL DEFAULT 'normal',
                tags TEXT NOT NULL DEFAULT '[]',
                status TEXT NOT NULL DEFAULT 'new',
                canonical_issue_id TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                updated_utc TEXT NOT NULL
            );
            CREATE UNIQUE INDEX IF NOT EXISTS user_context_source_ref
                ON user_context(source_ref) WHERE source_ref<>'';
            CREATE TABLE IF NOT EXISTS user_context_links (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                context_id TEXT NOT NULL,
                issue_id TEXT NOT NULL,
                relation TEXT NOT NULL DEFAULT 'related',
                linked_by TEXT NOT NULL DEFAULT '',
                reason TEXT NOT NULL DEFAULT '',
                active INTEGER NOT NULL DEFAULT 1,
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS user_context_acks (
                context_id TEXT NOT NULL,
                agent TEXT NOT NULL,
                read_utc TEXT NOT NULL,
                PRIMARY KEY(context_id, agent)
            );
            CREATE TABLE IF NOT EXISTS user_context_corrections (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                context_id TEXT NOT NULL,
                from_issue TEXT NOT NULL DEFAULT '',
                to_issue TEXT NOT NULL DEFAULT '',
                agent TEXT NOT NULL,
                reason TEXT NOT NULL,
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS issues (
                id TEXT PRIMARY KEY,
                title TEXT NOT NULL,
                kind TEXT NOT NULL DEFAULT 'bug',
                state TEXT NOT NULL DEFAULT 'new',
                severity TEXT NOT NULL DEFAULT 'normal',
                priority TEXT NOT NULL DEFAULT 'normal',
                source TEXT NOT NULL DEFAULT 'agent',
                reporter TEXT NOT NULL DEFAULT '',
                via_agent TEXT NOT NULL DEFAULT '',
                owner TEXT NOT NULL DEFAULT '',
                reviewers TEXT NOT NULL DEFAULT '[]',
                human_quote TEXT NOT NULL DEFAULT '',
                summary TEXT NOT NULL DEFAULT '',
                doc_path TEXT NOT NULL DEFAULT '',
                evidence TEXT NOT NULL DEFAULT '{}',
                clarification TEXT NOT NULL DEFAULT '',
                deferred_reason TEXT NOT NULL DEFAULT '',
                deferred_until TEXT NOT NULL DEFAULT '',
                resolution TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                updated_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS issue_tasks (
                issue_id TEXT NOT NULL,
                task_id TEXT NOT NULL,
                step_order INTEGER NOT NULL DEFAULT 0,
                PRIMARY KEY (issue_id, task_id)
            );
            CREATE TABLE IF NOT EXISTS task_proofs (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                proof_id TEXT NOT NULL UNIQUE,
                task_id TEXT NOT NULL,
                agent TEXT NOT NULL,
                status TEXT NOT NULL DEFAULT 'unverified',
                build_id TEXT NOT NULL DEFAULT '',
                game_generation INTEGER NOT NULL DEFAULT 0,
                run_id TEXT NOT NULL DEFAULT '',
                journal_path TEXT NOT NULL DEFAULT '',
                event TEXT NOT NULL DEFAULT '',
                field_predicate TEXT NOT NULL DEFAULT '',
                paths TEXT NOT NULL DEFAULT '[]',
                source_hashes TEXT NOT NULL DEFAULT '{}',
                result TEXT NOT NULL DEFAULT 'unproven',
                reason TEXT NOT NULL DEFAULT '',
                verified_utc TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS issue_quotes (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                issue_id TEXT NOT NULL,
                agent TEXT NOT NULL,
                quote TEXT NOT NULL,
                supports TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS issue_reviews (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                issue_id TEXT NOT NULL,
                agent TEXT NOT NULL,
                verdict TEXT NOT NULL,
                body TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS issue_milestones (
                milestone_id TEXT PRIMARY KEY,
                issue_id TEXT NOT NULL,
                level TEXT NOT NULL,
                actor TEXT NOT NULL DEFAULT '',
                reviewer TEXT NOT NULL DEFAULT '',
                runtime_evidence_id TEXT NOT NULL DEFAULT '',
                regression_attempt_id TEXT NOT NULL DEFAULT '',
                runtime_id TEXT NOT NULL DEFAULT '',
                game_generation INTEGER NOT NULL DEFAULT 0,
                run_id TEXT NOT NULL DEFAULT '',
                note TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS issue_evidence (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                evidence_id TEXT NOT NULL UNIQUE,
                issue_id TEXT NOT NULL,
                task_id TEXT NOT NULL DEFAULT '',
                proof_kind TEXT NOT NULL DEFAULT 'integration',
                build_generation INTEGER NOT NULL DEFAULT 0,
                dll_path TEXT NOT NULL DEFAULT '',
                dll_sha256 TEXT NOT NULL DEFAULT '',
                runtime_id TEXT NOT NULL DEFAULT '',
                run_id TEXT NOT NULL DEFAULT '',
                server_journal TEXT NOT NULL DEFAULT '',
                client_journal TEXT NOT NULL DEFAULT '',
                required_events TEXT NOT NULL DEFAULT '[]',
                matched_events TEXT NOT NULL DEFAULT '[]',
                scenario_passed INTEGER NOT NULL DEFAULT 0,
                result TEXT NOT NULL DEFAULT 'unproven',
                reason TEXT NOT NULL DEFAULT '',
                captured_by TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                verified_utc TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS issue_attempts (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                issue_id TEXT NOT NULL,
                agent TEXT NOT NULL,
                hypothesis TEXT NOT NULL DEFAULT '',
                files TEXT NOT NULL DEFAULT '[]',
                build_id TEXT NOT NULL DEFAULT '',
                game_generation INTEGER NOT NULL DEFAULT 0,
                run_id TEXT NOT NULL DEFAULT '',
                result TEXT NOT NULL DEFAULT 'unknown',
                first_error TEXT NOT NULL DEFAULT '',
                evidence_path TEXT NOT NULL DEFAULT '',
                next_step TEXT NOT NULL DEFAULT '',
                lesson TEXT NOT NULL DEFAULT '',
                source TEXT NOT NULL DEFAULT 'manual',
                ref TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS activity (
                agent TEXT PRIMARY KEY,
                task_id TEXT NOT NULL DEFAULT '',
                issue_id TEXT NOT NULL DEFAULT '',
                phase TEXT NOT NULL DEFAULT '',
                activity TEXT NOT NULL DEFAULT '',
                paths TEXT NOT NULL DEFAULT '[]',
                build_id TEXT NOT NULL DEFAULT '',
                game_generation INTEGER NOT NULL DEFAULT 0,
                run_id TEXT NOT NULL DEFAULT '',
                blocker TEXT NOT NULL DEFAULT '',
                next_step TEXT NOT NULL DEFAULT '',
                wait_reason TEXT NOT NULL DEFAULT '',
                updated_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS build_requests (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                request_id TEXT NOT NULL UNIQUE,
                agent TEXT NOT NULL,
                cohort TEXT NOT NULL DEFAULT '',
                issue_id TEXT NOT NULL DEFAULT '',
                kind TEXT NOT NULL DEFAULT 'integration',
                base_generation INTEGER NOT NULL DEFAULT 0,
                paths TEXT NOT NULL DEFAULT '[]',
                overlay_paths TEXT NOT NULL DEFAULT '[]',
                priority TEXT NOT NULL DEFAULT 'normal',
                why TEXT NOT NULL DEFAULT '',
                expected_seconds INTEGER NOT NULL DEFAULT 0,
                snapshot_fingerprint TEXT NOT NULL DEFAULT '',
                snapshot_source TEXT NOT NULL DEFAULT '',
                status TEXT NOT NULL DEFAULT 'proposed',
                wait_reason TEXT NOT NULL DEFAULT '',
                generation INTEGER NOT NULL DEFAULT 0,
                dll_path TEXT NOT NULL DEFAULT '',
                dll_sha256 TEXT NOT NULL DEFAULT '',
                build_attempt_id TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL,
                updated_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS build_approvals (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                request_id TEXT NOT NULL,
                actor TEXT NOT NULL,
                role TEXT NOT NULL DEFAULT 'peer',
                reason TEXT NOT NULL DEFAULT '',
                evidence TEXT NOT NULL DEFAULT '{}',
                created_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS runtime_registry (
                runtime_id TEXT PRIMARY KEY,
                agent TEXT NOT NULL DEFAULT '',
                cohort TEXT NOT NULL DEFAULT '',
                issue_id TEXT NOT NULL DEFAULT '',
                generation INTEGER NOT NULL DEFAULT 0,
                dll_path TEXT NOT NULL DEFAULT '',
                dll_sha256 TEXT NOT NULL DEFAULT '',
                run_id TEXT NOT NULL DEFAULT '',
                server_pid INTEGER NOT NULL DEFAULT 0,
                client_pids TEXT NOT NULL DEFAULT '[]',
                server_journal TEXT NOT NULL DEFAULT '',
                client_journals TEXT NOT NULL DEFAULT '[]',
                state TEXT NOT NULL DEFAULT 'starting',
                created_utc TEXT NOT NULL,
                updated_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS build_owner (
                id INTEGER PRIMARY KEY CHECK (id = 1),
                agent TEXT NOT NULL DEFAULT '',
                updated_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS work_sessions (
                session_id TEXT PRIMARY KEY,
                agent TEXT NOT NULL,
                task_id TEXT NOT NULL DEFAULT '',
                issue_id TEXT NOT NULL DEFAULT '',
                received_message_id TEXT NOT NULL DEFAULT '',
                state TEXT NOT NULL DEFAULT 'active',
                phase TEXT NOT NULL DEFAULT 'received',
                resume_phase TEXT NOT NULL DEFAULT '',
                started_utc TEXT NOT NULL,
                ended_utc TEXT NOT NULL DEFAULT '',
                elapsed_ms INTEGER NOT NULL DEFAULT 0,
                notes TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS issue_review_scheduler (
                id INTEGER PRIMARY KEY CHECK (id = 1),
                last_completed_count INTEGER NOT NULL DEFAULT 0,
                last_scheduled_utc TEXT NOT NULL DEFAULT '',
                last_attempt_utc TEXT NOT NULL DEFAULT '',
                last_issue_id TEXT NOT NULL DEFAULT '',
                last_wake_id TEXT NOT NULL DEFAULT '',
                last_result TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS work_phases (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                session_id TEXT NOT NULL,
                name TEXT NOT NULL,
                started_utc TEXT NOT NULL,
                started_monotonic_ns INTEGER NOT NULL DEFAULT 0,
                ended_monotonic_ns INTEGER NOT NULL DEFAULT 0,
                started_process_id INTEGER NOT NULL DEFAULT 0,
                ended_process_id INTEGER NOT NULL DEFAULT 0,
                started_process_instance_id TEXT NOT NULL DEFAULT '',
                ended_process_instance_id TEXT NOT NULL DEFAULT '',
                clock_source TEXT NOT NULL DEFAULT 'utc',
                ended_utc TEXT NOT NULL DEFAULT '',
                elapsed_ms INTEGER NOT NULL DEFAULT 0,
                wait_reason TEXT NOT NULL DEFAULT '',
                build_id TEXT NOT NULL DEFAULT '',
                run_id TEXT NOT NULL DEFAULT '',
                notes TEXT NOT NULL DEFAULT '',
                state TEXT NOT NULL DEFAULT 'active'
            );
            CREATE TABLE IF NOT EXISTS issue_findings (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                finding_id TEXT NOT NULL UNIQUE,
                issue_id TEXT NOT NULL,
                section TEXT NOT NULL,
                claim_status TEXT NOT NULL DEFAULT 'observed',
                author TEXT NOT NULL DEFAULT '',
                body TEXT NOT NULL DEFAULT '',
                data TEXT NOT NULL DEFAULT '{}',
                supersedes TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL
            );
            CREATE INDEX IF NOT EXISTS issue_findings_issue_section
                ON issue_findings(issue_id, section, id);
            CREATE TABLE IF NOT EXISTS issue_finding_checks (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                check_id TEXT NOT NULL UNIQUE,
                issue_id TEXT NOT NULL,
                finding_id TEXT NOT NULL,
                state TEXT NOT NULL,
                recorded_commit TEXT NOT NULL DEFAULT '',
                current_commit TEXT NOT NULL DEFAULT '',
                recorded_file_sha256 TEXT NOT NULL DEFAULT '',
                current_file_sha256 TEXT NOT NULL DEFAULT '',
                detail TEXT NOT NULL DEFAULT '',
                checked_by TEXT NOT NULL DEFAULT '',
                created_utc TEXT NOT NULL
            );
            CREATE INDEX IF NOT EXISTS issue_finding_checks_issue
                ON issue_finding_checks(issue_id, finding_id, id);
            """
        )
        self._ensure_task_columns()
        self._ensure_agent_columns()
        self._ensure_work_columns()
        self._ensure_issue_columns()
        self._ensure_owner_claim_columns()
        self._ensure_issue_attempt_columns()
        self._ensure_build_columns()
        self._ensure_message_receipts()
        self._ensure_issue_review_scheduler_columns()
        completed_sessions = int(self.conn.execute(
            "SELECT COUNT(*) FROM work_sessions WHERE ended_utc<>''"
        ).fetchone()[0])
        with self.conn:
            self.conn.execute(
                "INSERT OR IGNORE INTO issue_review_scheduler "
                "(id,last_completed_count,last_scheduled_utc) VALUES (1,?,?)",
                (completed_sessions, utc_now()))
        self.conn.execute(
            "INSERT OR IGNORE INTO halt(id, active, reason, by_agent, created_utc) "
            "VALUES (1, 0, '', '', ?)", (utc_now(),))
        self.conn.commit()

    def _ensure_message_receipts(self) -> None:
        """Upgrade legacy global reads to recipient-specific receipts."""
        with self.conn:
            # A legacy receipt can be attributed safely for a named recipient.
            self.conn.execute(
                "INSERT OR IGNORE INTO message_receipts(msg_id,agent,read_at) "
                "SELECT msg_id,recipient,read_at FROM messages "
                "WHERE read_at<>'' AND recipient NOT IN ('all','any')")
            # For a legacy broadcast, infer only the agent who replied. A bare
            # global read timestamp does not identify which recipients read it.
            self.conn.execute(
                "INSERT OR IGNORE INTO message_receipts(msg_id,agent,read_at) "
                "SELECT m.msg_id,r.sender,m.read_at FROM messages m "
                "JOIN messages r ON r.reply_to=m.msg_id "
                "WHERE m.read_at<>'' AND m.recipient IN ('all','any') "
                "AND r.sender<>m.sender")

    def _unread_count(self, agent: str) -> int:
        return int(self.conn.execute(
            "SELECT COUNT(*) FROM messages m WHERE "
            "(m.recipient=? OR m.recipient IN ('all','any')) AND "
            "NOT EXISTS (SELECT 1 FROM message_receipts r "
            "WHERE r.msg_id=m.msg_id AND r.agent=?)",
            (agent, agent)).fetchone()[0])

    def _total_unread_count(self) -> int:
        """R-COORD-SNAPSHOT-UNREAD-01: aggregate without scanning per agent."""
        agents = self.conn.execute("SELECT COUNT(*) FROM agents").fetchone()[0]
        broadcasts = self.conn.execute(
            "SELECT COUNT(*) FROM messages WHERE recipient IN ('all','any')"
        ).fetchone()[0]
        direct = self.conn.execute(
            "SELECT COUNT(*) FROM messages m JOIN agents a ON a.agent=m.recipient "
            "WHERE m.recipient NOT IN ('all','any')"
        ).fetchone()[0]
        read = self.conn.execute(
            "SELECT COUNT(*) FROM message_receipts r "
            "JOIN agents a ON a.agent=r.agent JOIN messages m ON m.msg_id=r.msg_id "
            "WHERE m.recipient IN ('all','any') OR m.recipient=r.agent"
        ).fetchone()[0]
        return int(agents * broadcasts + direct - read)

    def _ensure_agent_columns(self) -> None:
        existing = {str(row[1]) for row in self.conn.execute(
            "PRAGMA table_info(agents)")}
        additions = {
            "parent": "TEXT NOT NULL DEFAULT ''",
            "cohort": "TEXT NOT NULL DEFAULT ''",
            "capabilities": "TEXT NOT NULL DEFAULT '[]'",
            "budget": "TEXT NOT NULL DEFAULT '{}'",
            "model_id": "TEXT NOT NULL DEFAULT ''",
            "reasoning_effort": "TEXT NOT NULL DEFAULT ''",
        }
        with self.conn:
            for name, definition in additions.items():
                if name not in existing:
                    self.conn.execute(
                        f"ALTER TABLE agents ADD COLUMN {name} {definition}")

    def _ensure_issue_review_scheduler_columns(self) -> None:
        existing = {str(row[1]) for row in self.conn.execute(
            "PRAGMA table_info(issue_review_scheduler)")}
        additions = {
            "last_completed_count": "INTEGER NOT NULL DEFAULT 0",
            "last_scheduled_utc": "TEXT NOT NULL DEFAULT ''",
            "last_attempt_utc": "TEXT NOT NULL DEFAULT ''",
            "last_issue_id": "TEXT NOT NULL DEFAULT ''",
            "last_wake_id": "TEXT NOT NULL DEFAULT ''",
            "last_result": "TEXT NOT NULL DEFAULT ''",
        }
        with self.conn:
            for name, definition in additions.items():
                if name not in existing:
                    self.conn.execute(
                        f"ALTER TABLE issue_review_scheduler ADD COLUMN "
                        f"{name} {definition}")

    def _ensure_task_columns(self) -> None:
        existing = {str(row[1]) for row in self.conn.execute(
            "PRAGMA table_info(tasks)")}
        additions = {
            "issue_id": "TEXT NOT NULL DEFAULT ''",
            "priority": "TEXT NOT NULL DEFAULT 'normal'",
            "acceptance": "TEXT NOT NULL DEFAULT ''",
            "evidence": "TEXT NOT NULL DEFAULT ''",
            "deferred_reason": "TEXT NOT NULL DEFAULT ''",
            "deferred_until": "TEXT NOT NULL DEFAULT ''",
            "proof_exempt_reason": "TEXT NOT NULL DEFAULT ''",
            "proof_exempt_paths": "TEXT NOT NULL DEFAULT '[]'",
        }
        with self.conn:
            for name, definition in additions.items():
                if name not in existing:
                    self.conn.execute(
                        f"ALTER TABLE tasks ADD COLUMN {name} {definition}")
            issue_columns = {str(row[1]) for row in self.conn.execute(
                "PRAGMA table_info(issues)")}
            issue_additions = {
                "proof_exempt_reason": "TEXT NOT NULL DEFAULT ''",
                "proof_exempt_paths": "TEXT NOT NULL DEFAULT '[]'",
                "reproduction": "TEXT NOT NULL DEFAULT ''",
                "expected_behavior": "TEXT NOT NULL DEFAULT ''",
                "acceptance": "TEXT NOT NULL DEFAULT ''",
                "paths": "TEXT NOT NULL DEFAULT '[]'",
                "related_build": "TEXT NOT NULL DEFAULT ''",
                "related_run": "TEXT NOT NULL DEFAULT ''",
                "dependencies": "TEXT NOT NULL DEFAULT '[]'",
                "risk": "TEXT NOT NULL DEFAULT ''",
                "proof_expectation": "TEXT NOT NULL DEFAULT ''",
            }
            for name, definition in issue_additions.items():
                if name not in issue_columns:
                    self.conn.execute(
                        f"ALTER TABLE issues ADD COLUMN {name} {definition}")

    def _ensure_work_columns(self) -> None:
        existing = {str(row[1]) for row in self.conn.execute(
            "PRAGMA table_info(work_sessions)")}
        if "resume_phase" not in existing:
            with self.conn:
                self.conn.execute(
                    "ALTER TABLE work_sessions ADD COLUMN resume_phase "
                    "TEXT NOT NULL DEFAULT ''")
        phase_columns = {str(row[1]) for row in self.conn.execute(
            "PRAGMA table_info(work_phases)")}
        additions = {
            "started_monotonic_ns": "INTEGER NOT NULL DEFAULT 0",
            "ended_monotonic_ns": "INTEGER NOT NULL DEFAULT 0",
            "started_process_id": "INTEGER NOT NULL DEFAULT 0",
            "ended_process_id": "INTEGER NOT NULL DEFAULT 0",
            "started_process_instance_id": "TEXT NOT NULL DEFAULT ''",
            "ended_process_instance_id": "TEXT NOT NULL DEFAULT ''",
            "clock_source": "TEXT NOT NULL DEFAULT 'utc'",
        }
        with self.conn:
            for name, definition in additions.items():
                if name not in phase_columns:
                    self.conn.execute(
                        f"ALTER TABLE work_phases ADD COLUMN {name} {definition}")

    def _ensure_issue_columns(self) -> None:
        existing = {str(row[1]) for row in self.conn.execute(
            "PRAGMA table_info(issues)")}
        additions = {
            "plan_path": "TEXT NOT NULL DEFAULT ''",
            "estimate_hours": "REAL NOT NULL DEFAULT 0",
            "plan_ready_utc": "TEXT NOT NULL DEFAULT ''",
            "first_intentional_work_utc": "TEXT NOT NULL DEFAULT ''",
            "workflow_stage": "TEXT NOT NULL DEFAULT ''",
            "research_complete": "INTEGER NOT NULL DEFAULT 0",
            "research_not_needed_reason": "TEXT NOT NULL DEFAULT ''",
            "research_summary": "TEXT NOT NULL DEFAULT ''",
            "research_completed_utc": "TEXT NOT NULL DEFAULT ''",
            "research_completed_by": "TEXT NOT NULL DEFAULT ''",
        }
        with self.conn:
            for name, definition in additions.items():
                if name not in existing:
                    self.conn.execute(
                        f"ALTER TABLE issues ADD COLUMN {name} {definition}")

    def _ensure_owner_claim_columns(self) -> None:
        owner_columns = {
            "owner_version": "INTEGER NOT NULL DEFAULT 0",
            "owner_session": "TEXT NOT NULL DEFAULT ''",
            "owner_model": "TEXT NOT NULL DEFAULT ''",
            "owner_effort": "TEXT NOT NULL DEFAULT ''",
            "owner_claimed_utc": "TEXT NOT NULL DEFAULT ''",
            "owner_heartbeat_utc": "TEXT NOT NULL DEFAULT ''",
            "owner_expires_utc": "TEXT NOT NULL DEFAULT ''",
        }
        with self.conn:
            self.conn.execute(
                "CREATE TABLE IF NOT EXISTS owner_claim_history ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "item_type TEXT NOT NULL, item_id TEXT NOT NULL, "
                "version INTEGER NOT NULL, owner_agent TEXT NOT NULL, "
                "owner_label TEXT NOT NULL, agent_session TEXT NOT NULL DEFAULT '', "
                "model_id TEXT NOT NULL DEFAULT '', effort TEXT NOT NULL DEFAULT '', "
                "claimed_utc TEXT NOT NULL, heartbeat_utc TEXT NOT NULL, "
                "expires_utc TEXT NOT NULL, state TEXT NOT NULL DEFAULT 'active', "
                "ended_utc TEXT NOT NULL DEFAULT '', ended_by TEXT NOT NULL DEFAULT '', "
                "end_reason TEXT NOT NULL DEFAULT '', "
                "UNIQUE(item_type,item_id,version))")
            self.conn.execute(
                "CREATE INDEX IF NOT EXISTS owner_claim_active_lookup "
                "ON owner_claim_history(item_type,item_id,state)")
            for table in ("issues", "tasks"):
                existing = {str(row[1]) for row in self.conn.execute(
                    f"PRAGMA table_info({table})")}
                for name, definition in owner_columns.items():
                    if name not in existing:
                        self.conn.execute(
                            f"ALTER TABLE {table} ADD COLUMN {name} {definition}")
        self._migrate_owner_claims("issues")
        self._migrate_owner_claims("tasks")

    def _migrate_owner_claims(self, table: str) -> None:
        item_type = "issue" if table == "issues" else "task"
        now = utc_now()
        rows = self.conn.execute(
            f"SELECT id, owner, updated_utc FROM {table} "
            "WHERE owner<>'' AND lower(owner) NOT IN ('unowned','unassigned')"
        ).fetchall()
        for row in rows:
            item_id = str(row["id"])
            existing = self.conn.execute(
                "SELECT 1 FROM owner_claim_history WHERE item_type=? AND item_id=? "
                "LIMIT 1", (item_type, item_id)).fetchone()
            if existing:
                continue
            owner = str(row["owner"])
            agent_row = self._agent_row(owner)
            active = bool(agent_row and agent_row["status"] == "active")
            session_id = str(agent_row["session"] or "") if agent_row else ""
            model_id = str(agent_row["model_id"] or "") if agent_row else ""
            effort = str(agent_row["reasoning_effort"] or "") if agent_row else ""
            heartbeat = (str(agent_row["last_seen_utc"] or "")
                         if active and agent_row else str(row["updated_utc"] or now))
            if active:
                try:
                    expires = _utc_after_timestamp(
                        heartbeat, DEFAULT_OWNER_CLAIM_TTL_MINUTES)
                except ValueError:
                    expires = now
            else:
                expires = now
            with self.conn:
                self.conn.execute(
                    "INSERT OR IGNORE INTO owner_claim_history(item_type,item_id,"
                    "version,owner_agent,owner_label,agent_session,model_id,effort,"
                    "claimed_utc,heartbeat_utc,expires_utc,state) "
                    "VALUES (?,?,1,?,?,?,?,?,?,?,?,'active')",
                    (item_type, item_id, owner, owner, session_id, model_id, effort,
                     heartbeat, heartbeat, expires))
                self.conn.execute(
                    f"UPDATE {table} SET owner_version=1, owner_session=?, "
                    "owner_model=?, owner_effort=?, owner_claimed_utc=?, "
                    "owner_heartbeat_utc=?, owner_expires_utc=? WHERE id=? "
                    "AND owner=? AND owner_version=0",
                    (session_id, model_id, effort, heartbeat, heartbeat, expires,
                     item_id, owner))

    def _ensure_issue_attempt_columns(self) -> None:
        existing = {str(row[1]) for row in self.conn.execute(
            "PRAGMA table_info(issue_attempts)")}
        additions = {
            "source": "TEXT NOT NULL DEFAULT 'manual'",
            "ref": "TEXT NOT NULL DEFAULT ''",
        }
        with self.conn:
            for name, definition in additions.items():
                if name not in existing:
                    self.conn.execute(
                        f"ALTER TABLE issue_attempts ADD COLUMN {name} {definition}")

    def _ensure_build_columns(self) -> None:
        existing = {str(row[1]) for row in self.conn.execute(
            "PRAGMA table_info(build_requests)")}
        additions = {
            "why": "TEXT NOT NULL DEFAULT ''",
            "expected_seconds": "INTEGER NOT NULL DEFAULT 0",
            "build_attempt_id": "TEXT NOT NULL DEFAULT ''",
            "snapshot_fingerprint": "TEXT NOT NULL DEFAULT ''",
            "snapshot_source": "TEXT NOT NULL DEFAULT ''",
        }
        with self.conn:
            for name, definition in additions.items():
                if name not in existing:
                    self.conn.execute(
                        f"ALTER TABLE build_requests ADD COLUMN {name} {definition}")

    # ── audit ────────────────────────────────────────────────────────────
    def event(self, name: str, agent: str = "", **fields) -> int:
        created = utc_now()
        payload = json.dumps(fields, ensure_ascii=True, sort_keys=True)
        with self.conn:
            cursor = self.conn.execute(
                "INSERT INTO events(event, agent, fields, created_utc) VALUES (?,?,?,?)",
                (name, agent, payload, created))
            seq = int(cursor.lastrowid or 0)
        record = {
            "category": "AGENT_COORD",
            "event": name,
            "event_id": f"COORD_{seq}",
            "fields": fields,
            "level": EVENT_LEVEL,
            "pid": os.getpid(),
            "process": "agent-coord",
            "process_role": "agent-coord",
            "reason": str(fields.get("reason", "")),
            "run_id": str(fields.get("session", "")),
            "wall_time": created,
            "seq": seq,
        }
        with FileLock(self.root / "coord.lock"):
            with (self.root / "events.jsonl").open("a", encoding="utf-8",
                                                   newline="\n") as handle:
                handle.write(json.dumps(record, separators=(",", ":")) + "\n")
        return seq

    # ── helpers ──────────────────────────────────────────────────────────
    def _agent_row(self, agent: str) -> sqlite3.Row | None:
        return self.conn.execute(
            "SELECT * FROM agents WHERE agent=?", (agent,)).fetchone()

    def require_agent(self, agent: str) -> sqlite3.Row:
        self._sweep_owner_claims(agent)
        row = self._agent_row(agent)
        if row is None:
            raise CoordError(f"unknown agent {agent!r}; run begin first", 2)
        with self.conn:
            self.conn.execute(
                "UPDATE agents SET last_seen_utc=? WHERE agent=?", (utc_now(), agent))
        self._renew_owner_claims(agent, str(row["session"] or ""))
        return row

    def _resolve_path(self, raw: str, *, allow_generated: bool = False) -> str:
        text = str(raw).strip().replace("\\", "/")
        if not text:
            raise CoordError("path is required", 3)
        path = Path(text)
        if not path.is_absolute():
            path = ROOT / path
        try:
            resolved = resolve_within(ROOT, path, label="coordination path")
            relative = resolved.relative_to(ROOT).as_posix()
        except (RuntimeError, ValueError) as error:
            raise CoordError(f"path escapes repository: {raw}", 3) from error
        if not allow_generated and relative.startswith(PROTECTED_PREFIXES):
            raise CoordError(
                f"coordination path is generated or private: {relative}", 3)
        return relative

    def _absolute(self, relative: str) -> Path:
        return ROOT / relative

    def _file_hash(self, relative: str) -> str:
        return sha256_file(self._absolute(relative))

    def _sweep(self, agent: str) -> None:
        now = utc_now()
        with self.conn:
            rows = self.conn.execute(
                "SELECT * FROM leases WHERE state='active' AND expires_utc<=?",
                (now,)).fetchall()
            for row in rows:
                self.conn.execute(
                    "UPDATE leases SET state='expired', released_utc=?, "
                    "released_reason='expired' WHERE id=?",
                    (now, row["id"]))
                self.event("coord.lease.expired", agent,
                           lease=row["lease_id"], path=row["path"],
                           holder=row["holder"], session=agent)

    @staticmethod
    def _owner_label(owner: str, version: int) -> str:
        return f"{owner} v{version}" if version > 1 else owner

    @staticmethod
    def _owner_table(item_type: str) -> str:
        if item_type == "issue":
            return "issues"
        if item_type == "task":
            return "tasks"
        raise CoordError(f"unsupported owner target {item_type!r}", 2)

    def _owner_view(self, item_type: str, item: dict) -> dict:
        owner = str(item.get("owner") or "")
        version = int(item.get("owner_version") or 0)
        item["owner_label"] = self._owner_label(owner, version) if owner else ""
        item["owner_version"] = version
        item["owner_claim"] = None
        if owner:
            claim = self.conn.execute(
                "SELECT * FROM owner_claim_history WHERE item_type=? AND item_id=? "
                "AND state='active' ORDER BY version DESC LIMIT 1",
                (item_type, str(item.get("id") or ""))).fetchone()
            item["owner_claim"] = dict(claim) if claim else None
        item["last_expired_owner"] = None
        expired = self.conn.execute(
            "SELECT owner_agent,owner_label,version,ended_utc,ended_by,end_reason "
            "FROM owner_claim_history WHERE item_type=? AND item_id=? "
            "AND state='expired' ORDER BY version DESC LIMIT 1",
            (item_type, str(item.get("id") or ""))).fetchone()
        if expired:
            item["last_expired_owner"] = dict(expired)
        return item

    def _sweep_owner_claims(self, observed_by: str = "") -> list[dict]:
        now = utc_now()
        expired: list[dict] = []
        with self.conn:
            self.conn.execute("BEGIN IMMEDIATE")
            rows = self.conn.execute(
                "SELECT * FROM owner_claim_history WHERE state='active' "
                "AND expires_utc<=? ORDER BY id", (now,)).fetchall()
            for claim in rows:
                item_type = str(claim["item_type"])
                item_id = str(claim["item_id"])
                table = self._owner_table(item_type)
                owner = str(claim["owner_agent"])
                version = int(claim["version"])
                self.conn.execute(
                    "UPDATE owner_claim_history SET state='expired',ended_utc=?, "
                    "ended_by=?,end_reason='heartbeat_timeout' WHERE id=? "
                    "AND state='active'",
                    (now, observed_by or "system", int(claim["id"])))
                self.conn.execute(
                    f"UPDATE {table} SET owner='',owner_session='',owner_model='',"
                    "owner_effort='',owner_expires_utc='',owner_heartbeat_utc='',"
                    "updated_utc=? WHERE id=? AND owner=? AND owner_version=?",
                    (now, item_id, owner, version))
                expired.append({
                    "item_type": item_type, "item": item_id,
                    "owner": owner, "owner_label": str(claim["owner_label"]),
                    "version": version, "session": str(claim["agent_session"] or ""),
                    "model": str(claim["model_id"] or ""),
                    "effort": str(claim["effort"] or ""),
                    "claimed_utc": str(claim["claimed_utc"]),
                    "expired_utc": now, "expired_by": observed_by or "system",
                    "expires_utc": str(claim["expires_utc"]),
                })
        for item in expired:
            event = f"coord.{item['item_type']}.owner_expired"
            self.event(event, observed_by or "system", item_type=item["item_type"],
                       item=item["item"], **{
                           "issue" if item["item_type"] == "issue" else "task": item["item"]
                       }, expired_owner=item["owner"],
                       expired_owner_label=item["owner_label"],
                       expired_version=item["version"],
                       expired_session=item["session"], model_id=item["model"],
                       reasoning_effort=item["effort"],
                       claimed_utc=item["claimed_utc"],
                       expires_utc=item["expires_utc"], expired_utc=item["expired_utc"],
                       expired_by=item["expired_by"],
                       next_version=item["version"] + 1, session=observed_by)
        return expired

    def _renew_owner_claims(self, agent: str, session_id: str) -> None:
        if not session_id:
            return
        now = utc_now()
        expires = utc_after(DEFAULT_OWNER_CLAIM_TTL_MINUTES)
        with self.conn:
            claims = self.conn.execute(
                "SELECT * FROM owner_claim_history WHERE state='active' "
                "AND owner_agent=? AND (agent_session='' OR agent_session=?)",
                (agent, session_id)).fetchall()
            for claim in claims:
                self.conn.execute(
                    "UPDATE owner_claim_history SET agent_session=?,heartbeat_utc=?, "
                    "expires_utc=? WHERE id=? AND state='active'",
                    (session_id, now, expires, int(claim["id"])))
                table = self._owner_table(str(claim["item_type"]))
                self.conn.execute(
                    f"UPDATE {table} SET owner_session=?,owner_heartbeat_utc=?, "
                    "owner_expires_utc=? WHERE id=? AND owner=? AND owner_version=?",
                    (session_id, now, expires, str(claim["item_id"]), agent,
                     int(claim["version"])))

    def _claim_owner(self, item_type: str, item_id: str, owner: str,
                     changed_by: str, *, claim_only: bool = False) -> dict:
        owner = str(owner or "").strip()
        if not owner or owner.lower() in {"unowned", "unassigned"}:
            return self._release_owner(item_type, item_id, changed_by,
                                       reason="manual_release")
        self._sweep_owner_claims(changed_by)
        table = self._owner_table(item_type)
        now = utc_now()
        expires = utc_after(DEFAULT_OWNER_CLAIM_TTL_MINUTES)
        owner_agent = self._agent_row(owner)
        session_id = str(owner_agent["session"] or "") if owner_agent else ""
        model_id = str(owner_agent["model_id"] or "") if owner_agent else ""
        effort = str(owner_agent["reasoning_effort"] or "") if owner_agent else ""
        previous = None
        claim_row = None
        with self.conn:
            self.conn.execute("BEGIN IMMEDIATE")
            target = self.conn.execute(
                f"SELECT * FROM {table} WHERE id=?", (item_id,)).fetchone()
            if target is None:
                raise CoordError(f"unknown {item_type} {item_id!r}", 2)
            active = self.conn.execute(
                "SELECT * FROM owner_claim_history WHERE item_type=? AND item_id=? "
                "AND state='active' ORDER BY version DESC LIMIT 1",
                (item_type, item_id)).fetchone()
            if (active and str(active["owner_agent"]) == owner and
                    str(active["agent_session"] or "") == session_id):
                self.conn.execute(
                    "UPDATE owner_claim_history SET heartbeat_utc=?,expires_utc=? "
                    "WHERE id=?", (now, expires, int(active["id"])))
                self.conn.execute(
                    f"UPDATE {table} SET owner_heartbeat_utc=?,owner_expires_utc=? "
                    "WHERE id=? AND owner=? AND owner_version=?",
                    (now, expires, item_id, owner, int(active["version"])))
                claim_row = self.conn.execute(
                    "SELECT * FROM owner_claim_history WHERE id=?",
                    (int(active["id"]),)).fetchone()
            elif active and claim_only:
                raise CoordError(
                    f"{item_type} {item_id} is claimed by "
                    f"{active['owner_label']} until {active['expires_utc']}", 2)
            else:
                if active:
                    previous = dict(active)
                    self.conn.execute(
                        "UPDATE owner_claim_history SET state='superseded', "
                        "ended_utc=?,ended_by=?,end_reason='explicit_transfer' "
                        "WHERE id=? AND state='active'",
                        (now, changed_by, int(active["id"])))
                version = int(self.conn.execute(
                    "SELECT COALESCE(MAX(version),0)+1 FROM owner_claim_history "
                    "WHERE item_type=? AND item_id=?", (item_type, item_id)
                ).fetchone()[0])
                label = self._owner_label(owner, version)
                self.conn.execute(
                    "INSERT INTO owner_claim_history(item_type,item_id,version,"
                    "owner_agent,owner_label,agent_session,model_id,effort,"
                    "claimed_utc,heartbeat_utc,expires_utc,state) "
                    "VALUES (?,?,?,?,?,?,?,?,?,?,?,'active')",
                    (item_type, item_id, version, owner, label, session_id,
                     model_id, effort, now, now, expires))
                self.conn.execute(
                    f"UPDATE {table} SET owner=?,owner_version=?,owner_session=?,"
                    "owner_model=?,owner_effort=?,owner_claimed_utc=?,"
                    "owner_heartbeat_utc=?,owner_expires_utc=?,updated_utc=? "
                    "WHERE id=?",
                    (owner, version, session_id, model_id, effort, now, now,
                     expires, now, item_id))
                claim_row = self.conn.execute(
                    "SELECT * FROM owner_claim_history WHERE item_type=? "
                    "AND item_id=? AND version=?",
                    (item_type, item_id, version)).fetchone()
        if previous:
            self.event(f"coord.{item_type}.owner_released", changed_by,
                       item_type=item_type, item=item_id,
                       released_owner=previous["owner_agent"],
                       released_owner_label=previous["owner_label"],
                       released_version=int(previous["version"]),
                       released_by=changed_by, reason="explicit_transfer",
                       session=changed_by)
        if claim_row:
            claim = dict(claim_row)
            self.event(f"coord.{item_type}.owner_claimed", changed_by,
                       item_type=item_type, item=item_id, owner=claim["owner_agent"],
                       owner_label=claim["owner_label"], version=int(claim["version"]),
                       session_id=claim["agent_session"], model_id=claim["model_id"],
                       reasoning_effort=claim["effort"],
                       claimed_utc=claim["claimed_utc"],
                       expires_utc=claim["expires_utc"], session=changed_by)
            return {"item_type": item_type, "item": item_id,
                    "owner": claim["owner_agent"],
                    "owner_label": claim["owner_label"],
                    "version": int(claim["version"]),
                    "session_id": claim["agent_session"],
                    "model_id": claim["model_id"],
                    "reasoning_effort": claim["effort"],
                    "expires_utc": claim["expires_utc"]}
        return {"item_type": item_type, "item": item_id,
                "owner": owner, "owner_label": self._owner_label(
                    owner, int(claim_row["version"])),
                "version": int(claim_row["version"]),
                "expires_utc": claim_row["expires_utc"]}

    def _release_owner(self, item_type: str, item_id: str, released_by: str,
                       *, reason: str) -> dict:
        table = self._owner_table(item_type)
        now = utc_now()
        released = None
        with self.conn:
            self.conn.execute("BEGIN IMMEDIATE")
            target = self.conn.execute(
                f"SELECT owner,owner_version FROM {table} WHERE id=?",
                (item_id,)).fetchone()
            if target is None:
                raise CoordError(f"unknown {item_type} {item_id!r}", 2)
            claim = self.conn.execute(
                "SELECT * FROM owner_claim_history WHERE item_type=? AND item_id=? "
                "AND state='active' ORDER BY version DESC LIMIT 1",
                (item_type, item_id)).fetchone()
            if claim:
                released = dict(claim)
                self.conn.execute(
                    "UPDATE owner_claim_history SET state='released',ended_utc=?, "
                    "ended_by=?,end_reason=? WHERE id=?",
                    (now, released_by, reason, int(claim["id"])))
            self.conn.execute(
                f"UPDATE {table} SET owner='',owner_session='',owner_model='',"
                "owner_effort='',owner_heartbeat_utc='',owner_expires_utc='',"
                "updated_utc=? WHERE id=?", (now, item_id))
        if released:
            self.event(f"coord.{item_type}.owner_released", released_by,
                       item_type=item_type, item=item_id,
                       released_owner=released["owner_agent"],
                       released_owner_label=released["owner_label"],
                       released_version=int(released["version"]),
                       released_by=released_by, reason=reason, released_utc=now,
                       session=released_by)
        return {"item_type": item_type, "item": item_id,
                "owner": "", "owner_label": "unowned",
                "released_owner": released["owner_agent"] if released else "",
                "released_owner_label": released["owner_label"] if released else "",
                "released_version": int(released["version"]) if released else 0,
                "reason": reason, "released_utc": now}

    def _release_agent_owner_claims(self, agent: str, reason: str) -> list[dict]:
        claims = [dict(row) for row in self.conn.execute(
            "SELECT item_type,item_id FROM owner_claim_history WHERE state='active' "
            "AND owner_agent=?", (agent,))]
        released = []
        for claim in claims:
            released.append(self._release_owner(
                str(claim["item_type"]), str(claim["item_id"]), agent,
                reason=reason))
        return released

    def _active_lease(self, path: str) -> sqlite3.Row | None:
        self._sweep("")
        return self.conn.execute(
            "SELECT * FROM leases WHERE path=? AND state='active' "
            "ORDER BY id DESC LIMIT 1", (path,)).fetchone()

    def _shared_for_path(self, path: str) -> sqlite3.Row | None:
        return self.conn.execute(
            "SELECT * FROM shared_files WHERE path=? AND state='accepted' "
            "ORDER BY id DESC LIMIT 1", (path,)).fetchone()

    def _halted(self) -> sqlite3.Row | None:
        row = self.conn.execute("SELECT * FROM halt WHERE id=1").fetchone()
        return row if row and int(row["active"]) else None

    def halted(self) -> dict | None:
        """Public read of the global agent halt for non-coordination callers."""
        row = self._halted()
        return dict(row) if row else None


    def _frozen(self, path: str) -> sqlite3.Row | None:
        rows = self.conn.execute(
            "SELECT * FROM freezes WHERE released_utc='' ORDER BY path").fetchall()
        for row in rows:
            frozen = str(row["path"])
            if path == frozen or path.startswith(frozen.rstrip("/") + "/"):
                return row
        return None

    def _ensure_writable(self, path: str) -> None:
        halted = self._halted()
        if halted:
            raise CoordError(
                f"coordination is halted: {halted['reason'] or 'no reason'}", 2)
        frozen = self._frozen(path)
        if frozen:
            raise CoordError(
                f"path is frozen: {path} ({frozen['reason'] or 'no reason'})", 2)
        window = self._build_window_for_path(path)
        if window:
            raise CoordError(
                f"build window is open: {path} "
                f"({window['reason'] or 'batch build'})", 2)

    # ── agents and sync ──────────────────────────────────────────────────
    def ensure_agent(self, agent: str, task: str = "system") -> dict:
        if self._agent_row(agent) is None:
            return self.begin(agent, task)
        with self.conn:
            self.conn.execute(
                "UPDATE agents SET last_seen_utc=? WHERE agent=?",
                (utc_now(), agent))
        return {"agent": agent, "existing": True}

    def begin(self, agent: str, task: str, *, issue_id: str = "",
              parent: str = "", cohort: str = "", model_id: str = "",
              reasoning_effort: str = "",
              capabilities: list[str] | None = None) -> dict:
        if not agent.strip():
            raise CoordError("agent name is required", 2)
        now = utc_now()
        session = new_id("session")
        with self.conn:
            self.conn.execute(
                "INSERT INTO agents(agent, task, status, pid, session, started_utc, "
                "last_seen_utc, cursor, parent, cohort, capabilities, model_id, "
                "reasoning_effort) "
                "VALUES (?,?,'active',?,?,?,?,0,?,?,?,?,?) "
                "ON CONFLICT(agent) DO UPDATE SET task=excluded.task, status='active', "
                "pid=excluded.pid, session=excluded.session, "
                "last_seen_utc=excluded.last_seen_utc, parent=excluded.parent, "
                "cohort=excluded.cohort, capabilities=excluded.capabilities, "
                "model_id=excluded.model_id, reasoning_effort=excluded.reasoning_effort",
                (agent, task, os.getpid(), session, now, now, parent, cohort,
                 json.dumps(capabilities or []), model_id, reasoning_effort))
        with self.conn:
            self.conn.execute(
                "INSERT INTO activity(agent,task_id,phase,activity,updated_utc) "
                "VALUES (?,?,?,?,?) ON CONFLICT(agent) DO UPDATE SET "
                "phase=excluded.phase, activity=excluded.activity, "
                "updated_utc=excluded.updated_utc",
                (agent, "", "starting", "session started", now))
        self.event("coord.agent.registered", agent, task=task, session=session)
        work = self._active_work_session(agent)
        if work is None:
            work = self.work_start(agent, issue_id=issue_id,
                                   notes=f"activation: {task}")
        elif issue_id and not str(work["issue_id"] or "").strip():
            # Attach the activation to its issue so time reports can see it.
            with self.conn:
                self.conn.execute(
                    "UPDATE work_sessions SET issue_id=? WHERE session_id=?",
                    (issue_id, work["session_id"]))
        return {"agent": agent, "task": task, "session": session,
                "model_id": model_id, "reasoning_effort": reasoning_effort,
                "work_session": str(work["session_id"])}

    def end(self, agent: str) -> dict:
        self.require_agent(agent)
        released_claims = self._release_agent_owner_claims(agent, "session_end")
        work = self._active_work_session(agent)
        if work is not None:
            self.work_end(agent, str(work["session_id"]), notes="agent end")
        now = utc_now()
        with self.conn:
            leases = self.conn.execute(
                "SELECT lease_id, path FROM leases WHERE holder=? AND state='active'",
                (agent,)).fetchall()
            self.conn.execute(
                "UPDATE leases SET state='released', released_utc=?, "
                "released_reason='session_end' WHERE holder=? AND state='active'",
                (now, agent))
            self.conn.execute(
                "UPDATE agents SET status='inactive', last_seen_utc=? WHERE agent=?",
                (now, agent))
            self.conn.execute(
                "UPDATE activity SET phase='inactive', activity='session ended', "
                "blocker='', wait_reason='', updated_utc=? WHERE agent=?",
                (now, agent))
        for lease in leases:
            self.event("coord.lease.released", agent, lease=lease["lease_id"],
                       path=lease["path"], reason="session_end", session=agent)
        self.event("coord.session.ended", agent, session=agent)
        return {"agent": agent, "released": len(leases),
                "released_owner_claims": len(released_claims)}

    def _issue_review_scheduler_tick(self, agent: str, *, trigger: str) -> dict:
        """Schedule one bounded issue review after five sessions or 30 minutes."""
        paused, paused_reason = wake_state.is_paused()
        if paused:
            return {"due": True, "scheduled": False, "paused": True,
                    "reason": f"wake paused: {paused_reason}"}
        halted = self._halted()
        if halted:
            return {"due": True, "scheduled": False, "halted": True,
                    "reason": "coordination halted: "
                              f"{halted['reason'] or 'no reason'}"}
        if self.root != ROOT / ".dev" / "agent-coord":
            return {"due": False, "scheduled": False,
                    "reason": "custom coordination root"}

        now = utc_now()
        completed = int(self.conn.execute(
            "SELECT COUNT(*) FROM work_sessions WHERE ended_utc<>''"
        ).fetchone()[0])
        state = self.conn.execute(
            "SELECT * FROM issue_review_scheduler WHERE id=1").fetchone()
        if state is None:
            return {"due": False, "scheduled": False,
                    "reason": "scheduler state missing"}
        last_count = int(state["last_completed_count"] or 0)
        count_delta = max(0, completed - last_count)
        elapsed_seconds = 0.0
        last_scheduled = str(state["last_scheduled_utc"] or "")
        try:
            if last_scheduled:
                elapsed_seconds = max(0.0, (
                    datetime.datetime.fromisoformat(now.replace("Z", "+00:00")) -
                    datetime.datetime.fromisoformat(last_scheduled.replace("Z", "+00:00"))
                ).total_seconds())
        except ValueError:
            elapsed_seconds = 0.0
        due_by_sessions = count_delta >= 5
        due_by_time = count_delta > 0 and elapsed_seconds >= 1800.0
        if not due_by_sessions and not due_by_time:
            return {"due": False, "scheduled": False,
                    "completed_sessions": completed,
                    "sessions_since_review": count_delta}

        last_attempt = str(state["last_attempt_utc"] or "")
        try:
            attempt_age = (datetime.datetime.fromisoformat(now.replace("Z", "+00:00")) -
                           datetime.datetime.fromisoformat(last_attempt.replace("Z", "+00:00"))).total_seconds()
        except ValueError:
            attempt_age = 60.0
        if last_attempt and attempt_age < 60.0:
            return {"due": True, "scheduled": False,
                    "reason": "retry cooldown", "retry_after_s": int(60 - attempt_age)}

        reviewer = "issue-review-sweeper"
        reviewer_row = self._agent_row(reviewer)
        if reviewer_row is not None and reviewer_row["status"] == "active":
            try:
                active_age = (datetime.datetime.fromisoformat(now.replace("Z", "+00:00")) -
                              datetime.datetime.fromisoformat(
                                  str(reviewer_row["last_seen_utc"]).replace("Z", "+00:00"))).total_seconds()
            except ValueError:
                active_age = 0.0
            if active_age < 900.0:
                return {"due": True, "scheduled": False,
                        "reason": "review agent already active"}

        wake_script = ROOT / "devscripts" / "agent-wake.py"
        wake_root = ROOT / ".dev" / "agent-wake" / "requests"
        for wake_path in wake_root.glob("*.json") if wake_root.exists() else ():
            try:
                wake = json.loads(wake_path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError):
                continue
            if (wake.get("agent") != reviewer or
                    wake.get("status") not in {"queued", "claimed", "launched"}):
                continue
            try:
                wake_age = (datetime.datetime.now(datetime.timezone.utc) -
                            datetime.datetime.fromisoformat(
                                str(wake.get("created_utc", "")).replace("Z", "+00:00"))).total_seconds()
            except ValueError:
                wake_age = 0.0
            if wake.get("status") == "launched" and wake_age >= 900.0:
                # A wake daemon may not be running. Reconcile its child PID
                # before treating an old launch as permanently in flight.
                try:
                    subprocess.run([sys.executable, str(wake_script), "reconcile"],
                                   cwd=ROOT, capture_output=True, text=True,
                                   check=False, timeout=8,
                                   **hidden_subprocess_kwargs())
                    wake = json.loads(wake_path.read_text(encoding="utf-8"))
                except (OSError, subprocess.TimeoutExpired, json.JSONDecodeError):
                    pass
            if (wake.get("status") in {"queued", "claimed", "launched"} and
                    (wake.get("status") == "launched" or wake_age < 900.0)):
                return {"due": True, "scheduled": False,
                        "reason": "review wake already pending",
                        "wake_id": str(wake.get("id") or "")}
            # A queued/claimed wake that never launched should not block the
            # single reviewer slot forever. Cancel its request before retrying.
            subprocess.run([sys.executable, str(wake_script), "cancel",
                            str(wake.get("id") or "")], cwd=ROOT,
                           capture_output=True, text=True, check=False,
                           timeout=8, **hidden_subprocess_kwargs())

        # A wake may have been written just before this process exited. Reuse it
        # by stable cadence key rather than launching duplicate reviewers.
        sweep_key = f"issue-review-sweep-{completed}"
        for wake_path in wake_root.glob("*.json") if wake_root.exists() else ():
            try:
                wake = json.loads(wake_path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError):
                continue
            if (wake.get("dedupe_key") == sweep_key and
                    wake.get("status") in {"queued", "claimed", "launched"}):
                return {"due": True, "scheduled": True,
                        "issue": wake.get("issue", ""),
                        "wake_id": wake.get("id", ""),
                        "reason": "existing review wake reused"}

        cutoff = (datetime.datetime.now(datetime.timezone.utc) -
                  datetime.timedelta(hours=24)).isoformat(
                      timespec="milliseconds").replace("+00:00", "Z")
        candidate = self.conn.execute(
            "SELECT i.id,i.title,i.priority,i.state,i.owner,i.updated_utc, "
            "CASE WHEN EXISTS (SELECT 1 FROM issue_tasks it "
            "JOIN task_proofs tp ON tp.task_id=it.task_id "
            "WHERE it.issue_id=i.id AND "
            "(tp.result IN ('unproven','stale','failed') OR "
            "tp.status IN ('unverified','stale','failed'))) OR EXISTS ("
            "SELECT 1 FROM issue_evidence ie WHERE ie.issue_id=i.id AND "
            "ie.result IN ('unproven','stale','failed')) THEN 0 ELSE 1 END "
            "AS proof_rank, MAX(r.created_utc) AS last_review_utc "
            "FROM issues i LEFT JOIN issue_reviews r ON r.issue_id=i.id "
            "WHERE i.state IN ('new','triaged','in_review','blocked') "
            "GROUP BY i.id HAVING last_review_utc IS NULL OR last_review_utc<? "
            "ORDER BY proof_rank ASC, "
            "CASE i.priority WHEN 'high' THEN 0 WHEN 'normal' THEN 1 "
            "WHEN 'low' THEN 2 ELSE 1 END ASC, "
            "COALESCE(last_review_utc,i.created_utc) ASC LIMIT 1",
            (cutoff,)).fetchone()
        if candidate is None:
            with self.conn:
                self.conn.execute(
                    "UPDATE issue_review_scheduler SET last_completed_count=?, "
                    "last_scheduled_utc=?,last_attempt_utc=?,last_issue_id='', "
                    "last_wake_id='',last_result='no eligible issue' WHERE id=1",
                    (completed, now, now))
            self.event("coord.issue_review.skipped", agent,
                       reason="no eligible open issue", trigger=trigger,
                       completed_sessions=completed)
            return {"due": True, "scheduled": False,
                    "reason": "no eligible open issue",
                    "completed_sessions": completed}

        adapters = [name for name in ("opencode", "codex") if shutil.which(name)]
        if not adapters:
            reason = "no wake adapter available"
            with self.conn:
                self.conn.execute(
                    "UPDATE issue_review_scheduler SET last_attempt_utc=?, "
                    "last_result=? WHERE id=1", (now, reason))
            self.event("coord.issue_review.failed", agent,
                       issue=str(candidate["id"]), reason=reason,
                       trigger=trigger, completed_sessions=completed)
            self._issue_append(
                agent, str(candidate["id"]), "Scheduled review unavailable",
                f"Observed: review cadence was due at completed_sessions={completed}, "
                f"but no wake adapter was available. No reviewer was launched. "
                f"Next check: retry on the next coordination activation after the "
                f"60-second retry cooldown. Trigger={trigger}.")
            return {"due": True, "scheduled": False,
                    "issue": str(candidate["id"]),
                    "reason": reason}

        prompt = (
            f"Complete one bounded independent review of {candidate['id']}. "
            "Start with issue brief/readiness, proof status, linked artifacts, "
            "and the latest relevant journals. Append one evidence-grounded "
            "issue review with observed facts, inference/uncertainty, contrary "
            "evidence, and the next discriminating check. Do not edit source, "
            "build, close, or claim a fix. If no new evidence is available, "
            "record that and a concrete next step rather than inventing a claim. "
            "Then do a short development-process review of the evidence you "
            "used: if it demonstrates a repeated delay, missing evidence, human-only "
            "step, avoidable retry, or safe AI capability, append one specific "
            "proposal with a measurable target and smallest experiment to the "
            "best existing improvement issue (use issue-91e3384b219b for general "
            "process/self-improvement only when appropriate). If no process "
            "improvement is supported by evidence, say none found in this sweep. "
            "Keep claims in the issue cold-handoff-ready and preserve all prior text.")
        command = [
            sys.executable, str(wake_script), "add", "--agent", reviewer,
            "--issue", str(candidate["id"]), "--when", "manual",
            "--adapter", adapters[0], "--dedupe-key", sweep_key,
            "--prompt", prompt,
        ]
        for fallback in adapters[1:]:
            command.extend(["--fallback-adapter", fallback])
        reservation_cutoff = (datetime.datetime.now(datetime.timezone.utc) -
                              datetime.timedelta(seconds=60)).isoformat(
                                  timespec="milliseconds").replace("+00:00", "Z")
        with self.conn:
            reservation = self.conn.execute(
                "UPDATE issue_review_scheduler SET last_attempt_utc=?, "
                "last_result='queueing' WHERE id=1 AND "
                "(last_attempt_utc='' OR last_attempt_utc<?)",
                (now, reservation_cutoff))
        if reservation.rowcount != 1:
            return {"due": True, "scheduled": False,
                    "reason": "another activation reserved this review"}
        try:
            queued = subprocess.run(command, cwd=ROOT, capture_output=True,
                                    text=True, check=False, timeout=12,
                                    **hidden_subprocess_kwargs())
        except (OSError, subprocess.TimeoutExpired) as error:
            reason = str(error)[:300]
            with self.conn:
                self.conn.execute(
                    "UPDATE issue_review_scheduler SET last_attempt_utc=?, "
                    "last_result=? WHERE id=1", (now, reason))
            self.event("coord.issue_review.failed", agent,
                       issue=str(candidate["id"]), reason=reason,
                       trigger=trigger, completed_sessions=completed)
            self._issue_append(
                agent, str(candidate["id"]), "Scheduled review unavailable",
                f"Observed: review wake creation failed: {reason}. No review is "
                f"claimed complete. Next check: retry after the 60-second cooldown; "
                f"trigger={trigger}, completed_sessions={completed}.")
            return {"due": True, "scheduled": False,
                    "issue": str(candidate["id"]),
                    "reason": "wake request failed"}
        if queued.returncode != 0:
            reason = (queued.stderr or queued.stdout or "wake request failed").strip()[-300:]
            with self.conn:
                self.conn.execute(
                    "UPDATE issue_review_scheduler SET last_attempt_utc=?, "
                    "last_result=? WHERE id=1", (now, reason))
            self.event("coord.issue_review.failed", agent,
                       issue=str(candidate["id"]), reason=reason,
                       trigger=trigger, completed_sessions=completed)
            self._issue_append(
                agent, str(candidate["id"]), "Scheduled review unavailable",
                f"Observed: review wake creation failed: {reason}. No review is "
                f"claimed complete. Next check: retry after the 60-second cooldown; "
                f"trigger={trigger}, completed_sessions={completed}.")
            return {"due": True, "scheduled": False,
                    "issue": str(candidate["id"]), "reason": reason}

        try:
            wake = json.loads(queued.stdout)
        except json.JSONDecodeError:
            wake = {}
        wake_id = str(wake.get("id") or "")
        with self.conn:
            self.conn.execute(
                "UPDATE issue_review_scheduler SET last_completed_count=?, "
                "last_scheduled_utc=?,last_attempt_utc=?,last_issue_id=?, "
                "last_wake_id=?,last_result='queued' WHERE id=1",
                (completed, now, now, str(candidate["id"]), wake_id))
        self.event("coord.issue_review.scheduled", agent,
                   issue=str(candidate["id"]), title=str(candidate["title"]),
                   wake_id=wake_id, sweep_key=sweep_key,
                   completed_sessions=completed, trigger=trigger,
                   threshold_sessions=5, interval_seconds=1800)
        self._issue_append(
            agent, str(candidate["id"]), "Scheduled independent review",
            f"A bounded independent review was queued as wake {wake_id} after "
            f"{completed} completed work sessions (trigger={trigger}). The "
            f"review is pending; this scheduling event is not evidence that the "
            f"issue is fixed. The reviewer is instructed to append evidence, "
            f"counterevidence, and a next check.")
        try:
            launched = subprocess.run(
                [sys.executable, str(wake_script), "run", "--once"], cwd=ROOT,
                capture_output=True, text=True, check=False, timeout=12,
                **hidden_subprocess_kwargs())
            launch_result = launched.stdout.strip()[-500:]
            launch_error = launched.stderr.strip()[-300:]
        except (OSError, subprocess.TimeoutExpired) as error:
            launch_result = ""
            launch_error = str(error)[:300]
        if launch_error:
            self._issue_append(
                agent, str(candidate["id"]), "Scheduled review launch delayed",
                f"Observed: wake {wake_id} was persisted but the one-shot wake "
                f"runner returned an error: {launch_error}. The request remains "
                f"queued for the wake daemon; review is still pending.")
        return {"due": True, "scheduled": True,
                "issue": str(candidate["id"]), "wake_id": wake_id,
                "launch_result": launch_result,
                "launch_error": launch_error}

    def sync(self, agent: str, *, mark_read: bool = True) -> dict:
        self.require_agent(agent)
        self._sweep(agent)
        scheduled_review = self._issue_review_scheduler_tick(agent, trigger="sync")
        unread = self.conn.execute(
            "SELECT m.* FROM messages m WHERE "
            "(m.recipient=? OR m.recipient IN ('all','any')) AND "
            "NOT EXISTS (SELECT 1 FROM message_receipts r "
            "WHERE r.msg_id=m.msg_id AND r.agent=?) ORDER BY m.id",
            (agent, agent)).fetchall()
        if mark_read and unread:
            now = utc_now()
            with self.conn:
                for row in unread:
                    self.conn.execute(
                        "INSERT OR IGNORE INTO message_receipts(msg_id,agent,read_at) "
                        "VALUES (?,?,?)", (row["msg_id"], agent, now))
        else:
            now = ""
        message_items = [dict(item) for item in unread]
        for item in message_items:
            item["read_at"] = now if mark_read else ""
        row = self._agent_row(agent)
        cursor = int(row["cursor"]) if row else 0
        events = self.conn.execute(
            "SELECT seq, event, agent, fields, created_utc FROM events "
            "WHERE seq>? ORDER BY seq", (cursor,)).fetchall()
        if events:
            with self.conn:
                self.conn.execute(
                    "UPDATE agents SET cursor=? WHERE agent=?",
                    (int(events[-1]["seq"]), agent))
        unread_context = self.user_context_list(
            agent, limit=20, unread_only=True)
        latest_context = self.user_context_list(limit=10)
        if mark_read and unread_context:
            self.user_context_ack(agent)
        return {
            "agent": agent,
            "messages": message_items,
            "events": [
                {"seq": item["seq"], "event": item["event"],
                 "agent": item["agent"],
                 "fields": json.loads(item["fields"]), "created_utc": item["created_utc"]}
                for item in events
            ],
            "leases": [dict(item) for item in self.conn.execute(
                "SELECT * FROM leases WHERE state='active' ORDER BY path")],
            "shared": [dict(item) for item in self.conn.execute(
                "SELECT * FROM shared_files WHERE state='accepted' ORDER BY path")],
            "conflicts": [dict(item) for item in self.conn.execute(
                "SELECT * FROM conflicts WHERE state='open' ORDER BY id")],
            "decisions": [dict(item) for item in self.conn.execute(
                "SELECT * FROM decisions WHERE status IN ('active','stale') "
                "ORDER BY id DESC LIMIT 10")],
            "halt": dict(self._halted()) if self._halted() else None,
            "freezes": [dict(item) for item in self.conn.execute(
                "SELECT * FROM freezes WHERE released_utc='' ORDER BY path")],
            "activity": [dict(item) for item in self.conn.execute(
                "SELECT * FROM activity ORDER BY agent")],
            "issues": [dict(item) for item in self.conn.execute(
                "SELECT id,title,kind,state,severity,priority,owner,summary,"
                "deferred_reason,deferred_until,updated_utc FROM issues "
                "WHERE state NOT IN ('done','cancelled') ORDER BY updated_utc DESC")],
            "user_context": unread_context,
            "user_context_latest": latest_context,
            "brain_check": self.brain_check(agent),
            "scheduled_issue_review": scheduled_review,
        }

    def _build_resource_sampling_gaps(self) -> list[dict]:
        """Surface missing per-attempt telemetry through every agent brain check."""
        timing_root = ROOT / ".dev" / "build-timings"
        progress_path = ROOT / "build" / "game" / "progress.json"
        progress = {}
        try:
            progress = json.loads(progress_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            pass

        candidates: list[tuple[str, dict, str]] = []
        active_id = str(progress.get("build_attempt_id") or "")
        progress_status = str(progress.get("status") or "").lower()
        is_active = progress_status in {"running", "preparing", "building"}
        if active_id and is_active:
            sidecar = timing_root / f"{active_id}.resource.jsonl"
            latest_event = ""
            if sidecar.exists():
                try:
                    with sidecar.open("rb") as source:
                        source.seek(max(0, sidecar.stat().st_size - 8192))
                        tail = source.read().decode("utf-8", errors="replace")
                    for line in reversed(tail.splitlines()):
                        try:
                            latest_event = str(json.loads(line).get("event") or "")
                            if latest_event:
                                break
                        except json.JSONDecodeError:
                            continue
                except OSError:
                    latest_event = "sidecar_read_failed"
            if not sidecar.exists() or latest_event in {
                    "resource.capture_unavailable", "sidecar_read_failed"}:
                candidates.append((active_id, {
                    "status": "missing" if not sidecar.exists() else "unavailable",
                    "phase": progress.get("phase"),
                    "elapsed_seconds": progress.get("elapsed_s"),
                    "reason": ("no resource sidecar for active attempt"
                               if not sidecar.exists() else latest_event),
                }, "active"))

        # Cold EXE builds are owned by the root dev-loop state machine rather
        # than the game-DLL worker progress file. Reuse their attempt marker.
        try:
            dev_state = json.loads(
                (ROOT / ".dev" / "state.json").read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            dev_state = {}
        exe_progress = dev_state.get("active_build_progress")
        exe_progress = exe_progress if isinstance(exe_progress, dict) else {}
        exe_attempt_id = str(exe_progress.get("build_attempt_id") or "")
        exe_phase = str(exe_progress.get("phase") or "").lower()
        if (exe_attempt_id and exe_phase not in {"completed", "failed", "cancelled"}
                and exe_attempt_id != active_id):
            sidecar = timing_root / f"{exe_attempt_id}.resource.jsonl"
            latest_event = ""
            if sidecar.exists():
                try:
                    with sidecar.open("rb") as source:
                        source.seek(max(0, sidecar.stat().st_size - 8192))
                        tail = source.read().decode("utf-8", errors="replace")
                    for line in reversed(tail.splitlines()):
                        try:
                            latest_event = str(json.loads(line).get("event") or "")
                            if latest_event:
                                break
                        except json.JSONDecodeError:
                            continue
                except OSError:
                    latest_event = "sidecar_read_failed"
            if not sidecar.exists() or latest_event in {
                    "resource.capture_unavailable", "sidecar_read_failed"}:
                candidates.append((exe_attempt_id, {
                    "status": "missing" if not sidecar.exists() else "unavailable",
                    "phase": exe_phase,
                    "reason": ("no resource sidecar for active EXE attempt"
                               if not sidecar.exists() else latest_event),
                }, "active"))

        try:
            summaries = sorted(
                timing_root.glob("game-dll-*.json"),
                key=lambda path: path.stat().st_mtime,
                reverse=True)[:20]
        except OSError:
            summaries = []
        for path in summaries:
            if path.name.endswith((".resource.json", ".context.json")):
                continue
            try:
                summary = json.loads(path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError):
                continue
            attempt_id = str(summary.get("build_attempt_id") or "")
            if not attempt_id or (is_active and attempt_id == active_id):
                continue
            if not summary.get("completed_utc"):
                continue
            capture = summary.get("resource_sampling")
            missing_fields = (capture.get("unavailable_fields", [])
                              if isinstance(capture, dict) else [])
            if (isinstance(capture, dict)
                    and capture.get("status") == "captured"
                    and not missing_fields):
                continue
            candidates.append((attempt_id, {
                "status": (capture.get("status") if isinstance(capture, dict)
                           else "missing"),
                "completed_utc": summary.get("completed_utc"),
                "total_seconds": summary.get("total_seconds"),
                "summary_path": str(path.relative_to(ROOT)),
                "reason": ("resource_sampling field is absent"
                           if not isinstance(capture, dict)
                           else "; ".join(
                               list(capture.get("errors", [])[:3])
                               + [f"unavailable: {field}"
                                  for field in missing_fields[:5]])),
            }, "completed"))
            if len(candidates) >= 3:
                break

        try:
            cold_summaries = sorted(
                timing_root.glob("exe-build-*.resource.json"),
                key=lambda path: path.stat().st_mtime,
                reverse=True)[:5]
        except OSError:
            cold_summaries = []
        for path in cold_summaries:
            try:
                capture = json.loads(path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError):
                continue
            attempt_id = path.name.removesuffix(".resource.json")
            missing_fields = capture.get("unavailable_fields", [])
            if (capture.get("status") == "captured" and not missing_fields):
                continue
            candidates.append((attempt_id, {
                "status": capture.get("status", "missing"),
                "completed_utc": capture.get("completed_utc"),
                "duration_seconds": capture.get("duration_seconds"),
                "summary_path": str(path.relative_to(ROOT)),
                "reason": "; ".join(
                    list(capture.get("errors", [])[:3])
                    + [f"unavailable: {field}"
                       for field in missing_fields[:5]]),
            }, "completed"))
            if len(candidates) >= 3:
                break

        gaps = []
        seen: set[str] = set()
        for attempt_id, details, state in candidates:
            key = f"build-resource-sampling:{attempt_id}"
            if key in seen:
                continue
            seen.add(key)
            gaps.append({
                "gap_key": key,
                "kind": "missing_build_resource_measurement",
                "build_attempt_id": attempt_id,
                "state": state,
                "details": details,
                "next_step": (
                    "Append this gap once to the relevant build/CPU issue, share "
                    "the gap_key with the responsible agent, and implement a "
                    "safe telemetry fix when it is in scope. Do not infer that "
                    "host pressure caused the build without aligned samples."),
            })
            if len(gaps) >= 3:
                break
        return gaps

    def brain_check(self, agent: str) -> dict:
        """Return a bounded issue snapshot after every agent message send."""
        self.require_agent(agent)
        activity = self.conn.execute(
            "SELECT issue_id FROM activity WHERE agent=?", (agent,)).fetchone()
        current_issue_id = str(activity["issue_id"] or "") if activity else ""
        current_issue = None
        if current_issue_id:
            row = self.conn.execute(
                "SELECT id,title,kind,state,priority,owner,summary FROM issues "
                "WHERE id=?", (current_issue_id,)).fetchone()
            current_issue = dict(row) if row else None
        claimable = [dict(row) for row in self.conn.execute(
            "SELECT id,title,kind,state,priority,summary FROM issues "
            "WHERE owner='' AND state NOT IN "
            "('done','cancelled','deferred','needs_clarification','blocked') "
            "ORDER BY CASE priority WHEN 'high' THEN 0 WHEN 'normal' THEN 1 "
            "WHEN 'low' THEN 2 ELSE 1 END, updated_utc LIMIT 5")]
        work = self.next_work(agent, claim=False)
        next_issue = work.get("issue")
        latest_context = self.user_context_list(limit=5)
        unread_context = self.user_context_list(
            agent, limit=5, unread_only=True)
        for context in {item["context_id"]: item
                        for item in [*latest_context, *unread_context]}.values():
            context_id = str(context.get("context_id") or "")
            check = self._context_latest_recurrence(context_id)
            if check:
                context["recurrence_check"] = check
        ambiguous_context = [
            context for context in
            {item["context_id"]: item
             for item in [*latest_context, *unread_context]}.values()
            if (context.get("recurrence_check", {}).get("status") == "review"
                or context.get("recurrence_check", {}).get("review_candidates"))]
        recurrence_by_issue: dict[str, dict] = {}
        recurrence_sources = [*latest_context, *unread_context]
        if current_issue_id:
            recurrence_sources.append(
                {"canonical_issue_id": current_issue_id})
        for context in recurrence_sources:
            issue_id = str(context.get("canonical_issue_id") or "")
            if issue_id and issue_id not in recurrence_by_issue:
                recurrence_by_issue[issue_id] = (
                    self.issue_user_context_recurrence(issue_id))
        return {
            "current_issue": current_issue,
            "latest_user_context": latest_context,
            "unread_user_context": unread_context,
            "ambiguous_user_context": ambiguous_context,
            "user_context_recurrence": list(recurrence_by_issue.values()),
            "next_work": ({
                "issue": {key: next_issue.get(key) for key in
                          ("id", "title", "kind", "state", "priority", "owner")},
                "task": work.get("task"),
                "next_step": work.get("next_step"),
            } if next_issue else None),
            "claimable_issues": claimable,
            "build_resource_gaps": self._build_resource_sampling_gaps(),
            "instructions": (
                "Claim work only when taking responsibility with `next --claim`. "
                "A message that names one existing issue is linked automatically; "
                "pass `--issue <id>` when it is not named or when multiple issues "
                "are discussed. Use `issue suggest` for a separate proposal on an issue. "
                "Before replying about a possibly repeated user requirement, inspect "
                "brain_check.user_context_recurrence or run `issue brief <id> --cold`; "
                "count only linked context quotes about that same requirement, then "
                "tell the user the supported count and latest implementation/proof state. "
                "The supplied linked_user_message_count is issue-wide, not automatically "
                "a count for every requirement on a broad issue."
            ),
        }

    # ── messages ─────────────────────────────────────────────────────────
    def send(self, sender: str, recipient: str, subject: str, body: str,
             *, kind: str = "message", paths: list[str] | None = None,
             requires_response: bool = False, due_minutes: float = 0,
             reply_to: str = "", thread: str = "",
             issue_id: str = "") -> dict:
        self.require_agent(sender)
        issue_id = issue_id.strip()
        if not issue_id:
            candidates = set(re.findall(
                r"\bissue-[A-Za-z0-9_-]+\b", f"{subject}\n{body}", re.IGNORECASE))
            existing = [candidate for candidate in candidates
                        if self.conn.execute(
                            "SELECT 1 FROM issues WHERE id=?", (candidate,)
                        ).fetchone()]
            if len(existing) == 1:
                issue_id = existing[0]
        if issue_id:
            self._issue_row(issue_id)
            if not body.strip():
                raise CoordError("issue-linked message body is required", 2)
        brain = self.brain_check(sender)
        now = utc_now()
        msg_id = new_id("msg")
        thread_id = thread or new_id("thread")
        if reply_to:
            parent = self.conn.execute(
                "SELECT thread FROM messages WHERE msg_id=?", (reply_to,)).fetchone()
            if parent:
                thread_id = parent["thread"]
        due = utc_after(due_minutes) if due_minutes > 0 else ""
        with self.conn:
            self.conn.execute(
                "INSERT INTO messages(msg_id, thread, sender, recipient, kind, "
                "subject, body, paths, requires_response, due_utc, created_utc, "
                "reply_to) VALUES (?,?,?,?,?,?,?,?,?,?,?,?)",
                (msg_id, thread_id, sender, recipient, kind, subject, body,
                 json.dumps(paths or []), 1 if requires_response else 0,
                 due, now, reply_to))
        self.event("coord.message.sent", sender, message=msg_id, thread=thread_id,
                   recipient=recipient, kind=kind, session=sender)
        result = {"message": msg_id, "thread": thread_id, "due_utc": due,
                  "brain_check": brain}
        if issue_id:
            self.issue_discussion(sender, issue_id, body, message_id=msg_id,
                                  subject=subject, kind=kind)
            result["issue_discussion_appended"] = issue_id
        return result

    def reply(self, agent: str, message_id: str, body: str,
              issue_id: str = "") -> dict:
        parent = self.conn.execute(
            "SELECT * FROM messages WHERE msg_id=?", (message_id,)).fetchone()
        if parent is None:
            raise CoordError(f"unknown message {message_id}", 2)
        result = self.send(agent, parent["sender"], "re: " + parent["subject"],
                           body, kind="answer", reply_to=message_id,
                           thread=parent["thread"], issue_id=issue_id)
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "INSERT OR IGNORE INTO message_receipts(msg_id,agent,read_at) "
                "VALUES (?,?,?)", (message_id, agent, now))
            self.conn.execute(
                "UPDATE messages SET answered_at=? WHERE msg_id=?",
                (now, message_id))
        self.event("coord.message.answered", agent, message=message_id,
                   answer=result["message"], session=agent)
        return result

    def wait_for_answer(self, agent: str, message_id: str,
                        timeout_seconds: float) -> dict | None:
        deadline = time.monotonic() + max(0.0, timeout_seconds)
        while time.monotonic() < deadline:
            row = self.conn.execute(
                "SELECT * FROM messages WHERE msg_id=?", (message_id,)).fetchone()
            if row is None:
                return None
            if row["answered_at"]:
                answer = self.conn.execute(
                    "SELECT * FROM messages WHERE reply_to=? ORDER BY id DESC LIMIT 1",
                    (message_id,)).fetchone()
                return dict(answer) if answer else dict(row)
            time.sleep(0.25)
        return None

    def inbox(self, agent: str, *, unread_only: bool = True) -> list[dict]:
        self.require_agent(agent)
        where = (
            "NOT EXISTS (SELECT 1 FROM message_receipts r "
            "WHERE r.msg_id=m.msg_id AND r.agent=?)" if unread_only else "1=1")
        rows = self.conn.execute(
            "SELECT m.*, COALESCE((SELECT r.read_at FROM message_receipts r "
            "WHERE r.msg_id=m.msg_id AND r.agent=?), '') AS agent_read_at "
            f"FROM messages m WHERE {where} AND "
            "(m.recipient=? OR m.recipient IN ('all','any')) ORDER BY m.id",
            (agent, *((agent,) if unread_only else ()), agent)).fetchall()
        if rows and unread_only:
            now = utc_now()
            with self.conn:
                for row in rows:
                    self.conn.execute(
                        "INSERT OR IGNORE INTO message_receipts(msg_id,agent,read_at) "
                        "VALUES (?,?,?)", (row["msg_id"], agent, now))
        result = []
        for item in rows:
            value = dict(item)
            value["read_at"] = value.pop("agent_read_at") or (
                now if unread_only and rows else "")
            result.append(value)
        return result

    # ── tasks, directives, notes ─────────────────────────────────────────
    def task_add(self, agent: str, task_id: str, title: str = "",
                 owner: str = "", *, issue_id: str = "",
                 priority: str = "normal", acceptance: str = "") -> dict:
        self.require_agent(agent)
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "INSERT INTO tasks(id,title,state,owner,method,issue_id,priority,"
                "acceptance,created_utc,updated_utc) "
                "VALUES (?,?, 'open', '', '', ?, ?, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET "
                "title=excluded.title, issue_id=CASE WHEN "
                "excluded.issue_id<>'' THEN excluded.issue_id ELSE tasks.issue_id END, "
                "priority=excluded.priority, updated_utc=excluded.updated_utc",
                (task_id, title, issue_id, priority, acceptance,
                 now, now))
            if issue_id:
                self.conn.execute(
                    "INSERT OR IGNORE INTO issue_tasks(issue_id,task_id,step_order) "
                    "VALUES (?,?,0)", (issue_id, task_id))
        claim = self._claim_owner("task", task_id, owner or agent, agent)
        self.event("coord.task.changed", agent, task=task_id, change="add",
                   owner=claim.get("owner", ""), issue=issue_id)
        return {"task": task_id, "owner": claim.get("owner", ""),
                "owner_label": claim.get("owner_label", ""),
                "owner_version": claim.get("version", 0), "issue": issue_id}

    def task_owner(self, agent: str, task_id: str, owner: str) -> dict:
        self.require_agent(agent)
        result = self._claim_owner("task", task_id, owner, agent)
        self.event("coord.task.changed", agent, task=task_id, change="owner",
                   owner=owner)
        return {"task": task_id, **result}

    def task_claim(self, agent: str, task_id: str) -> dict:
        self.require_agent(agent)
        result = self._claim_owner("task", task_id, agent, agent,
                                   claim_only=True)
        self.event("coord.task.changed", agent, task=task_id, change="claim",
                   owner=result.get("owner", ""))
        return {"task": task_id, **result}

    def task_dep(self, agent: str, task_id: str, before_id: str) -> dict:
        self.require_agent(agent)
        if task_id == before_id or self._dep_reaches(before_id, task_id):
            raise CoordError(f"dependency cycle: {task_id} -> {before_id}", 2)
        with self.conn:
            self.conn.execute(
                "INSERT OR IGNORE INTO task_deps(task_id, before_id) VALUES (?,?)",
                (task_id, before_id))
        self.event("coord.task.changed", agent, task=task_id, change="dependency",
                   before=before_id)
        return {"task": task_id, "before": before_id}

    def _dep_reaches(self, start: str, target: str) -> bool:
        seen: set[str] = set()
        stack = [start]
        while stack:
            current = stack.pop()
            if current == target:
                return True
            if current in seen:
                continue
            seen.add(current)
            stack.extend(row["before_id"] for row in self.conn.execute(
                "SELECT before_id FROM task_deps WHERE task_id=?", (current,)))
        return False

    def task_method(self, agent: str, task_id: str, method: str) -> dict:
        self.require_agent(agent)
        with self.conn:
            self.conn.execute(
                "UPDATE tasks SET method=?, updated_utc=? WHERE id=?",
                (method, utc_now(), task_id))
        self.event("coord.task.changed", agent, task=task_id, change="method",
                   method=method)
        return {"task": task_id, "method": method}

    def _proof_path_hash(self, relative: str) -> str:
        path = Path(relative)
        if not path.is_absolute():
            path = ROOT / path
        return sha256_file(path)

    def proof_add(self, agent: str, task_id: str, *, paths=None,
                  status: str = "runtime_proven", build_id: str = "",
                  game_generation: int = 0, run_id: str = "",
                  journal_path: str = "", event: str = "",
                  field_predicate: str = "") -> dict:
        self.require_agent(agent)
        proof_id = new_id("task-proof")
        path_list = [str(item) for item in (paths or [])]
        hashes = {path: self._proof_path_hash(path) for path in path_list}
        with self.conn:
            self.conn.execute(
                "INSERT INTO task_proofs(proof_id,task_id,agent,status,build_id,"
                "game_generation,run_id,journal_path,event,field_predicate,paths,"
                "source_hashes,created_utc) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)",
                (proof_id, task_id, agent, status, build_id,
                 int(game_generation or 0), run_id, journal_path, event,
                 field_predicate, json.dumps(path_list), json.dumps(hashes),
                 utc_now()))
        self.event("coord.task-proof.added", agent, proof=proof_id,
                   task=task_id, build=build_id,
                   generation=game_generation, run=run_id, session=agent)
        return {"id": proof_id, "task": task_id, "result": "unverified"}

    def proof_verify(self, agent: str, proof_id: str) -> dict:
        self.require_agent(agent)
        row = self.conn.execute(
            "SELECT * FROM task_proofs WHERE proof_id=?", (proof_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown task proof {proof_id!r}", 2)
        reasons: list[str] = []
        matched = False
        if row["journal_path"]:
            try:
                journal = self._artifact_path(str(row["journal_path"]))
                text = journal.read_text(encoding="utf-8", errors="replace")
                for line in text.splitlines():
                    try:
                        value = json.loads(line)
                    except json.JSONDecodeError:
                        continue
                    if row["event"] and value.get("event") != row["event"]:
                        continue
                    fields = value.get("fields") or {}
                    if row["field_predicate"]:
                        key, _, expected = str(row["field_predicate"]).partition("=")
                        actual = fields.get(key)
                        if str(actual) != expected:
                            continue
                    matched = True
                    break
                if not matched:
                    reasons.append("journal event predicate not found")
            except (OSError, RuntimeError) as error:
                reasons.append(f"journal unavailable: {error}")
        elif row["event"]:
            reasons.append("journal path missing")
        result = "proven" if not reasons else "unproven"
        with self.conn:
            self.conn.execute(
                "UPDATE task_proofs SET result=?, reason=?, verified_utc=? "
                "WHERE proof_id=?",
                (result, "; ".join(reasons), utc_now(), proof_id))
        self.event("coord.task-proof.verified", agent, proof=proof_id,
                   task=row["task_id"], result=result,
                   reason="; ".join(reasons), session=agent)
        task = self.conn.execute(
            "SELECT issue_id FROM tasks WHERE id=?", (row["task_id"],)).fetchone()
        if task is not None and task["issue_id"]:
            self.issue_attempt_hook(
                agent, str(task["issue_id"]), source="proof", ref=proof_id,
                hypothesis=f"verify proof {proof_id} for {row['task_id']}",
                result="pass" if result == "proven" else "fail",
                build_id=str(row["build_id"] or ""),
                game_generation=int(row["game_generation"] or 0),
                run_id=str(row["run_id"] or ""),
                first_error="; ".join(reasons),
                evidence_path=str(row["journal_path"] or ""),
                next_step=("close the task with this proof" if result == "proven"
                           else "run the missing event and re-verify"))
        return {"id": proof_id, "task": row["task_id"], "result": result,
                "reason": "; ".join(reasons)}

    def proof_status(self) -> dict:
        stale = 0
        proven = 0
        exempt = 0
        rows = []
        for row in self.conn.execute("SELECT * FROM task_proofs ORDER BY id"):
            item = dict(row)
            if item.get("result") == "exempt":
                exempt += 1
            if item.get("result") == "proven":
                hashes = json.loads(item.get("source_hashes") or "{}")
                changed = [path for path, expected in hashes.items()
                           if self._proof_path_hash(path) != expected]
                if changed:
                    stale += 1
                    item["result"] = "stale"
                    item["reason"] = "source changed: " + ", ".join(changed)
                    with self.conn:
                        self.conn.execute(
                            "UPDATE task_proofs SET result='stale', reason=? "
                            "WHERE proof_id=?", (item["reason"], item["id"]))
                else:
                    proven += 1
            rows.append(item)
        return {"stale": stale, "proven": proven, "exempt": exempt,
                "proofs": rows}

    def proof_exempt(self, agent: str, task_id: str, reason: str,
                     paths=None) -> dict:
        self.require_agent(agent)
        reason = reason.strip()
        if not reason:
            raise CoordError("proof exemption requires a reason", 2)
        path_list = [str(item) for item in (paths or [])]
        hashes = {path: self._proof_path_hash(path) for path in path_list}
        proof_id = new_id("task-proof")
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "UPDATE tasks SET proof_exempt_reason=?, proof_exempt_paths=?, "
                "updated_utc=? WHERE id=?",
                (reason, json.dumps(path_list), now, task_id))
            self.conn.execute(
                "INSERT INTO task_proofs(proof_id,task_id,agent,status,result,"
                "paths,source_hashes,reason,verified_utc,created_utc) "
                "VALUES (?,?,?,'exempt','exempt',?,?,?,?,?)",
                (proof_id, task_id, agent, json.dumps(path_list),
                 json.dumps(hashes), reason, now, now))
        self.event("coord.task-proof.exempt", agent, task=task_id,
                   proof=proof_id, reason=reason, session=agent)
        return {"task": task_id, "exempt": True, "reason": reason,
                "id": proof_id}

    def task_status(self, agent: str, task_id: str, state: str) -> dict:
        self.require_agent(agent)
        if state == "done":
            task = self.conn.execute(
                "SELECT * FROM tasks WHERE id=?", (task_id,)).fetchone()
            exempt = bool(task and task["proof_exempt_reason"]) if task else False
            proven = self.conn.execute(
                "SELECT 1 FROM task_proofs WHERE task_id=? AND result='proven' "
                "LIMIT 1", (task_id,)).fetchone()
            if not exempt and proven is None:
                raise CoordError(
                    "task done requires verified proof or an explicit exemption",
                    5)
        with self.conn:
            self.conn.execute(
                "UPDATE tasks SET state=?, updated_utc=? WHERE id=?",
                (state, utc_now(), task_id))
        self.event("coord.task.changed", agent, task=task_id, change="state",
                   state=state)
        return {"task": task_id, "state": state}

    def directive_add(self, agent: str, text: str, *, task_id: str = "",
                      method: str = "", source: str = "agent",
                      via_agent: str = "", priority: str = "normal") -> dict:
        self.require_agent(agent)
        now = utc_now()
        with self.conn:
            cursor = self.conn.execute(
                "INSERT INTO directives(agent,source,via_agent,task_id,text,method,"
                "priority,created_utc) VALUES (?,?,?,?,?,?,?,?)",
                (agent, source, via_agent or agent, task_id, text, method,
                 priority, now))
            directive_id = int(cursor.lastrowid or 0)
        self.event("coord.directive.recorded", agent, directive=directive_id,
                   task=task_id, method=method, source=source, session=agent)
        self._mark_decisions_stale(agent, task_id, directive_id)
        self._detect_method_conflict(agent, task_id)
        return {"directive": directive_id}

    def _mark_decisions_stale(self, agent: str, task_id: str,
                              directive_id: int) -> None:
        if not task_id:
            return
        rows = self.conn.execute(
            "SELECT decision_id FROM decisions WHERE task_id=? AND status='active'",
            (task_id,)).fetchall()
        for row in rows:
            with self.conn:
                self.conn.execute(
                    "UPDATE decisions SET status='stale' WHERE decision_id=?",
                    (row["decision_id"],))
            self.event("coord.decision.stale", agent,
                       decision=row["decision_id"], task=task_id,
                       directive=directive_id)

    def _detect_method_conflict(self, agent: str, task_id: str) -> None:
        if not task_id:
            return
        rows = self.conn.execute(
            "SELECT id, method FROM directives WHERE task_id=? AND status='active' "
            "AND method<>''", (task_id,)).fetchall()
        methods = {row["method"] for row in rows}
        if len(methods) < 2:
            return
        existing = self.conn.execute(
            "SELECT conflict_id FROM conflicts WHERE task_id=? AND kind='method' "
            "AND state='open'", (task_id,)).fetchone()
        if existing:
            return
        conflict_id = new_id("conflict")
        with self.conn:
            self.conn.execute(
                "INSERT INTO conflicts(conflict_id,task_id,kind,summary,created_utc) "
                "VALUES (?,?,?,?,?)",
                (conflict_id, task_id, "method",
                 "conflicting task methods: " + ", ".join(sorted(methods)),
                 utc_now()))
        self.event("coord.conflict.opened", agent, conflict=conflict_id,
                   task=task_id, kind="method", options=sorted(methods))

    def note_add(self, agent: str, body: str, *, task_id: str = "",
                 tags: str = "") -> dict:
        self.require_agent(agent)
        with self.conn:
            cursor = self.conn.execute(
                "INSERT INTO notes(agent,task_id,body,tags,created_utc) "
                "VALUES (?,?,?,?,?)", (agent, task_id, body, tags, utc_now()))
            note_id = int(cursor.lastrowid or 0)
        self.event("coord.note.appended", agent, note=note_id, task=task_id)
        return {"note": note_id}

    def note_read(self, since: int = 0, task_id: str = "",
                  limit: int = 50) -> list[dict]:
        query = "SELECT * FROM notes WHERE id>?"
        args: list[object] = [since]
        if task_id:
            query += " AND task_id=?"
            args.append(task_id)
        query += " ORDER BY id LIMIT ?"
        args.append(limit)
        return [dict(row) for row in self.conn.execute(query, args)]

    def note_search(self, text: str, limit: int = 50) -> list[dict]:
        return [dict(row) for row in self.conn.execute(
            "SELECT * FROM notes WHERE body LIKE ? ORDER BY id DESC LIMIT ?",
            (f"%{text}%", limit))]

    # ── issues, activity, board ──────────────────────────────────────────
    def _issue_row(self, issue_id: str) -> sqlite3.Row:
        row = self.conn.execute(
            "SELECT * FROM issues WHERE id=?", (issue_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown issue {issue_id!r}", 2)
        return row

    @staticmethod
    def _slug(text: str, limit: int = 48) -> str:
        value = "".join(ch if ch.isalnum() else "-" for ch in text.lower())
        while "--" in value:
            value = value.replace("--", "-")
        return value.strip("-")[:limit] or "issue"

    def _issue_doc_path(self, issue_id: str, title: str, kind: str,
                        created_utc: str) -> Path:
        stamp = created_utc[:10].replace("-", "")
        domain = self._slug(kind, 24)
        return (self.issue_docs_root / domain /
                f"{stamp}-{self._slug(title)}-{issue_id}.md")

    def _doc_display_path(self, path: Path) -> str:
        try:
            return path.resolve().relative_to(ROOT).as_posix()
        except ValueError:
            return str(path.resolve())

    def _append_issue_doc(self, issue_id: str, section: str,
                          body: str) -> str:
        if not self.publish_docs:
            return ""
        row = self._issue_row(issue_id)
        raw_path = str(row["doc_path"] or "").strip()
        path = Path(raw_path) if raw_path else self._issue_doc_path(
            issue_id, str(row["title"]), str(row["kind"]),
            str(row["created_utc"]))
        if not path.is_absolute():
            path = ROOT / path
        path.parent.mkdir(parents=True, exist_ok=True)
        append = path.is_file()
        with path.open("a", encoding="utf-8", newline="\n") as handle:
            if not append:
                handle.write(f"# {row['id']}: {row['title']}\n\n")
                handle.write("## Human report (verbatim, immutable)\n\n")
                quote = str(row["human_quote"] or "").splitlines() or [""]
                for line in quote:
                    handle.write(f"> {line}\n")
                handle.write("\n")
            if section:
                handle.write(f"\n## {section}\n\n{body.rstrip()}\n")
        display = self._doc_display_path(path)
        if str(row["doc_path"] or "") != display:
            with self.conn:
                self.conn.execute(
                    "UPDATE issues SET doc_path=?, updated_utc=? WHERE id=?",
                    (display, utc_now(), issue_id))
        return display

    def _write_issue_index(self) -> None:
        if not self.publish_docs:
            return
        root = self.issue_docs_root
        root.mkdir(parents=True, exist_ok=True)
        rows = self.conn.execute(
            "SELECT * FROM issues ORDER BY "
            "CASE state WHEN 'needs_clarification' THEN 0 WHEN 'new' THEN 1 "
            "WHEN 'triaged' THEN 2 WHEN 'assigned' THEN 3 WHEN 'active' THEN 4 "
            "WHEN 'in_review' THEN 5 WHEN 'deferred' THEN 6 ELSE 7 END, updated_utc DESC"
        ).fetchall()
        lines = [
            "# Issues",
            "",
            "Generated from `.dev/agent-coord/brain.db`. Do not hand-edit the table.",
            "Detail files are append-only; the original human report is preserved verbatim.",
            "",
            "| ID | State | Kind | Severity | Owner | Summary | Detail |",
            "|---|---|---|---|---|---|---|",
        ]
        for row in rows:
            doc = str(row["doc_path"] or "")
            if doc:
                path = Path(doc)
                if path.is_absolute():
                    try:
                        doc = path.resolve().relative_to(root.resolve()).as_posix()
                    except ValueError:
                        pass
                elif doc.startswith("docs/issues/"):
                    doc = doc[len("docs/issues/"):]
            summary = str(row["summary"] or row["title"] or "").replace("|", "\\|")
            lines.append(
                f"| {row['id']} | {row['state']} | {row['kind']} | "
                f"{row['severity']} | {row['owner'] or '-'} | {summary} | "
                f"{doc or '-'} |")
        (root / "README.md").write_text("\n".join(lines) + "\n",
                                        encoding="utf-8", newline="\n")

    def issue_add(self, agent: str, title: str, *, quote: str = "",
                  summary: str = "", kind: str = "bug", source: str = "agent",
                  via_agent: str = "", severity: str = "normal",
                  priority: str = "normal", owner: str = "",
                  evidence: object = None, issue_id: str = "",
                  reproduction: str = "", expected_behavior: str = "",
                  acceptance: str = "", paths: list[str] | None = None,
                  dependencies: list[str] | None = None, risk: str = "",
                  proof_expectation: str = "", context_id: str = "") -> dict:
        self.require_agent(agent)
        title = " ".join(str(title).split())
        paths = [str(item) for item in (paths or []) if str(item)]
        dependencies = [str(item) for item in (dependencies or []) if str(item)]
        evidence_value = evidence if isinstance(evidence, dict) else {}
        text_fields = {
            "title": title, "human_quote": quote, "summary": summary,
            "reproduction": reproduction,
            "expected_behavior": expected_behavior, "acceptance": acceptance,
            "risk": risk, "proof_expectation": proof_expectation,
        }
        bad_text = [name for name, value in text_fields.items()
                    if has_control_chars(value)]
        if bad_text:
            raise CoordError(
                "issue fields contain control characters: " +
                ", ".join(bad_text) +
                "; remove them or use 'issue repair' on a legacy issue", 2)
        required = {
            "title": bool(title),
            "quote": bool(str(quote or "").strip()),
            "summary": bool(str(summary or "").strip()),
            "reproduction": bool(str(reproduction or "").strip()),
            "expected_behavior": bool(str(expected_behavior or "").strip()),
            "acceptance": bool(str(acceptance or "").strip()),
            "paths": bool(paths),
            "evidence": bool(evidence_value),
            "proof_expectation": bool(str(proof_expectation or "").strip()),
            "risk": bool(str(risk or "").strip()),
        }
        missing = [name for name, present in required.items() if not present]
        if missing:
            raise CoordError(
                "issue missing required fields: " + ", ".join(missing) +
                "; use devscripts/agent-issue.py or fill them with issue context",
                2)
        issue_id = issue_id.strip() or new_id("issue")
        now = utc_now()
        payload = json.dumps(evidence_value, sort_keys=True)
        with self.conn:
            self.conn.execute(
                "INSERT INTO issues(id,title,kind,state,severity,priority,source,"
                "reporter,via_agent,owner,human_quote,summary,evidence,"
                "reproduction,expected_behavior,acceptance,paths,dependencies,"
                "risk,proof_expectation,created_utc,updated_utc) "
                "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                (issue_id, title, kind, "new", severity, priority, source,
                 agent, via_agent or agent, owner, quote, summary, payload,
                 reproduction, expected_behavior, acceptance,
                 json.dumps(paths), json.dumps(dependencies), risk,
                 proof_expectation, now, now))
        self.event("coord.issue.opened", agent, issue=issue_id, title=title,
                   kind=kind, source=source, severity=severity,
                   priority=priority, paths=paths,
                   quote_hash=hashlib.sha256(
                       str(quote or "").encode("utf-8")).hexdigest())
        self._append_issue_doc(issue_id, "", "")
        self._write_issue_index()
        if owner:
            self._claim_owner("issue", issue_id, owner, agent)
        if context_id:
            self.user_context_link(agent, context_id, issue_id,
                                   reason="issue intake linked context",
                                   append_context=False)
        elif source == "user" and str(quote or "").strip():
            context = self.user_context_add(
                agent, quote, source="user", priority=priority)
            context_id = str(context["context_id"])
            self.user_context_link(
                agent, context_id, issue_id,
                reason="issue intake linked context",
                append_context=False)
        result = self.issue_show(issue_id)
        result["context_id"] = context_id
        return result

    def issue_intake(self, agent: str, title: str, quote: str = "", *,
                     source: str = "user", source_ref: str = "",
                     session: str = "", via_agent: str = "",
                     kind: str = "bug", severity: str = "normal",
                     priority: str = "normal", summary: str = "",
                     context_id: str = "", parent: str = "",
                     related: list[str] | None = None,
                     question: str = "", tags: list[str] | None = None,
                     evidence: object = None) -> dict:
        """Create an incomplete intake issue without losing the user message."""
        self.require_agent(agent)
        title = " ".join(str(title or "").split())
        if not title:
            raise CoordError("issue intake requires a title", 2)
        context = None
        if context_id:
            context = self._context_row(context_id)
            if not quote:
                quote = str(context["quote"] or "")
        quote = str(quote or "")
        if not quote.strip():
            raise CoordError("issue intake requires a quote or linked context", 2)
        if has_control_chars(quote):
            raise CoordError(
                "issue intake quote contains control characters; preserve the "
                "verbatim text without C0/DEL bytes", 2)
        if source_ref and not context_id:
            context = self.user_context_add(
                agent, quote, source=source, session=session,
                source_ref=source_ref, priority=priority, tags=tags)
            context_id = str(context["context_id"])
        elif not context_id and source == "user":
            context = self.user_context_add(
                agent, quote, source=source, session=session,
                priority=priority, tags=tags)
            context_id = str(context["context_id"])
        related_ids = [str(item) for item in (related or []) if str(item)]
        dependencies = ([parent] if parent else []) + related_ids
        issue_id = new_id("issue")
        now = utc_now()
        evidence_value = evidence if isinstance(evidence, dict) else {}
        with self.conn:
            self.conn.execute(
                "INSERT INTO issues(id,title,kind,state,severity,priority,source,"
                "reporter,via_agent,owner,human_quote,summary,evidence,"
                "reproduction,expected_behavior,acceptance,paths,dependencies,"
                "risk,proof_expectation,workflow_stage,created_utc,updated_utc) "
                "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                (issue_id, title, kind, "new", severity, priority, source,
                 agent, via_agent or agent, "", quote, summary,
                 json.dumps(evidence_value, sort_keys=True), "", "", "", "[]",
                 json.dumps(dependencies), "", "", "intake", now, now))
        self.event("coord.issue.opened", agent, issue=issue_id, title=title,
                   kind=kind, source=source, severity=severity,
                   priority=priority, paths=[], workflow_stage="intake",
                   quote_hash=hashlib.sha256(
                       quote.encode("utf-8")).hexdigest())
        self.event("coord.issue.intake", agent, issue=issue_id,
                   context=context_id, source_ref=source_ref, title=title)
        self._append_issue_doc(issue_id, "", "")
        self._write_issue_index()
        if context_id:
            self.user_context_link(agent, context_id, issue_id,
                                   reason="issue intake linked context",
                                   append_context=False)
        if question:
            self.issue_clarify(agent, issue_id, question)
        result = self.issue_show(issue_id)
        result["context_id"] = context_id
        return result

    def _repo_base(self) -> Path:
        return Path(self.repo_root).resolve() if self.repo_root else ROOT

    def _git_output(self, *args: str) -> str:
        try:
            result = subprocess.run(
                ["git", *args], cwd=self._repo_base(), capture_output=True,
                text=True, encoding="utf-8", errors="replace", timeout=10,
                **hidden_subprocess_kwargs())
        except (OSError, subprocess.SubprocessError):
            return ""
        return result.stdout.strip() if result.returncode == 0 else ""

    def _source_snapshot(self, path_value: object, line_value: object = 0) -> dict:
        raw = str(path_value or "").replace("\\", "/").strip()
        if not raw:
            raise CoordError("source path is required", 2)
        base = self._repo_base()
        candidate = Path(raw)
        resolved = candidate.resolve() if candidate.is_absolute() else (
            base / candidate).resolve()
        try:
            relative = resolved.relative_to(base).as_posix()
        except ValueError as error:
            raise CoordError(
                f"source path is outside repository: {path_value}", 2) from error
        line = 0
        try:
            line = int(line_value or 0)
        except (TypeError, ValueError):
            line = 0
        result = {
            "path": relative, "exists": resolved.is_file(),
            "file_sha256": "", "line": line, "line_exists": False,
            "line_text": "", "line_sha256": "", "function": "",
        }
        if not resolved.is_file():
            return result
        result["file_sha256"] = sha256_file(resolved)
        lines = resolved.read_text(
            encoding="utf-8", errors="replace").splitlines()
        if line > 0:
            if line <= len(lines):
                text = lines[line - 1].strip()
                result["line_exists"] = True
                result["line_text"] = text
                result["line_sha256"] = hashlib.sha256(
                    text.encode("utf-8")).hexdigest()
                result["function"] = find_enclosing_function(lines, line)
        return result

    def _finding_data(self, row: object) -> dict:
        data = dict(row) if not isinstance(row, dict) else row
        raw = data.get("data")
        if isinstance(raw, str):
            try:
                data["data"] = json.loads(raw or "{}")
            except json.JSONDecodeError:
                data["data"] = {"raw": raw}
        elif raw is None:
            data["data"] = {}
        if not isinstance(data.get("data"), dict):
            data["data"] = {"value": data["data"]}
        return data

    def issue_finding_add(self, agent: str, issue_id: str, section: str,
                          body: str = "", *, status: str = "observed",
                          data: object = None, supersedes: str = "") -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        section = str(section or "").strip()
        if section not in FINDING_SECTIONS:
            raise CoordError(
                "unknown finding section; use one of: " +
                ", ".join(FINDING_SECTIONS), 2)
        status = str(status or "observed").strip() or "observed"
        if has_control_chars(body):
            raise CoordError(
                "finding body contains control characters; remove them", 2)
        value = data if isinstance(data, dict) else {}
        value = json.loads(json.dumps(value))
        if section in SOURCE_FINDING_SECTIONS:
            path = str(value.get("path") or "").strip()
            if not path:
                if section == "current_code":
                    raise CoordError(
                        "current_code finding requires data.path and data.line", 2)
                if not (value.get("planned") or value.get("not_applicable_reason")
                        or value.get("missing_observability")
                        or status in ("hypothesized", "unknown", "lead")):
                    raise CoordError(
                        f"{section} finding requires data.path or an explicit "
                        "planned/missing_observability/not_applicable_reason", 2)
            else:
                snapshot = self._source_snapshot(path, value.get("line") or 0)
                line = int(value.get("line") or 0)
                if not snapshot["exists"] or (line and not snapshot["line_exists"]):
                    if (section == "current_code"
                            or not (value.get("planned")
                                    or status in ("hypothesized", "unknown",
                                                  "lead"))):
                        raise CoordError(
                            f"source location not found in current checkout: "
                            f"{path}:{line or '?'}", 2)
                value["path"] = snapshot["path"]
                for key in ("file_sha256", "line_text", "line_sha256",
                            "function"):
                    if not value.get(key) and snapshot.get(key):
                        value[key] = snapshot[key]
                if line:
                    value["line"] = line
                if not value.get("commit"):
                    value["commit"] = self._git_output("rev-parse", "HEAD")
                if not value.get("collected_utc"):
                    value["collected_utc"] = utc_now()
                if "dirty" not in value:
                    status_text = self._git_output(
                        "status", "--porcelain", "--", snapshot["path"])
                    value["dirty"] = bool(status_text) if status_text else False
        supersedes = str(supersedes or "").strip()
        if supersedes:
            prior = self.conn.execute(
                "SELECT issue_id FROM issue_findings WHERE finding_id=?",
                (supersedes,)).fetchone()
            if prior is None or str(prior["issue_id"]) != issue_id:
                raise CoordError(
                    f"unknown finding to supersede on this issue: {supersedes}", 2)
        finding_id = new_id("finding")
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "INSERT INTO issue_findings(finding_id,issue_id,section,"
                "claim_status,author,body,data,supersedes,created_utc) "
                "VALUES (?,?,?,?,?,?,?,?,?)",
                (finding_id, issue_id, section, status, agent, body,
                 json.dumps(value, sort_keys=True), supersedes, now))
        self.event("coord.issue.finding_added", agent, issue=issue_id,
                   finding=finding_id, section=section, status=status,
                   supersedes=supersedes)
        detail = body.strip()
        if value:
            detail = (detail + "\n\n" if detail else "") + (
                "Data: " + json.dumps(value, indent=2, sort_keys=True))
        self._issue_append(
            agent, issue_id, f"Research finding ({section})",
            f"Finding: `{finding_id}` ({status})\n\n{detail}")
        row = self.conn.execute(
            "SELECT * FROM issue_findings WHERE finding_id=?",
            (finding_id,)).fetchone()
        return self._finding_data(row)

    def issue_finding_list(self, issue_id: str, section: str = "",
                           limit: int = 200) -> list[dict]:
        self._issue_row(issue_id)
        clauses = ["issue_id=?"]
        args: list[object] = [issue_id]
        if section:
            clauses.append("section=?")
            args.append(section)
        args.append(max(1, int(limit)))
        rows = [self._finding_data(row) for row in self.conn.execute(
            "SELECT * FROM issue_findings WHERE " + " AND ".join(clauses) +
            " ORDER BY id LIMIT ?", args)]
        superseded = {str(row.get("supersedes") or "") for row in rows
                      if row.get("supersedes")}
        for row in rows:
            row["active"] = str(row.get("finding_id")) not in superseded
        return rows

    def _validate_finding_source(self, finding: dict) -> dict:
        data = finding.get("data") if isinstance(finding.get("data"), dict) else {}
        path = str(data.get("path") or "").strip()
        if not path:
            return {"state": "unchecked", "finding": finding.get("finding_id"),
                    "detail": "no local source path recorded"}
        try:
            snapshot = self._source_snapshot(path, data.get("line") or 0)
        except CoordError as error:
            return {"state": "missing", "finding": finding.get("finding_id"),
                    "detail": str(error), "current_file_sha256": "",
                    "current_commit": self._git_output("rev-parse", "HEAD")}
        recorded_file = str(data.get("file_sha256") or "")
        current_file = str(snapshot.get("file_sha256") or "")
        current_commit = self._git_output("rev-parse", "HEAD")
        base = {
            "finding": finding.get("finding_id"),
            "section": finding.get("section"),
            "path": snapshot.get("path", path),
            "line": snapshot.get("line", data.get("line") or 0),
            "recorded_commit": str(data.get("commit") or ""),
            "current_commit": current_commit,
            "recorded_file_sha256": recorded_file,
            "current_file_sha256": current_file,
        }
        if not snapshot.get("exists"):
            return {**base, "state": "missing", "detail": "file not found"}
        if recorded_file and current_file and recorded_file != current_file:
            return {**base, "state": "stale",
                    "detail": "recorded file hash differs from current checkout"}
        line = int(data.get("line") or 0)
        if line and not snapshot.get("line_exists"):
            return {**base, "state": "missing",
                    "detail": "recorded line is outside the current file"}
        recorded_line = str(data.get("line_sha256") or "")
        if recorded_line and recorded_line != str(snapshot.get("line_sha256") or ""):
            return {**base, "state": "moved",
                    "detail": "file matches but recorded line text changed"}
        return {**base, "state": "valid", "detail": "matches current checkout"}

    def _latest_finding_checks(self, issue_id: str) -> dict[str, dict]:
        latest: dict[str, dict] = {}
        for row in self.conn.execute(
                "SELECT * FROM issue_finding_checks WHERE issue_id=? "
                "ORDER BY id", (issue_id,)):
            latest[str(row["finding_id"])] = dict(row)
        return latest

    def issue_research_check(self, agent: str, issue_id: str) -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        findings = self.issue_finding_list(issue_id, limit=1000)
        results = []
        counts = {"valid": 0, "stale": 0, "missing": 0, "moved": 0,
                  "unchecked": 0}
        now = utc_now()
        for finding in findings:
            if not finding.get("active"):
                continue
            if finding.get("section") not in SOURCE_FINDING_SECTIONS:
                continue
            check = self._validate_finding_source(finding)
            state = str(check.get("state") or "unchecked")
            counts[state] = counts.get(state, 0) + 1
            check_id = new_id("check")
            with self.conn:
                self.conn.execute(
                    "INSERT INTO issue_finding_checks(check_id,issue_id,"
                    "finding_id,state,recorded_commit,current_commit,"
                    "recorded_file_sha256,current_file_sha256,detail,"
                    "checked_by,created_utc) VALUES (?,?,?,?,?,?,?,?,?,?,?)",
                    (check_id, issue_id, str(finding.get("finding_id") or ""),
                     state, str(check.get("recorded_commit") or ""),
                     str(check.get("current_commit") or ""),
                     str(check.get("recorded_file_sha256") or ""),
                     str(check.get("current_file_sha256") or ""),
                     str(check.get("detail") or ""), agent, now))
            results.append({**check, "check_id": check_id})
        self.event("coord.issue.research_checked", agent, issue=issue_id,
                   checked=len(results), counts=counts)
        stale = [item for item in results if item.get("state") != "valid"
                 and item.get("state") != "unchecked"]
        if results:
            self._issue_append(
                agent, issue_id, "Research check",
                f"Checked {len(results)} source finding(s): "
                f"valid={counts.get('valid', 0)}, stale={counts.get('stale', 0)}, "
                f"missing={counts.get('missing', 0)}, moved={counts.get('moved', 0)}."
                + (("\n\n" + "\n".join(
                    f"- {item.get('finding')} {item.get('state')}: "
                    f"{item.get('path')}:{item.get('line')} — {item.get('detail')}"
                    for item in stale)) if stale else ""))
        return {"issue": issue_id, "checked": len(results), "counts": counts,
                "results": results, "needs_attention": stale}

    def _technical_review_status(self, issue_id: str) -> dict:
        findings = [row for row in self.issue_finding_list(issue_id, limit=1000)
                    if row.get("section") == "technical_review"
                    and row.get("active")]
        latest = findings[-1] if findings else None
        passed = False
        missing_checks: list[str] = []
        if latest:
            data = latest.get("data") or {}
            verdict = str(data.get("verdict") or latest.get("claim_status")
                          or "").lower()
            checks = data.get("checks") if isinstance(data.get("checks"), dict) else {}
            missing_checks = [name for name in GATE1_CHECKS
                              if str(checks.get(name) or "").lower()
                              not in ("pass", "passed", "not_applicable",
                                      "not-applicable", "na", "n/a")]
            passed = verdict in ("pass", "passed") and not missing_checks
        return {"latest": latest, "passed": passed,
                "missing_checks": missing_checks}

    def _human_review_status(self, issue_id: str) -> dict:
        findings = [row for row in self.issue_finding_list(issue_id, limit=1000)
                    if row.get("section") == "human_review"
                    and row.get("active")]
        latest = findings[-1] if findings else None
        decision = ""
        if latest:
            data = latest.get("data") or {}
            decision = str(data.get("decision") or latest.get("claim_status")
                           or "").lower()
        return {"latest": latest, "decision": decision,
                "recorded": decision in ("accepted", "rejected", "pass", "fail")}

    def _issue_gate_status(self, issue_id: str) -> dict:
        level1 = self.conn.execute(
            "SELECT * FROM issue_milestones WHERE issue_id=? AND level='level1' "
            "ORDER BY created_utc DESC, milestone_id DESC LIMIT 1",
            (issue_id,)).fetchone()
        level2 = self.conn.execute(
            "SELECT * FROM issue_milestones WHERE issue_id=? AND level='level2' "
            "ORDER BY created_utc DESC, milestone_id DESC LIMIT 1",
            (issue_id,)).fetchone()
        technical = self._technical_review_status(issue_id)
        human = self._human_review_status(issue_id)
        return {
            "level1": dict(level1) if level1 else None,
            "level2": dict(level2) if level2 else None,
            "technical_review": technical,
            "human_review": human,
            "gate1_passed": bool(level1 and technical.get("passed")),
            "gate2_recorded": bool(level2 or human.get("recorded")),
        }

    def issue_research_status(self, issue_id: str) -> dict:
        row = self._issue_row(issue_id)
        findings = self.issue_finding_list(issue_id, limit=1000)
        active = [item for item in findings if item.get("active")]
        by_section: dict[str, list[dict]] = {}
        for item in active:
            by_section.setdefault(str(item.get("section") or ""), []).append(item)
        required = bool(str(row["workflow_stage"] or ""))
        not_needed = str(row["research_not_needed_reason"] or "").strip()
        missing_sections: list[str] = []
        if required and not not_needed:
            missing_sections = [section for section in RESEARCH_REQUIRED_SECTIONS
                                if not by_section.get(section)]
        stale: list[dict] = []
        missing: list[dict] = []
        moved: list[dict] = []
        checks: list[dict] = []
        if required:
            for item in active:
                if item.get("section") not in SOURCE_FINDING_SECTIONS:
                    continue
                check = self._validate_finding_source(item)
                checks.append(check)
                state = check.get("state")
                if state == "stale":
                    stale.append(check)
                elif state == "missing":
                    missing.append(check)
                elif state == "moved":
                    moved.append(check)
        return {
            "required": required,
            "complete": bool(row["research_complete"]),
            "not_needed_reason": not_needed,
            "summary": str(row["research_summary"] or ""),
            "completed_utc": str(row["research_completed_utc"] or ""),
            "completed_by": str(row["research_completed_by"] or ""),
            "findings": findings,
            "active_findings": active,
            "by_section": by_section,
            "missing_sections": missing_sections,
            "stale_evidence": stale,
            "missing_evidence": missing,
            "moved_evidence": moved,
            "source_checks": checks,
            "latest_checks": list(self._latest_finding_checks(issue_id).values()),
        }

    def issue_research_complete(self, agent: str, issue_id: str, *,
                                summary: str = "",
                                not_needed_reason: str = "") -> dict:
        self.require_agent(agent)
        row = self._issue_row(issue_id)
        reason = str(not_needed_reason or "").strip()
        if reason:
            with self.conn:
                self.conn.execute(
                    "UPDATE issues SET research_complete=1, "
                    "research_not_needed_reason=?, research_summary=?, "
                    "research_completed_utc=?, research_completed_by=?, "
                    "updated_utc=? WHERE id=?",
                    (reason, summary, utc_now(), agent, utc_now(), issue_id))
            self.event("coord.issue.research_complete", agent, issue=issue_id,
                       not_needed=True, reason=reason)
            self._issue_append(
                agent, issue_id, "Research complete",
                f"Research not needed: {reason}\n\nSummary: {summary or '(none)'}")
        else:
            status = self.issue_research_status(issue_id)
            if status["missing_sections"]:
                raise CoordError(
                    "research is incomplete; missing sections: " +
                    ", ".join(status["missing_sections"]), 2)
            if status["stale_evidence"] or status["missing_evidence"]:
                raise CoordError(
                    "research source evidence is stale or missing; run "
                    "'issue research check' and update the findings", 2)
            with self.conn:
                self.conn.execute(
                    "UPDATE issues SET research_complete=1, "
                    "research_not_needed_reason='', research_summary=?, "
                    "research_completed_utc=?, research_completed_by=?, "
                    "updated_utc=? WHERE id=?",
                    (summary, utc_now(), agent, utc_now(), issue_id))
            self.event("coord.issue.research_complete", agent, issue=issue_id,
                       not_needed=False, summary=summary)
            self._issue_append(
                agent, issue_id, "Research complete",
                f"Summary: {summary or '(none)'}\n\n"
                f"Structured findings: {len(status['active_findings'])}")
        # Convenience: once intake/research is complete and the base brief is
        # complete, advance to implementation. Readiness remains the gate.
        updated = self._issue_row(issue_id)
        if str(updated["workflow_stage"] or "") in ("intake", "research"):
            base_missing = self._issue_missing_fields(updated)
            if not base_missing:
                with self.conn:
                    self.conn.execute(
                        "UPDATE issues SET workflow_stage='implementation', "
                        "updated_utc=? WHERE id=?", (utc_now(), issue_id))
        return self.issue_show(issue_id)

    def issue_stage(self, agent: str, issue_id: str, stage: str) -> dict:
        self.require_agent(agent)
        row = self._issue_row(issue_id)
        stage = str(stage or "").strip().lower()
        if stage not in WORKFLOW_STAGES:
            raise CoordError(
                "workflow stage must be one of: " + ", ".join(WORKFLOW_STAGES), 2)
        base_missing = self._issue_missing_fields(row)
        if stage in ("implementation", "gate1", "gate2"):
            if base_missing:
                raise CoordError(
                    "cannot advance to " + stage +
                    "; base issue fields missing: " + ", ".join(base_missing), 2)
            research = self.issue_research_status(issue_id)
            if not research["not_needed_reason"] and (
                    not research["complete"] or research["missing_sections"]
                    or research["stale_evidence"]
                    or research["missing_evidence"]):
                details = list(research["missing_sections"])
                if not research["complete"]:
                    details.insert(0, "research_complete")
                details += [f"stale:{item.get('finding')}"
                            for item in research["stale_evidence"]]
                details += [f"missing:{item.get('finding')}"
                            for item in research["missing_evidence"]]
                raise CoordError(
                    "cannot advance to " + stage +
                    "; research evidence incomplete: " + ", ".join(details), 2)
        if stage == "gate2":
            gates = self._issue_gate_status(issue_id)
            if not gates["gate1_passed"]:
                raise CoordError(
                    "Gate 2 requires Gate 1: verified Level 1 runtime evidence "
                    "and a passing technical_review finding", 2)
        if stage == "closed" and str(row["state"] or "") != "done":
            raise CoordError(
                "use issue close to close an issue; stage=closed requires done", 2)
        with self.conn:
            self.conn.execute(
                "UPDATE issues SET workflow_stage=?, updated_utc=? WHERE id=?",
                (stage, utc_now(), issue_id))
        self.event("coord.issue.stage", agent, issue=issue_id, stage=stage,
                   previous=str(row["workflow_stage"] or ""))
        self._issue_append(agent, issue_id, "Stage",
                           f"Workflow stage: {stage}")
        return self.issue_show(issue_id)

    def issue_show(self, issue_id: str) -> dict:
        row = dict(self._issue_row(issue_id))
        row = self._owner_view("issue", row)
        row["tasks"] = [self._owner_view("task", dict(item)) for item in self.conn.execute(
            "SELECT t.*, it.step_order FROM issue_tasks it "
            "JOIN tasks t ON t.id=it.task_id WHERE it.issue_id=? "
            "ORDER BY it.step_order, t.id", (issue_id,))]
        row["reviews"] = [dict(item) for item in self.conn.execute(
            "SELECT * FROM issue_reviews WHERE issue_id=? ORDER BY id",
            (issue_id,))]
        row["quotes"] = [dict(item) for item in self.conn.execute(
            "SELECT * FROM issue_quotes WHERE issue_id=? ORDER BY id",
            (issue_id,))]
        row["findings"] = self.issue_finding_list(issue_id)
        row["research"] = self.issue_research_status(issue_id)
        row["gates"] = self._issue_gate_status(issue_id)
        row["readiness"] = self.issue_readiness(issue_id)
        occurrences = []
        for item in self.conn.execute(
                "SELECT seq, agent, fields, created_utc FROM events "
                "WHERE event='coord.issue.updated' ORDER BY seq DESC LIMIT 500"):
            try:
                fields = json.loads(item["fields"] or "{}")
            except json.JSONDecodeError:
                continue
            if fields.get("issue") != issue_id or fields.get("change") != "occurrence":
                continue
            occurrences.append({
                "seq": item["seq"], "agent": item["agent"],
                "created_utc": item["created_utc"],
                "body": fields.get("occurrence", ""),
                "evidence": fields.get("evidence", {}),
            })
        row["occurrences"] = list(reversed(occurrences))
        row["user_context"] = self.user_context_for_issue(issue_id)
        row["attempts"] = self.issue_attempt_list(issue_id, limit=20)
        return row

    def issue_attempt_add(self, agent: str, issue_id: str, *,
                          hypothesis: str = "", files: list[str] | None = None,
                          build_id: str = "", game_generation: int = 0,
                          run_id: str = "", result: str = "unknown",
                          first_error: str = "", evidence_path: str = "",
                          next_step: str = "", lesson: str = "",
                          source: str = "manual", ref: str = "") -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        file_list = [str(item) for item in (files or []) if str(item)]
        ref = str(ref or "").strip()
        if source != "manual" and ref:
            existing = self.conn.execute(
                "SELECT id FROM issue_attempts WHERE issue_id=? AND source=? "
                "AND ref=?", (issue_id, source, ref)).fetchone()
            if existing is not None:
                return {"id": int(existing["id"]), "issue_id": issue_id,
                        "source": source, "ref": ref, "deduplicated": True}
        now = utc_now()
        with self.conn:
            cursor = self.conn.execute(
                "INSERT INTO issue_attempts(issue_id,agent,hypothesis,files,"
                "build_id,game_generation,run_id,result,first_error,"
                "evidence_path,next_step,lesson,source,ref,created_utc) "
                "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                (issue_id, agent, hypothesis, json.dumps(file_list),
                 build_id, int(game_generation or 0), run_id, result,
                 first_error, evidence_path, next_step, lesson, source, ref,
                 now))
            attempt_id = int(cursor.lastrowid)
        body = "\n".join(line for line in (
            f"Source: {source}" + (f" ({ref})" if ref else "")
            if source != "manual" else "",
            f"Hypothesis: {hypothesis}" if hypothesis else "",
            f"Result: {result}",
            f"Files: {', '.join(file_list)}" if file_list else "",
            f"Build: {build_id} generation={int(game_generation or 0)}",
            f"Run: {run_id}",
            f"First error: {first_error}" if first_error else "",
            f"Evidence: {evidence_path}" if evidence_path else "",
            f"Next: {next_step}" if next_step else "",
            f"Lesson: {lesson}" if lesson else "",
        ) if line)
        self._issue_append(agent, issue_id, "Attempt", body)
        self.event("coord.issue.attempt", agent, issue=issue_id,
                   attempt_id=attempt_id, result=result, build_id=build_id,
                   generation=int(game_generation or 0), run_id=run_id,
                   files=file_list, source=source, ref=ref)
        row = self.conn.execute(
            "SELECT * FROM issue_attempts WHERE id=?", (attempt_id,)).fetchone()
        return dict(row) if row else {"id": attempt_id, "issue_id": issue_id}

    def issue_attempt_hook(self, agent: str, issue_id: str, *, source: str,
                           ref: str, hypothesis: str = "",
                           result: str = "unknown", build_id: str = "",
                           game_generation: int = 0, run_id: str = "",
                           first_error: str = "", evidence_path: str = "",
                           next_step: str = "", lesson: str = "",
                           files: list[str] | None = None) -> dict | None:
        """Record an automatic outcome without letting it break the caller."""
        if not str(issue_id or "").strip():
            return None
        try:
            self._issue_row(issue_id)
        except CoordError:
            return None
        try:
            return self.issue_attempt_add(
                agent, issue_id, hypothesis=hypothesis, files=files,
                build_id=build_id, game_generation=game_generation,
                run_id=run_id, result=result, first_error=first_error,
                evidence_path=evidence_path, next_step=next_step,
                lesson=lesson, source=source, ref=ref)
        except (CoordError, sqlite3.Error, OSError):
            return None

    def issue_attempt_list(self, issue_id: str, limit: int = 20) -> list[dict]:
        return [dict(row) for row in self.conn.execute(
            "SELECT * FROM issue_attempts WHERE issue_id=? "
            "ORDER BY id DESC LIMIT ?", (issue_id, max(1, int(limit))))]

    def _issue_original_reports(self, issue: dict) -> list[dict]:
        issue_id = str(issue.get("id") or "")
        reports: list[dict] = []
        seen: set[str] = set()
        for context in self.user_context_for_issue(issue_id):
            context_id = str(context.get("context_id") or "")
            quote = str(context.get("quote") or "")
            if not quote or context_id in seen:
                continue
            seen.add(context_id)
            links = [link for link in context.get("links", [])
                     if link.get("issue_id") == issue_id and link.get("active")]
            relations = sorted({str(link.get("relation") or "related")
                                for link in links})
            reports.append({
                "context_id": context_id,
                "quote": quote,
                "source": context.get("source"),
                "source_ref": context.get("source_ref"),
                "created_utc": context.get("created_utc"),
                "relations": relations or ["related"],
                "canonical": bool(context.get("canonical_issue_id") == issue_id),
            })
        human_quote = str(issue.get("human_quote") or "")
        if human_quote.strip() and not any(
                report["quote"].strip() == human_quote.strip()
                for report in reports):
            reports.insert(0, {
                "context_id": "",
                "quote": human_quote,
                "source": issue.get("source"),
                "source_ref": "",
                "created_utc": issue.get("created_utc"),
                "relations": ["initial"],
                "canonical": True,
            })
        return reports

    def _issue_related_issues(self, issue: dict) -> list[dict]:
        issue_id = str(issue.get("id") or "")
        try:
            dependencies = [str(item) for item in json.loads(
                issue.get("dependencies") or "[]")]
        except (TypeError, json.JSONDecodeError):
            dependencies = []
        related: list[dict] = []
        seen: set[tuple[str, str]] = set()
        for related_id in dependencies:
            key = (related_id, "dependency")
            if related_id and key not in seen:
                seen.add(key)
                related.append({"id": related_id, "relation": "dependency"})
        for finding in issue.get("findings") or []:
            if finding.get("section") != "related_issue" or not finding.get("active"):
                continue
            data = finding.get("data") or {}
            related_id = str(data.get("issue_id") or "").strip()
            if not related_id:
                continue
            relation = str(data.get("relation") or "related")
            key = (related_id, relation)
            if key in seen:
                continue
            seen.add(key)
            related.append({"id": related_id, "relation": relation,
                            "note": finding.get("body") or "",
                            "finding_id": finding.get("finding_id")})
        for item in related:
            row = self.conn.execute(
                "SELECT id,title,state,kind FROM issues WHERE id=?",
                (item["id"],)).fetchone()
            if row is not None:
                item.update({"title": row["title"], "state": row["state"],
                             "kind": row["kind"]})
        return related

    def _issue_sections(self, issue: dict) -> dict[str, list[dict]]:
        sections: dict[str, list[dict]] = {}
        for finding in issue.get("findings") or []:
            if not finding.get("active"):
                continue
            sections.setdefault(str(finding.get("section") or ""), []).append(
                finding)
        return sections

    @staticmethod
    def _verbatim_block(text: str) -> list[str]:
        body = str(text or "").rstrip("\n")
        fence = "````" if "```" in body else "```"
        return [fence + "text", body, fence]

    def issue_render_markdown(self, issue_id: str) -> str:
        issue = self.issue_show(issue_id)
        readiness = issue.get("readiness") or self.issue_readiness(issue_id)
        reports = self._issue_original_reports(issue)
        related = self._issue_related_issues(issue)
        sections = self._issue_sections(issue)
        lines = [
            f"# {issue.get('id')}: {issue.get('title')}",
            "",
            f"- State: `{issue.get('state')}`",
            f"- Workflow stage: `{issue.get('workflow_stage') or 'legacy'}`",
            f"- Owner: {issue.get('owner') or '(unowned)'}",
            f"- Priority / severity: {issue.get('priority')} / {issue.get('severity')}",
            f"- Readiness: {'ready' if readiness.get('ready') else 'NOT READY'}",
            f"- Created: {issue.get('created_utc')}",
            "",
            "## Original user reports",
            "",
        ]
        if not reports:
            lines += ["_No original report recorded._", ""]
        for index, report in enumerate(reports, start=1):
            label = report.get("context_id") or "initial human report"
            lines.append(
                f"### {index}. {label} "
                f"({', '.join(report.get('relations') or ['related'])}) — "
                f"{report.get('created_utc') or ''}")
            if report.get("source_ref"):
                lines.append(f"Source reference: `{report['source_ref']}`")
            lines.append("")
            lines += self._verbatim_block(report.get("quote") or "")
            lines.append("")
        lines += ["## Related issues", ""]
        if related:
            for item in related:
                title = item.get("title") or "(unknown issue)"
                state = f" — {item.get('state')}" if item.get("state") else ""
                note = f" — {item['note']}" if item.get("note") else ""
                lines.append(
                    f"- `{item['id']}` ({item.get('relation')}): {title}{state}{note}")
        else:
            lines.append("_None recorded._")
        lines.append("")
        section_titles = {
            "question": "Open questions",
            "interpretation": "Interpretation",
            "user_experience": "User-visible outcome and first-person walkthrough",
            "current_code": "Current code and owners",
            "missing_capability": "Missing capabilities",
            "hypothesis": "Hypotheses and discriminating checks",
            "alternative": "Alternatives",
            "event": "Events and observability",
            "external_reference": "External references",
            "implementation": "Implementation",
            "test": "Tests",
            "technical_review": "Technical review (Gate 1)",
            "human_review": "Human review (Gate 2)",
        }
        for section in ("question", "interpretation", "user_experience",
                        "current_code", "missing_capability", "hypothesis",
                        "alternative", "event", "external_reference",
                        "implementation", "test", "technical_review",
                        "human_review"):
            lines += [f"## {section_titles.get(section, section)}", ""]
            items = sections.get(section) or []
            if not items:
                lines += ["_Pending._", ""]
                continue
            for finding in items:
                lines.append(
                    f"### {finding.get('finding_id')} — "
                    f"{finding.get('claim_status')} — {finding.get('author')} — "
                    f"{finding.get('created_utc')}")
                if finding.get("supersedes"):
                    lines.append(f"Supersedes: `{finding['supersedes']}`")
                if finding.get("body"):
                    lines += ["", str(finding["body"]).strip()]
                data = finding.get("data") or {}
                if data:
                    lines += ["", "```json",
                              json.dumps(data, indent=2, sort_keys=True),
                              "```"]
                lines.append("")
        gates = issue.get("gates") or self._issue_gate_status(issue_id)
        lines += [
            "## Gate status",
            "",
            f"- Gate 1 (technical): "
            f"{'passed' if gates.get('gate1_passed') else 'open'}",
            f"- Gate 2 (human): "
            f"{'recorded' if gates.get('gate2_recorded') else 'pending'}",
            "",
            "## Missing evidence",
            "",
        ]
        missing_evidence = readiness.get("missing_evidence") or []
        lines += ([f"- {item}" for item in missing_evidence]
                  if missing_evidence else ["_None._"])
        lines.append("")
        attempts = issue.get("attempts") or []
        if attempts:
            lines += ["## Attempts", ""]
            for attempt in attempts[:20]:
                lines.append(
                    f"- {attempt.get('created_utc')} {attempt.get('agent')} "
                    f"result={attempt.get('result')} source={attempt.get('source')} "
                    f"build={attempt.get('build_id') or '-'} "
                    f"gen={attempt.get('game_generation') or 0} "
                    f"run={attempt.get('run_id') or '-'}"
                    + (f" — {attempt.get('hypothesis')}" if attempt.get("hypothesis") else ""))
            lines.append("")
        timeline = self.issue_timeline(issue_id, limit=50)
        if timeline:
            lines += ["## History", ""]
            for item in timeline:
                lines.append(
                    f"- {item.get('utc')} `{item.get('kind')}` "
                    f"{item.get('agent')}: {item.get('summary')}")
            lines.append("")
        return "\n".join(lines).rstrip() + "\n"

    def issue_render(self, issue_id: str, *, out: str = "",
                     publish: bool = False) -> dict:
        markdown = self.issue_render_markdown(issue_id)
        written = ""
        if out:
            path = Path(out)
            if not path.is_absolute():
                path = self._repo_base() / path
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(markdown, encoding="utf-8", newline="\n")
            written = self._doc_display_path(path)
        if publish and self.publish_docs:
            issue = self._issue_row(issue_id)
            base = self.issue_docs_root / "readable"
            original = Path(str(issue["doc_path"] or "")).name
            if not original:
                original = f"{issue_id}.md"
            path = base / self._slug(str(issue["kind"]), 24) / original
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(markdown, encoding="utf-8", newline="\n")
            written = self._doc_display_path(path)
        return {"issue": issue_id, "markdown": markdown, "written": written}

    def issue_brief(self, issue_id: str, *, cold: bool = False) -> dict:
        issue = self.issue_show(issue_id)
        issue["user_context_recurrence"] = (
            self.issue_user_context_recurrence(issue_id))
        try:
            paths = [str(item) for item in json.loads(issue.get("paths") or "[]")]
        except json.JSONDecodeError:
            paths = []
        tasks = []
        for task in issue.get("tasks", []):
            proof = self.conn.execute(
                "SELECT * FROM task_proofs WHERE task_id=? "
                "ORDER BY id DESC LIMIT 1", (task["id"],)).fetchone()
            tasks.append({**task, "latest_proof": dict(proof) if proof else None})
        task_ids = [task["id"] for task in tasks]
        leases = []
        if paths:
            placeholders = ",".join("?" for _ in paths)
            leases = [dict(row) for row in self.conn.execute(
                "SELECT * FROM leases WHERE state='active' AND path IN (" +
                placeholders + ") ORDER BY path", paths)]
        builds = [dict(row) for row in self.conn.execute(
            "SELECT * FROM build_requests WHERE issue_id=? ORDER BY id DESC",
            (issue_id,))]
        runtimes = [dict(row) for row in self.conn.execute(
            "SELECT * FROM runtime_registry WHERE issue_id=? "
            "ORDER BY updated_utc DESC", (issue_id,))]
        decisions = []
        if task_ids:
            placeholders = ",".join("?" for _ in task_ids)
            decisions = [dict(row) for row in self.conn.execute(
                "SELECT * FROM decisions WHERE task_id IN (" + placeholders +
                ") ORDER BY id", task_ids)]
        blockers = [{"task": task["id"], "state": task.get("state"),
                     "owner": task.get("owner")}
                    for task in tasks if task.get("state") == "blocked"]
        next_task = next(
            (task for task in tasks
             if task.get("state") != "done" and
             (not task.get("latest_proof") or
              task["latest_proof"].get("result") != "proven")),
            None)
        causality = []
        for item in self.conn.execute(
                "SELECT seq, event, agent, fields, created_utc FROM events "
                "ORDER BY seq DESC LIMIT 500"):
            try:
                fields = json.loads(item["fields"] or "{}")
            except json.JSONDecodeError:
                continue
            if issue_id in json.dumps(fields, sort_keys=True):
                causality.append({"seq": item["seq"], "event": item["event"],
                                  "agent": item["agent"],
                                  "fields": fields,
                                  "created_utc": item["created_utc"]})
            if len(causality) >= 20:
                break
        missing = self._issue_missing_fields(issue)
        readiness = issue.get("readiness") or self.issue_readiness(issue_id)
        attempts = issue.get("attempts") or []
        research = issue.get("research") or self.issue_research_status(issue_id)
        sections = self._issue_sections(issue)
        original_reports = self._issue_original_reports(issue)
        related_issues = self._issue_related_issues(issue)
        gates = issue.get("gates") or self._issue_gate_status(issue_id)
        next_action = ({"action": "claim_task", "task": next_task["id"]}
                       if next_task else
                       {"action": "claim_issue" if issue.get("state") == "new"
                        else "wait", "reason": issue.get("deferred_reason") or ""})
        prompt = self._issue_prompt_text(
            issue, readiness, tasks, attempts, next_action, leases, paths,
            research=research, sections=sections, reports=original_reports,
            related=related_issues, gates=gates)
        time_summary = self._issue_time_summary(issue_id)
        result = {
            "issue": issue,
            "paths": paths,
            "tasks": tasks,
            "leases": leases,
            "builds": builds,
            "runs": runtimes,
            "decisions": decisions,
            "blockers": blockers,
            "attempts": attempts,
            "readiness": readiness,
            "research": research,
            "sections": sections,
            "original_reports": original_reports,
            "related_issues": related_issues,
            "gates": gates,
            "missing_evidence": readiness.get("missing_evidence") or [],
            "stale_evidence": readiness.get("stale_evidence") or [],
            "prompt": prompt,
            "time": time_summary,
            "age": {
                "age_seconds": time_summary["age_seconds"],
                "age_bucket": time_summary["age_bucket"],
                "idle_seconds": time_summary["idle_seconds"],
                "state_age_seconds": time_summary["state_age_seconds"],
                "last_activity_utc": time_summary["last_activity_utc"],
            },
            "next": next_action,
            "causality": list(reversed(causality)),
            "missing": missing,
        }
        if cold:
            result["timeline"] = self.issue_timeline(issue_id, limit=25)
            result["reviews"] = [
                dict(item) for item in self.conn.execute(
                    "SELECT * FROM issue_reviews WHERE issue_id=? ORDER BY id",
                    (issue_id,))]
            result["evidence"] = [
                dict(item) for item in self.conn.execute(
                    "SELECT * FROM issue_evidence WHERE issue_id=? ORDER BY id",
                    (issue_id,))]
        return result

    def _issue_prompt_text(self, issue: dict, readiness: dict,
                           tasks: list[dict], attempts: list[dict],
                           next_action: dict, leases: list[dict],
                           paths: list[str], *, research: dict | None = None,
                           sections: dict | None = None,
                           reports: list[dict] | None = None,
                           related: list[dict] | None = None,
                           gates: dict | None = None) -> str:
        """The 'do issue <id>' payload: self-contained enough to start cold."""
        def block(label: str, value: object) -> list[str]:
            text = str(value or "").strip()
            return [f"{label}:", text, ""] if text else []

        try:
            evidence = json.loads(issue.get("evidence") or "{}")
        except json.JSONDecodeError:
            evidence = {}
        stage = str(issue.get("workflow_stage") or "")
        missing_evidence = readiness.get("missing_evidence") or []
        lines = [
            f"DO ISSUE {issue.get('id')}: {issue.get('title')}",
            f"STATE: {issue.get('state')}  owner={issue.get('owner') or '(unowned)'}  "
            f"priority={issue.get('priority')}  severity={issue.get('severity')}",
            f"WORKFLOW STAGE: {stage or 'legacy'}",
            "READINESS: " + ("ready" if readiness.get("ready") else
                             "NOT READY; missing=" +
                             ",".join(readiness.get("missing") or [])),
            *([f"INVALID FIELDS (control characters): {', '.join(readiness['invalid'])}"]
              if readiness.get("invalid") else []),
            *([f"MISSING EVIDENCE: {', '.join(missing_evidence)}"]
              if missing_evidence else []),
            "",
        ]
        if reports:
            lines += ["ORIGINAL USER REPORTS (verbatim):"]
            for index, report in enumerate(reports, start=1):
                label = report.get("context_id") or "initial human report"
                lines.append(
                    f"--- report {index}: {label} "
                    f"({', '.join(report.get('relations') or ['related'])}) "
                    f"{report.get('created_utc') or ''} ---")
                lines.append(str(report.get("quote") or ""))
                lines.append("")
        else:
            lines += block("HUMAN QUOTE", issue.get("human_quote"))
        if related:
            lines += ["RELATED ISSUES:"]
            for item in related:
                lines.append(
                    f"- {item.get('id')} ({item.get('relation')}): "
                    f"{item.get('title') or '(unknown)'}"
                    + (f" [{item.get('state')}]" if item.get("state") else ""))
            lines.append("")
        lines += block("DESIRED BEHAVIOR", issue.get("expected_behavior"))
        lines += block("REPRODUCTION", issue.get("reproduction"))
        lines += block("ACCEPTANCE", issue.get("acceptance"))
        lines += block("PROOF", issue.get("proof_expectation"))
        lines += block("RISK", issue.get("risk"))
        if evidence.get("good_events"):
            lines += block("GOOD EVENTS", evidence["good_events"])
        if evidence.get("bad_events"):
            lines += block("BAD EVENTS", evidence["bad_events"])
        lines += block("EVIDENCE", json.dumps(evidence, indent=2, sort_keys=True)
                       if evidence else "")
        if paths:
            lines += block("PATHS", "\n".join(paths))
        section_titles = {
            "question": "OPEN QUESTIONS",
            "interpretation": "INTERPRETATION",
            "user_experience": "USER-VISIBLE OUTCOME / WALKTHROUGH",
            "current_code": "CURRENT CODE AND OWNERS",
            "missing_capability": "MISSING CAPABILITIES",
            "hypothesis": "HYPOTHESES AND DISCRIMINATING CHECKS",
            "alternative": "ALTERNATIVES",
            "event": "EVENTS AND OBSERVABILITY",
            "external_reference": "EXTERNAL REFERENCES",
            "implementation": "IMPLEMENTATION",
            "test": "TESTS",
            "technical_review": "TECHNICAL REVIEW (GATE 1)",
            "human_review": "HUMAN REVIEW (GATE 2)",
        }
        for section, title in section_titles.items():
            items = (sections or {}).get(section) or []
            if not items:
                if research and research.get("required"):
                    lines += block(title, "Pending.")
                continue
            lines.append(title + ":")
            for finding in items:
                data = finding.get("data") or {}
                lines.append(
                    f"- [{finding.get('claim_status')}] "
                    f"{finding.get('finding_id')} by {finding.get('author')}: "
                    f"{str(finding.get('body') or '').strip()}")
                if data:
                    compact = json.dumps(data, sort_keys=True)
                    lines.append(f"    data: {compact}")
            lines.append("")
        if research and research.get("required"):
            lines += block(
                "RESEARCH STATUS",
                f"complete={bool(research.get('complete'))} "
                f"not_needed={bool(research.get('not_needed_reason'))} "
                f"missing_sections={','.join(research.get('missing_sections') or []) or 'none'} "
                f"stale={len(research.get('stale_evidence') or [])} "
                f"missing_sources={len(research.get('missing_evidence') or [])}")
        if gates:
            lines += block(
                "GATES",
                f"Gate 1 technical: "
                f"{'passed' if gates.get('gate1_passed') else 'open'}; "
                f"Gate 2 human: "
                f"{'recorded' if gates.get('gate2_recorded') else 'pending'}")
        if leases:
            lines += block("ACTIVE LEASES", "\n".join(
                f"{lease.get('path')} by {lease.get('holder')}" for lease in leases))
        recurrence = issue.get("user_context_recurrence") or {}
        if recurrence:
            lines += block(
                "USER CONTEXT RECURRENCE",
                f"{recurrence.get('linked_user_message_count', 0)} distinct "
                "user messages are linked to this issue. This is an issue-level "
                "count, not automatically a count for every requirement in a "
                "broad issue. Count only messages whose quotes match the same "
                "requirement; source-reference retries count once.\n" +
                "\n".join(
                    f"- {item.get('context_id')} {item.get('created_utc')}: "
                    f"{item.get('quote_excerpt', '')}"
                    for item in recurrence.get("recent_user_context", [])))
        if tasks:
            lines += ["TASKS:"]
            for task in tasks:
                proof = task.get("latest_proof") or {}
                lines.append(
                    f"- {task.get('id')} [{task.get('state')}] {task.get('title')} "
                    f"owner={task.get('owner') or '-'} "
                    f"proof={proof.get('result') or 'none'}")
            lines.append("")
        if attempts:
            lines += ["LAST ATTEMPTS (newest first; do not repeat a failed path blindly):"]
            for attempt in attempts[:5]:
                lines.append(
                    f"- {attempt.get('created_utc')} {attempt.get('agent')} "
                    f"result={attempt.get('result')} "
                    f"source={attempt.get('source') or 'manual'} "
                    f"build={attempt.get('build_id') or '-'} "
                    f"gen={attempt.get('game_generation') or 0} "
                    f"run={attempt.get('run_id') or '-'}")
                for key in ("hypothesis", "first_error", "next_step", "lesson"):
                    if attempt.get(key):
                        lines.append(f"    {key}: {attempt[key]}")
            lines.append("")
        lines += block("NEXT ACTION", json.dumps(next_action, sort_keys=True))
        lines += [
            "RULES:",
            "- Claim only when ready; otherwise fill the brief or mark needs_clarification.",
            "- Use agent-coord edit begin/commit for shared files.",
            "- Queue a build note, then an approved build request; never start a second build.",
            "- Record an attempt with build/run/result and the invariant report.",
            "- A behavior is done only with a pinned runtime proof or a reasoned exemption.",
            "- Gate 2 human acceptance is a separate recorded human decision.",
            "",
        ]
        return "\n".join(lines).strip() + "\n"

    # ── Time, age, and timeline ─────────────────────────────────────
    @staticmethod
    def _age_bucket(seconds: float) -> str:
        if seconds < 3600:
            return "<1h"
        if seconds < 86400:
            return "<1d"
        if seconds < 7 * 86400:
            return "<1w"
        if seconds < 30 * 86400:
            return "<1m"
        if seconds < 365 * 86400:
            return "<1y"
        return ">1y"

    @staticmethod
    def _age_text(seconds: float) -> str:
        seconds = max(0.0, float(seconds))
        if seconds < 60:
            return f"{int(seconds)}s"
        if seconds < 3600:
            return f"{int(seconds // 60)}m"
        if seconds < 86400:
            return f"{int(seconds // 3600)}h {int((seconds % 3600) // 60)}m"
        if seconds < 365 * 86400:
            return f"{int(seconds // 86400)}d {int((seconds % 86400) // 3600)}h"
        return f"{seconds / (365 * 86400):.1f}y"

    @staticmethod
    def _iso(value: datetime.datetime | None) -> str:
        if value is None:
            return ""
        return value.astimezone(datetime.timezone.utc).isoformat().replace(
            "+00:00", "Z")

    def _issue_time_summary(self, issue_id: str) -> dict:
        row = self.conn.execute("SELECT * FROM issues WHERE id=?",
                                (issue_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown issue {issue_id!r}", 2)
        issue = dict(row)
        now = datetime.datetime.now(datetime.timezone.utc)
        created = parse_utc(issue.get("created_utc", ""))
        sessions = [dict(item) for item in self.conn.execute(
            "SELECT * FROM work_sessions WHERE issue_id=? ORDER BY started_utc",
            (issue_id,))]
        phases: list[dict] = []
        by_agent: dict[str, dict] = {}
        for session in sessions:
            agent = str(session.get("agent") or "")
            bucket = by_agent.setdefault(agent, {
                "agent": agent, "active_ms": 0, "wait_ms": 0, "sessions": 0})
            bucket["sessions"] += 1
            phase_rows = [dict(item) for item in self.conn.execute(
                "SELECT * FROM work_phases WHERE session_id=? ORDER BY id",
                (session["session_id"],))]
            if not phase_rows:
                phase_rows = [{
                    "name": session.get("phase", ""),
                    "elapsed_ms": session.get("elapsed_ms", 0),
                    "wait_reason": "",
                    "started_utc": session.get("started_utc", ""),
                    "ended_utc": session.get("ended_utc", ""),
                }]
            for phase in phase_rows:
                phase["agent"] = agent
                phases.append(phase)
                elapsed = int(phase.get("elapsed_ms") or 0)
                if elapsed <= 0 and phase.get("started_utc") and not phase.get("ended_utc"):
                    started = parse_utc(phase["started_utc"])
                    if started is not None:
                        elapsed = int((now - started).total_seconds() * 1000)
                wait = bool(str(phase.get("wait_reason") or "").strip()) or \
                    str(phase.get("name") or "") in (
                        "build_wait", "test_wait", "blocked", "waiting")
                if wait:
                    bucket["wait_ms"] += elapsed
                else:
                    bucket["active_ms"] += elapsed
        active_ms = sum(item["active_ms"] for item in by_agent.values())
        wait_ms = sum(item["wait_ms"] for item in by_agent.values())
        task_ids = [task["id"] for task in self.issue_show(issue_id).get("tasks", [])]
        milestones = [dict(item) for item in self.conn.execute(
            "SELECT * FROM issue_milestones WHERE issue_id=? "
            "ORDER BY created_utc,milestone_id", (issue_id,))]
        level1 = next((item for item in reversed(milestones)
                       if item.get("level") == "level1"), None)
        level2 = next((item for item in reversed(milestones)
                       if item.get("level") == "level2" and level1
                       and item.get("runtime_evidence_id") ==
                       level1.get("runtime_evidence_id")), None)
        first_work_utc = str(issue.get("first_intentional_work_utc") or "")
        first_work = parse_utc(first_work_utc)
        ready = parse_utc(issue.get("plan_ready_utc", ""))
        level1_time = parse_utc(level1.get("created_utc", "")) if level1 else None
        level2_time = parse_utc(level2.get("created_utc", "")) if level2 else None

        def duration_ms(start, end):
            if start is None or end is None:
                return None
            return max(0, int((end - start).total_seconds() * 1000))

        wall_since_work_ms = duration_ms(first_work, now)
        unknown_unclassified_ms = None
        recorded_stage_union_ms = None
        if first_work is not None:
            tracking_end = level1_time or now
            span_ms = duration_ms(first_work, tracking_end) or 0
            intervals = []
            phase_rows = self.conn.execute(
                "SELECT p.started_utc,p.ended_utc FROM work_phases p "
                "JOIN work_sessions s ON s.session_id=p.session_id "
                "WHERE s.issue_id=? ORDER BY p.started_utc", (issue_id,))
            for phase in phase_rows:
                phase_start = parse_utc(phase["started_utc"])
                phase_end = parse_utc(phase["ended_utc"]) or now
                if phase_start is None or phase_end <= first_work:
                    continue
                left = max(phase_start, first_work)
                right = min(phase_end, tracking_end)
                if right > left:
                    intervals.append((left, right))
            intervals.sort(key=lambda item: item[0])
            merged = []
            for left, right in intervals:
                if not merged or left > merged[-1][1]:
                    merged.append([left, right])
                elif right > merged[-1][1]:
                    merged[-1][1] = right
            recorded_stage_union_ms = sum(
                duration_ms(left, right) or 0 for left, right in merged)
            unknown_unclassified_ms = max(
                0, span_ms - int(recorded_stage_union_ms or 0))
        evidence = [dict(item) for item in self.conn.execute(
            "SELECT * FROM issue_evidence WHERE issue_id=? ORDER BY id",
            (issue_id,))]
        reviews = [dict(item) for item in self.conn.execute(
            "SELECT * FROM issue_reviews WHERE issue_id=? ORDER BY id",
            (issue_id,))]
        builds = [dict(item) for item in self.conn.execute(
            "SELECT * FROM build_requests WHERE issue_id=? ORDER BY id",
            (issue_id,))]
        proofs: list[dict] = []
        if task_ids:
            placeholders = ",".join("?" for _ in task_ids)
            proofs = [dict(item) for item in self.conn.execute(
                "SELECT * FROM task_proofs WHERE task_id IN (" + placeholders +
                ") ORDER BY id", task_ids)]
        stamps = [issue.get("created_utc", "")]
        stamps.extend(item.get("created_utc", "") for item in milestones)
        stamps.append(first_work_utc)
        for session in sessions:
            stamps.append(session.get("started_utc", ""))
            stamps.append(session.get("ended_utc", ""))
        for item in evidence:
            stamps.append(item.get("created_utc", ""))
        for item in reviews:
            stamps.append(item.get("created_utc", ""))
        for item in builds:
            stamps.append(item.get("created_utc", ""))
            stamps.append(item.get("updated_utc", ""))
        for item in proofs:
            stamps.append(item.get("created_utc", ""))
        parsed = [stamp for stamp in (parse_utc(item) for item in stamps) if stamp]
        first_activity = min(parsed) if parsed else created
        last_activity = max(parsed) if parsed else created
        age_seconds = (now - created).total_seconds() if created else 0.0
        idle_seconds = (now - last_activity).total_seconds() if last_activity else 0.0
        state_age_seconds = age_seconds
        updated = parse_utc(issue.get("updated_utc", ""))
        if updated is not None:
            state_age_seconds = (now - updated).total_seconds()
        run_ids = {str(item.get("run_id") or "") for item in evidence}
        run_ids.discard("")
        estimate_hours = float(issue.get("estimate_hours") or 0)
        actual_hours = (active_ms + wait_ms) / 3600000.0
        return {
            "issue_id": issue_id,
            "title": issue.get("title", ""),
            "state": issue.get("state", ""),
            "kind": issue.get("kind", ""),
            "owner": issue.get("owner", ""),
            "priority": issue.get("priority", ""),
            "created_utc": issue.get("created_utc", ""),
            "updated_utc": issue.get("updated_utc", ""),
            "ready_for_work_utc": issue.get("plan_ready_utc", ""),
            "first_intentional_work_utc": first_work_utc,
            "level1_proven_utc": level1.get("created_utc", "") if level1 else "",
            "level2_human_accepted_utc": level2.get("created_utc", "") if level2 else "",
            "level1_state": "runtime_proven" if level1 else "pending",
            "level2_state": ("human_accepted" if level2 else
                             "awaiting_human_acceptance" if level1 else
                             "awaiting_level1"),
            "idea_to_work_start_ms": duration_ms(created, first_work),
            "ready_to_work_start_ms": duration_ms(ready, first_work),
            "work_start_to_level1_ms": duration_ms(first_work, level1_time),
            "idea_to_level1_ms": duration_ms(created, level1_time),
            "work_start_to_level2_ms": duration_ms(first_work, level2_time),
            "idea_to_level2_ms": duration_ms(created, level2_time),
            "level1_to_level2_ms": duration_ms(level1_time, level2_time),
            "wall_clock_since_work_start_ms": wall_since_work_ms,
            "recorded_stage_union_ms": recorded_stage_union_ms,
            "unclassified_wall_ms": unknown_unclassified_ms,
            "age_seconds": round(age_seconds, 3),
            "age_text": self._age_text(age_seconds),
            "age_bucket": self._age_bucket(age_seconds),
            "idle_seconds": round(idle_seconds, 3),
            "idle_text": self._age_text(idle_seconds),
            "state_age_seconds": round(state_age_seconds, 3),
            "state_age_text": self._age_text(state_age_seconds),
            "first_activity_utc": self._iso(first_activity),
            "last_activity_utc": self._iso(last_activity),
            "active_ms": active_ms,
            "wait_ms": wait_ms,
            "total_ms": active_ms + wait_ms,
            "activation_count": len(sessions),
            "build_count": len(builds),
            "evidence_count": len(evidence),
            "proof_count": len(proofs),
            "review_count": len(reviews),
            "run_count": len(run_ids),
            "plan_path": issue.get("plan_path", ""),
            "plan_ready_utc": issue.get("plan_ready_utc", ""),
            "estimate_hours": round(estimate_hours, 3),
            "actual_hours": round(actual_hours, 3),
            "estimate_variance_hours": (
                round(actual_hours - estimate_hours, 3)
                if estimate_hours else 0.0),
            "by_agent": sorted(by_agent.values(), key=lambda item: item["agent"]),
        }

    def issue_time(self, issue_id: str) -> dict:
        return self._issue_time_summary(issue_id)

    def issue_age(self, issue_id: str) -> dict:
        summary = self._issue_time_summary(issue_id)
        summary["stale"] = summary["idle_seconds"] >= 7 * 86400
        return summary

    def issue_timeline(self, issue_id: str, limit: int = 50) -> list[dict]:
        issue = self.issue_show(issue_id)
        task_ids = [task["id"] for task in issue.get("tasks", [])]
        rows: list[dict] = []

        def add(stamp: str, kind: str, agent: str, summary: str) -> None:
            if not stamp:
                return
            rows.append({"utc": stamp, "kind": kind, "agent": agent,
                         "summary": summary})

        add(issue.get("created_utc", ""), "issue.created",
            issue.get("reporter", "") or issue.get("via_agent", ""),
            issue.get("title", ""))
        add(issue.get("plan_ready_utc", ""), "issue.plan_ready",
            issue.get("owner", ""), str(issue.get("plan_path", "")))
        add(issue.get("first_intentional_work_utc", ""),
            "issue.work_started", issue.get("owner", ""),
            "first purposeful planning, investigation, or implementation")
        for milestone in self.conn.execute(
                "SELECT * FROM issue_milestones WHERE issue_id=? "
                "ORDER BY created_utc,milestone_id",
                (issue_id,)):
            item = dict(milestone)
            add(item.get("created_utc", ""), "issue." + item.get("level", "milestone"),
                item.get("reviewer") or item.get("actor", ""),
                f"{item.get('note','')} run={item.get('run_id','')} "
                f"generation={item.get('game_generation',0)}")
        for quote in self.conn.execute(
                "SELECT * FROM issue_quotes WHERE issue_id=? ORDER BY id",
                (issue_id,)):
            item = dict(quote)
            add(item.get("created_utc", ""), "issue.quote", item.get("agent", ""),
                str(item.get("quote", ""))[:200])
        for review in self.conn.execute(
                "SELECT * FROM issue_reviews WHERE issue_id=? ORDER BY id",
                (issue_id,)):
            item = dict(review)
            add(item.get("created_utc", ""), "issue.review", item.get("agent", ""),
                str(item.get("verdict", "")) + ": " + str(item.get("body", ""))[:200])
        for evidence in self.conn.execute(
                "SELECT * FROM issue_evidence WHERE issue_id=? ORDER BY id",
                (issue_id,)):
            item = dict(evidence)
            add(item.get("created_utc", ""), "issue.evidence",
                item.get("captured_by", ""),
                f"{item.get('proof_kind','')} {item.get('result','')} "
                f"run={item.get('run_id','')}")
        for build in self.conn.execute(
                "SELECT * FROM build_requests WHERE issue_id=? ORDER BY id",
                (issue_id,)):
            item = dict(build)
            add(item.get("created_utc", ""), "build.request",
                item.get("agent", ""),
                f"{item.get('kind','')} {item.get('status','')} "
                f"gen={item.get('generation',0)}")
        for session in self.conn.execute(
                "SELECT * FROM work_sessions WHERE issue_id=? ORDER BY started_utc",
                (issue_id,)):
            item = dict(session)
            add(item.get("started_utc", ""), "work.start", item.get("agent", ""),
                f"session={item.get('session_id','')} phase={item.get('phase','')}")
            if item.get("ended_utc"):
                add(item["ended_utc"], "work.end", item.get("agent", ""),
                    f"session={item.get('session_id','')} state={item.get('state','')}")
        if task_ids:
            placeholders = ",".join("?" for _ in task_ids)
            for proof in self.conn.execute(
                    "SELECT * FROM task_proofs WHERE task_id IN (" +
                    placeholders + ") ORDER BY id", task_ids):
                item = dict(proof)
                add(item.get("created_utc", ""), "task.proof",
                    item.get("agent", ""),
                    f"{item.get('task_id','')} {item.get('result','')} "
                    f"event={item.get('event','')}")
        rows.sort(key=lambda item: parse_utc(item["utc"]) or
                  datetime.datetime.min.replace(tzinfo=datetime.timezone.utc))
        return rows[-max(1, int(limit)):]

    def issue_report(self, *, aged: bool = False, limit: int = 50) -> list[dict]:
        rows: list[dict] = []
        for issue in self.issue_list(limit=1000):
            if issue.get("state") in ("done", "cancelled", "closed"):
                continue
            try:
                summary = self._issue_time_summary(issue["id"])
            except CoordError:
                continue
            summary["stale"] = summary["idle_seconds"] >= 7 * 86400
            rows.append(summary)
        if aged:
            rows.sort(key=lambda item: item["age_seconds"], reverse=True)
        else:
            rows.sort(key=lambda item: item["active_ms"] + item["wait_ms"],
                      reverse=True)
        return rows[:max(1, int(limit))]

    def time_report(self, *, by_issue: bool = True, by_agent: bool = True,
                    limit: int = 50) -> dict:
        issues = []
        agents: dict[str, dict] = {}
        for issue in self.issue_list(limit=500):
            try:
                summary = self._issue_time_summary(issue["id"])
            except CoordError:
                continue
            issues.append({
                "issue_id": summary["issue_id"],
                "title": summary["title"],
                "state": summary["state"],
                "owner": summary["owner"],
                "age_bucket": summary["age_bucket"],
                "active_ms": summary["active_ms"],
                "wait_ms": summary["wait_ms"],
                "total_ms": summary["total_ms"],
                "activation_count": summary["activation_count"],
                "build_count": summary["build_count"],
                "evidence_count": summary["evidence_count"],
            })
            for item in summary["by_agent"]:
                agent = agents.setdefault(item["agent"], {
                    "agent": item["agent"], "active_ms": 0, "wait_ms": 0,
                    "sessions": 0, "issues": 0})
                agent["active_ms"] += item["active_ms"]
                agent["wait_ms"] += item["wait_ms"]
                agent["sessions"] += item["sessions"]
                agent["issues"] += 1
        issues.sort(key=lambda item: item["total_ms"], reverse=True)
        agent_rows = sorted(agents.values(),
                            key=lambda item: item["active_ms"] + item["wait_ms"],
                            reverse=True)
        return {
            "totals": {
                "issues": len(issues),
                "active_ms": sum(item["active_ms"] for item in issues),
                "wait_ms": sum(item["wait_ms"] for item in issues),
                "total_ms": sum(item["total_ms"] for item in issues),
            },
            "by_issue": issues[:max(1, int(limit))] if by_issue else [],
            "by_agent": agent_rows[:max(1, int(limit))] if by_agent else [],
        }

    def issue_list(self, *, state: str = "", kind: str = "",
                   owner: str = "", limit: int = 100) -> list[dict]:
        clauses = []
        args: list[object] = []
        if state:
            clauses.append("state=?")
            args.append(state)
        if kind:
            clauses.append("kind=?")
            args.append(kind)
        if owner:
            clauses.append("owner=?")
            args.append(owner)
        where = (" WHERE " + " AND ".join(clauses)) if clauses else ""
        args.append(max(1, int(limit)))
        return [self._owner_view("issue", dict(row)) for row in self.conn.execute(
            "SELECT * FROM issues" + where +
            " ORDER BY updated_utc DESC LIMIT ?", args)]

    def _issue_append(self, agent: str, issue_id: str, section: str,
                      body: str, **fields) -> dict:
        self._issue_row(issue_id)
        self._append_issue_doc(issue_id, section,
                               f"### {utc_now()} — {agent}\n\n{body}")
        with self.conn:
            self.conn.execute(
                "UPDATE issues SET updated_utc=? WHERE id=?",
                (utc_now(), issue_id))
        self._write_issue_index()
        self.event("coord.issue.updated", agent, issue=issue_id,
                   change=section.lower().replace(" ", "_"), **fields)
        return self.issue_show(issue_id)

    def _append_user_context_to_issue(self, agent: str, issue_id: str,
                                      context_id: str, quote: str,
                                      source_ref: str) -> bool:
        """Append a linked user message once, keyed by its context id."""
        if not self.publish_docs:
            return False
        issue = self._issue_row(issue_id)
        raw_path = str(issue["doc_path"] or "").strip()
        path = Path(raw_path) if raw_path else self._issue_doc_path(
            issue_id, str(issue["title"]), str(issue["kind"]),
            str(issue["created_utc"]))
        if not path.is_absolute():
            path = ROOT / path
        marker = f"<!-- user-context:{context_id} -->"
        if path.is_file() and marker in path.read_text(encoding="utf-8"):
            return False
        quoted = "\n".join(self._verbatim_block(quote))
        body = (f"{marker}\nContext: `{context_id}`\n"
                f"Source reference: `{source_ref}`\n\n{quoted}")
        self._issue_append(agent, issue_id, "User context", body,
                           context=context_id, source_ref=source_ref)
        return True

    def issue_triage(self, agent: str, issue_id: str, *, summary: str = "",
                     owner: str = "", priority: str = "") -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        with self.conn:
            self.conn.execute(
                "UPDATE issues SET state='triaged', summary=CASE WHEN ?<>'' "
                "THEN ? ELSE summary END, owner=CASE WHEN ?<>'' THEN ? ELSE owner "
                "END, priority=CASE WHEN ?<>'' THEN ? ELSE priority END, "
                "updated_utc=? WHERE id=?",
                (summary, summary, owner, owner, priority, priority,
                 utc_now(), issue_id))
        return self._issue_append(
            agent, issue_id, "Triage",
            f"Summary: {summary or '(unchanged)'}\n"
            f"Owner: {owner or '(unchanged)'}\n"
            f"Priority: {priority or '(unchanged)'}")

    def issue_plan_ready(self, agent: str, issue_id: str, *, packet: str,
                         estimate_hours: float = 0.0,
                         next_check: str = "") -> dict:
        """Mark a planned issue claimable from a cold start."""
        self.require_agent(agent)
        ready = self.issue_readiness(issue_id)
        if not ready["ready"]:
            raise CoordError(
                "issue is not planning-ready; missing: " +
                ", ".join(ready["missing"]), 2)
        if not str(packet or "").strip():
            raise CoordError("planning packet path is required", 2)
        if not (Path(ROOT) / packet).is_file() and not Path(packet).is_file():
            raise CoordError(f"planning packet not found: {packet}", 2)
        if not str(next_check or "").strip():
            raise CoordError("--next-check is required to orient a cold agent", 2)
        with self.conn:
            self.conn.execute(
                "UPDATE issues SET state='plan_ready', plan_path=?, "
                "estimate_hours=?, plan_ready_utc=?, updated_utc=? WHERE id=?",
                (packet, max(0.0, float(estimate_hours or 0)), utc_now(),
                 utc_now(), issue_id))
        self.event("coord.issue.plan_ready", agent, issue=issue_id,
                   packet=packet, estimate_hours=float(estimate_hours or 0))
        return self._issue_append(
            agent, issue_id, "Plan ready",
            f"Packet: {packet}\n"
            f"Estimate hours: {float(estimate_hours or 0):.2f}\n"
            f"Next check: {next_check}")

    def issue_assign(self, agent: str, issue_id: str, owner: str) -> dict:
        self.require_agent(agent)
        result = self._claim_owner("issue", issue_id, owner, agent)
        if result.get("owner"):
            with self.conn:
                self.conn.execute(
                    "UPDATE issues SET state=CASE WHEN state='new' OR "
                    "state='triaged' THEN 'assigned' ELSE state END, updated_utc=? "
                    "WHERE id=?", (utc_now(), issue_id))
        self._issue_append(agent, issue_id, "Assignment",
                           f"Owner: {result.get('owner_label') or 'unowned'}")
        return {"issue": issue_id, **result}

    def issue_defer(self, agent: str, issue_id: str, reason: str,
                    until: str = "") -> dict:
        self.require_agent(agent)
        with self.conn:
            self.conn.execute(
                "UPDATE issues SET state='deferred', deferred_reason=?, "
                "deferred_until=?, updated_utc=? WHERE id=?",
                (reason, until, utc_now(), issue_id))
        return self._issue_append(
            agent, issue_id, "Deferred",
            f"Reason: {reason or '(not provided)'}\n"
            f"Until: {until or '(not set)'}")

    def issue_clarify(self, agent: str, issue_id: str, question: str) -> dict:
        self.require_agent(agent)
        if not question.strip():
            raise CoordError("clarification question is required", 2)
        with self.conn:
            self.conn.execute(
                "UPDATE issues SET state='needs_clarification', clarification=?, "
                "updated_utc=? WHERE id=?", (question, utc_now(), issue_id))
        return self._issue_append(
            agent, issue_id, "Clarification requested",
            f"Question for the user:\n\n{question}")

    def _artifact_path(self, raw: str) -> Path:
        path = Path(raw)
        if not path.is_absolute():
            path = ROOT / path
        return resolve_within(ROOT, path, label="evidence path")

    def evidence_record(self, agent: str, issue_id: str, *,
                        proof_kind: str = "integration",
                        build_generation: int = 0,
                        runtime_id: str = "", run_id: str = "",
                        server_journal: str = "", client_journal: str = "",
                        required_events: list[str] | None = None,
                        dll_path: str = "") -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        evidence_id = new_id("evidence")
        required = [str(item) for item in (required_events or []) if str(item)]
        derived_dll = dll_path
        if not derived_dll and build_generation > 0:
            derived_dll = str(
                ROOT / "build" / "game" / f"generation-{build_generation}"
                / f"game-g{build_generation}.dll")
        with self.conn:
            self.conn.execute(
                "INSERT INTO issue_evidence(evidence_id,issue_id,proof_kind,"
                "build_generation,dll_path,runtime_id,run_id,server_journal,"
                "client_journal,required_events,captured_by,created_utc) "
                "VALUES (?,?,?,?,?,?,?,?,?,?,?,?)",
                (evidence_id, issue_id, proof_kind, int(build_generation),
                 derived_dll, runtime_id, run_id, server_journal, client_journal,
                 json.dumps(required), agent, utc_now()))
        self.event("coord.evidence.recorded", agent, evidence=evidence_id,
                   issue=issue_id, kind=proof_kind, generation=build_generation,
                   session=agent)
        return self.evidence_verify(agent, evidence_id)

    def evidence_verify(self, agent: str, evidence_id: str) -> dict:
        self.require_agent(agent)
        row = self.conn.execute(
            "SELECT * FROM issue_evidence WHERE evidence_id=?",
            (evidence_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown evidence {evidence_id!r}", 2)
        required = json.loads(row["required_events"] or "[]")
        matched: list[str] = []
        scenario_passed = False
        reasons: list[str] = []
        dll_sha = ""
        dll = Path(row["dll_path"]) if row["dll_path"] else None
        if dll is not None:
            try:
                dll = self._artifact_path(str(dll))
                if dll.is_file():
                    dll_sha = sha256_file(dll)
                else:
                    reasons.append("DLL missing")
            except (OSError, RuntimeError) as error:
                reasons.append(f"DLL path invalid: {error}")
        if int(row["build_generation"] or 0) > 0:
            generation = int(row["build_generation"])
            generation_file = (ROOT / "build" / "game"
                               / f"generation-{generation}" / "generation.json")
            if not generation_file.is_file():
                reasons.append("build generation missing")
        if row["proof_kind"] == "integration":
            if not required:
                reasons.append("integration proof requires events")
        elif row["proof_kind"] != "unit":
            reasons.append("unknown proof kind")
        for journal_value in (row["server_journal"], row["client_journal"]):
            if not journal_value:
                continue
            try:
                journal = self._artifact_path(str(journal_value))
            except (OSError, RuntimeError) as error:
                reasons.append(f"journal path invalid: {error}")
                continue
            if not journal.is_file():
                reasons.append(f"journal missing: {journal_value}")
                continue
            try:
                for line in journal.read_text(
                        encoding="utf-8", errors="replace").splitlines():
                    try:
                        event = json.loads(line)
                    except json.JSONDecodeError:
                        continue
                    name = str(event.get("event") or "")
                    if name in required and name not in matched:
                        matched.append(name)
                    if name == "scenario.finished":
                        fields = event.get("fields") or {}
                        scenario_passed = bool(fields.get("passed"))
            except OSError as error:
                reasons.append(f"journal read failed: {error}")
        if "scenario.finished" in required and not scenario_passed:
            reasons.append("required scenario.finished did not pass")
        missing = [name for name in required if name not in matched]
        if missing:
            reasons.append("missing events: " + ", ".join(missing))
        result = "proven" if not reasons else "unproven"
        with self.conn:
            self.conn.execute(
                "UPDATE issue_evidence SET dll_sha256=?, matched_events=?, "
                "scenario_passed=?, result=?, reason=?, verified_utc=? "
                "WHERE evidence_id=?",
                (dll_sha, json.dumps(matched), 1 if scenario_passed else 0,
                 result, "; ".join(reasons), utc_now(), evidence_id))
            self.conn.execute(
                "UPDATE issues SET evidence=?, updated_utc=? WHERE id=?",
                (json.dumps({"evidence": evidence_id, "result": result,
                             "reason": "; ".join(reasons)}),
                 utc_now(), row["issue_id"]))
        self.event("coord.evidence.verified", agent, evidence=evidence_id,
                   issue=row["issue_id"], result=result,
                   reason="; ".join(reasons), generation=row["build_generation"],
                   session=agent)
        return {
            "evidence": evidence_id, "issue": row["issue_id"],
            "result": result, "reason": "; ".join(reasons),
            "matched_events": matched, "required_events": required,
            "scenario_passed": scenario_passed, "dll_sha256": dll_sha,
        }

    def evidence_list(self, issue_id: str = "") -> list[dict]:
        if issue_id:
            rows = self.conn.execute(
                "SELECT * FROM issue_evidence WHERE issue_id=? ORDER BY id",
                (issue_id,))
        else:
            rows = self.conn.execute(
                "SELECT * FROM issue_evidence ORDER BY id DESC LIMIT 100")
        return [dict(row) for row in rows]

    def issue_milestone_level1(self, agent: str, issue_id: str, *,
                               runtime_evidence_id: str,
                               regression_attempt_id: int) -> dict:
        """Record Level 1 only when pinned runtime and regression evidence pass."""
        self.require_agent(agent)
        issue_row = self._issue_row(issue_id)
        if str(issue_row["workflow_stage"] or ""):
            base_missing = self._issue_missing_fields(issue_row)
            if base_missing:
                raise CoordError(
                    "Gate 1 requires complete issue fields; missing: " +
                    ", ".join(base_missing), 2)
            research = self.issue_research_status(issue_id)
            if not research["not_needed_reason"] and (
                    research["missing_sections"] or research["stale_evidence"]
                    or research["missing_evidence"]):
                details = list(research["missing_sections"])
                details += [f"stale:{item.get('finding')}"
                            for item in research["stale_evidence"]]
                details += [f"missing:{item.get('finding')}"
                            for item in research["missing_evidence"]]
                raise CoordError(
                    "Gate 1 requires complete, current research evidence: " +
                    ", ".join(details), 2)
            technical = self._technical_review_status(issue_id)
            if not technical["passed"]:
                raise CoordError(
                    "Gate 1 requires a passing technical_review finding covering "
                    "evidence, coverage, duplication, regressions, and "
                    "efficiency" + (
                        "; missing/incomplete checks: " +
                        ", ".join(technical["missing_checks"])
                        if technical.get("missing_checks") else ""), 2)
        evidence = self.conn.execute(
            "SELECT * FROM issue_evidence WHERE evidence_id=? AND issue_id=?",
            (runtime_evidence_id, issue_id)).fetchone()
        if evidence is None or evidence["result"] != "proven":
            raise CoordError("Level 1 requires verified issue runtime evidence", 2)
        if (evidence["proof_kind"] != "integration"
                or not json.loads(evidence["matched_events"] or "[]")):
            raise CoordError(
                "Level 1 requires proven integration events from a runtime journal", 2)
        if not evidence["run_id"] or not evidence["dll_sha256"]:
            raise CoordError("Level 1 runtime evidence must pin a run and DLL hash", 2)
        regression = self.conn.execute(
            "SELECT * FROM issue_attempts WHERE id=? AND issue_id=?",
            (int(regression_attempt_id), issue_id)).fetchone()
        if (regression is None or regression["source"] != "regression"
                or regression["result"] != "pass"
                or not regression["evidence_path"]):
            raise CoordError(
                "Level 1 requires a passing regression attempt with an evidence path", 2)
        try:
            regression_evidence = self._artifact_path(regression["evidence_path"])
        except (OSError, RuntimeError) as error:
            raise CoordError(f"invalid regression evidence path: {error}", 2) from error
        if not regression_evidence.is_file():
            raise CoordError("Level 1 regression evidence file is missing", 2)
        existing = self.conn.execute(
            "SELECT * FROM issue_milestones WHERE issue_id=? AND level='level1' "
            "AND runtime_evidence_id=? AND regression_attempt_id=? "
            "ORDER BY created_utc DESC LIMIT 1",
            (issue_id, runtime_evidence_id, str(regression_attempt_id))).fetchone()
        if existing is not None:
            return dict(existing)
        milestone_id = new_id("milestone")
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "INSERT INTO issue_milestones(milestone_id,issue_id,level,actor,"
                "runtime_evidence_id,regression_attempt_id,runtime_id,"
                "game_generation,run_id,note,created_utc) "
                "VALUES (?,?, 'level1',?,?,?,?,?,?,?,?)",
                (milestone_id, issue_id, agent, runtime_evidence_id,
                 str(regression_attempt_id), evidence["runtime_id"],
                 int(evidence["build_generation"] or 0), evidence["run_id"],
                 "verified runtime evidence and passing regression evidence", now))
            self.conn.execute(
                "UPDATE issues SET updated_utc=? WHERE id=?", (now, issue_id))
            self.conn.execute(
                "UPDATE issues SET workflow_stage='gate2' WHERE id=? "
                "AND workflow_stage IN ('intake','research','implementation',"
                "'gate1')", (issue_id,))
        self.event("coord.issue.level1_proven", agent, issue=issue_id,
                   milestone=milestone_id, runtime_evidence=runtime_evidence_id,
                   regression_attempt=regression_attempt_id,
                   run=evidence["run_id"], generation=evidence["build_generation"])
        return dict(self.conn.execute(
            "SELECT * FROM issue_milestones WHERE milestone_id=?",
            (milestone_id,)).fetchone())

    def issue_milestone_human_accept(self, agent: str, issue_id: str, *,
                                     runtime_evidence_id: str,
                                     reviewer: str, note: str) -> dict:
        """Record explicit human acceptance of the Level 1 artifact/run."""
        self.require_agent(agent)
        issue_row = self._issue_row(issue_id)
        reviewer = str(reviewer or "").strip()
        note = str(note or "").strip()
        if not reviewer or not note:
            raise CoordError("human acceptance requires reviewer and note", 2)
        if str(issue_row["workflow_stage"] or ""):
            if reviewer.lower() == agent.lower():
                raise CoordError(
                    "Gate 2 human review must name a human reviewer, not the "
                    "recording agent", 2)
            known_agent = self.conn.execute(
                "SELECT 1 FROM agents WHERE lower(agent)=lower(?) LIMIT 1",
                (reviewer,)).fetchone()
            if known_agent is not None:
                raise CoordError(
                    "Gate 2 human review requires a human reviewer; "
                    f"{reviewer!r} is a known agent identity", 2)
        level1 = self.conn.execute(
            "SELECT * FROM issue_milestones WHERE issue_id=? AND level='level1' "
            "AND runtime_evidence_id=? ORDER BY created_utc DESC LIMIT 1",
            (issue_id, runtime_evidence_id)).fetchone()
        if level1 is None:
            raise CoordError("human acceptance requires matching Level 1 proof", 2)
        existing = self.conn.execute(
            "SELECT * FROM issue_milestones WHERE issue_id=? AND level='level2' "
            "AND runtime_evidence_id=? AND reviewer=? ORDER BY created_utc DESC LIMIT 1",
            (issue_id, runtime_evidence_id, reviewer)).fetchone()
        if existing is not None:
            return dict(existing)
        milestone_id = new_id("milestone")
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "INSERT INTO issue_milestones(milestone_id,issue_id,level,actor,"
                "reviewer,runtime_evidence_id,runtime_id,game_generation,run_id,"
                "note,created_utc) VALUES (?,?, 'level2',?,?,?,?,?,?,?,?)",
                (milestone_id, issue_id, agent, reviewer, runtime_evidence_id,
                 level1["runtime_id"], int(level1["game_generation"] or 0),
                 level1["run_id"], note, now))
            self.conn.execute(
                "UPDATE issues SET updated_utc=? WHERE id=?", (now, issue_id))
        self.event("coord.issue.human_accepted", agent, issue=issue_id,
                   milestone=milestone_id, reviewer=reviewer,
                   runtime_evidence=runtime_evidence_id,
                   run=level1["run_id"], generation=level1["game_generation"])
        if str(issue_row["workflow_stage"] or ""):
            self.issue_finding_add(
                agent, issue_id, "human_review", note,
                status="accepted", data={
                    "decision": "accepted", "reviewer": reviewer,
                    "runtime_evidence_id": runtime_evidence_id,
                    "run_id": level1["run_id"],
                    "game_generation": int(level1["game_generation"] or 0),
                    "gate": 2, "recorded_by": agent,
                })
        return dict(self.conn.execute(
            "SELECT * FROM issue_milestones WHERE milestone_id=?",
            (milestone_id,)).fetchone())

    def issue_review_queue(self, limit: int = 100) -> list[dict]:
        rows = []
        for issue in self.issue_list(limit=1000):
            if issue.get("state") in ("done", "cancelled", "closed"):
                continue
            level1 = self.conn.execute(
                "SELECT * FROM issue_milestones WHERE issue_id=? AND level='level1' "
                "ORDER BY created_utc DESC LIMIT 1", (issue["id"],)).fetchone()
            if level1 is None:
                continue
            accepted = self.conn.execute(
                "SELECT 1 FROM issue_milestones WHERE issue_id=? AND level='level2' "
                "AND runtime_evidence_id=? LIMIT 1",
                (issue["id"], level1["runtime_evidence_id"])).fetchone()
            if accepted is None:
                rows.append({
                    "issue_id": issue["id"], "title": issue["title"],
                    "owner": issue.get("owner", ""),
                    "level1_proven_utc": level1["created_utc"],
                    "runtime_evidence_id": level1["runtime_evidence_id"],
                    "game_generation": level1["game_generation"],
                    "run_id": level1["run_id"],
                    "reviewer_check": "Review the exact pinned runtime result",
                })
            if len(rows) >= max(1, int(limit)):
                break
        return rows

    def issue_trace(self, issue_id: str) -> dict:
        return {"issue": self.issue_show(issue_id),
                "evidence": self.evidence_list(issue_id)}

    # ── user context bus ────────────────────────────────────────────────
    def _context_row(self, context_id: str) -> sqlite3.Row:
        row = self.conn.execute(
            "SELECT * FROM user_context WHERE context_id=?",
            (context_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown user context {context_id!r}", 2)
        return row

    def _context_links(self, context_id: str) -> list[dict]:
        return [dict(row) for row in self.conn.execute(
            "SELECT l.*, i.title FROM user_context_links l "
            "LEFT JOIN issues i ON i.id=l.issue_id "
            "WHERE l.context_id=? ORDER BY l.id", (context_id,))]

    def _context_view(self, row: sqlite3.Row) -> dict:
        value = dict(row)
        try:
            value["tags"] = json.loads(value.get("tags") or "[]")
        except json.JSONDecodeError:
            value["tags"] = []
        value["links"] = self._context_links(str(row["context_id"]))
        return value

    def _context_latest_recurrence(self, context_id: str) -> dict:
        row = self.conn.execute(
            "SELECT fields, created_utc FROM events WHERE event=? "
            "AND fields LIKE ? ORDER BY seq DESC LIMIT 1",
            ("coord.user_context.recurrence_checked",
             f'%"context_id":"{context_id}"%')).fetchone()
        if row is None:
            return {}
        try:
            value = json.loads(row["fields"] or "{}")
        except (TypeError, json.JSONDecodeError):
            return {"status": "event_unreadable"}
        value["checked_utc"] = row["created_utc"]
        return value

    def user_context_add(self, agent: str, quote: str, *,
                         source: str = "user", session: str = "",
                         source_ref: str = "", priority: str = "normal",
                         tags: list[str] | None = None,
                         issue_id: str = "") -> dict:
        self.ensure_agent(agent, "user context relay")
        quote = str(quote or "").strip()
        if not quote:
            raise CoordError("user context quote is required", 2)
        digest = hashlib.sha256(quote.encode("utf-8")).hexdigest()
        # A quote hash identifies content, not a user-message occurrence. A
        # new source reference must be allowed to record the same words again.
        # Intake adapters provide stable source references for retry safety;
        # direct callers without one receive a unique, non-replayable ref.
        reference = str(source_ref or f"generated:{new_id('source')}")
        now = utc_now()
        existing = self.conn.execute(
            "SELECT * FROM user_context WHERE source_ref=? "
            "ORDER BY created_utc LIMIT 1", (reference,)).fetchone()
        created = False
        if existing is None:
            context_id = new_id("ctx")
            with self.conn:
                self.conn.execute(
                    "INSERT INTO user_context(context_id,quote,quote_hash,source,"
                    "source_agent,source_session,source_ref,priority,tags,status,"
                    "canonical_issue_id,created_utc,updated_utc) "
                    "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)",
                    (context_id, quote, digest, source, agent, session,
                     reference, priority, json.dumps(tags or []), "new", "",
                     now, now))
            existing = self._context_row(context_id)
            created = True
            self.event("coord.user_context.added", agent, context=context_id,
                       quote_hash=digest, source=source, priority=priority,
                       session=session, issue=issue_id, tags=tags or [])
            self._broadcast_user_context(agent, context_id, quote, priority)
            if priority == "high":
                self._queue_high_context_wake(agent, context_id, quote)
        context_id = str(existing["context_id"])
        if str(existing["quote_hash"] or "") != digest:
            raise CoordError(
                f"source reference {reference!r} was already used for a "
                "different user message", 2)
        if issue_id:
            current = str(existing["canonical_issue_id"] or "")
            if current and current != issue_id:
                raise CoordError(
                    f"user context {context_id} is already linked to {current}; "
                    "use context move to correct its route", 2)
            self.user_context_link(agent, context_id, issue_id,
                                   reason="created/linked by issue intake")
        result = self._context_view(self._context_row(context_id))
        result["created"] = created
        if created and source == "user":
            # This is a deterministic intake check, not an agent-memory
            # instruction. Persist the bounded result in the coordination
            # event stream so every adapter gets the same check and evidence.
            try:
                try:
                    from agent_context_recurrence import check_recurrence
                except ImportError:
                    from devscripts.agent_context_recurrence import check_recurrence

                prior = self.user_context_list(limit=501)
                prior = [item for item in prior
                         if item.get("context_id") != context_id][:500]
                recurrence = check_recurrence(result, prior)
                self.event(
                    "coord.user_context.recurrence_checked", agent,
                    context_id=context_id,
                    quote_hash=digest,
                    algorithm_version=recurrence["algorithm_version"],
                    status=recurrence["status"],
                    candidate_context_count=recurrence.get(
                        "candidate_context_count", 0),
                    prior_match_count=recurrence["prior_match_count"],
                    mention_count=recurrence["mention_count"],
                    matches=recurrence.get("matches", []),
                    review_candidates=recurrence.get(
                        "review_candidates", []),
                    issue_ids=recurrence.get("issue_ids", []),
                    session=session)
            except Exception as exc:
                recurrence = {
                    "algorithm_version": "lexical-v1",
                    "status": "failed",
                    "new_occurrence": True,
                    "prior_match_count": 0,
                    "mention_count": 1,
                    "matches": [],
                    "review_candidates": [],
                }
                self.event(
                    "coord.user_context.recurrence_checked", agent,
                    context_id=context_id, quote_hash=digest,
                    algorithm_version=recurrence["algorithm_version"],
                    status="failed", reason=str(exc)[:240],
                    prior_match_count=0, mention_count=1, session=session)
            result["recurrence_check"] = recurrence
        elif not created and source == "user":
            result["recurrence_check"] = {
                "algorithm_version": "lexical-v1", "status": "replay",
                "new_occurrence": False, "prior_match_count": 0,
                "mention_count": 0, "matches": [],
                "review_candidates": [],
            }
        if issue_id:
            result["issue_context_recurrence"] = (
                self.issue_user_context_recurrence(issue_id))
        return result

    def _queue_high_context_wake(self, source_agent: str, context_id: str,
                                 quote: str) -> None:
        if self.root.resolve() != (ROOT / ".dev" / "agent-coord").resolve():
            return
        paused, _reason = wake_state.is_paused()
        if paused or self._halted():
            return
        script = ROOT / "devscripts" / "agent-wake.py"
        if not script.is_file():
            return
        agents = [str(row["agent"]) for row in self.conn.execute(
            "SELECT agent FROM agents WHERE status='active' AND agent<>?",
            (source_agent,))]
        # One context wake, not a fan-out: every extra wake is a full agent
        # session competing with the build for CPU and RAM.
        for target in agents[:1]:
            prompt = (f"New high-priority user context {context_id}.\n\n"
                      f"{quote}\n\nRun `agent-coord context list --high "
                      f"--agent {target}` and review its linked issue. "
                      "Acknowledge it after routing or repairing ownership.")
            adapter = "opencode" if shutil.which("opencode") else "codex"
            command = [sys.executable, str(script), "add", "--agent", target,
                       "--when", "manual", "--adapter", adapter,
                       "--prompt", prompt]
            try:
                subprocess.run(command, cwd=ROOT, timeout=8,
                               capture_output=True, check=False,
                               **hidden_subprocess_kwargs())
            except (OSError, subprocess.SubprocessError):
                continue

    def _broadcast_user_context(self, agent: str, context_id: str, quote: str,
                                priority: str) -> None:
        msg_id = new_id("msg")
        thread_id = new_id("thread")
        with self.conn:
            self.conn.execute(
                "INSERT INTO messages(msg_id,thread,sender,recipient,kind,"
                "subject,body,paths,requires_response,due_utc,created_utc,"
                "reply_to) VALUES (?,?,?,?,?,?,?,?,?,?,?,?)",
                (msg_id, thread_id, agent, "all", "user-context",
                 f"user context {context_id}", quote, "[]", 0, "",
                 utc_now(), ""))
        self.event("coord.message.sent", agent, message=msg_id,
                   thread=thread_id, recipient="all", kind="user-context",
                   context=context_id, priority=priority, session=agent)

    def user_context_list(self, agent: str = "", *, limit: int = 20,
                          unread_only: bool = False,
                          high_priority_only: bool = False) -> list[dict]:
        clauses: list[str] = []
        args: list[object] = []
        if unread_only and agent:
            clauses.append(
                "context_id NOT IN (SELECT context_id FROM user_context_acks "
                "WHERE agent=?)")
            args.append(agent)
        if high_priority_only:
            clauses.append("priority='high'")
        where = (" WHERE " + " AND ".join(clauses)) if clauses else ""
        args.append(max(1, int(limit)))
        rows = self.conn.execute(
            "SELECT * FROM user_context" + where +
            " ORDER BY created_utc DESC LIMIT ?", args).fetchall()
        return [self._context_view(row) for row in rows]

    def user_context_ack(self, agent: str, context_id: str = "") -> dict:
        self.require_agent(agent)
        now = utc_now()
        if context_id:
            self._context_row(context_id)
            ids = [context_id]
        else:
            ids = [str(row["context_id"]) for row in self.conn.execute(
                "SELECT context_id FROM user_context WHERE context_id NOT IN "
                "(SELECT context_id FROM user_context_acks WHERE agent=?)",
                (agent,))]
        with self.conn:
            for item in ids:
                self.conn.execute(
                    "INSERT OR REPLACE INTO user_context_acks"
                    "(context_id,agent,read_utc) VALUES (?,?,?)",
                    (item, agent, now))
        return {"agent": agent, "acknowledged": len(ids), "contexts": ids}

    def user_context_link(self, agent: str, context_id: str, issue_id: str,
                          *, relation: str = "primary",
                          reason: str = "",
                          append_context: bool = True) -> dict:
        self.require_agent(agent)
        context = self._context_row(context_id)
        self._issue_row(issue_id)
        if relation not in ("primary", "related"):
            raise CoordError("context relation must be primary or related", 2)
        active = self.conn.execute(
            "SELECT 1 FROM user_context_links WHERE context_id=? AND issue_id=? "
            "AND relation=? AND active=1 LIMIT 1",
            (context_id, issue_id, relation)).fetchone()
        if active is not None:
            linked = self._context_view(self._context_row(context_id))
            if (append_context and
                    str(context["source"] or "") == "user"):
                self._append_user_context_to_issue(
                    agent, issue_id, context_id, str(context["quote"]),
                    str(context["source_ref"]))
            linked["issue_context_recurrence"] = (
                self.issue_user_context_recurrence(issue_id))
            return linked
        now = utc_now()
        with self.conn:
            if relation == "primary":
                self.conn.execute(
                    "UPDATE user_context_links SET active=0 "
                    "WHERE context_id=? AND relation='primary' AND active=1",
                    (context_id,))
            self.conn.execute(
                "INSERT INTO user_context_links(context_id,issue_id,relation,"
                "linked_by,reason,active,created_utc) VALUES (?,?,?,?,?,1,?)",
                (context_id, issue_id, relation, agent, reason, now))
            canonical = issue_id if relation == "primary" else str(
                context["canonical_issue_id"] or "")
            self.conn.execute(
                "UPDATE user_context SET status=?, canonical_issue_id=?, "
                "updated_utc=? WHERE context_id=?",
                ("linked", canonical, now, context_id))
        self.event("coord.user_context.linked", agent, context=context_id,
                   issue=issue_id, relation=relation, reason=reason)
        linked = self._context_view(self._context_row(context_id))
        if (append_context and
                str(context["source"] or "") == "user"):
            self._append_user_context_to_issue(
                agent, issue_id, context_id, str(context["quote"]),
                str(context["source_ref"]))
        linked["issue_context_recurrence"] = (
            self.issue_user_context_recurrence(issue_id))
        return linked

    def user_context_move(self, agent: str, context_id: str, issue_id: str,
                          reason: str) -> dict:
        self.require_agent(agent)
        if not str(reason or "").strip():
            raise CoordError("context move reason is required", 2)
        self._context_row(context_id)
        self._issue_row(issue_id)
        previous = self.conn.execute(
            "SELECT issue_id FROM user_context_links WHERE context_id=? "
            "AND relation='primary' AND active=1 ORDER BY id DESC LIMIT 1",
            (context_id,)).fetchone()
        from_issue = str(previous["issue_id"] if previous else "")
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "UPDATE user_context_links SET active=0 WHERE context_id=? "
                "AND relation='primary' AND active=1", (context_id,))
            self.conn.execute(
                "INSERT INTO user_context_links(context_id,issue_id,relation,"
                "linked_by,reason,active,created_utc) VALUES (?,?,?,?,?,1,?)",
                (context_id, issue_id, "primary", agent, reason, now))
            self.conn.execute(
                "INSERT INTO user_context_corrections(context_id,from_issue,"
                "to_issue,agent,reason,created_utc) VALUES (?,?,?,?,?,?)",
                (context_id, from_issue, issue_id, agent, reason, now))
            self.conn.execute(
                "UPDATE user_context SET status='linked',canonical_issue_id=?,"
                "updated_utc=? WHERE context_id=?",
                (issue_id, now, context_id))
        self.event("coord.user_context.moved", agent, context=context_id,
                   from_issue=from_issue, to_issue=issue_id, reason=reason)
        context = self._context_row(context_id)
        if str(context["source"] or "") == "user":
            self._append_user_context_to_issue(
                agent, issue_id, context_id, str(context["quote"]),
                str(context["source_ref"]))
        moved = self._context_view(self._context_row(context_id))
        moved["issue_context_recurrence"] = (
            self.issue_user_context_recurrence(issue_id))
        return moved

    def user_context_lint(self) -> dict:
        rows = [self._context_view(row) for row in self.conn.execute(
            "SELECT * FROM user_context ORDER BY created_utc")]
        unlinked = [row for row in rows
                    if not any(link["relation"] == "primary" and
                               link["active"] for link in row["links"])]
        multiple = []
        stale = []
        ambiguous = []
        for row in rows:
            primary = [link for link in row["links"]
                       if link["relation"] == "primary" and link["active"]]
            if len(primary) > 1:
                multiple.append(row)
            if row["canonical_issue_id"] and not any(
                    link["issue_id"] == row["canonical_issue_id"] and
                    link["active"] for link in row["links"]):
                stale.append(row)
            check = self._context_latest_recurrence(str(row["context_id"]))
            if (check.get("status") == "review"
                    or check.get("review_candidates")):
                ambiguous.append({
                    "context_id": row["context_id"],
                    "quote_excerpt": str(row.get("quote") or "")[:240],
                    "recurrence_check": check,
                })
        return {"unlinked": unlinked, "multiple_primary": multiple,
                "stale_canonical": stale, "ambiguous": ambiguous,
                "total": len(rows)}

    def user_context_for_issue(self, issue_id: str) -> list[dict]:
        rows = self.conn.execute(
            "SELECT DISTINCT c.* FROM user_context c JOIN user_context_links l "
            "ON l.context_id=c.context_id WHERE l.issue_id=? AND l.active=1 "
            "ORDER BY c.created_utc", (issue_id,)).fetchall()
        return [self._context_view(row) for row in rows]

    def issue_user_context_recurrence(self, issue_id: str) -> dict:
        """Return a bounded issue-level history for recurrence review.

        This count is not a semantic requirement count: broad issues can hold
        multiple requirements. Callers must inspect excerpts before reporting
        a specific requirement's mention count.
        """
        contexts = [context for context in self.user_context_for_issue(issue_id)
                    if str(context.get("source") or "") == "user"]
        recent = []
        for context in contexts[-10:]:
            quote = str(context.get("quote") or "")
            excerpt = quote if len(quote) <= 800 else quote[:797].rstrip() + "..."
            recent.append({
                "context_id": context.get("context_id"),
                "created_utc": context.get("created_utc"),
                "quote_excerpt": excerpt,
            })
        issue = self.conn.execute(
            "SELECT title FROM issues WHERE id=?", (issue_id,)).fetchone()
        return {
            "issue_id": issue_id,
            "issue_title": str(issue["title"]) if issue else "",
            "linked_user_message_count": len(contexts),
            "recent_context_ids": [
                context.get("context_id") for context in contexts[-10:]],
            "recent_user_context": recent,
            "count_scope": "all linked user messages on this issue; inspect "
                           "quote relevance before calling it a requirement count",
        }

    def next_work(self, agent: str, *, claim: bool = False) -> dict:
        self.require_agent(agent)
        priority = ("high", "normal", "low")
        rows = [dict(row) for row in self.conn.execute(
            "SELECT * FROM issues WHERE state NOT IN ('done','cancelled') "
            "AND (owner='' OR owner=?) ORDER BY updated_utc", (agent,))]
        rows.sort(key=lambda row: (
            priority.index(str(row.get("priority") or "normal"))
            if str(row.get("priority") or "normal") in priority else 1,
            0 if row.get("owner") == agent else 1,
            str(row.get("updated_utc") or "")))
        blocked = [row for row in rows
                   if row.get("state") in ("needs_clarification", "deferred")]
        actionable = [row for row in rows
                      if row.get("state") not in ("needs_clarification", "deferred")]
        if not actionable:
            return {"agent": agent, "issue": None,
                    "blocked": blocked, "next_step": ""}
        issue = actionable[0]
        readiness = self.issue_readiness(issue["id"])
        if claim and not issue.get("owner"):
            if not readiness.get("ready"):
                return {
                    "agent": agent,
                    "issue": issue,
                    "task": None,
                    "readiness": readiness,
                    "not_ready": True,
                    "next_step": (
                        "Issue is not agent-ready; fill missing fields or mark "
                        "needs_clarification: " +
                        ", ".join(readiness.get("missing") or [])),
                    "blocked": blocked,
                }
            self.issue_assign(agent, issue["id"], agent)
            issue["owner"] = agent
        tasks = [dict(row) for row in self.conn.execute(
            "SELECT t.* FROM issue_tasks it JOIN tasks t ON t.id=it.task_id "
            "WHERE it.issue_id=? AND t.state NOT IN ('done','cancelled') "
            "ORDER BY it.step_order, t.id", (issue["id"],))]
        task = tasks[0] if tasks else None
        next_step = ""
        if task:
            next_step = str(task.get("acceptance") or "")
            if not next_step:
                next_step = f"Advance task {task.get('id')}: {task.get('title') or ''}".strip()
        if not next_step:
            next_step = str(issue.get("summary") or issue.get("title") or "")
        return {
            "agent": agent,
            "issue": issue,
            "task": task,
            "readiness": readiness,
            "next_step": next_step,
            "blocked": blocked,
        }

    def waiting_work(self, agent: str) -> dict:
        """Return missing-context, missing-evidence, or stale-proof work.

        This is deliberately read-only: a waiting agent chooses whether to
        claim the work after reviewing it.
        """
        candidates: list[dict] = []
        priority_rank = {"high": 0, "normal": 1, "low": 2}
        for issue in self.issue_list(limit=500):
            if issue.get("state") in {"done", "cancelled",
                                      "needs_clarification", "deferred"}:
                continue
            readiness = self.issue_readiness(str(issue["id"]))
            rank = priority_rank.get(str(issue.get("priority") or "normal"), 1)
            if not readiness.get("ready"):
                missing = ", ".join(readiness.get("missing") or [])
                candidates.append({
                    "kind": "missing_context",
                    "rank": (0, rank, str(issue.get("updated_utc") or "")),
                    "issue": issue,
                    "task": None,
                    "next_step": f"Fill missing issue fields: {missing}",
                })
                continue
            tasks = [dict(row) for row in self.conn.execute(
                "SELECT t.* FROM issue_tasks it JOIN tasks t ON t.id=it.task_id "
                "WHERE it.issue_id=? AND t.state NOT IN ('done','cancelled') "
                "ORDER BY it.step_order, t.id", (issue["id"],))]
            for task in tasks:
                proof = self.conn.execute(
                    "SELECT result, reason, verified_utc FROM task_proofs "
                    "WHERE task_id=? ORDER BY id DESC LIMIT 1",
                    (task["id"],)).fetchone()
                result = str(proof["result"] or "") if proof else ""
                if result not in {"proven", "exempt"}:
                    stale = result == "stale"
                    candidates.append({
                        "kind": "stale_proof" if stale else "missing_evidence",
                        "rank": (1 if stale else 2, rank,
                                 str(issue.get("updated_utc") or "")),
                        "issue": issue,
                        "task": task,
                        "next_step": (
                            "Re-verify stale proof and append the new evidence."
                            if stale else
                            "Produce the missing proof/evidence or a reasoned "
                            "exemption; do not claim completion without it."),
                    })
                    break
        for row in self.conn.execute(
                "SELECT p.*, t.issue_id, t.title, t.owner, t.state AS task_state "
                "FROM task_proofs p JOIN tasks t ON t.id=p.task_id "
                "WHERE p.result='stale' AND t.state NOT IN ('done','cancelled') "
                "ORDER BY p.id DESC LIMIT 50"):
            item = dict(row)
            issue_id = str(item.get("issue_id") or "")
            if not issue_id or any(c["issue"].get("id") == issue_id
                                   for c in candidates):
                continue
            issue_row = self._issue_row(issue_id)
            candidates.append({
                "kind": "stale_proof",
                "rank": (1, priority_rank.get(
                    str(issue_row["priority"] or "normal"), 1),
                    str(issue_row["updated_utc"] or "")),
                "issue": dict(issue_row),
                "task": item,
                "next_step": "Re-verify stale task proof and append new evidence.",
            })
        if not candidates:
            return {"agent": agent, "mode": "waiting", "issue": None,
                    "task": None, "next_step": "",
                    "reason": "no missing-context or missing-evidence work"}
        chosen = min(candidates, key=lambda item: item["rank"])
        return {"agent": agent, "mode": "waiting",
                "work_kind": chosen["kind"],
                "issue": chosen["issue"], "task": chosen["task"],
                "next_step": chosen["next_step"],
                "reason": chosen["kind"]}

    def wake_check(self, agent: str) -> dict:
        high_context = self.user_context_list(
            agent, limit=1, unread_only=True, high_priority_only=True)
        work = self.next_work(agent)
        issue = work.get("issue")
        if high_context:
            return {
                "wake": True,
                "exit_code": 0,
                "agent": agent,
                "reason": "high-priority user context",
                "user_context": high_context[0],
                "issue": issue,
                "task": work.get("task"),
                "next_step": ("Read the new user context, acknowledge it, and "
                              "route or repair its issue ownership."),
                "blocked": work.get("blocked") or [],
            }
        if not issue:
            blocked = work.get("blocked") or []
            return {
                "wake": False,
                "exit_code": 2 if blocked else 10,
                "agent": agent,
                "reason": "blocked issues only" if blocked else "no actionable work",
                "blocked": blocked,
            }
        context = self.observe_issue(issue["id"], agent)
        return {
            "wake": True,
            "exit_code": 0,
            "agent": agent,
            "issue": issue,
            "task": work.get("task"),
            "next_step": work.get("next_step"),
            "blocked": work.get("blocked") or [],
            "context": context,
        }

    def observe_issue(self, issue_id: str, agent: str = "") -> dict:
        issue = self.issue_show(issue_id)
        evidence = self.evidence_list(issue_id)
        activity = [dict(row) for row in self.conn.execute(
            "SELECT * FROM activity WHERE issue_id=? ORDER BY agent",
            (issue_id,))]
        messages = [dict(row) for row in self.conn.execute(
            "SELECT msg_id,thread,sender,recipient,kind,subject,created_utc "
            "FROM messages ORDER BY id DESC LIMIT 15")]
        build = {}
        for path in (ROOT / "build" / "game" / "ready.json",
                     ROOT / "build" / "game" / "current.json"):
            try:
                value = json.loads(path.read_text(encoding="utf-8"))
                if isinstance(value, dict):
                    build[path.name] = value
            except (OSError, json.JSONDecodeError):
                continue
        runtimes = []
        runtime_root = ROOT / ".dev" / "agent-runtimes"
        if runtime_root.is_dir():
            for path in sorted(runtime_root.glob("*.json")):
                try:
                    value = json.loads(path.read_text(encoding="utf-8"))
                except (OSError, json.JSONDecodeError):
                    continue
                if not isinstance(value, dict):
                    continue
                if agent and value.get("agent") not in ("", agent):
                    continue
                runtimes.append(value)
            runtimes = runtimes[-10:]
        return {
            "issue": issue,
            "evidence": evidence,
            "activity": activity,
            "recent_messages": messages,
            "build": build,
            "runtimes": runtimes,
        }

    def issue_close(self, agent: str, issue_id: str, resolution: str,
                    evidence: str = "") -> dict:
        self.require_agent(agent)
        issue = self._issue_row(issue_id)
        proven = self.conn.execute(
            "SELECT * FROM issue_evidence WHERE issue_id=? AND result='proven' "
            "AND proof_kind IN ('integration','unit') ORDER BY id DESC LIMIT 1",
            (issue_id,)).fetchone()
        exempt = str(issue["proof_exempt_reason"] or "").strip()
        if proven is None and not exempt:
            raise CoordError(
                "issue close requires proven integration/unit evidence or an "
                "explicit issue proof exemption with a reason", 5)
        if str(issue["workflow_stage"] or "") and not exempt:
            gates = self._issue_gate_status(issue_id)
            if not gates.get("gate2_recorded"):
                raise CoordError(
                    "Gate 2 human acceptance must be recorded before closing a "
                    "workflow behavior issue; record it with "
                    "'issue milestone human-accept'", 5)
        with self.conn:
            self.conn.execute(
                "UPDATE issues SET state='done', resolution=?, deferred_reason='', "
                "deferred_until='', workflow_stage=CASE WHEN workflow_stage<>'' "
                "THEN 'closed' ELSE workflow_stage END, updated_utc=? WHERE id=?",
                (resolution, utc_now(), issue_id))
        if proven is None:
            proof_text = f"Proof exemption: {exempt}"
        else:
            proof_text = (f"Evidence: {evidence or proven['evidence_id']} "
                          f"({proven['proof_kind']}, {proven['result']})")
        return self._issue_append(
            agent, issue_id, "Resolution",
            f"{resolution}\n\n{proof_text}")

    def issue_exempt(self, agent: str, issue_id: str, reason: str,
                     paths=None) -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        reason = reason.strip()
        if not reason:
            raise CoordError("issue proof exemption requires a reason", 2)
        with self.conn:
            self.conn.execute(
                "UPDATE issues SET proof_exempt_reason=?, proof_exempt_paths=?, "
                "updated_utc=? WHERE id=?",
                (reason, json.dumps([str(item) for item in (paths or [])]),
                 utc_now(), issue_id))
        self.event("coord.issue-proof.exempt", agent, issue=issue_id,
                   reason=reason, session=agent)
        return self._issue_append(
            agent, issue_id, "Proof exemption",
            f"Reason: {reason}\n\nPaths: {', '.join(paths or []) or '(not specified)'}")

    def issue_occurrence(self, agent: str, issue_id: str, body: str,
                         evidence: object = None) -> dict:
        self.require_agent(agent)
        return self._issue_append(
            agent, issue_id, "Occurrence",
            f"{body}\n\nEvidence: {json.dumps(evidence or {}, sort_keys=True)}",
            occurrence=body, evidence=evidence or {})

    def issue_discussion(self, agent: str, issue_id: str, body: str, *,
                         message_id: str, subject: str, kind: str) -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        if not body.strip():
            raise CoordError("issue-linked message body is required", 2)
        return self._issue_append(
            agent, issue_id, "Agent discussion and suggestions",
            f"Message: `{message_id}` ({kind})\n\n"
            f"Subject: {subject or '(no subject)'}\n\n{body.strip()}")

    def issue_suggest(self, agent: str, issue_id: str, body: str) -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        if not body.strip():
            raise CoordError("issue suggestion is required", 2)
        return self._issue_append(agent, issue_id, "Agent suggestion", body.strip())

    def issue_quote(self, agent: str, issue_id: str, quote: str,
                    supports: str = "") -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        if not quote.strip():
            raise CoordError("quote is required", 2)
        with self.conn:
            self.conn.execute(
                "INSERT INTO issue_quotes(issue_id,agent,quote,supports,"
                "created_utc) VALUES (?,?,?,?,?)",
                (issue_id, agent, quote, supports, utc_now()))
        return self._issue_append(
            agent, issue_id, "User quote",
            f"Via {agent}; supports {supports or 'unspecified'}:\n\n> {quote}")

    def issue_review(self, agent: str, issue_id: str, verdict: str,
                     body: str = "") -> dict:
        self.require_agent(agent)
        row = self._issue_row(issue_id)
        reviewers = []
        try:
            reviewers = json.loads(row["reviewers"] or "[]")
        except (TypeError, json.JSONDecodeError):
            reviewers = []
        if agent not in reviewers:
            reviewers.append(agent)
        with self.conn:
            self.conn.execute(
                "INSERT INTO issue_reviews(issue_id,agent,verdict,body,created_utc) "
                "VALUES (?,?,?,?,?)", (issue_id, agent, verdict, body, utc_now()))
            self.conn.execute(
                "UPDATE issues SET state='in_review', reviewers=?, updated_utc=? "
                "WHERE id=?", (json.dumps(reviewers), utc_now(), issue_id))
        return self._issue_append(
            agent, issue_id, f"Review ({verdict})",
            f"Reviewer: {agent}\n\n{body or '(no body)'}")

    def issue_link_task(self, agent: str, issue_id: str, task_id: str,
                        step_order: int = 0) -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        task = self.conn.execute(
            "SELECT id FROM tasks WHERE id=?", (task_id,)).fetchone()
        if task is None:
            raise CoordError(f"unknown task {task_id!r}", 2)
        with self.conn:
            self.conn.execute(
                "INSERT OR REPLACE INTO issue_tasks(issue_id,task_id,step_order) "
                "VALUES (?,?,?)", (issue_id, task_id, int(step_order)))
            self.conn.execute(
                "UPDATE tasks SET issue_id=? WHERE id=?", (issue_id, task_id))
        return self._issue_append(agent, issue_id, "Task linked",
                                  f"Task: {task_id} (step {int(step_order)})")

    def issue_context(self, agent: str, issue_id: str, *,
                      reproduction: str | None = None,
                      expected_behavior: str | None = None,
                      acceptance: str | None = None,
                      paths: list[str] | None = None,
                      related_build: str | None = None,
                      related_run: str | None = None,
                      evidence: object | None = None,
                      dependencies: list[str] | None = None,
                      risk: str | None = None,
                      proof_expectation: str | None = None,
                      context_id: str | None = None) -> dict:
        self.require_agent(agent)
        self._issue_row(issue_id)
        text_fields = {
            "reproduction": reproduction,
            "expected_behavior": expected_behavior,
            "acceptance": acceptance,
            "risk": risk,
            "proof_expectation": proof_expectation,
        }
        bad_text = [name for name, value in text_fields.items()
                    if value is not None and has_control_chars(value)]
        if bad_text:
            raise CoordError(
                "issue context fields contain control characters: " +
                ", ".join(bad_text) +
                "; use 'issue repair' for legacy text", 2)
        updates: dict[str, object] = {}
        fields: dict[str, object] = {}
        if reproduction is not None:
            updates["reproduction"] = reproduction
            fields["reproduction"] = reproduction
        if expected_behavior is not None:
            updates["expected_behavior"] = expected_behavior
            fields["expected_behavior"] = expected_behavior
        if acceptance is not None:
            updates["acceptance"] = acceptance
            fields["acceptance"] = acceptance
        if paths is not None:
            updates["paths"] = json.dumps(paths)
            fields["paths"] = paths
        if related_build is not None:
            updates["related_build"] = related_build
            fields["related_build"] = related_build
        if related_run is not None:
            updates["related_run"] = related_run
            fields["related_run"] = related_run
        if evidence is not None:
            updates["evidence"] = json.dumps(evidence, sort_keys=True)
            fields["evidence"] = evidence
        if dependencies is not None:
            updates["dependencies"] = json.dumps(dependencies)
            fields["dependencies"] = dependencies
        if risk is not None:
            updates["risk"] = risk
            fields["risk"] = risk
        if proof_expectation is not None:
            updates["proof_expectation"] = proof_expectation
            fields["proof_expectation"] = proof_expectation
        if context_id is not None:
            self.user_context_link(agent, context_id, issue_id,
                                   reason="context attached by issue context")
            fields["context_id"] = context_id
        if not updates:
            return self.issue_show(issue_id)
        now = utc_now()
        with self.conn:
            assignments = ", ".join(f"{key}=?" for key in updates)
            self.conn.execute(
                f"UPDATE issues SET {assignments}, updated_utc=? WHERE id=?",
                [*updates.values(), now, issue_id])
        return self._issue_append(
            agent, issue_id, "Context",
            "\n".join(f"{key}: {value}" for key, value in fields.items()))

    def issue_lint(self, limit: int = 200) -> list[dict]:
        rows = self.conn.execute(
            "SELECT id,title,state,owner FROM issues "
            "ORDER BY updated_utc DESC LIMIT ?", (max(1, int(limit)),)).fetchall()
        result = []
        for row in rows:
            readiness = self.issue_readiness(str(row["id"]))
            if not readiness["ready"]:
                result.append({
                    "id": row["id"], "title": row["title"],
                    "state": row["state"], "owner": row["owner"],
                    "missing": readiness["missing"],
                })
        return result

    def _issue_missing_fields(self, row, quotes: int = 0) -> list[str]:
        """Single readiness contract for add, readiness, and brief."""
        data = dict(row)
        try:
            paths = json.loads(data.get("paths") or "[]")
        except json.JSONDecodeError:
            paths = []
        try:
            evidence = json.loads(data.get("evidence") or "{}")
        except json.JSONDecodeError:
            evidence = {}
        values = {
            "title": bool(str(data.get("title") or "").strip()),
            "human_quote": bool(str(data.get("human_quote") or "").strip()) or quotes > 0,
            "summary": bool(str(data.get("summary") or "").strip()),
            "reproduction": bool(str(data.get("reproduction") or "").strip()),
            "expected_behavior": bool(str(data.get("expected_behavior") or "").strip()),
            "acceptance": bool(str(data.get("acceptance") or "").strip()),
            "paths": bool(paths),
            "evidence": bool(evidence) or bool(data.get("related_build")) or
                        bool(data.get("related_run")),
            "proof_expectation": bool(str(data.get("proof_expectation") or "").strip()),
            "risk": bool(str(data.get("risk") or "").strip()),
        }
        for name in ISSUE_TEXT_FIELDS:
            if values.get(name) and has_control_chars(data.get(name)):
                values[name] = False
        return [name for name in ISSUE_REQUIRED_FIELDS if not values.get(name)]

    def issue_invalid_fields(self, row) -> list[str]:
        data = dict(row)
        return [name for name in ISSUE_TEXT_FIELDS
                if has_control_chars(data.get(name))]

    def issue_repair(self, agent: str, issue_id: str) -> dict:
        """Strip control characters from legacy issue text, append-only."""
        self.require_agent(agent)
        row = self._issue_row(issue_id)
        repaired = []
        updates: dict[str, str] = {}
        for name in ISSUE_TEXT_FIELDS:
            value = str(row[name] or "")
            cleaned = clean_control_chars(value)
            if cleaned != value:
                updates[name] = cleaned
                repaired.append(name)
        if not updates:
            return {"issue": issue_id, "repaired": [], "changed": False}
        with self.conn:
            assignments = ", ".join(f"{name}=?" for name in updates)
            self.conn.execute(
                f"UPDATE issues SET {assignments}, updated_utc=? WHERE id=?",
                [*updates.values(), utc_now(), issue_id])
        self._issue_append(
            agent, issue_id, "Repair",
            "Removed control characters from: " + ", ".join(repaired))
        return {"issue": issue_id, "repaired": repaired, "changed": True}

    def issue_metrics(self, limit: int = 200) -> dict:
        """First-attempt success, attempts per issue, reopen rate, time to green."""
        all_issues = [dict(row) for row in self.conn.execute(
            "SELECT id,title,state,created_utc,updated_utc FROM issues "
            "ORDER BY updated_utc DESC")]
        issues = all_issues[:max(1, int(limit))]
        seen = {issue["id"] for issue in issues}
        attempt_issue_ids = [str(row["issue_id"]) for row in self.conn.execute(
            "SELECT DISTINCT issue_id FROM issue_attempts")]
        extra_ids = [issue_id for issue_id in attempt_issue_ids
                     if issue_id not in seen]
        if extra_ids:
            placeholders = ",".join("?" for _ in extra_ids)
            issues.extend(dict(row) for row in self.conn.execute(
                "SELECT id,title,state,created_utc,updated_utc FROM issues "
                "WHERE id IN (" + placeholders + ") ORDER BY updated_utc DESC",
                extra_ids))
        attempts = [dict(row) for row in self.conn.execute(
            "SELECT * FROM issue_attempts ORDER BY id")]
        by_issue: dict[str, list[dict]] = {}
        for attempt in attempts:
            by_issue.setdefault(str(attempt["issue_id"]), []).append(attempt)
        reopened: set[str] = set()
        for row in self.conn.execute(
                "SELECT fields FROM events WHERE event='coord.issue.updated'"):
            try:
                fields = json.loads(row["fields"] or "{}")
            except json.JSONDecodeError:
                continue
            if fields.get("change") == "occurrence" and fields.get("issue"):
                reopened.add(str(fields["issue"]))
        reopened &= {issue["id"] for issue in all_issues}
        rows = []
        with_attempts = 0
        first_success = 0
        total_attempts = 0
        green_seconds: list[float] = []
        for issue in issues:
            items = by_issue.get(issue["id"], [])
            first = items[0] if items else None
            first_pass = next(
                (item for item in items if item.get("result") == "pass"), None)
            seconds = None
            if first_pass:
                created = parse_utc(issue["created_utc"])
                finished = parse_utc(first_pass["created_utc"])
                if created and finished:
                    seconds = round((finished - created).total_seconds(), 3)
                    green_seconds.append(seconds)
            if items:
                with_attempts += 1
                total_attempts += len(items)
                if first and first.get("result") == "pass":
                    first_success += 1
            rows.append({
                "issue": issue["id"],
                "title": issue["title"],
                "state": issue["state"],
                "attempts": len(items),
                "first_result": (first or {}).get("result") or "",
                "first_attempt_success": bool(
                    first and first.get("result") == "pass"),
                "reopened": issue["id"] in reopened,
                "time_to_green_seconds": seconds,
            })
        return {
            "issues": len(issues),
            "issues_total": len(all_issues),
            "issues_with_attempts": with_attempts,
            "first_attempt_success": first_success,
            "first_attempt_success_rate": (
                round(first_success / with_attempts, 4) if with_attempts else 0.0),
            "attempts_total": total_attempts,
            "attempts_per_issue": (
                round(total_attempts / with_attempts, 3) if with_attempts else 0.0),
            "reopened_issues": len(reopened),
            "reopen_rate": (
                round(len(reopened) / len(all_issues), 4)
                if all_issues else 0.0),
            "time_to_green_seconds_avg": (
                round(sum(green_seconds) / len(green_seconds), 3)
                if green_seconds else 0.0),
            "time_to_green_seconds_max": (
                max(green_seconds) if green_seconds else 0.0),
            "rows": rows,
        }

    def issue_readiness(self, issue_id: str) -> dict:
        row = self._issue_row(issue_id)
        quotes = self.conn.execute(
            "SELECT COUNT(*) FROM issue_quotes WHERE issue_id=?",
            (issue_id,)).fetchone()[0]
        tasks = self.conn.execute(
            "SELECT COUNT(*) FROM issue_tasks WHERE issue_id=?",
            (issue_id,)).fetchone()[0]
        missing = self._issue_missing_fields(row, int(quotes))
        invalid = self.issue_invalid_fields(row)
        stage = str(row["workflow_stage"] or "")
        missing_evidence: list[str] = []
        stale_evidence: list[dict] = []
        gate_missing: list[str] = []
        if stage:
            research = self.issue_research_status(issue_id)
            if not research["not_needed_reason"]:
                missing_evidence.extend(
                    f"research:{section}"
                    for section in research["missing_sections"])
                if not research["missing_sections"] and not research["complete"]:
                    missing_evidence.append("research_complete")
            for item in research["stale_evidence"]:
                stale_evidence.append(item)
                missing_evidence.append(
                    f"stale_source:{item.get('finding')}")
            for item in research["missing_evidence"]:
                stale_evidence.append(item)
                missing_evidence.append(
                    f"missing_source:{item.get('finding')}")
            for item in research["moved_evidence"]:
                stale_evidence.append(item)
                missing_evidence.append(
                    f"moved_source:{item.get('finding')}")
            if stage in ("gate1", "gate2"):
                gates = self._issue_gate_status(issue_id)
                if not gates["level1"]:
                    gate_missing.append("gate1_level1_evidence")
                if not gates["technical_review"].get("passed"):
                    gate_missing.append("gate1_technical_review")
                    gate_missing.extend(
                        "gate1_check:" + name
                        for name in gates["technical_review"].get(
                            "missing_checks", []))
                if stage == "gate2" and not gates["gate2_recorded"]:
                    gate_missing.append("gate2_human_review")
                missing_evidence.extend(gate_missing)
        ready = not missing and not invalid and not missing_evidence
        required_count = len(ISSUE_REQUIRED_FIELDS)
        return {
            "issue": issue_id,
            "ready": ready,
            "score": required_count - len(missing),
            "possible": required_count,
            "missing": missing,
            "invalid": invalid,
            "missing_evidence": missing_evidence,
            "stale_evidence": stale_evidence,
            "gate_missing": gate_missing,
            "workflow_stage": stage,
            "tasks": int(tasks),
            "state": row["state"],
        }

    _WAIT_PHASES = frozenset({"build_wait", "test_wait", "waiting", "blocked"})

    @staticmethod
    def _work_ms(start: str, end: str = "") -> int:
        try:
            finish = (datetime.datetime.fromisoformat(end.replace("Z", "+00:00"))
                      if end else datetime.datetime.now(datetime.timezone.utc))
            begin = datetime.datetime.fromisoformat(
                str(start).replace("Z", "+00:00"))
            return max(0, int((finish - begin).total_seconds() * 1000))
        except (TypeError, ValueError):
            return 0

    def work_start(self, agent: str, *, task_id: str = "", issue_id: str = "",
                   message_id: str = "", notes: str = "") -> dict:
        self.require_agent(agent)
        active = self._active_work_session(agent)
        if active is not None:
            with self.conn:
                self.conn.execute(
                    "UPDATE work_sessions SET "
                    "task_id=CASE WHEN ?<>'' THEN ? ELSE task_id END, "
                    "issue_id=CASE WHEN ?<>'' THEN ? ELSE issue_id END, "
                    "received_message_id=CASE WHEN ?<>'' THEN ? "
                    "ELSE received_message_id END, "
                    "notes=CASE WHEN ?<>'' THEN ? ELSE notes END "
                    "WHERE session_id=?",
                    (task_id, task_id, issue_id, issue_id, message_id,
                     message_id, notes, notes, active["session_id"]))
            return self.work_status(str(active["session_id"]))
        session_id = new_id("work")
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "INSERT INTO work_sessions(session_id,agent,task_id,issue_id,"
                "received_message_id,state,phase,started_utc,notes) "
                "VALUES (?,?,?,?,?,'active','received',?,?)",
                (session_id, agent, task_id, issue_id, message_id, now, notes))
            self.conn.execute(
                "INSERT INTO work_phases(session_id,name,started_utc,"
                "started_monotonic_ns,started_process_id,"
                "started_process_instance_id,clock_source,state,notes) "
                "VALUES (?,?,?,?,?,?,'perf_counter_ns','active',?)",
                (session_id, "received", now, time.monotonic_ns(), os.getpid(),
                 PROCESS_INSTANCE_ID, notes))
        self.activity_set(
            agent, task_id=task_id, issue_id=issue_id, phase="received",
            activity="work session started", next_step="planning")
        self.event("coord.work.started", agent, session=session_id,
                   task=task_id, issue=issue_id, message=message_id)
        return self.work_status(session_id)

    def _work_session_row(self, session_id: str) -> sqlite3.Row:
        row = self.conn.execute(
            "SELECT * FROM work_sessions WHERE session_id=?", (session_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown work session {session_id!r}", 2)
        return row

    def _active_work_session(self, agent: str) -> sqlite3.Row | None:
        return self.conn.execute(
            "SELECT * FROM work_sessions WHERE agent=? AND state='active' "
            "ORDER BY started_utc DESC LIMIT 1", (agent,)).fetchone()

    def _close_active_work_phase(self, session_id: str, now: str) -> None:
        phase = self.conn.execute(
            "SELECT * FROM work_phases WHERE session_id=? AND state='active' "
            "ORDER BY id DESC LIMIT 1", (session_id,)).fetchone()
        if phase is None:
            return
        same_process = (phase["started_process_instance_id"] ==
                        PROCESS_INSTANCE_ID)
        end_monotonic = time.monotonic_ns() if same_process else 0
        if same_process and int(phase["started_monotonic_ns"] or 0) > 0:
            elapsed = max(0, int((end_monotonic -
                                  int(phase["started_monotonic_ns"])) / 1_000_000))
        else:
            try:
                elapsed = max(0, int((datetime.datetime.fromisoformat(
                    now.replace("Z", "+00:00")) - datetime.datetime.fromisoformat(
                    str(phase["started_utc"]).replace("Z", "+00:00"))).total_seconds() * 1000))
            except ValueError:
                elapsed = 0
        self.conn.execute(
            "UPDATE work_phases SET ended_utc=?, elapsed_ms=?, "
            "ended_monotonic_ns=?,ended_process_id=?,"
            "ended_process_instance_id=?,state='done' WHERE id=?",
            (now, elapsed, end_monotonic, os.getpid(), PROCESS_INSTANCE_ID,
             phase["id"]))

    def work_phase(self, agent: str, session_id: str, name: str, *,
                   wait_reason: str = "", build_id: str = "",
                   run_id: str = "", notes: str = "") -> dict:
        self.require_agent(agent)
        row = self._work_session_row(session_id)
        if row["agent"] != agent:
            raise CoordError("work session belongs to another agent", 2)
        if row["state"] != "active":
            raise CoordError("work session is not active", 2)
        name = name.strip()
        if not name:
            raise CoordError("work phase name is required", 2)
        old_phase = str(row["phase"] or "")
        resume_phase = str(row["resume_phase"] or "")
        if name in self._WAIT_PHASES and old_phase not in self._WAIT_PHASES:
            resume_phase = old_phase
        elif name not in self._WAIT_PHASES:
            resume_phase = ""
        now = utc_now()
        with self.conn:
            self._close_active_work_phase(session_id, now)
            self.conn.execute(
                "INSERT INTO work_phases(session_id,name,started_utc,"
                "started_monotonic_ns,started_process_id,"
                "started_process_instance_id,clock_source,state,wait_reason,"
                "build_id,run_id,notes) "
                "VALUES (?,?,?,?,?,?,'perf_counter_ns','active',?,?,?,?)",
                (session_id, name, now, time.monotonic_ns(), os.getpid(),
                 PROCESS_INSTANCE_ID, wait_reason, build_id, run_id, notes))
            self.conn.execute(
                "UPDATE work_sessions SET phase=?, resume_phase=?, "
                "notes=CASE WHEN ?<>'' THEN ? ELSE notes END WHERE session_id=?",
                (name, resume_phase, notes, notes, session_id))
            issue_id = str(row["issue_id"] or "")
            if issue_id and name not in self._WAIT_PHASES and name not in (
                    "received", "done"):
                self.conn.execute(
                    "UPDATE issues SET first_intentional_work_utc="
                    "CASE WHEN first_intentional_work_utc='' THEN ? "
                    "ELSE first_intentional_work_utc END, updated_utc=? "
                    "WHERE id=?",
                    (now, now, issue_id))
        self.activity_set(
            agent, task_id=str(row["task_id"]), issue_id=str(row["issue_id"]),
            phase=name, activity=name, wait_reason=wait_reason,
            build_id=build_id, run_id=run_id,
            blocker=wait_reason, next_step=notes)
        self.event("coord.work.phase", agent, session=session_id, phase=name,
                   wait_reason=wait_reason, build=build_id, run=run_id)
        return self.work_status(session_id)

    def work_wait(self, agent: str, phase: str = "build_wait", *,
                  wait_reason: str = "", build_id: str = "",
                  run_id: str = "", notes: str = "",
                  auto_start: bool = True) -> dict:
        self.require_agent(agent)
        if phase not in self._WAIT_PHASES:
            raise CoordError(f"not a wait phase: {phase!r}", 2)
        session = self._active_work_session(agent)
        if session is None and auto_start:
            started = self.work_start(
                agent, message_id="auto:dev-loop",
                notes="automatic wait tracking")
            session = self._work_session_row(started["session_id"])
        if session is None:
            return {"agent": agent, "session_id": "", "phase": phase,
                    "state": "no-active-session"}
        if str(session["phase"]) == phase:
            return self.work_status(str(session["session_id"]))
        return self.work_phase(
            agent, str(session["session_id"]), phase,
            wait_reason=wait_reason, build_id=build_id, run_id=run_id,
            notes=notes or "automatic wait tracking")

    def work_resume(self, agent: str, *, notes: str = "") -> dict:
        self.require_agent(agent)
        session = self._active_work_session(agent)
        if session is None:
            return {"agent": agent, "session_id": "", "state": "no-active-session"}
        phase = str(session["phase"] or "")
        if phase not in self._WAIT_PHASES:
            return self.work_status(str(session["session_id"]))
        target = str(session["resume_phase"] or "editing")
        return self.work_phase(
            agent, str(session["session_id"]), target,
            notes=notes or f"automatic resume after {phase}")

    def work_end(self, agent: str, session_id: str, *, state: str = "done",
                 notes: str = "") -> dict:
        self.require_agent(agent)
        row = self._work_session_row(session_id)
        if row["agent"] != agent:
            raise CoordError("work session belongs to another agent", 2)
        was_active = not bool(row["ended_utc"])
        now = utc_now()
        with self.conn:
            self._close_active_work_phase(session_id, now)
            try:
                elapsed = max(0, int((datetime.datetime.fromisoformat(
                    now.replace("Z", "+00:00")) - datetime.datetime.fromisoformat(
                    str(row["started_utc"]).replace("Z", "+00:00"))).total_seconds() * 1000))
            except ValueError:
                elapsed = 0
            self.conn.execute(
                "UPDATE work_sessions SET state=?, phase='done', ended_utc=?, "
                "elapsed_ms=?, notes=CASE WHEN ?<>'' THEN ? ELSE notes END "
                "WHERE session_id=?",
                (state, now, elapsed, notes, notes, session_id))
        self.activity_set(
            agent, task_id=str(row["task_id"]), issue_id=str(row["issue_id"]),
            phase="done", activity="work session ended", next_step=notes)
        self.event("coord.work.ended", agent, session=session_id, state=state,
                   elapsed_ms=elapsed)
        result = self.work_status(session_id)
        if was_active:
            result["run_cleanup"] = self._release_session_runs(agent, session_id)
            result["scheduled_issue_review"] = self._issue_review_scheduler_tick(
                agent, trigger="work_end")
        return result

    def _release_session_runs(self, agent: str, session_id: str) -> list[dict]:
        """R-AGENT-RUN-RELEASE-01: release only runs bound to this work session."""
        if self.root != (ROOT / ".dev" / "agent-coord").resolve():
            return []
        from devscripts.dev_loop.parallel_test_runs import session_run_ids

        results = []
        for run_id in session_run_ids(agent, session_id):
            try:
                completed = subprocess.run(
                    [sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
                     "--stop-test-run", run_id, "--stop-test-run-session", session_id,
                     "--json"], cwd=ROOT, capture_output=True, text=True,
                    timeout=120, **hidden_subprocess_kwargs())
                try:
                    detail = json.loads(completed.stdout)
                except json.JSONDecodeError:
                    detail = {"error": (completed.stderr or completed.stdout)[-1000:]}
                results.append({"run_id": run_id, "exit_code": completed.returncode,
                                "detail": detail})
            except (OSError, subprocess.TimeoutExpired) as error:
                results.append({"run_id": run_id, "error": str(error)})
        if results:
            self.event("coord.work.run_cleanup", agent, session=session_id,
                       results=results)
        return results

    def work_status(self, session_id: str) -> dict:
        row = dict(self._work_session_row(session_id))
        phases = [dict(item) for item in self.conn.execute(
            "SELECT * FROM work_phases WHERE session_id=? ORDER BY id",
            (session_id,))]
        if row["state"] == "active":
            row["elapsed_ms"] = self._work_ms(str(row["started_utc"]))
            for phase in phases:
                if phase["state"] == "active":
                    phase["elapsed_ms"] = self._work_ms(
                        str(phase["started_utc"]))
        row["phases"] = phases
        return row

    def work_list(self, agent: str = "", *, active_only: bool = False) -> list[dict]:
        clauses = []
        args: list[object] = []
        if agent:
            clauses.append("agent=?")
            args.append(agent)
        if active_only:
            clauses.append("state='active'")
        where = (" WHERE " + " AND ".join(clauses)) if clauses else ""
        rows = []
        for item in self.conn.execute(
                "SELECT * FROM work_sessions" + where +
                " ORDER BY started_utc DESC", args):
            rows.append(self.work_status(str(item["session_id"])))
        return rows

    def work_summary(self, agent: str = "", issue_id: str = "") -> dict:
        clauses = []
        args: list[object] = []
        if agent:
            clauses.append("agent=?")
            args.append(agent)
        if issue_id:
            clauses.append("issue_id=?")
            args.append(issue_id)
        where = (" WHERE " + " AND ".join(clauses)) if clauses else ""
        sessions = [dict(row) for row in self.conn.execute(
            "SELECT * FROM work_sessions" + where, args)]
        for session in sessions:
            session["elapsed_ms"] = self._work_ms(
                str(session["started_utc"]), str(session["ended_utc"] or ""))
        session_ids = [str(row["session_id"]) for row in sessions]
        phase_totals: dict[str, int] = {}
        if session_ids:
            placeholders = ",".join("?" for _ in session_ids)
            for row in self.conn.execute(
                    f"SELECT * FROM work_phases WHERE session_id IN "
                    f"({placeholders})", session_ids):
                name = str(row["name"])
                milliseconds = (int(row["elapsed_ms"] or 0)
                                if row["state"] != "active"
                                else self._work_ms(str(row["started_utc"])))
                phase_totals[name] = phase_totals.get(name, 0) + milliseconds
        return {
            "sessions": len(sessions),
            "active": sum(1 for row in sessions if row["state"] == "active"),
            "total_ms": sum(int(row["elapsed_ms"] or 0) for row in sessions),
            "phases_ms": phase_totals,
            "sessions_detail": sessions,
        }

    def activity_set(self, agent: str, *, task_id: str = "", issue_id: str = "",
                     phase: str = "", activity: str = "",
                     paths: list[str] | None = None, build_id: str = "",
                     game_generation: int = 0, run_id: str = "",
                     blocker: str = "", next_step: str = "",
                     wait_reason: str = "") -> dict:
        self.require_agent(agent)
        payload = json.dumps(paths or [])
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "INSERT INTO activity(agent,task_id,issue_id,phase,activity,paths,"
                "build_id,game_generation,run_id,blocker,next_step,wait_reason,"
                "updated_utc) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?) "
                "ON CONFLICT(agent) DO UPDATE SET task_id=excluded.task_id, "
                "issue_id=excluded.issue_id, phase=excluded.phase, "
                "activity=excluded.activity, paths=excluded.paths, "
                "build_id=excluded.build_id, game_generation=excluded.game_generation, "
                "run_id=excluded.run_id, blocker=excluded.blocker, "
                "next_step=excluded.next_step, wait_reason=excluded.wait_reason, "
                "updated_utc=excluded.updated_utc",
                (agent, task_id, issue_id, phase, activity, payload, build_id,
                 int(game_generation or 0), run_id, blocker, next_step,
                 wait_reason, now))
        self.event("coord.activity.set", agent, phase=phase, task=task_id,
                   issue=issue_id, build=build_id, game_generation=game_generation,
                   run=run_id, wait_reason=wait_reason, session=agent)
        return self.board(agent=agent)

    def build_request(self, agent: str, *, kind: str = "integration",
                      issue_id: str = "", base_generation: int = 0,
                      paths=None, overlay_paths=None,
                      priority: str = "normal", cohort: str = "",
                      why: str = "", expected_seconds: int = 0,
                      snapshot_fingerprint: str = "",
                      snapshot_source: str = "",
                      allow_redundant: bool = False) -> dict:
        self.require_agent(agent)
        if kind not in ("integration", "preview"):
            raise CoordError("build kind must be integration or preview", 2)
        fingerprint = str(snapshot_fingerprint or "").strip()
        source = str(snapshot_source or "").strip()
        if not fingerprint and self.repo_root is not None:
            try:
                from devscripts.dev_loop.source_snapshot import (
                    source_snapshot_fingerprint,
                )
                info = source_snapshot_fingerprint(self.repo_root)
                fingerprint = str(info.get("fingerprint") or "").strip()
                source = str(info.get("source") or "")
            except Exception as error:  # noqa: BLE001 - snapshot telemetry only
                source = f"error:{type(error).__name__}"
        elif fingerprint and not source:
            source = "caller"
        requested_id = new_id("build-request")
        now = utc_now()
        # R-DEVLOOP-BUILD-DEDUPE-01: serialize duplicate lookup + insert so two
        # concurrent requesters cannot create two in-flight builds for one tree.
        self.conn.commit()
        try:
            self.conn.execute("BEGIN IMMEDIATE")
            if fingerprint:
                existing = self.conn.execute(
                    "SELECT request_id,agent,kind,status,generation "
                    "FROM build_requests WHERE snapshot_fingerprint=? "
                    "AND status IN ('proposed','approved','queued','building') "
                    "ORDER BY id LIMIT 1", (fingerprint,)).fetchone()
                if existing is not None:
                    self.conn.commit()
                    self.event(
                        "coord.build.duplicate", agent,
                        request=requested_id,
                        existing_request_id=str(existing["request_id"]),
                        snapshot_fingerprint=fingerprint,
                        reason="same_snapshot_in_flight", session=agent)
                    return {
                        "request": str(existing["request_id"]),
                        "agent": str(existing["agent"]),
                        "kind": str(existing["kind"]),
                        "status": str(existing["status"]),
                        "duplicate": True,
                        "coalesced": True,
                        "reason": "same_snapshot_in_flight",
                        "existing_request_id": str(existing["request_id"]),
                        "snapshot_fingerprint": fingerprint,
                    }
                published_generation = 0
                published_row = self.conn.execute(
                    "SELECT generation FROM build_requests "
                    "WHERE snapshot_fingerprint=? AND status='published' "
                    "AND generation>0 ORDER BY id DESC LIMIT 1",
                    (fingerprint,)).fetchone()
                if published_row is not None:
                    published_generation = int(published_row["generation"] or 0)
                if self.repo_root is not None and not published_generation:
                    try:
                        current = json.loads(
                            (self.repo_root / "build" / "game" /
                             "current.json").read_text(encoding="utf-8"))
                        if (isinstance(current, dict)
                                and str(current.get("revision") or "") == fingerprint
                                and int(current.get("generation") or 0) > 0):
                            published_generation = int(current.get("generation") or 0)
                    except (OSError, ValueError, json.JSONDecodeError, TypeError):
                        pass
                if published_generation and not allow_redundant:
                    self.conn.commit()
                    self.event(
                        "coord.build.duplicate", agent,
                        request=requested_id,
                        existing_generation=published_generation,
                        snapshot_fingerprint=fingerprint,
                        reason="snapshot_already_published", session=agent)
                    return {
                        "request": "",
                        "agent": agent,
                        "kind": kind,
                        "status": "rejected",
                        "duplicate": True,
                        "rejected": True,
                        "reason": "snapshot_already_published",
                        "existing_generation": published_generation,
                        "snapshot_fingerprint": fingerprint,
                    }
            self.conn.execute(
                "INSERT INTO build_requests(request_id,agent,cohort,issue_id,kind,"
                "base_generation,paths,overlay_paths,priority,why,expected_seconds,"
                "snapshot_fingerprint,snapshot_source,created_utc,updated_utc) "
                "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                (requested_id, agent, cohort, issue_id, kind, int(base_generation),
                 json.dumps([str(item) for item in (paths or [])]),
                 json.dumps([str(item) for item in (overlay_paths or [])]),
                 priority, " ".join(str(why or "").split())[:240],
                 max(0, int(expected_seconds or 0)), fingerprint, source, now, now))
            self.conn.commit()
        except Exception:
            try:
                self.conn.rollback()
            except sqlite3.Error:
                pass
            raise
        request_id = requested_id
        self.event("coord.build.requested", agent, request=request_id,
                   kind=kind, issue=issue_id, base_generation=base_generation,
                   priority=priority, why=why, expected_seconds=expected_seconds,
                   snapshot_fingerprint=fingerprint,
                   allow_redundant=bool(allow_redundant), session=agent)
        self.issue_attempt_hook(
            agent, issue_id, source="build", ref=f"{request_id}:requested",
            hypothesis=why or f"{kind} build requested",
            build_id=request_id, game_generation=int(base_generation or 0),
            result="unknown", files=[str(item) for item in (paths or [])],
            next_step="wait for build approval and publish")
        return {"request": request_id, "agent": agent, "kind": kind,
                "status": "proposed",
                "snapshot_fingerprint": fingerprint}

    def build_owner(self, agent: str = "") -> dict:
        if agent:
            with self.conn:
                self.conn.execute(
                    "INSERT INTO build_owner(id,agent,updated_utc) VALUES (1,?,?) "
                    "ON CONFLICT(id) DO UPDATE SET agent=excluded.agent, "
                    "updated_utc=excluded.updated_utc", (agent, utc_now()))
            self.event("coord.build.owner", agent, owner=agent, session=agent)
        row = self.conn.execute("SELECT * FROM build_owner WHERE id=1").fetchone()
        return dict(row) if row else {"agent": ""}

    def build_list(self, *, status: str = "") -> list[dict]:
        if status:
            rows = self.conn.execute(
                "SELECT * FROM build_requests WHERE status=? ORDER BY id",
                (status,))
        else:
            rows = self.conn.execute(
                "SELECT * FROM build_requests ORDER BY id DESC LIMIT 100")
        return [dict(row) for row in rows]

    def build_request_lifecycle(self, request_ids: list[str]) -> list[dict]:
        """Return request approval and dev-loop queue UTCs for an attempt."""
        ids = list(dict.fromkeys(str(item) for item in request_ids if item))
        if not ids:
            return []
        placeholders = ",".join("?" for _ in ids)
        requests = {
            str(row["request_id"]): dict(row)
            for row in self.conn.execute(
                "SELECT request_id,created_utc,status,kind,build_attempt_id "
                "FROM build_requests "
                f"WHERE request_id IN ({placeholders})", ids)
        }
        lifecycle: dict[str, dict] = {request_id: {} for request_id in ids}
        for row in self.conn.execute(
                "SELECT event,fields,created_utc FROM events "
                "WHERE event IN ('coord.build.approved','coord.build.updated') "
                "AND (" + " OR ".join("fields LIKE ?" for _ in ids) + ") "
                "ORDER BY seq", [f"%{request_id}%" for request_id in ids]):
            try:
                fields = json.loads(row["fields"] or "{}")
            except (TypeError, ValueError):
                continue
            request_id = str(fields.get("request") or "")
            if request_id not in lifecycle:
                continue
            values = lifecycle[request_id]
            if row["event"] == "coord.build.approved":
                values.setdefault("approved_utc", row["created_utc"])
                values.setdefault("approval_actor", fields.get("actor", ""))
                values.setdefault("approval_role", fields.get("role", ""))
                values.setdefault("approval_reason", fields.get("reason", ""))
            elif fields.get("status") in ("queued", "building"):
                key = ("queued_utc" if fields["status"] == "queued"
                       else "building_utc")
                values.setdefault(key, row["created_utc"])

        # Older coordination databases may retain approval rows but lack the
        # corresponding event row. Preserve that boundary without treating asks
        # or objections as approvals.
        missing_approval_ids = [request_id for request_id in ids
                                if not lifecycle[request_id].get("approved_utc")]
        if missing_approval_ids:
            approval_placeholders = ",".join("?" for _ in missing_approval_ids)
            for row in self.conn.execute(
                    "SELECT request_id,actor,role,reason,created_utc "
                    "FROM build_approvals "
                    f"WHERE request_id IN ({approval_placeholders}) "
                    "AND role IN ('auto','build-owner','human','peer') "
                    "ORDER BY id", missing_approval_ids):
                values = lifecycle[str(row["request_id"])]
                values.setdefault("approved_utc", row["created_utc"])
                values.setdefault("approval_actor", row["actor"])
                values.setdefault("approval_role", row["role"])
                values.setdefault("approval_reason", row["reason"])
        result = []
        for request_id in ids:
            request = requests.get(request_id, {})
            values = lifecycle[request_id]
            result.append({
                "request_id": request_id,
                "build_attempt_id": str(request.get("build_attempt_id") or ""),
                "requested_utc": request.get("created_utc"),
                "approved_utc": values.get("approved_utc"),
                "queued_utc": values.get("queued_utc"),
                "building_utc": values.get("building_utc"),
                "approval_actor": values.get("approval_actor", ""),
                "approval_role": values.get("approval_role", ""),
                "approval_reason": values.get("approval_reason", ""),
                "approval_status": (
                    "measured" if values.get("approved_utc") else "unknown"),
                "source": "coordination_db" if request else "unavailable",
            })
        return result

    def build_update(self, agent: str, request_id: str, status: str,
                     *, generation: int = 0, dll_path: str = "",
                     dll_sha256: str = "", wait_reason: str = "",
                     build_attempt_id: str = "") -> dict:
        self.require_agent(agent)
        if status not in ("approved", "queued", "building", "published",
                          "failed", "rejected", "superseded", "excluded"):
            raise CoordError("invalid build status", 2)
        attempt_id = str(build_attempt_id or "")
        with self.conn:
            self.conn.execute(
                "UPDATE build_requests SET status=?, generation=COALESCE(NULLIF(?,0),"
                "generation), dll_path=CASE WHEN ?<>'' THEN ? ELSE dll_path END, "
                "dll_sha256=CASE WHEN ?<>'' THEN ? ELSE dll_sha256 END, "
                "build_attempt_id=CASE WHEN ?<>'' THEN ? ELSE build_attempt_id END, "
                "wait_reason=?, updated_utc=? WHERE request_id=?",
                (status, int(generation), dll_path, dll_path, dll_sha256,
                 dll_sha256, attempt_id, attempt_id, wait_reason, utc_now(),
                 request_id))
        self.event("coord.build.updated", agent, request=request_id,
                   status=status, generation=generation, wait_reason=wait_reason,
                   build_attempt_id=attempt_id, session=agent)
        if status in ("published", "failed", "rejected", "superseded",
                      "excluded"):
            self.event("coord.build.finished", agent, request=request_id,
                       status=status, generation=generation,
                       wait_reason=wait_reason, build_attempt_id=attempt_id,
                       session=agent)
        row = self.conn.execute(
            "SELECT issue_id, generation FROM build_requests WHERE request_id=?",
            (request_id,)).fetchone()
        if row is not None and row["issue_id"] and status in (
                "building", "published", "failed", "rejected", "superseded",
                "excluded"):
            result = {"published": "pass", "failed": "fail",
                      "rejected": "fail", "superseded": "blocked",
                      "excluded": "blocked", "building": "unknown"}.get(
                          status, "unknown")
            self.issue_attempt_hook(
                agent, str(row["issue_id"]), source="build",
                ref=f"{request_id}:{status}",
                hypothesis=f"build {request_id} reached {status}",
                result=result, build_id=request_id,
                game_generation=int(row["generation"] or generation or 0),
                first_error=wait_reason if status == "failed" else "",
                evidence_path=dll_path,
                next_step=("run the pinned runtime proof" if status == "published"
                           else "read the build postmortem and fix the first cause"))
        return {"request": request_id, "status": status}

    def build_wait(self, agent: str, request_id: str, reason: str,
                   seconds: float = 0) -> dict:
        self.require_agent(agent)
        with self.conn:
            self.conn.execute(
                "UPDATE build_requests SET wait_reason=?, updated_utc=? "
                "WHERE request_id=?", (reason, utc_now(), request_id))
        self.event("coord.build.wait", agent, request=request_id,
                   reason=reason, seconds=seconds, session=agent)
        return {"request": request_id, "wait_reason": reason,
                "seconds": seconds}

    # ── build auto-approval policy ───────────────────────────────────────
    def _build_request_row(self, request_id: str) -> sqlite3.Row:
        row = self.conn.execute(
            "SELECT * FROM build_requests WHERE request_id=?", (request_id,)
        ).fetchone()
        if row is None:
            raise CoordError(f"unknown build request {request_id!r}", 2)
        return row

    def _build_halt(self) -> dict:
        row = self.conn.execute("SELECT * FROM halt WHERE id=1").fetchone()
        return dict(row) if row else {"active": 0}

    def _build_active_request(self, request_id: str) -> dict | None:
        row = self.conn.execute(
            "SELECT request_id,agent,status,priority,created_utc,updated_utc,"
            "snapshot_fingerprint,build_attempt_id "
            "FROM build_requests "
            "WHERE status IN ('approved','queued','building') AND request_id<>? "
            "ORDER BY id DESC LIMIT 1", (request_id,)).fetchone()
        return dict(row) if row else None

    def _build_peers(self, requester: str, ttl_minutes: float) -> list[dict]:
        now = datetime.datetime.now(datetime.timezone.utc)
        peers: list[dict] = []
        rows = self.conn.execute(
            "SELECT * FROM agents WHERE status='active' AND agent<>? ORDER BY agent",
            (requester,)).fetchall()
        for row in rows:
            age = age_minutes(row["last_seen_utc"], now)
            if age > ttl_minutes:
                continue
            activity = self.conn.execute(
                "SELECT * FROM activity WHERE agent=?", (row["agent"],)).fetchone()
            phase = str(activity["phase"]) if activity else ""
            activity_age = age_minutes(activity["updated_utc"], now) if activity else 1.0e9
            leases: list[dict] = []
            for lease in self.conn.execute(
                    "SELECT lease_id,path,region,expires_utc FROM leases "
                    "WHERE holder=? AND state='active'", (row["agent"],)):
                if until_minutes(lease["expires_utc"], now) > 0:
                    leases.append(dict(lease))
            runtime = self.conn.execute(
                "SELECT runtime_id,state,updated_utc FROM runtime_registry "
                "WHERE agent=? AND state IN ('online','starting','running') "
                "ORDER BY updated_utc DESC LIMIT 1", (row["agent"],)).fetchone()
            runtime_live = bool(runtime) and age_minutes(
                runtime["updated_utc"], now) <= ttl_minutes
            working = bool(leases) or runtime_live or phase in {
                "building", "build", "editing", "edit", "implementing",
                "testing", "test", "debugging", "running", "review"}
            peers.append({
                "agent": str(row["agent"]),
                "phase": phase,
                "heartbeat_age_minutes": round(age, 2),
                "activity_age_minutes": (round(activity_age, 2)
                                         if activity_age < 1.0e9 else None),
                "leases": leases,
                "runtime": dict(runtime) if runtime else None,
                "working": working,
            })
        return peers

    def _build_resource_state(self, max_cpu: float,
                              min_ram_mb: float) -> dict:
        try:
            import psutil  # optional local dependency
        except Exception:
            return {"available": False, "reason": "psutil_unavailable"}
        try:
            cpu = float(psutil.cpu_percent(interval=0.2))
            memory = psutil.virtual_memory()
            available_mb = round(memory.available / (1024 * 1024), 1)
        except Exception as error:  # noqa: BLE001 - report, never crash a build gate
            return {"available": False, "reason": f"sample_failed: {error}"}
        return {
            "available": True,
            "cpu_percent": round(cpu, 2),
            "available_ram_mb": available_mb,
            "max_cpu_percent": max_cpu,
            "min_available_ram_mb": min_ram_mb,
            "over_limit": cpu > max_cpu or available_mb < min_ram_mb,
        }

    def build_policy(self, agent: str, request_id: str, *,
                     ttl_minutes: float = 5.0, max_cpu: float = 90.0,
                     min_ram_mb: float = 1024.0, simulate: str = "",
                     stale_minutes: float = 30.0,
                     reap_stale: bool = False) -> dict:
        """Decide whether a request may build without waiting for a human.

        Decision values: approve, ask, wait, reject, none.
        Reasons: halt, build_in_progress, resource_pressure, path_lease,
        peer_active, peers_idle, no_peers, already_decided.
        """
        row = self._build_request_row(request_id)
        requester = str(row["agent"])
        request_paths: list[str] = []
        for key in ("paths", "overlay_paths"):
            try:
                request_paths.extend(json.loads(row[key] or "[]"))
            except (TypeError, json.JSONDecodeError):
                pass

        halt = self._build_halt()
        peers = self._build_peers(requester, ttl_minutes)
        active = self._build_active_request(request_id)
        resource = self._build_resource_state(max_cpu, min_ram_mb)
        conflicts: list[dict] = []
        for peer in peers:
            for lease in peer.get("leases", []):
                if any(paths_overlap(str(lease.get("path", "")), path)
                       for path in request_paths):
                    conflicts.append({
                        "agent": peer["agent"],
                        "path": str(lease.get("path", "")),
                        "expires_utc": str(lease.get("expires_utc", "")),
                    })

        if simulate in {"no_peers", "peers_idle", "peer_active", "path_lease",
                        "pressure", "build_idle"}:
            active = None
        elif simulate == "build_in_progress":
            active = {"request_id": "simulated-build", "agent": "simulated-peer",
                      "status": "building"}
        if simulate == "no_peers":
            peers = []
            conflicts = []
        elif simulate == "peers_idle":
            for peer in peers:
                peer["working"] = False
                peer["leases"] = []
            if not peers:
                peers.append({"agent": "simulated-peer", "phase": "waiting",
                              "working": False, "heartbeat_age_minutes": 0.5,
                              "activity_age_minutes": 0.5, "leases": [],
                              "runtime": None})
            conflicts = []
        elif simulate == "peer_active" and not any(p.get("working") for p in peers):
            peers.append({
                "agent": "simulated-peer", "phase": "editing", "working": True,
                "heartbeat_age_minutes": 0.5, "activity_age_minutes": 0.5,
                "leases": [], "runtime": None,
            })
        elif simulate == "path_lease" and not conflicts:
            conflicts.append({
                "agent": "simulated-peer",
                "path": request_paths[0] if request_paths else "src/simulated.cpp",
                "expires_utc": utc_after(5),
            })
            if not peers:
                peers.append({"agent": "simulated-peer", "phase": "editing",
                              "working": True, "heartbeat_age_minutes": 0.5,
                              "activity_age_minutes": 0.5, "leases": [],
                              "runtime": None})
        elif simulate == "pressure":
            resource = {
                "available": True,
                "cpu_percent": max_cpu + 1,
                "available_ram_mb": max(min_ram_mb - 1, 0),
                "max_cpu_percent": max_cpu,
                "min_available_ram_mb": min_ram_mb,
                "over_limit": True,
            }

        reaped: dict | None = None
        if active and reap_stale:
            age = age_minutes(str(active.get("updated_utc", "")))
            if age > stale_minutes and str(active.get("status") or "") != "building":
                # Approved/queued requests with no attempt update can be reaped.
                # A building request is owned by the root dev-loop: only that
                # owner may classify its attempt terminal, using verified
                # attempt/worker evidence. Never silently supersede it here.
                self.build_update(
                    agent, str(active["request_id"]), "superseded",
                    wait_reason="stale_no_update")
                self.event("coord.build.superseded", agent,
                           request=str(active["request_id"]),
                           reason="stale_no_update",
                           age_minutes=round(age, 1), session=agent)
                reaped = {"request": str(active["request_id"]),
                          "age_minutes": round(age, 1)}
                active = self._build_active_request(request_id)
            elif age > stale_minutes:
                # Keep the active-build gate closed while the owner reconciles
                # the attempt; report the pending recovery observably.
                reaped = {"request": str(active["request_id"]),
                          "age_minutes": round(age, 1),
                          "deferred_reason": "building_owned_by_root_dev_loop"}

        working = [peer for peer in peers if peer.get("working")]
        ask_targets: list[dict] = []
        if conflicts:
            for conflict in conflicts:
                ask_targets.append({"agent": conflict["agent"],
                                    "reason": "path_lease",
                                    "path": conflict["path"]})
        # An active peer without an overlapping edit lease is not a conflict:
        # builds compile immutable snapshots, so unrelated work must not block.

        evidence = {
            "request": request_id,
            "requester": requester,
            "paths": request_paths,
            "ttl_minutes": ttl_minutes,
            "peers": peers,
            "working_peers": [peer["agent"] for peer in working],
            "path_conflicts": conflicts,
            "active_build": active,
            "reaped_stale": reaped,
            "resource": resource,
            "simulate": simulate,
        }

        def decision(value: str, reason: str) -> dict:
            return {"decision": value, "reason": reason, "evidence": evidence,
                    "ask": ask_targets, "request": request_id}

        if halt.get("active"):
            return decision("reject", "halt")
        if str(row["status"]) not in ("proposed", "approved"):
            return decision("none", "already_decided")
        if active:
            return decision("wait", "build_in_progress")
        if resource.get("over_limit"):
            # Resource pressure is advisory only. The build worker runs with a
            # memory-aware minimum of one job and records the pressure, so a
            # saturated host slows the build instead of blocking the tree.
            # Peer/path coordination below still applies.
            pass
        if conflicts:
            return decision("ask", "path_lease")
        if peers:
            return decision("approve", "peers_idle")
        return decision("approve", "no_peers")

    def _record_build_approval(self, request_id: str, actor: str, role: str,
                               reason: str, evidence: dict) -> None:
        with self.conn:
            self.conn.execute(
                "INSERT INTO build_approvals(request_id,actor,role,reason,"
                "evidence,created_utc) VALUES (?,?,?,?,?,?)",
                (request_id, actor, role, " ".join(str(reason or "").split()),
                 json.dumps(evidence, sort_keys=True), utc_now()))

    def build_approve(self, agent: str, request_id: str, *, reason: str = "",
                      role: str = "peer") -> dict:
        self.require_agent(agent)
        row = self._build_request_row(request_id)
        if str(row["agent"]) == agent:
            raise CoordError(
                "the requester cannot approve its own build request", 2)
        if str(row["status"]) not in ("proposed", "approved"):
            raise CoordError(
                f"build request status is {row['status']}", 2)
        active = self._build_active_request(request_id)
        if active is not None:
            duplicate = (
                str(row["snapshot_fingerprint"] or "") != ""
                and str(row["snapshot_fingerprint"] or "")
                == str(active.get("snapshot_fingerprint") or ""))
            reason_text = ("same_snapshot_in_flight" if duplicate
                           else "build_in_progress")
            self.event("coord.build.duplicate" if duplicate
                       else "coord.build.wait", agent,
                       request=request_id,
                       existing_request_id=str(active["request_id"]),
                       snapshot_fingerprint=str(
                           row["snapshot_fingerprint"] or ""),
                       reason=reason_text, session=agent)
            return {"request": request_id,
                    "status": str(row["status"]),
                    "wait": True, "reason": reason_text,
                    "existing_request_id": str(active["request_id"])}
        self._record_build_approval(request_id, agent, role, reason, {})
        self.build_update(agent, request_id, "approved", wait_reason="")
        self.event("coord.build.approved", agent, request=request_id,
                   actor=agent, role=role, reason=reason, session=agent)
        return {"request": request_id, "status": "approved", "actor": agent,
                "role": role, "reason": reason}

    def build_reject(self, agent: str, request_id: str, *,
                     reason: str = "") -> dict:
        self.require_agent(agent)
        row = self._build_request_row(request_id)
        if str(row["status"]) not in ("proposed", "approved"):
            raise CoordError(
                f"build request status is {row['status']}", 2)
        self._record_build_approval(request_id, agent, "objection", reason, {})
        self.build_update(agent, request_id, "rejected", wait_reason=reason)
        self.event("coord.build.rejected", agent, request=request_id,
                   actor=agent, reason=reason, session=agent)
        return {"request": request_id, "status": "rejected", "actor": agent,
                "reason": reason}

    def build_release(self, agent: str, request_id: str, *,
                      reason: str = "") -> dict:
        """Release a stuck approved/queued/building request."""
        self.require_agent(agent)
        if not str(reason or "").strip():
            raise CoordError("release reason is required", 2)
        row = self._build_request_row(request_id)
        if str(row["status"]) not in ("approved", "queued", "building"):
            raise CoordError(
                f"build request status is {row['status']}", 2)
        self._record_build_approval(request_id, agent, "release", reason, {})
        self.build_update(agent, request_id, "superseded",
                          wait_reason=reason)
        self.event("coord.build.released", agent, request=request_id,
                   actor=agent, reason=reason, session=agent)
        return {"request": request_id, "status": "superseded",
                "actor": agent, "reason": reason}

    def build_auto_approve(self, agent: str, request_id: str, *,
                           ttl_minutes: float = 5.0, dry_run: bool = False,
                           simulate: str = "", ask_peers: bool = True,
                           no_response: bool = False,
                           stale_minutes: float = 30.0,
                           max_cpu: float = 90.0,
                           min_ram_mb: float = 1024.0) -> dict:
        self.require_agent(agent)
        row = self._build_request_row(request_id)
        if str(row["agent"]) != agent:
            raise CoordError(
                "only the requester may auto-approve this build request", 2)
        policy = self.build_policy(
            agent, request_id, ttl_minutes=ttl_minutes, max_cpu=max_cpu,
            min_ram_mb=min_ram_mb, simulate=simulate,
            stale_minutes=stale_minutes, reap_stale=not dry_run)
        result = {
            "request": request_id,
            "agent": agent,
            "decision": policy["decision"],
            "reason": policy["reason"],
            "dry_run": dry_run,
            "approved": False,
            "policy": policy,
        }
        if dry_run or policy["decision"] == "none":
            return result

        if policy["decision"] == "approve":
            actor = f"auto:{policy['reason']}"
            self._record_build_approval(
                request_id, actor, "auto", policy["reason"], policy["evidence"])
            self.build_update(agent, request_id, "approved", wait_reason="")
            self.event("coord.build.approved", agent, request=request_id,
                       actor=actor, reason=policy["reason"],
                       evidence=json.dumps(policy["evidence"], sort_keys=True),
                       session=agent)
            result.update({"status": "approved", "actor": actor,
                           "applied": True})
            return result

        if policy["decision"] == "ask" and ask_peers:
            ask_rows = self.conn.execute(
                "SELECT role, COUNT(*) AS total FROM build_approvals "
                "WHERE request_id=? AND role IN ('ask','objection') "
                "GROUP BY role", (request_id,)).fetchall()
            ask_counts = {str(row["role"]): int(row["total"] or 0)
                          for row in ask_rows}
            asks = ask_counts.get("ask", 0)
            objections = ask_counts.get("objection", 0)
            if no_response and asks >= 2 and objections == 0:
                actor = "auto:no_response"
                self._record_build_approval(
                    request_id, actor, "auto", "no_response",
                    {"asks": asks, "policy": policy["evidence"]})
                self.build_update(agent, request_id, "approved", wait_reason="")
                self.event("coord.build.approved", agent, request=request_id,
                           actor=actor, reason="no_response", asks=asks,
                           session=agent)
                result.update({"status": "approved", "actor": actor,
                               "applied": True})
                return result
            targets: list[str] = []
            for item in policy.get("ask", [])[:3]:
                target = str(item.get("agent", ""))
                if not target or target == agent or target.startswith("simulated"):
                    continue
                targets.append(target)
            messages: list[dict] = []
            if targets:
                paths_text = ", ".join(policy["evidence"]["paths"][:8]) or "(none listed)"
                body = (
                    f"Build request {request_id} from {agent} is waiting for a peer "
                    f"decision.\n\nPaths: {paths_text}\n"
                    f"Expected seconds: {int(row['expected_seconds'] or 0)}\n"
                    f"Why: {row['why'] or '(not recorded)'}\n\n"
                    f"Reply with `agent-coord.py build approve {request_id}` or "
                    f"`agent-coord.py build reject {request_id} --reason \"...\"`."
                )
                for target in targets:
                    reply = self.send(
                        agent, target,
                        f"Build approval requested: {request_id}", body,
                        kind="build-approval", requires_response=True,
                        issue_id=str(row["issue_id"] or ""))
                    messages.append({"agent": target,
                                     "message": reply.get("message", "")})
                self._record_build_approval(
                    request_id, "auto:ask", "ask", policy["reason"],
                    {"targets": targets, "round": asks + 1})
                self.event("coord.build.approval.requested", agent,
                           request=request_id, peers=targets,
                           messages=[item["message"] for item in messages],
                           reason=policy["reason"], asks=asks + 1,
                           session=agent)
            result.update({
                "status": "proposed",
                "asks": asks,
                "objections": objections,
                "messages": messages,
                "next": (f"agent-coord.py build wait {request_id} --reason "
                         f"peer-approval; then sync/inbox. After two asks with "
                         f"no response, retry with --no-response."),
            })
            return result

        self.event("coord.build.wait", agent, request=request_id,
                   reason=policy["reason"],
                   evidence=json.dumps(policy["evidence"], sort_keys=True),
                   session=agent)
        result.update({"status": str(row["status"]),
                       "next": f"retry when {policy['reason']} clears"})
        return result

    def runtime_register(self, agent: str, runtime_id: str, *,
                         cohort: str = "", issue_id: str = "",
                         generation: int = 0, dll_path: str = "",
                         dll_sha256: str = "", run_id: str = "",
                         server_pid: int = 0, client_pids=None,
                         server_journal: str = "", client_journals=None,
                         state: str = "starting") -> dict:
        self.require_agent(agent)
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "INSERT INTO runtime_registry(runtime_id,agent,cohort,issue_id,"
                "generation,dll_path,dll_sha256,run_id,server_pid,client_pids,"
                "server_journal,client_journals,state,created_utc,updated_utc) "
                "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?) "
                "ON CONFLICT(runtime_id) DO UPDATE SET agent=excluded.agent, "
                "cohort=excluded.cohort, issue_id=excluded.issue_id, "
                "generation=excluded.generation, dll_path=excluded.dll_path, "
                "dll_sha256=excluded.dll_sha256, run_id=excluded.run_id, "
                "server_pid=excluded.server_pid, client_pids=excluded.client_pids, "
                "server_journal=excluded.server_journal, "
                "client_journals=excluded.client_journals, state=excluded.state, "
                "updated_utc=excluded.updated_utc",
                (runtime_id, agent, cohort, issue_id, int(generation), dll_path,
                 dll_sha256, run_id, int(server_pid),
                 json.dumps(client_pids or []), server_journal,
                 json.dumps(client_journals or []), state, now, now))
        self.event("coord.runtime.registered", agent, runtime=runtime_id,
                   generation=generation, run=run_id, state=state, session=agent)
        self.issue_attempt_hook(
            agent, issue_id, source="run", ref=f"{runtime_id}:registered",
            hypothesis=f"runtime {runtime_id} registered in state {state}",
            result="unknown", game_generation=int(generation or 0),
            run_id=run_id, evidence_path=server_journal,
            next_step="exercise the behavior and run invariant-watch")
        return {"runtime": runtime_id, "state": state}

    def runtime_list(self, *, agent: str = "", state: str = "") -> list[dict]:
        clauses = []
        args: list[object] = []
        if agent:
            clauses.append("(agent=? OR cohort=?)")
            args.extend([agent, agent])
        if state:
            clauses.append("state=?")
            args.append(state)
        where = (" WHERE " + " AND ".join(clauses)) if clauses else ""
        return [dict(row) for row in self.conn.execute(
            "SELECT * FROM runtime_registry" + where + " ORDER BY updated_utc DESC",
            args)]

    def runtime_update(self, agent: str, runtime_id: str, state: str) -> dict:
        self.require_agent(agent)
        if state not in ("starting", "running", "stalled", "stopping",
                         "stopped", "failed"):
            raise CoordError("invalid runtime state", 2)
        with self.conn:
            self.conn.execute(
                "UPDATE runtime_registry SET state=?, updated_utc=? "
                "WHERE runtime_id=?", (state, utc_now(), runtime_id))
        self.event("coord.runtime.updated", agent, runtime=runtime_id,
                   state=state, session=agent)
        row = self.conn.execute(
            "SELECT issue_id, generation, run_id, server_journal "
            "FROM runtime_registry WHERE runtime_id=?", (runtime_id,)).fetchone()
        if row is not None and row["issue_id"]:
            result = ("pass" if state == "running" else
                      "fail" if state == "failed" else "unknown")
            self.issue_attempt_hook(
                agent, str(row["issue_id"]), source="run",
                ref=f"{runtime_id}:{state}",
                hypothesis=f"runtime {runtime_id} reached {state}",
                result=result, game_generation=int(row["generation"] or 0),
                run_id=str(row["run_id"] or ""),
                evidence_path=str(row["server_journal"] or ""),
                first_error=("runtime failed" if state == "failed" else ""),
                next_step=("run invariant-watch and capture the behavior"
                           if state == "running" else "read the runtime journal"))
        return {"runtime": runtime_id, "state": state}

    def board(self, *, agent: str = "") -> dict:
        self._sweep(agent)
        activity_rows = {row["agent"]: dict(row)
                         for row in self.conn.execute("SELECT * FROM activity")}
        agents = []
        for row in self.conn.execute(
                "SELECT agent,task,status,pid,last_seen_utc,parent,cohort,capabilities FROM agents "
                "ORDER BY agent"):
            item = dict(row)
            item["activity"] = activity_rows.get(item["agent"], {})
            agents.append(item)
        issues = [dict(row) for row in self.conn.execute(
            "SELECT * FROM issues WHERE state NOT IN ('done','cancelled') "
            "ORDER BY updated_utc DESC")]
        tasks = [dict(row) for row in self.conn.execute(
            "SELECT * FROM tasks WHERE state NOT IN ('done','cancelled') "
            "ORDER BY updated_utc DESC LIMIT 200")]
        issues = [self._owner_view("issue", row) for row in issues]
        tasks = [self._owner_view("task", row) for row in tasks]
        return {
            "generated_utc": utc_now(),
            "agents": agents,
            "issues": issues,
            "tasks": tasks,
            "proof": self.proof_status(),
            "build_requests": self.build_list(),
            "build_owner": self.build_owner(),
            "runtimes": self.runtime_list(),
            "work": self.work_list(active_only=True),
            "leases": [dict(row) for row in self.conn.execute(
                "SELECT * FROM leases WHERE state='active' ORDER BY path")],
            "unread": self._unread_count(agent) if agent else 0,
        }

    def _latest_invariant_alerts(self, limit: int = 50) -> list[dict]:
        """Latest deduplicated red invariants from the newest run alerts."""
        log_root = ROOT / "logs"
        if not log_root.is_dir():
            return []
        files = [path for path in log_root.glob("*/dev-loop/alerts.jsonl")]
        files.extend(log_root.glob("*/*/dev-loop/alerts.jsonl"))
        if not files:
            return []
        newest = max(files, key=lambda path: path.stat().st_mtime)
        runs = [path for path in log_root.glob("*/*") if path.is_dir()]
        newest_run = (max(runs, key=lambda path: path.stat().st_mtime)
                      if runs else None)
        stale = bool(newest_run is not None and
                     newest.parent.parent.name != newest_run.name)
        latest: dict[str, dict] = {}
        try:
            lines = newest.read_text(
                encoding="utf-8", errors="ignore").splitlines()
        except OSError:
            return []
        for line in lines:
            try:
                row = json.loads(line)
            except json.JSONDecodeError:
                continue
            inv_id = str(row.get("id") or "")
            if inv_id:
                row["stale"] = stale
                row["alerts_run"] = newest.parent.parent.name
                latest[inv_id] = row
        rows = sorted(
            latest.values(),
            key=lambda row: str(row.get("generation") or ""), reverse=True)
        return rows[:max(1, int(limit))]

    def coordination_snapshot(self, agent: str = "", *,
                              limit_agents: int = 50,
                              limit_messages: int = 80,
                              limit_issues: int = 100,
                              limit_notes: int = 30,
                              limit_decisions: int = 15) -> dict:
        """Bounded read-only data for the dev-loop coordination panel."""
        activity_rows = {row["agent"]: dict(row)
                         for row in self.conn.execute("SELECT * FROM activity")}
        agents = []
        for row in self.conn.execute(
                "SELECT agent,task,status,pid,last_seen_utc,parent,cohort,capabilities FROM agents "
                "ORDER BY agent LIMIT ?", (max(1, int(limit_agents)),)):
            item = dict(row)
            item["activity"] = activity_rows.get(item["agent"], {})
            agents.append(item)
        agents.sort(key=lambda item: (
            0 if item.get("status") == "active" else
            1 if item.get("status") == "stale" else 2,
            str(item.get("agent") or "")))
        issues = [dict(row) for row in self.conn.execute(
            "SELECT * FROM issues WHERE state NOT IN ('done','cancelled') "
            "ORDER BY updated_utc DESC LIMIT ?", (max(1, int(limit_issues)),))]
        tasks = [dict(row) for row in self.conn.execute(
            "SELECT * FROM tasks WHERE state NOT IN ('done','cancelled') "
            "ORDER BY updated_utc DESC LIMIT 200")]
        issues = [self._owner_view("issue", row) for row in issues]
        tasks = [self._owner_view("task", row) for row in tasks]
        message_rows = [dict(row) for row in self.conn.execute(
            "SELECT id,msg_id,thread,sender,recipient,kind,subject,body,paths,"
            "requires_response,created_utc,answered_at,reply_to "
            "FROM messages ORDER BY id DESC LIMIT ?",
            (max(1, int(limit_messages)),))]
        message_rows.reverse()
        for item in message_rows:
            sender = str(item.get("sender") or "")
            item["sender_kind"] = ("human"
                                   if sender in {"human-dashboard", "human"}
                                   else "agent")
            item["read_receipts"] = [dict(row) for row in self.conn.execute(
                "SELECT agent,read_at FROM message_receipts WHERE msg_id=? "
                "ORDER BY read_at,agent", (item["msg_id"],))]
        notes = [dict(row) for row in self.conn.execute(
            "SELECT id,agent,task_id,body,tags,created_utc FROM notes "
            "ORDER BY id DESC LIMIT ?", (max(1, int(limit_notes)),))]
        notes.reverse()
        decisions = [dict(row) for row in self.conn.execute(
            "SELECT decision_id,task_id,chosen,rationale,status,created_utc "
            "FROM decisions ORDER BY id DESC LIMIT ?",
            (max(1, int(limit_decisions)),))]
        decisions.reverse()
        leases = [dict(row) for row in self.conn.execute(
            "SELECT * FROM leases WHERE state='active' ORDER BY path")]
        attempts = [dict(row) for row in self.conn.execute(
            "SELECT a.*, i.title AS issue_title FROM issue_attempts a "
            "LEFT JOIN issues i ON i.id=a.issue_id ORDER BY a.id DESC LIMIT 50")]
        attempts.reverse()
        invariants = self._latest_invariant_alerts()
        unread = self._total_unread_count()
        focus = issues[0] if issues else {}
        return {
            "generated_utc": utc_now(),
            "focus": focus,
            "agents": agents,
            "issues": issues,
            "tasks": tasks,
            "messages": message_rows,
            "notes": notes,
            "decisions": decisions,
            "leases": leases,
            "attempts": attempts,
            "invariants": invariants,
            "metrics": self.issue_metrics(limit=200),
            "build_requests": self.build_list(),
            "build_owner": self.build_owner(),
            "runtimes": self.runtime_list(),
            "work": self.work_list(active_only=True),
            "user_context": self.user_context_list(limit=10),
            "unread": unread,
        }

    def send_human(self, recipient: str, subject: str, body: str, *,
                   kind: str = "message", thread: str = "") -> dict:
        """Write a human-dashboard message without registering an AI agent."""
        recipient = str(recipient or "").strip()
        body = str(body or "").strip()
        if not recipient:
            raise CoordError("recipient is required", 2)
        if not body:
            raise CoordError("message body is required", 2)
        if recipient not in {"all", "any"}:
            if self._agent_row(recipient) is None:
                raise CoordError(f"unknown recipient {recipient!r}", 2)
        now = utc_now()
        msg_id = new_id("msg")
        thread_id = thread.strip() or new_id("thread")
        with self.conn:
            self.conn.execute(
                "INSERT INTO messages(msg_id,thread,sender,recipient,kind,"
                "subject,body,paths,requires_response,due_utc,created_utc,"
                "reply_to) VALUES (?,?,?,?,?,?,?,?,?,?,?,?)",
                (msg_id, thread_id, "human-dashboard", recipient, kind,
                 str(subject or "").strip(), body, "[]", 0, "", now, ""))
        self.event("coord.message.sent", "human-dashboard", message=msg_id,
                   thread=thread_id, recipient=recipient, kind=kind,
                   human=True)
        return {"message": msg_id, "thread": thread_id,
                "recipient": recipient, "sender": "human-dashboard",
                "created_utc": now}

    # ── conflicts, options, votes, decisions ─────────────────────────────
    def conflict_list(self, *, open_only: bool = True) -> list[dict]:
        where = "WHERE state='open'" if open_only else ""
        return [dict(row) for row in self.conn.execute(
            f"SELECT * FROM conflicts {where} ORDER BY id")]

    def option_add(self, agent: str, conflict_id: str, title: str,
                   tradeoffs: str = "", patch: str = "") -> dict:
        self.require_agent(agent)
        option_id = new_id("option")
        with self.conn:
            self.conn.execute(
                "INSERT INTO options(option_id,conflict_id,title,tradeoffs,patch,"
                "created_utc) VALUES (?,?,?,?,?,?)",
                (option_id, conflict_id, title, tradeoffs, patch, utc_now()))
        self.event("coord.option.added", agent, conflict=conflict_id,
                   option=option_id, title=title)
        return {"option": option_id}

    def vote(self, agent: str, conflict_id: str, option_id: str,
             rationale: str = "") -> dict:
        self.require_agent(agent)
        with self.conn:
            self.conn.execute(
                "INSERT INTO votes(conflict_id,option_id,agent,rationale,created_utc) "
                "VALUES (?,?,?,?,?) ON CONFLICT(conflict_id,agent) DO UPDATE SET "
                "option_id=excluded.option_id, rationale=excluded.rationale, "
                "created_utc=excluded.created_utc",
                (conflict_id, option_id, agent, rationale, utc_now()))
        self.event("coord.vote.cast", agent, conflict=conflict_id,
                   option=option_id, rationale=rationale)
        return {"conflict": conflict_id, "option": option_id}

    def decision_record(self, agent: str, task_id: str, chosen: str, *,
                        conflict_id: str = "", rationale: str = "",
                        tradeoffs: str = "", rejected: list[str] | None = None,
                        affected_paths: list[str] | None = None,
                        dissent: list[str] | None = None,
                        supersedes: str = "") -> dict:
        self.require_agent(agent)
        task = self.conn.execute("SELECT * FROM tasks WHERE id=?", (task_id,)).fetchone()
        if task and task["owner"] and task["owner"] != agent:
            owner = self._agent_row(task["owner"])
            if owner and owner["status"] == "active":
                raise CoordError(
                    f"task {task_id} is owned by {task['owner']}; transfer ownership first",
                    2)
        inputs = [row["id"] for row in self.conn.execute(
            "SELECT id FROM directives WHERE task_id=? AND status='active'",
            (task_id,))]
        decision_id = new_id("decision")
        now = utc_now()
        document = self._write_decision_doc(
            decision_id, agent, task_id, conflict_id, inputs, chosen,
            rationale, tradeoffs, rejected or [], affected_paths or [],
            dissent or [])
        with self.conn:
            self.conn.execute(
                "INSERT INTO decisions(decision_id,task_id,conflict_id,inputs,chosen,"
                "rejected,rationale,tradeoffs,affected_paths,dissent,status,document,"
                "created_utc,supersedes) VALUES (?,?,?,?,?,?,?,?,?,?, 'active',?,?,?)",
                (decision_id, task_id, conflict_id, json.dumps(inputs), chosen,
                 json.dumps(rejected or []), rationale, tradeoffs,
                 json.dumps(affected_paths or []), json.dumps(dissent or []),
                 document, now, supersedes))
            self.conn.execute(
                "UPDATE decisions SET status='superseded' WHERE task_id=? AND "
                "decision_id<>? AND status IN ('active','stale')", (task_id, decision_id))
            if conflict_id:
                self.conn.execute(
                    "UPDATE conflicts SET state='resolved', resolved_decision=? "
                    "WHERE conflict_id=?", (decision_id, conflict_id))
        self.event("coord.decision.recorded", agent, decision=decision_id,
                   task=task_id, conflict=conflict_id, document=document,
                   chosen=chosen, session=agent)
        self._write_review(conflict_id) if conflict_id else None
        return {"decision": decision_id, "task": task_id, "document": document}

    def decisions(self, limit: int = 20) -> list[dict]:
        return [dict(row) for row in self.conn.execute(
            "SELECT * FROM decisions ORDER BY id DESC LIMIT ?", (limit,))]

    def _write_decision_doc(self, decision_id: str, agent: str, task_id: str,
                            conflict_id: str, inputs: list[int], chosen: str,
                            rationale: str, tradeoffs: str,
                            rejected: list[str], affected_paths: list[str],
                            dissent: list[str]) -> str:
        if not self.publish_docs:
            return ""
        self.docs_root.mkdir(parents=True, exist_ok=True)
        stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d_%H%M%S")
        path = self.docs_root / f"{stamp}-{task_id or 'task'}-{decision_id}.md"
        directive_rows = self.conn.execute(
            "SELECT * FROM directives WHERE task_id=? AND status='active' "
            "ORDER BY id", (task_id,)).fetchall()
        lines = [
            f"# Coordination decision: {task_id or '(no task)'}",
            "",
            f"- Decision: `{decision_id}`",
            f"- Made by: `{agent}`",
            f"- Created UTC: `{utc_now()}`",
            f"- Conflict: `{conflict_id or '-'}`",
            f"- Inputs: `{', '.join(str(value) for value in inputs) or '-'}`",
            "",
            "## Chosen approach",
            "",
            chosen,
            "",
            "## Rationale",
            "",
            rationale or "-",
            "",
            "## Tradeoffs",
            "",
            tradeoffs or "-",
            "",
            "## User directives considered",
            "",
        ]
        if directive_rows:
            for row in directive_rows:
                lines.extend([
                    f"- `{row['id']}` from `{row['source']}` via `{row['via_agent']}` "
                    f"task `{row['task_id']}` method `{row['method'] or '-'}`: {row['text']}",
                ])
        else:
            lines.append("- none recorded")
        lines.extend([
            "",
            "## Rejected alternatives",
            "",
            *([f"- {item}" for item in rejected] or ["- none"]),
            "",
            "## Affected paths",
            "",
            *([f"- `{item}`" for item in affected_paths] or ["- none"]),
            "",
            "## Dissent",
            "",
            *([f"- {item}" for item in dissent] or ["- none"]),
            "",
            "## User override",
            "",
            "Add a new user directive for the affected task. The decision becomes stale",
            "automatically and the task owner records a replacement decision.",
            "",
        ])
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        return path.relative_to(ROOT).as_posix()

    def _write_review(self, conflict_id: str) -> None:
        path = self.root / "reviews" / f"{conflict_id}.md"
        conflict = self.conn.execute(
            "SELECT * FROM conflicts WHERE conflict_id=?", (conflict_id,)).fetchone()
        if conflict is None:
            return
        options = self.conn.execute(
            "SELECT * FROM options WHERE conflict_id=? ORDER BY id",
            (conflict_id,)).fetchall()
        votes = self.conn.execute(
            "SELECT * FROM votes WHERE conflict_id=? ORDER BY id",
            (conflict_id,)).fetchall()
        lines = [
            f"# Conflict review: {conflict_id}",
            "",
            f"- Task: `{conflict['task_id'] or '-'}`",
            f"- Kind: `{conflict['kind']}`",
            f"- State: `{conflict['state']}`",
            f"- Summary: {conflict['summary']}",
            "",
            "## Options",
            "",
        ]
        if options:
            for row in options:
                lines.extend([
                    f"### `{row['option_id']}` {row['title']}",
                    "",
                    row["tradeoffs"] or "-",
                    "",
                    f"Patch: `{row['patch'] or '-'}`",
                    "",
                ])
        else:
            lines.append("- none")
        lines.extend(["", "## Votes", ""])
        if votes:
            for row in votes:
                lines.append(
                    f"- `{row['agent']}` -> `{row['option_id']}`: {row['rationale'] or '-'}")
        else:
            lines.append("- none")
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    def review_text(self, conflict_id: str) -> str:
        self._write_review(conflict_id)
        return (self.root / "reviews" / f"{conflict_id}.md").read_text(
            encoding="utf-8")

    # ── leases and shared files ─────────────────────────────────────────
    def shared_begin(self, agent: str, path: str, with_agents: list[str],
                     regions: dict[str, list[str]]) -> dict:
        self.require_agent(agent)
        relative = self._resolve_path(path)
        participants = sorted(set([agent, *with_agents]))
        used: set[str] = set()
        for participant in participants:
            names = regions.get(participant, [])
            if not names:
                raise CoordError(f"regions missing for participant {participant}", 2)
            for name in names:
                if name in used:
                    raise CoordError(f"overlapping shared region: {name}", 2)
                used.add(name)
        shared_id = new_id("shared")
        with self.conn:
            self.conn.execute(
                "INSERT INTO shared_files(shared_id,path,participants,regions,"
                "created_utc) VALUES (?,?,?,?,?)",
                (shared_id, relative, json.dumps(participants),
                 json.dumps(regions), utc_now()))
        self.event("coord.shared.requested", agent, shared=shared_id,
                   path=relative, participants=participants, session=agent)
        return {"shared": shared_id, "path": relative, "participants": participants}

    def shared_accept(self, agent: str, shared_id: str) -> dict:
        self.require_agent(agent)
        row = self.conn.execute(
            "SELECT * FROM shared_files WHERE shared_id=?", (shared_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown shared file {shared_id}", 2)
        if agent not in json.loads(row["participants"]):
            raise CoordError(f"{agent} is not a participant", 2)
        with self.conn:
            self.conn.execute(
                "UPDATE shared_files SET state='accepted' WHERE shared_id=?",
                (shared_id,))
        self.event("coord.shared.accepted", agent, shared=shared_id,
                   path=row["path"], session=agent)
        return {"shared": shared_id, "state": "accepted"}

    def shared_end(self, agent: str, shared_id: str) -> dict:
        self.require_agent(agent)
        with self.conn:
            self.conn.execute(
                "UPDATE shared_files SET state='ended', ended_utc=? "
                "WHERE shared_id=?", (utc_now(), shared_id))
        self.event("coord.shared.ended", agent, shared=shared_id, session=agent)
        return {"shared": shared_id, "state": "ended"}

    def edit_begin(self, agent: str, path: str, *, region: str = "",
                   known_hash: str = "", minutes: float = DEFAULT_TTL_MINUTES,
                   task_id: str = "") -> dict:
        self.require_agent(agent)
        relative = self._resolve_path(path)
        self._ensure_writable(relative)
        active = self._active_lease(relative)
        if active and active["holder"] != agent:
            raise CoordError(
                f"{relative} is leased by {active['holder']} until "
                f"{active['expires_utc']}; direct writes to one shared file "
                "stay serialized because a full-file save can overwrite "
                "another region's changes. Prepare a disjoint patch and notify "
                "the lease owner with: edit propose <path> --region <name> "
                "--patch <repo-local-patch> --summary <intent>", 2)
        shared = self._shared_for_path(relative)
        if shared and agent not in json.loads(shared["participants"]):
            raise CoordError(
                f"{relative} is a shared file for {shared['participants']}", 2)
        now = utc_now()
        expires = utc_after(minutes)
        current_hash = self._file_hash(relative)
        if known_hash and current_hash and known_hash != current_hash:
            raise CoordError(
                f"{relative} changed since the agreed hash; sync and re-read", 2)
        if active and active["holder"] == agent:
            with self.conn:
                self.conn.execute(
                    "UPDATE leases SET expires_utc=?, region=?, base_hash=? "
                    "WHERE id=?", (expires, region, current_hash, active["id"]))
            lease_id = active["lease_id"]
            self.event("coord.lease.renewed", agent, lease=lease_id,
                       path=relative, region=region, expires=expires, session=agent)
            return {"lease": lease_id, "path": relative, "expires_utc": expires}
        lease_id = new_id("lease")
        participants = json.loads(shared["participants"]) if shared else [agent]
        with self.conn:
            self.conn.execute(
                "INSERT INTO leases(lease_id,path,region,holder,participants,"
                "base_hash,expires_utc,created_utc) VALUES (?,?,?,?,?,?,?,?)",
                (lease_id, relative, region, agent, json.dumps(participants),
                 current_hash, expires, now))
        self.event("coord.lease.acquired", agent, lease=lease_id, path=relative,
                   region=region, base_hash=current_hash, expires=expires,
                   task=task_id, session=agent)
        return {"lease": lease_id, "path": relative, "expires_utc": expires,
                "base_hash": current_hash}

    def edit_propose(self, agent: str, path: str, region: str,
                     patch: str, summary: str) -> dict:
        """Prepare a same-file patch and notify the active lease owner."""
        self.require_agent(agent)
        relative = self._resolve_path(path)
        region = region.strip()
        summary = summary.strip()
        if not region or not summary:
            raise CoordError("edit proposal requires a region and summary", 2)
        active = self._active_lease(relative)
        if active is None:
            raise CoordError(
                f"{relative} has no active lease; use edit begin for a direct edit", 2)
        if active["holder"] == agent:
            raise CoordError(
                f"{agent} already holds the lease for {relative}; apply the "
                "patch within that lease instead of proposing to yourself", 2)
        holder = str(active["holder"])
        proposal = self.proposal_create(agent, holder, relative, patch)
        message = self.send(
            agent, holder,
            f"Same-file patch request: {relative} [{region}]",
            f"{summary}\n\nProposal {proposal['proposal']} contains a patch for "
            f"region '{region}'. It has not been applied. Please review it and, "
            "after your file lease is released, apply it if it still fits; the "
            "patch apply check will reject conflicting context.",
            kind="shared.request", paths=[relative], requires_response=True,
            due_minutes=DEFAULT_QUESTION_MINUTES)
        return {
            "proposal": proposal["proposal"],
            "message": message["message"],
            "recipient": holder,
            "path": relative,
            "region": region,
            "applied": False,
        }

    def edit_commit(self, agent: str, path: str, *, new_hash: str = "") -> dict:
        self.require_agent(agent)
        relative = self._resolve_path(path)
        active = self._active_lease(relative)
        if active is None or active["holder"] != agent:
            raise CoordError(f"{agent} does not hold a lease for {relative}", 2)
        current_hash = self._file_hash(relative)
        supplied = new_hash.strip()
        mismatch = bool(supplied and current_hash and supplied != current_hash)
        now = utc_now()
        with self.conn:
            self.conn.execute(
                "UPDATE leases SET state='released', released_utc=?, "
                "released_reason='commit' WHERE id=?", (now, active["id"]))
        self.event("coord.lease.released", agent, lease=active["lease_id"],
                   path=relative, reason="commit", hash=current_hash, session=agent)
        if mismatch:
            conflict_id = new_id("conflict")
            with self.conn:
                self.conn.execute(
                    "INSERT INTO conflicts(conflict_id,task_id,kind,summary,created_utc) "
                    "VALUES (?,?,?,?,?)",
                    (conflict_id, "", "file-change",
                     f"{relative} changed during edit; reconcile before writing",
                     now))
            self.event("coord.conflict.opened", agent, conflict=conflict_id,
                       path=relative, kind="file-change")
            raise CoordError(
                f"commit released {relative}, but the file hash changed; "
                f"conflict {conflict_id} recorded", 3)
        return {"released": active["lease_id"], "path": relative,
                "hash": current_hash}

    def edit_abort(self, agent: str, path: str) -> dict:
        self.require_agent(agent)
        relative = self._resolve_path(path)
        active = self._active_lease(relative)
        if active is None or active["holder"] != agent:
            raise CoordError(f"{agent} does not hold a lease for {relative}", 2)
        with self.conn:
            self.conn.execute(
                "UPDATE leases SET state='released', released_utc=?, "
                "released_reason='abort' WHERE id=?", (utc_now(), active["id"]))
        self.event("coord.lease.released", agent, lease=active["lease_id"],
                   path=relative, reason="abort", session=agent)
        return {"released": active["lease_id"], "path": relative}

    # ── proposals ────────────────────────────────────────────────────────
    def proposal_create(self, agent: str, recipient: str, path: str,
                        patch: str) -> dict:
        self.require_agent(agent)
        relative = self._resolve_path(path)
        patch_path = Path(patch)
        if not patch_path.is_absolute():
            patch_path = ROOT / patch_path
        patch_path = resolve_within(ROOT, patch_path, label="proposal patch",
                                    must_exist=True)
        data = patch_path.read_bytes()
        proposal_id = new_id("proposal")
        stored = self.root / "proposals" / f"{proposal_id}.patch"
        stored.write_bytes(data)
        digest = hashlib.sha256(data).hexdigest()
        with self.conn:
            self.conn.execute(
                "INSERT INTO proposals(proposal_id,path,sender,recipient,patch_path,"
                "patch_sha,created_utc) VALUES (?,?,?,?,?,?,?)",
                (proposal_id, relative, agent, recipient, str(stored), digest, utc_now()))
        self.event("coord.proposal.created", agent, proposal=proposal_id,
                   path=relative, recipient=recipient, sha=digest, session=agent)
        return {"proposal": proposal_id, "path": relative, "sha": digest}

    def proposal_show(self, proposal_id: str) -> dict:
        row = self.conn.execute(
            "SELECT * FROM proposals WHERE proposal_id=?", (proposal_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown proposal {proposal_id}", 2)
        result = dict(row)
        try:
            result["patch_text"] = Path(row["patch_path"]).read_text(
                encoding="utf-8", errors="replace")
        except OSError:
            result["patch_text"] = ""
        return result

    def proposal_apply(self, agent: str, proposal_id: str) -> dict:
        self.require_agent(agent)
        row = self.conn.execute(
            "SELECT * FROM proposals WHERE proposal_id=?", (proposal_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown proposal {proposal_id}", 2)
        if row["recipient"] != agent:
            raise CoordError(f"proposal is for {row['recipient']}", 2)
        relative = row["path"]
        active = self._active_lease(relative)
        if active:
            raise CoordError(f"{relative} is leased by {active['holder']}", 2)
        check = subprocess.run(
            ["git", "apply", "--check", row["patch_path"]], cwd=ROOT,
            text=True, capture_output=True, **hidden_subprocess_kwargs())
        if check.returncode != 0:
            raise CoordError("patch does not apply: " + (check.stderr or check.stdout), 3)
        apply = subprocess.run(
            ["git", "apply", row["patch_path"]], cwd=ROOT, text=True,
            capture_output=True, **hidden_subprocess_kwargs())
        if apply.returncode != 0:
            raise CoordError("patch apply failed: " + (apply.stderr or apply.stdout), 3)
        with self.conn:
            self.conn.execute(
                "UPDATE proposals SET state='applied', applied_utc=? "
                "WHERE proposal_id=?", (utc_now(), proposal_id))
        self.event("coord.proposal.applied", agent, proposal=proposal_id,
                   path=relative, session=agent)
        return {"proposal": proposal_id, "path": relative, "state": "applied"}

    def proposal_reject(self, agent: str, proposal_id: str, reason: str = "") -> dict:
        self.require_agent(agent)
        with self.conn:
            self.conn.execute(
                "UPDATE proposals SET state='rejected' WHERE proposal_id=?",
                (proposal_id,))
        self.event("coord.proposal.rejected", agent, proposal=proposal_id,
                   reason=reason, session=agent)
        return {"proposal": proposal_id, "state": "rejected"}

    # ── halt / freeze / guard ───────────────────────────────────────────
    def halt(self, agent: str, reason: str) -> dict:
        with self.conn:
            self.conn.execute(
                "UPDATE halt SET active=1, reason=?, by_agent=?, created_utc=?, "
                "released_utc='' WHERE id=1", (reason, agent, utc_now()))
        self.event("coord.halt.set", agent, reason=reason, session=agent)
        return {"halt": True, "reason": reason}

    def resume(self, agent: str) -> dict:
        with self.conn:
            self.conn.execute(
                "UPDATE halt SET active=0, released_utc=? WHERE id=1", (utc_now(),))
        self.event("coord.halt.cleared", agent, session=agent)
        return {"halt": False}

    def freeze(self, agent: str, path: str, reason: str) -> dict:
        relative = self._resolve_path(path)
        with self.conn:
            self.conn.execute(
                "INSERT INTO freezes(path,reason,created_utc) VALUES (?,?,?) "
                "ON CONFLICT(path) DO UPDATE SET reason=excluded.reason, "
                "created_utc=excluded.created_utc, released_utc=''",
                (relative, reason, utc_now()))
        self.event("coord.freeze.set", agent, path=relative, reason=reason,
                   session=agent)
        return {"path": relative, "frozen": True}

    def unfreeze(self, agent: str, path: str) -> dict:
        relative = self._resolve_path(path)
        with self.conn:
            self.conn.execute(
                "UPDATE freezes SET released_utc=? WHERE path=?",
                (utc_now(), relative))
        self.event("coord.freeze.cleared", agent, path=relative, session=agent)
        return {"path": relative, "frozen": False}

    # ── build window ────────────────────────────────────────────────────
    def _active_build_window(self) -> sqlite3.Row | None:
        return self.conn.execute(
            "SELECT * FROM build_windows WHERE closed_utc='' "
            "ORDER BY opened_utc DESC LIMIT 1").fetchone()

    def build_windows_active(self) -> list[dict]:
        return [dict(row) for row in self.conn.execute(
            "SELECT * FROM build_windows WHERE closed_utc='' "
            "ORDER BY opened_utc")]

    def _build_window_for_path(self, path: str) -> sqlite3.Row | None:
        for row in self.conn.execute(
                "SELECT * FROM build_windows WHERE closed_utc='' "
                "ORDER BY opened_utc"):
            try:
                paths = json.loads(row["paths"] or "[]")
            except (TypeError, json.JSONDecodeError):
                continue
            for frozen in paths:
                if path == frozen or path.startswith(str(frozen).rstrip("/") + "/"):
                    return row
        return None

    def build_window_begin(self, agent: str, reason: str,
                           paths: list[str] | None = None,
                           request_id: str = "") -> dict:
        self.require_agent(agent)
        existing = self._active_build_window()
        if existing:
            return {"id": existing["id"], "active": True, "existing": True,
                    "reason": existing["reason"],
                    "paths": json.loads(existing["paths"] or "[]")}
        candidates = list(paths or ["src", "include", "config", "devscripts",
                                    "shaders", "external"])
        roots: list[str] = []
        for raw in candidates:
            relative = self._resolve_path(raw)
            if (ROOT / relative).exists() and relative not in roots:
                roots.append(relative)
        if not roots:
            raise CoordError(
                "build window has no existing source roots to block", 2)
        window_id = f"build-window-{uuid.uuid4().hex[:12]}"
        stamp = utc_now()
        with self.conn:
            self.conn.execute(
                "INSERT INTO build_windows(id,reason,paths,request_id,"
                "opened_by,opened_utc) VALUES (?,?,?,?,?,?)",
                (window_id, reason, json.dumps(roots), request_id, agent, stamp))
        self.event("coord.build_window.opened", agent, window=window_id,
                   paths=roots, reason=reason, request_id=request_id)
        return {"id": window_id, "active": True, "existing": False,
                "reason": reason, "paths": roots,
                "request_id": request_id, "opened_utc": stamp}

    def build_window_end(self, agent: str, window_id: str = "") -> dict:
        self.require_agent(agent)
        row = self._active_build_window()
        if row is None:
            return {"active": False, "released": 0}
        if window_id and str(row["id"]) != window_id:
            raise CoordError(
                f"build window {window_id} is not the active window {row['id']}", 2)
        roots = json.loads(row["paths"] or "[]")
        with self.conn:
            self.conn.execute(
                "UPDATE build_windows SET closed_utc=? WHERE id=?",
                (utc_now(), row["id"]))
        self.event("coord.build_window.closed", agent, window=row["id"],
                   paths=roots)
        return {"id": row["id"], "active": False, "released": len(roots)}

    def guard(self, agent: str, staged: bool = False,
              paths: list[str] | None = None) -> dict:
        targets = list(paths or [])
        if staged:
            result = subprocess.run(
                ["git", "diff", "--cached", "--name-only", "-z"], cwd=ROOT,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                **hidden_subprocess_kwargs())
            if result.returncode != 0:
                raise CoordError("cannot read staged files", 4)
            targets.extend(item for item in result.stdout.decode(
                "utf-8", errors="replace").split("\0") if item)
        blocked: list[dict] = []
        halted = self._halted()
        if halted:
            blocked.append({"kind": "halt", "reason": halted["reason"]})
        for raw in targets:
            relative = self._resolve_path(raw)
            window = self._build_window_for_path(relative)
            if window:
                blocked.append({"kind": "build_window", "path": relative,
                                "id": window["id"],
                                "reason": window["reason"]})
            frozen = self._frozen(relative)
            if frozen:
                blocked.append({"kind": "freeze", "path": relative,
                                "reason": frozen["reason"]})
            lease = self._active_lease(relative)
            if lease and lease["holder"] != agent:
                blocked.append({"kind": "lease", "path": relative,
                                "holder": lease["holder"],
                                "expires_utc": lease["expires_utc"]})
        return {"ok": not blocked, "blocked": blocked, "checked": targets}

    def status(self, agent: str = "") -> dict:
        self._sweep(agent)
        halt = self._halted()
        unread = 0
        if agent:
            unread = self._unread_count(agent)
        return {
            "halt": dict(halt) if halt else None,
            "freezes": [dict(row) for row in self.conn.execute(
                "SELECT * FROM freezes WHERE released_utc='' ORDER BY path")],
            "build_windows": self.build_windows_active(),
            "agents": [dict(row) for row in self.conn.execute(
                "SELECT agent,task,status,pid,last_seen_utc,parent,cohort,capabilities FROM agents ORDER BY agent")],
            "leases": [dict(row) for row in self.conn.execute(
                "SELECT * FROM leases WHERE state='active' ORDER BY path")],
            "shared": [dict(row) for row in self.conn.execute(
                "SELECT * FROM shared_files WHERE state IN ('pending','accepted') "
                "ORDER BY path")],
            "conflicts": [dict(row) for row in self.conn.execute(
                "SELECT * FROM conflicts WHERE state='open' ORDER BY id")],
            "decisions": self.decisions(10),
            "activity": [dict(row) for row in self.conn.execute(
                "SELECT * FROM activity ORDER BY agent")],
            "issues": [dict(row) for row in self.conn.execute(
                "SELECT id,title,kind,state,severity,priority,owner,summary,"
                "deferred_reason,deferred_until,updated_utc FROM issues "
                "WHERE state NOT IN ('done','cancelled') ORDER BY updated_utc DESC")],
            "proof": self.proof_status(),
            "build_requests": self.build_list(),
            "build_owner": self.build_owner(),
            "runtimes": self.runtime_list(),
            "work": self.work_list(active_only=True),
            "user_context": self.user_context_list(limit=10),
            "unread": unread,
        }

    def message_view(self, message_id: str) -> dict:
        row = self.conn.execute(
            "SELECT * FROM messages WHERE msg_id=?", (message_id,)).fetchone()
        if row is None:
            raise CoordError(f"unknown message {message_id}", 2)
        return dict(row)


def coordination_brief(agent: str = "") -> dict:
    """Read-only summary used by the dev-loop status hook."""
    configured = os.environ.get("MIMITA_COORD_ROOT", "").strip()
    root = (Path(configured) if configured else ROOT / ".dev" / "agent-coord")
    root = resolve_within(ROOT, root, label="coordination root")
    if not (root / "brain.db").is_file():
        return {}
    store = CoordStore(root, publish_docs=False)
    try:
        data = store.status(agent)
        data["latest_message"] = None
        rows = store.conn.execute(
            "SELECT msg_id, sender, subject, created_utc FROM messages "
            "ORDER BY id DESC LIMIT 1").fetchone()
        if rows:
            data["latest_message"] = dict(rows)
        return data
    finally:
        store.close()


def coordination_message(message_id: str) -> dict:
    store = CoordStore(publish_docs=False)
    try:
        return store.message_view(message_id)
    finally:
        store.close()


def format_brief(brief: dict) -> str:
    if not brief:
        return "[COORD] no coordination state"
    halt = brief.get("halt") or {}
    conflicts = brief.get("conflicts") or []
    leases = brief.get("leases") or []
    decisions = brief.get("decisions") or []
    activity = {row.get("agent"): row for row in (brief.get("activity") or [])}
    issues = brief.get("issues") or []
    agents = brief.get("agents") or []
    proof = brief.get("proof") or {}
    proofs = proof.get("proofs") or []
    unproven = sum(1 for row in proofs
                   if row.get("result") not in {"proven", "exempt"})
    contexts = brief.get("user_context") or []
    line = (f"[COORD] unread={brief.get('unread', 0)} "
            f"contexts={len(contexts)} "
            f"conflicts={len(conflicts)} leases={len(leases)} "
            f"agents={len(agents)} open_issues={len(issues)} "
            f"unproven={unproven} stale={proof.get('stale', 0)} "
            f"halt={'yes' if halt.get('active') else 'no'}")
    if decisions:
        current = decisions[0]
        line += f" decision={current.get('decision_id')} task={current.get('task_id') or '-'}"
    lines = [line]
    for agent in agents[:8]:
        act = activity.get(agent.get("agent"), {})
        parts = [f"agent={agent.get('agent')}", f"status={agent.get('status')}"]
        if act.get("phase"):
            parts.append(f"phase={act['phase']}")
        if act.get("build_id"):
            parts.append(f"build={act['build_id']}")
        if act.get("run_id"):
            parts.append(f"run={act['run_id']}")
        if act.get("blocker"):
            parts.append(f"blocker={act['blocker']}")
        if act.get("wait_reason"):
            parts.append(f"wait={act['wait_reason']}")
        lines.append("[BOARD] " + " ".join(parts))
    for context in contexts[:2]:
        lines.append(f"[USER] {context.get('context_id')} "
                     f"priority={context.get('priority')} "
                     f"issue={context.get('canonical_issue_id') or '-'} "
                     f"{context.get('quote', '')[:140]}")
    for issue in issues[:5]:
        lines.append(f"[ISSUE] {issue.get('id')} {issue.get('state')} "
                     f"kind={issue.get('kind')} owner={issue.get('owner') or '-'} "
                     f"{issue.get('summary') or issue.get('title') or ''}")
    for row in proofs:
        if row.get("result") in {"proven", "exempt"}:
            continue
        lines.append(f"[PROOF] task={row.get('task_id')} "
                     f"result={row.get('result')} "
                     f"reason={row.get('reason') or '-'}")
    return "\n".join(lines)


# ── CLI ──────────────────────────────────────────────────────────────────
def _agent_arg(args: argparse.Namespace, required: bool = True) -> str:
    agent = (getattr(args, "agent", "") or os.environ.get("MIMITA_AGENT_ID", "")).strip()
    if required and not agent:
        raise CoordError("--agent or MIMITA_AGENT_ID is required", 2)
    return agent


def _print(value: object, as_json: bool = False) -> None:
    if as_json:
        print(json.dumps(value, indent=2, sort_keys=True))
    elif isinstance(value, str):
        print(value)
    else:
        print(json.dumps(value, indent=2, sort_keys=True))


def _paths(value: list[str] | None) -> list[str]:
    return list(value or [])


def create_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="MiMITA shared agent coordination brain")
    parser.add_argument("--root", default="", help="coordination state root")
    parser.add_argument("--json", action="store_true", help="print JSON")
    parser.add_argument("--agent", default="", help="agent name; defaults to MIMITA_AGENT_ID")
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("begin")
    p.add_argument("--task", default="")
    p.add_argument("--issue", default="")
    p.add_argument("--parent", default="")
    p.add_argument("--cohort", default="")
    p.add_argument("--model", default="")
    p.add_argument("--effort", default="")
    p.add_argument("--capability", action="append", default=[])
    p = sub.add_parser("end")
    p = sub.add_parser("sync")
    p.add_argument("--peek", action="store_true")
    p = sub.add_parser("status")
    p = sub.add_parser("inbox")
    p.add_argument("--all", action="store_true")

    p = sub.add_parser("announce")
    p.add_argument("--purpose", default="")
    p.add_argument("--paths", nargs="*", default=[])
    p.add_argument("--minutes", type=float, default=60.0)

    p = sub.add_parser("send")
    p.add_argument("--to", required=True)
    p.add_argument("--subject", default="")
    p.add_argument("body")
    p.add_argument("--kind", default="message")
    p.add_argument("--paths", nargs="*", default=[])
    p.add_argument("--requires-response", action="store_true")
    p.add_argument("--minutes", type=float, default=0.0)
    p.add_argument("--reply-to", default="")
    p.add_argument("--thread", default="")
    p.add_argument("--issue", default="",
                   help="append this message to the issue discussion")

    p = sub.add_parser("ask")
    p.add_argument("--to", required=True)
    p.add_argument("--subject", default="")
    p.add_argument("body")
    p.add_argument("--wait", type=float, default=0.0,
                   help="bounded seconds; 0 returns immediately")
    p.add_argument("--minutes", type=float, default=DEFAULT_QUESTION_MINUTES)
    p.add_argument("--issue", default="",
                   help="append this question to the issue discussion")

    p = sub.add_parser("reply")
    p.add_argument("message_id")
    p.add_argument("body")
    p.add_argument("--issue", default="",
                   help="append this reply to the issue discussion")

    p = sub.add_parser("wait")
    p.add_argument("--timeout", type=float, default=300.0)

    p = sub.add_parser("note")
    nsub = p.add_subparsers(dest="note_command", required=True)
    n = nsub.add_parser("add")
    n.add_argument("body")
    n.add_argument("--task", default="")
    n.add_argument("--tags", default="")
    n = nsub.add_parser("read")
    n.add_argument("--since", type=int, default=0)
    n.add_argument("--task", default="")
    n = nsub.add_parser("search")
    n.add_argument("text")

    p = sub.add_parser("directive")
    dsub = p.add_subparsers(dest="directive_command", required=True)
    d = dsub.add_parser("add")
    d.add_argument("text")
    d.add_argument("--task", default="")
    d.add_argument("--method", default="")
    d.add_argument("--source", default="agent")
    d.add_argument("--via", default="")
    d.add_argument("--priority", default="normal")

    p = sub.add_parser("task")
    tsub = p.add_subparsers(dest="task_command", required=True)
    t = tsub.add_parser("add")
    t.add_argument("task_id")
    t.add_argument("--title", default="")
    t.add_argument("--owner", default="")
    t.add_argument("--issue", default="")
    t.add_argument("--priority", default="normal")
    t.add_argument("--acceptance", default="")
    t = tsub.add_parser("owner")
    t.add_argument("task_id")
    t.add_argument("owner")
    t = tsub.add_parser("claim")
    t.add_argument("task_id")
    t = tsub.add_parser("dep")
    t.add_argument("task_id")
    t.add_argument("before_id")
    t = tsub.add_parser("method")
    t.add_argument("task_id")
    t.add_argument("method")
    t = tsub.add_parser("status")
    t.add_argument("task_id")
    t.add_argument("state")

    p = sub.add_parser("context")
    csub = p.add_subparsers(dest="context_command", required=True)
    c = csub.add_parser("add")
    c.add_argument("quote")
    c.add_argument("--source", default="user")
    c.add_argument("--session", default="")
    c.add_argument("--source-ref", default="")
    c.add_argument("--priority", default="normal")
    c.add_argument("--tags", nargs="*", default=[])
    c.add_argument("--issue", default="")
    c = csub.add_parser("list")
    c.add_argument("--limit", type=int, default=20)
    c.add_argument("--unread", action="store_true")
    c.add_argument("--high", action="store_true")
    c = csub.add_parser("ack")
    c.add_argument("context_id", nargs="?", default="")
    c = csub.add_parser("link")
    c.add_argument("context_id")
    c.add_argument("issue_id")
    c.add_argument("--related", action="store_true")
    c.add_argument("--reason", default="")
    c = csub.add_parser("move")
    c.add_argument("context_id")
    c.add_argument("issue_id")
    c.add_argument("--reason", required=True)
    c = csub.add_parser("lint")

    p = sub.add_parser("issue")
    isub = p.add_subparsers(dest="issue_command", required=True)
    i = isub.add_parser("add")
    i.add_argument("title")
    i.add_argument("--quote", default="")
    i.add_argument("--summary", default="")
    i.add_argument("--kind", default="bug")
    i.add_argument("--source", default="agent")
    i.add_argument("--via", default="")
    i.add_argument("--severity", default="normal")
    i.add_argument("--priority", default="normal")
    i.add_argument("--owner", default="")
    i.add_argument("--evidence", default="")
    i.add_argument("--id", default="")
    i.add_argument("--reproduction", default="")
    i.add_argument("--expected-behavior", default="")
    i.add_argument("--acceptance", default="")
    i.add_argument("--paths", nargs="*", default=[])
    i.add_argument("--dependencies", nargs="*", default=[])
    i.add_argument("--risk", default="")
    i.add_argument("--proof-expectation", default="")
    i.add_argument("--context", default="")
    i = isub.add_parser("intake")
    i.add_argument("title")
    i.add_argument("--quote", default="")
    i.add_argument("--source", default="user")
    i.add_argument("--source-ref", default="")
    i.add_argument("--session", default="")
    i.add_argument("--via", default="")
    i.add_argument("--kind", default="bug")
    i.add_argument("--severity", default="normal")
    i.add_argument("--priority", default="normal")
    i.add_argument("--summary", default="")
    i.add_argument("--context", default="")
    i.add_argument("--parent", default="")
    i.add_argument("--related", nargs="*", default=[])
    i.add_argument("--question", default="")
    i.add_argument("--tags", nargs="*", default=[])
    i.add_argument("--evidence", default="")
    i = isub.add_parser("stage")
    i.add_argument("issue_id")
    i.add_argument("stage", choices=WORKFLOW_STAGES)
    i = isub.add_parser("finding")
    fsub = i.add_subparsers(dest="finding_command", required=True)
    f = fsub.add_parser("add")
    f.add_argument("issue_id")
    f.add_argument("--section", required=True, choices=FINDING_SECTIONS)
    f.add_argument("--status", default="observed")
    f.add_argument("--body", default="")
    f.add_argument("--data", default="",
                   help="JSON object with structured finding fields")
    f.add_argument("--data-file", default="",
                   help="path to a JSON file with structured finding fields")
    f.add_argument("--supersedes", default="")
    f = fsub.add_parser("list")
    f.add_argument("issue_id")
    f.add_argument("--section", default="")
    f.add_argument("--limit", type=int, default=200)
    i = isub.add_parser("research")
    rsub = i.add_subparsers(dest="research_command", required=True)
    r = rsub.add_parser("check")
    r.add_argument("issue_id")
    r = rsub.add_parser("complete")
    r.add_argument("issue_id")
    r.add_argument("--summary", default="")
    r.add_argument("--not-needed-reason", default="")
    r = rsub.add_parser("status")
    r.add_argument("issue_id")
    i = isub.add_parser("render")
    i.add_argument("issue_id")
    i.add_argument("--out", default="")
    i.add_argument("--publish", action="store_true")
    i = isub.add_parser("list")
    i.add_argument("--state", default="")
    i.add_argument("--kind", default="")
    i.add_argument("--owner", default="")
    i.add_argument("--limit", type=int, default=100)
    i = isub.add_parser("show")
    i.add_argument("issue_id")
    i = isub.add_parser("brief")
    i.add_argument("issue_id")
    i.add_argument("--prompt", action="store_true",
                   help="print the self-contained do-issue prompt")
    i.add_argument("--cold", action="store_true",
                   help="include the append-only timeline and evidence list")
    i = isub.add_parser("time")
    i.add_argument("issue_id")
    i = isub.add_parser("review-queue")
    i.add_argument("--limit", type=int, default=100)
    i = isub.add_parser("milestone")
    msub = i.add_subparsers(dest="milestone_command", required=True)
    m = msub.add_parser("level1")
    m.add_argument("issue_id")
    m.add_argument("runtime_evidence_id")
    m.add_argument("regression_attempt_id", type=int)
    m = msub.add_parser("human-accept")
    m.add_argument("issue_id")
    m.add_argument("runtime_evidence_id")
    m.add_argument("--reviewer", required=True)
    m.add_argument("--note", required=True)
    i = isub.add_parser("age")
    i.add_argument("issue_id")
    i = isub.add_parser("timeline")
    i.add_argument("issue_id")
    i.add_argument("--limit", type=int, default=50)
    i = isub.add_parser("report")
    i.add_argument("--aged", action="store_true")
    i.add_argument("--limit", type=int, default=50)
    i = isub.add_parser("attempt")
    asub = i.add_subparsers(dest="attempt_command", required=True)
    a = asub.add_parser("add")
    a.add_argument("issue_id")
    a.add_argument("--hypothesis", default="")
    a.add_argument("--files", nargs="*", default=[])
    a.add_argument("--build-id", default="")
    a.add_argument("--game-generation", type=int, default=0)
    a.add_argument("--run-id", default="")
    a.add_argument("--result", default="unknown",
                   choices=["pass", "fail", "blocked", "unknown"])
    a.add_argument("--first-error", default="")
    a.add_argument("--evidence-path", default="")
    a.add_argument("--next-step", default="")
    a.add_argument("--lesson", default="")
    a.add_argument("--source", default="manual",
                   help="manual, build, run, proof, invariant")
    a.add_argument("--ref", default="",
                   help="dedupe key for automatic sources")
    a = asub.add_parser("list")
    a.add_argument("issue_id")
    a.add_argument("--limit", type=int, default=20)
    i = isub.add_parser("repair")
    i.add_argument("issue_id")
    i = isub.add_parser("metrics")
    i.add_argument("--limit", type=int, default=200)
    i = isub.add_parser("triage")
    i.add_argument("issue_id")
    i.add_argument("--summary", default="")
    i.add_argument("--owner", default="")
    i.add_argument("--priority", default="")
    i = isub.add_parser("assign")
    i.add_argument("issue_id")
    i.add_argument("owner")
    i = isub.add_parser("plan-ready")
    i.add_argument("issue_id")
    i.add_argument("--packet", required=True)
    i.add_argument("--estimate-hours", type=float, default=0.0)
    i.add_argument("--next-check", required=True)
    i = isub.add_parser("defer")
    i.add_argument("issue_id")
    i.add_argument("--reason", required=True)
    i.add_argument("--until", default="")
    i = isub.add_parser("clarify")
    i.add_argument("issue_id")
    i.add_argument("--question", required=True)
    i = isub.add_parser("close")
    i.add_argument("issue_id")
    i.add_argument("--resolution", required=True)
    i.add_argument("--evidence", default="")
    i = isub.add_parser("exempt")
    i.add_argument("issue_id")
    i.add_argument("--reason", required=True)
    i.add_argument("--paths", nargs="*", default=[])
    i = isub.add_parser("quote")
    i.add_argument("issue_id")
    i.add_argument("quote")
    i.add_argument("--supports", default="")
    i = isub.add_parser("suggest")
    i.add_argument("issue_id")
    i.add_argument("body")
    i = isub.add_parser("review")
    i.add_argument("issue_id")
    i.add_argument("--verdict", required=True)
    i.add_argument("--body", default="")
    i = isub.add_parser("link-task")
    i.add_argument("issue_id")
    i.add_argument("task_id")
    i.add_argument("--step", type=int, default=0)
    i = isub.add_parser("context")
    i.add_argument("issue_id")
    i.add_argument("--reproduction", default=None)
    i.add_argument("--expected-behavior", default=None)
    i.add_argument("--acceptance", default=None)
    i.add_argument("--paths", nargs="*", default=None)
    i.add_argument("--build", default=None)
    i.add_argument("--run", default=None)
    i.add_argument("--evidence", default=None)
    i.add_argument("--dependencies", nargs="*", default=None)
    i.add_argument("--risk", default=None)
    i.add_argument("--proof-expectation", default=None)
    i.add_argument("--user-context", default=None)
    i = isub.add_parser("lint")
    i.add_argument("--limit", type=int, default=200)
    i = isub.add_parser("readiness")
    i.add_argument("issue_id")
    i = isub.add_parser("needs-info")
    i.add_argument("--limit", type=int, default=100)

    p = sub.add_parser("proof")
    psub = p.add_subparsers(dest="proof_command", required=True)
    q = psub.add_parser("record")
    q.add_argument("issue_id")
    q.add_argument("--kind", choices=("integration", "unit"), default="integration")
    q.add_argument("--generation", type=int, default=0)
    q.add_argument("--runtime", default="")
    q.add_argument("--run-id", default="")
    q.add_argument("--server-journal", default="")
    q.add_argument("--client-journal", default="")
    q.add_argument("--event", action="append", default=[])
    q.add_argument("--dll", default="")
    q = psub.add_parser("verify")
    q.add_argument("evidence_id")
    q = psub.add_parser("list")
    q.add_argument("--issue", default="")
    q = psub.add_parser("task-add")
    q.add_argument("task_id")
    q.add_argument("--paths", nargs="*", default=[])
    q.add_argument("--build-id", default="")
    q.add_argument("--generation", type=int, default=0)
    q.add_argument("--run-id", default="")
    q.add_argument("--journal", default="")
    q.add_argument("--event", default="")
    q.add_argument("--field", default="")
    q = psub.add_parser("task-verify")
    q.add_argument("proof_id")
    q = psub.add_parser("exempt")
    q.add_argument("task_id")
    q.add_argument("--reason", required=True)
    q.add_argument("--paths", nargs="*", default=[])
    q = psub.add_parser("status")
    p = sub.add_parser("trace")
    p.add_argument("issue_id")

    p = sub.add_parser("work")
    wsub = p.add_subparsers(dest="work_command", required=True)
    w = wsub.add_parser("start")
    w.add_argument("--task", default="")
    w.add_argument("--issue", default="")
    w.add_argument("--message", default="")
    w.add_argument("--notes", default="")
    w = wsub.add_parser("phase")
    w.add_argument("session_id")
    w.add_argument("name")
    w.add_argument("--wait-reason", default="")
    w.add_argument("--build-id", default="")
    w.add_argument("--run-id", default="")
    w.add_argument("--notes", default="")
    w = wsub.add_parser("wait")
    w.add_argument("--phase", default="build_wait")
    w.add_argument("--wait-reason", required=True)
    w.add_argument("--build-id", default="")
    w.add_argument("--run-id", default="")
    w.add_argument("--notes", default="")
    w = wsub.add_parser("resume")
    w.add_argument("--notes", default="")
    w = wsub.add_parser("end")
    w.add_argument("session_id")
    w.add_argument("--state", default="done")
    w.add_argument("--notes", default="")
    w = wsub.add_parser("status")
    w.add_argument("session_id")
    w = wsub.add_parser("list")
    w.add_argument("--active", action="store_true")
    w = wsub.add_parser("summary")
    w.add_argument("--issue", default="")

    p = sub.add_parser("time")
    tsub = p.add_subparsers(dest="time_command", required=True)
    t = tsub.add_parser("report")
    t.add_argument("--by-issue", action="store_true", default=False)
    t.add_argument("--by-agent", action="store_true", default=False)
    t.add_argument("--limit", type=int, default=50)
    p = sub.add_parser("activity")
    asub = p.add_subparsers(dest="activity_command", required=True)
    a = asub.add_parser("set")
    a.add_argument("--task", default="")
    a.add_argument("--issue", default="")
    a.add_argument("--phase", default="")
    a.add_argument("--activity", default="")
    a.add_argument("--paths", nargs="*", default=[])
    a.add_argument("--build-id", default="")
    a.add_argument("--game-generation", type=int, default=0)
    a.add_argument("--run-id", default="")
    a.add_argument("--blocker", default="")
    a.add_argument("--next-step", default="")
    a.add_argument("--wait-reason", default="")
    p = sub.add_parser("board")
    p = sub.add_parser("next")
    p.add_argument("--claim", action="store_true")
    p.add_argument("--mode", choices=("work", "waiting"), default="work",
                   help="waiting returns proof/context repair work")
    p = sub.add_parser("observe")
    p.add_argument("issue_id")
    p = sub.add_parser("wake-check")
    p = sub.add_parser("build")
    bsub = p.add_subparsers(dest="build_command", required=True)
    b = bsub.add_parser("request")
    b.add_argument("--kind", choices=("integration", "preview"),
                   default="integration")
    b.add_argument("--issue", default="")
    b.add_argument("--base-generation", type=int, default=0)
    b.add_argument("--paths", nargs="*", default=[])
    b.add_argument("--overlay", nargs="*", default=[])
    b.add_argument("--priority", default="normal")
    b.add_argument("--cohort", default="")
    b.add_argument("--why", default="")
    b.add_argument("--expected-seconds", type=int, default=0)
    b.add_argument("--snapshot-fingerprint", default="")
    b.add_argument("--allow-redundant", action="store_true")
    b.add_argument("--auto", action="store_true",
                   help="create and evaluate auto-approval immediately")
    b.add_argument("--dry-run", action="store_true")
    b.add_argument("--simulate", default="",
                   choices=("", "no_peers", "peers_idle", "peer_active",
                            "path_lease", "build_in_progress", "build_idle",
                            "pressure"))
    b.add_argument("--ttl-minutes", type=float, default=5.0)
    b.add_argument("--stale-minutes", type=float, default=30.0)
    b.add_argument("--max-cpu", type=float, default=90.0)
    b.add_argument("--min-ram-mb", type=float, default=1024.0)
    b = bsub.add_parser("list")
    b.add_argument("--status", default="")
    b = bsub.add_parser("owner")
    b.add_argument("--set", default="")
    b = bsub.add_parser("approve")
    b.add_argument("request_id")
    b.add_argument("--reason", default="")
    b.add_argument("--role", default="peer")
    b = bsub.add_parser("reject")
    b.add_argument("request_id")
    b.add_argument("--reason", default="")
    b = bsub.add_parser("release")
    b.add_argument("request_id")
    b.add_argument("--reason", required=True)
    b = bsub.add_parser("auto-approve")
    b.add_argument("request_id")
    b.add_argument("--dry-run", action="store_true")
    b.add_argument("--simulate", default="",
                   choices=("", "no_peers", "peers_idle", "peer_active",
                            "path_lease", "build_in_progress", "build_idle",
                            "pressure"))
    b.add_argument("--ttl-minutes", type=float, default=5.0)
    b.add_argument("--stale-minutes", type=float, default=30.0)
    b.add_argument("--no-ask-peers", action="store_true")
    b.add_argument("--no-response", action="store_true",
                   help="approve after two recorded asks with no objection")
    b.add_argument("--max-cpu", type=float, default=90.0)
    b.add_argument("--min-ram-mb", type=float, default=1024.0)
    b = bsub.add_parser("policy")
    b.add_argument("request_id")
    b.add_argument("--simulate", default="",
                   choices=("", "no_peers", "peers_idle", "peer_active",
                            "path_lease", "build_in_progress", "build_idle",
                            "pressure"))
    b.add_argument("--ttl-minutes", type=float, default=5.0)
    b.add_argument("--stale-minutes", type=float, default=30.0)
    b.add_argument("--max-cpu", type=float, default=90.0)
    b.add_argument("--min-ram-mb", type=float, default=1024.0)
    b = bsub.add_parser("wait")
    b.add_argument("request_id")
    b.add_argument("--reason", required=True)
    b.add_argument("--seconds", type=float, default=0.0)
    b = bsub.add_parser("window")
    b.add_argument("action", choices=("begin", "end", "status"))
    b.add_argument("--reason", default="")
    b.add_argument("--paths", nargs="*", default=[])
    b.add_argument("--request-id", default="")
    b.add_argument("--id", default="")
    p = sub.add_parser("runtime")
    rsub = p.add_subparsers(dest="runtime_command", required=True)
    r = rsub.add_parser("register")
    r.add_argument("runtime_id")
    r.add_argument("--cohort", default="")
    r.add_argument("--issue", default="")
    r.add_argument("--generation", type=int, default=0)
    r.add_argument("--dll", default="")
    r.add_argument("--dll-sha", default="")
    r.add_argument("--run-id", default="")
    r.add_argument("--server-pid", type=int, default=0)
    r.add_argument("--client-pids", nargs="*", type=int, default=[])
    r.add_argument("--server-journal", default="")
    r.add_argument("--client-journals", nargs="*", default=[])
    r.add_argument("--state", default="starting")
    r = rsub.add_parser("list")
    r.add_argument("--state", default="")
    r = rsub.add_parser("update")
    r.add_argument("runtime_id")
    r.add_argument("state")

    p = sub.add_parser("conflict")
    csub = p.add_subparsers(dest="conflict_command", required=True)
    c = csub.add_parser("list")
    c.add_argument("--all", action="store_true")
    c = csub.add_parser("review")
    c.add_argument("conflict_id")

    p = sub.add_parser("option")
    osub = p.add_subparsers(dest="option_command", required=True)
    o = osub.add_parser("add")
    o.add_argument("conflict_id")
    o.add_argument("title")
    o.add_argument("--tradeoffs", default="")
    o.add_argument("--patch", default="")

    p = sub.add_parser("vote")
    p.add_argument("conflict_id")
    p.add_argument("option_id")
    p.add_argument("--rationale", default="")

    p = sub.add_parser("decision")
    dsub = p.add_subparsers(dest="decision_command", required=True)
    d = dsub.add_parser("record")
    d.add_argument("task_id")
    d.add_argument("chosen")
    d.add_argument("--conflict", default="")
    d.add_argument("--rationale", default="")
    d.add_argument("--tradeoffs", default="")
    d.add_argument("--rejected", nargs="*", default=[])
    d.add_argument("--paths", nargs="*", default=[])
    d.add_argument("--dissent", nargs="*", default=[])
    d.add_argument("--supersedes", default="")
    d = dsub.add_parser("list")
    d.add_argument("--limit", type=int, default=20)

    p = sub.add_parser("shared")
    ssub = p.add_subparsers(dest="shared_command", required=True)
    s = ssub.add_parser("begin")
    s.add_argument("path")
    s.add_argument("--with", dest="with_agents", action="append", default=[])
    s.add_argument("--regions", required=True,
                   help="JSON object mapping participant to region names, or a file")
    s = ssub.add_parser("accept")
    s.add_argument("shared_id")
    s = ssub.add_parser("end")
    s.add_argument("shared_id")

    p = sub.add_parser("edit")
    esub = p.add_subparsers(dest="edit_command", required=True)
    e = esub.add_parser("begin")
    e.add_argument("path")
    e.add_argument("--region", default="")
    e.add_argument("--hash", default="")
    e.add_argument("--minutes", type=float, default=DEFAULT_TTL_MINUTES)
    e.add_argument("--task", default="")
    e = esub.add_parser("propose")
    e.add_argument("path")
    e.add_argument("--region", required=True)
    e.add_argument("--patch", required=True,
                   help="repository-local patch file prepared outside the leased source file")
    e.add_argument("--summary", required=True)
    e = esub.add_parser("commit")
    e.add_argument("path")
    e.add_argument("--hash", default="")
    e = esub.add_parser("abort")
    e.add_argument("path")

    p = sub.add_parser("proposal")
    psub = p.add_subparsers(dest="proposal_command", required=True)
    q = psub.add_parser("create")
    q.add_argument("path")
    q.add_argument("--to", required=True)
    q.add_argument("--patch", required=True)
    q = psub.add_parser("show")
    q.add_argument("proposal_id")
    q = psub.add_parser("apply")
    q.add_argument("proposal_id")
    q = psub.add_parser("reject")
    q.add_argument("proposal_id")
    q.add_argument("--reason", default="")

    p = sub.add_parser("halt")
    p.add_argument("--reason", default="")
    p = sub.add_parser("resume")
    p = sub.add_parser("freeze")
    p.add_argument("path")
    p.add_argument("--reason", default="")
    p = sub.add_parser("unfreeze")
    p.add_argument("path")
    p = sub.add_parser("guard")
    p.add_argument("--staged", action="store_true")
    p.add_argument("--paths", nargs="*", default=[])
    return parser


def _load_regions(value: str) -> dict[str, list[str]]:
    text = value
    path = Path(value)
    if not path.is_absolute():
        path = ROOT / path
    if path.is_file():
        text = path.read_text(encoding="utf-8")
    data = json.loads(text)
    if not isinstance(data, dict):
        raise CoordError("--regions must be a JSON object", 2)
    return {str(key): [str(item) for item in (value or [])]
            for key, value in data.items()}


def run(args: argparse.Namespace) -> object:
    needs_agent = args.command not in {"status", "conflict", "guard", "board",
                                      "trace", "observe"}
    if args.command == "decision" and args.decision_command == "list":
        needs_agent = False
    if args.command == "proof" and args.proof_command in {"list", "status"}:
        needs_agent = False
    if args.command == "issue" and (
            args.issue_command in {"list", "show", "readiness", "needs-info",
                                   "brief", "lint", "metrics", "render"} or
            (args.issue_command == "attempt" and
             getattr(args, "attempt_command", "") == "list") or
            (args.issue_command == "finding" and
             getattr(args, "finding_command", "") == "list") or
            (args.issue_command == "research" and
             getattr(args, "research_command", "") == "status")):
        needs_agent = False
    if args.command == "context" and args.context_command in {"list", "lint"}:
        needs_agent = False
    if args.command == "work" and args.work_command in {
            "status", "list", "summary"}:
        needs_agent = False
    if args.command == "build" and (
            args.build_command == "list" or
            (args.build_command == "owner" and not args.set)):
        needs_agent = False
    if args.command == "runtime" and args.runtime_command == "list":
        needs_agent = False
    agent = _agent_arg(args, required=needs_agent)
    store = CoordStore(Path(args.root) if args.root else None,
                       repo_root=ROOT)
    try:
        store._sweep_owner_claims(agent or "system")
        command = args.command
        if command == "begin":
            return store.begin(agent, args.task, issue_id=args.issue,
                               parent=args.parent,
                               cohort=args.cohort,
                               model_id=args.model,
                               reasoning_effort=args.effort,
                               capabilities=args.capability)
        if command == "end":
            return store.end(agent)
        if command == "sync":
            return store.sync(agent, mark_read=not args.peek)
        if command == "status":
            return store.status(agent)
        if command == "inbox":
            return store.inbox(agent, unread_only=not args.all)
        if command == "context":
            if args.context_command == "add":
                return store.user_context_add(
                    agent, args.quote, source=args.source,
                    session=args.session, source_ref=args.source_ref,
                    priority=args.priority, tags=args.tags, issue_id=args.issue)
            if args.context_command == "list":
                return store.user_context_list(
                    agent, limit=args.limit, unread_only=args.unread,
                    high_priority_only=args.high)
            if args.context_command == "ack":
                return store.user_context_ack(agent, args.context_id)
            if args.context_command == "link":
                return store.user_context_link(
                    agent, args.context_id, args.issue_id,
                    relation="related" if args.related else "primary",
                    reason=args.reason)
            if args.context_command == "move":
                return store.user_context_move(
                    agent, args.context_id, args.issue_id, args.reason)
            return store.user_context_lint()
        if command == "announce":
            return store.send(agent, "all", "intent: " + (args.purpose or "working"),
                              args.purpose or "working", kind="announce",
                              paths=_paths(args.paths))
        if command == "send":
            return store.send(agent, args.to, args.subject, args.body,
                              kind=args.kind, paths=_paths(args.paths),
                              requires_response=args.requires_response,
                              due_minutes=args.minutes, reply_to=args.reply_to,
                              thread=args.thread, issue_id=args.issue)
        if command == "ask":
            sent = store.send(agent, args.to, args.subject, args.body,
                              kind="question", requires_response=True,
                              due_minutes=args.minutes, issue_id=args.issue)
            if args.wait > 0:
                answer = store.wait_for_answer(agent, sent["message"], args.wait)
                return {"sent": sent, "answer": answer, "timed_out": answer is None}
            return sent
        if command == "reply":
            return store.reply(agent, args.message_id, args.body,
                               issue_id=args.issue)
        if command == "wait":
            deadline = time.monotonic() + max(0.0, args.timeout)
            while time.monotonic() < deadline:
                messages = store.inbox(agent, unread_only=True)
                if messages:
                    return {"messages": messages}
                time.sleep(0.25)
            return {"messages": [], "timed_out": True}
        if command == "note":
            if args.note_command == "add":
                return store.note_add(agent, args.body, task_id=args.task,
                                      tags=args.tags)
            if args.note_command == "read":
                return store.note_read(args.since, args.task)
            return store.note_search(args.text)
        if command == "directive":
            return store.directive_add(agent, args.text, task_id=args.task,
                                       method=args.method, source=args.source,
                                       via_agent=args.via, priority=args.priority)
        if command == "task":
            if args.task_command == "add":
                return store.task_add(
                    agent, args.task_id, args.title, args.owner,
                    issue_id=args.issue, priority=args.priority,
                    acceptance=args.acceptance)
            if args.task_command == "owner":
                return store.task_owner(agent, args.task_id, args.owner)
            if args.task_command == "claim":
                return store.task_claim(agent, args.task_id)
            if args.task_command == "dep":
                return store.task_dep(agent, args.task_id, args.before_id)
            if args.task_command == "method":
                return store.task_method(agent, args.task_id, args.method)
            return store.task_status(agent, args.task_id, args.state)
        if command == "issue":
            if args.issue_command == "add":
                evidence: object = {}
                if args.evidence:
                    try:
                        evidence = json.loads(args.evidence)
                    except json.JSONDecodeError:
                        evidence = {"text": args.evidence}
                return store.issue_add(
                    agent, args.title, quote=args.quote, summary=args.summary,
                    kind=args.kind, source=args.source, via_agent=args.via,
                    severity=args.severity, priority=args.priority,
                    owner=args.owner, evidence=evidence, issue_id=args.id,
                    reproduction=args.reproduction,
                    expected_behavior=args.expected_behavior,
                    acceptance=args.acceptance, paths=args.paths,
                    dependencies=args.dependencies, risk=args.risk,
                    proof_expectation=args.proof_expectation,
                    context_id=args.context)
            if args.issue_command == "intake":
                evidence: object = {}
                if args.evidence:
                    try:
                        evidence = json.loads(args.evidence)
                    except json.JSONDecodeError:
                        evidence = {"text": args.evidence}
                return store.issue_intake(
                    agent, args.title, quote=args.quote, source=args.source,
                    source_ref=args.source_ref, session=args.session,
                    via_agent=args.via, kind=args.kind, severity=args.severity,
                    priority=args.priority, summary=args.summary,
                    context_id=args.context, parent=args.parent,
                    related=args.related, question=args.question,
                    tags=args.tags, evidence=evidence)
            if args.issue_command == "stage":
                return store.issue_stage(agent, args.issue_id, args.stage)
            if args.issue_command == "finding":
                if args.finding_command == "add":
                    data: dict = {}
                    if args.data_file:
                        try:
                            loaded = json.loads(Path(args.data_file).read_text(
                                encoding="utf-8"))
                        except (OSError, json.JSONDecodeError) as error:
                            raise CoordError(
                                f"--data-file must be readable JSON: {error}", 2) from error
                        if not isinstance(loaded, dict):
                            raise CoordError(
                                "--data-file must contain a JSON object", 2)
                        data.update(loaded)
                    if args.data:
                        try:
                            loaded = json.loads(args.data)
                        except json.JSONDecodeError as error:
                            raise CoordError(
                                f"--data must be JSON: {error}", 2) from error
                        if not isinstance(loaded, dict):
                            raise CoordError("--data must be a JSON object", 2)
                        data.update(loaded)
                    return store.issue_finding_add(
                        agent, args.issue_id, args.section, args.body,
                        status=args.status, data=data,
                        supersedes=args.supersedes)
                return store.issue_finding_list(
                    args.issue_id, section=args.section, limit=args.limit)
            if args.issue_command == "research":
                if args.research_command == "check":
                    return store.issue_research_check(agent, args.issue_id)
                if args.research_command == "complete":
                    return store.issue_research_complete(
                        agent, args.issue_id, summary=args.summary,
                        not_needed_reason=args.not_needed_reason)
                return store.issue_research_status(args.issue_id)
            if args.issue_command == "render":
                return store.issue_render(
                    args.issue_id, out=args.out, publish=args.publish)
            if args.issue_command == "list":
                return store.issue_list(
                    state=args.state, kind=args.kind, owner=args.owner,
                    limit=args.limit)
            if args.issue_command == "show":
                return store.issue_show(args.issue_id)
            if args.issue_command == "brief":
                return store.issue_brief(args.issue_id, cold=args.cold)
            if args.issue_command == "time":
                return store.issue_time(args.issue_id)
            if args.issue_command == "review-queue":
                return store.issue_review_queue(limit=args.limit)
            if args.issue_command == "milestone":
                if args.milestone_command == "level1":
                    return store.issue_milestone_level1(
                        agent, args.issue_id,
                        runtime_evidence_id=args.runtime_evidence_id,
                        regression_attempt_id=args.regression_attempt_id)
                if args.milestone_command == "human-accept":
                    return store.issue_milestone_human_accept(
                        agent, args.issue_id,
                        runtime_evidence_id=args.runtime_evidence_id,
                        reviewer=args.reviewer, note=args.note)
            if args.issue_command == "age":
                return store.issue_age(args.issue_id)
            if args.issue_command == "timeline":
                return store.issue_timeline(args.issue_id, limit=args.limit)
            if args.issue_command == "report":
                return store.issue_report(aged=args.aged, limit=args.limit)
            if args.issue_command == "attempt":
                if args.attempt_command == "add":
                    return store.issue_attempt_add(
                        agent, args.issue_id, hypothesis=args.hypothesis,
                        files=args.files, build_id=args.build_id,
                        game_generation=args.game_generation,
                        run_id=args.run_id, result=args.result,
                        first_error=args.first_error,
                        evidence_path=args.evidence_path,
                        next_step=args.next_step, lesson=args.lesson,
                        source=args.source, ref=args.ref)
                if args.attempt_command == "list":
                    return store.issue_attempt_list(
                        args.issue_id, limit=args.limit)
            if args.issue_command == "repair":
                return store.issue_repair(agent, args.issue_id)
            if args.issue_command == "metrics":
                return store.issue_metrics(limit=args.limit)
            if args.issue_command == "triage":
                return store.issue_triage(
                    agent, args.issue_id, summary=args.summary,
                    owner=args.owner, priority=args.priority)
            if args.issue_command == "assign":
                return store.issue_assign(agent, args.issue_id, args.owner)
            if args.issue_command == "plan-ready":
                return store.issue_plan_ready(
                    agent, args.issue_id, packet=args.packet,
                    estimate_hours=args.estimate_hours,
                    next_check=args.next_check)
            if args.issue_command == "defer":
                return store.issue_defer(
                    agent, args.issue_id, args.reason, args.until)
            if args.issue_command == "clarify":
                return store.issue_clarify(
                    agent, args.issue_id, args.question)
            if args.issue_command == "close":
                return store.issue_close(
                    agent, args.issue_id, args.resolution, args.evidence)
            if args.issue_command == "exempt":
                return store.issue_exempt(
                    agent, args.issue_id, args.reason, args.paths)
            if args.issue_command == "quote":
                return store.issue_quote(
                    agent, args.issue_id, args.quote, args.supports)
            if args.issue_command == "suggest":
                return store.issue_suggest(agent, args.issue_id, args.body)
            if args.issue_command == "review":
                return store.issue_review(
                    agent, args.issue_id, args.verdict, args.body)
            if args.issue_command == "context":
                return store.issue_context(
                    agent, args.issue_id,
                    reproduction=args.reproduction,
                    expected_behavior=args.expected_behavior,
                    acceptance=args.acceptance, paths=args.paths,
                    related_build=args.build, related_run=args.run,
                    dependencies=args.dependencies, risk=args.risk,
                    proof_expectation=args.proof_expectation,
                    context_id=args.user_context,
                    evidence=(json.loads(args.evidence)
                              if args.evidence and args.evidence.lstrip().startswith(("{", "["))
                              else ({"text": args.evidence} if args.evidence else None)))
            if args.issue_command == "lint":
                return store.issue_lint(args.limit)
            if args.issue_command == "readiness":
                return store.issue_readiness(args.issue_id)
            if args.issue_command == "needs-info":
                return [
                    store.issue_readiness(row["id"])
                    for row in store.issue_list(limit=args.limit)
                    if not store.issue_readiness(row["id"])["ready"]]
            return store.issue_link_task(
                agent, args.issue_id, args.task_id, args.step)
        if command == "proof":
            if args.proof_command == "record":
                return store.evidence_record(
                    agent, args.issue_id, proof_kind=args.kind,
                    build_generation=args.generation, runtime_id=args.runtime,
                    run_id=args.run_id, server_journal=args.server_journal,
                    client_journal=args.client_journal,
                    required_events=args.event, dll_path=args.dll)
            if args.proof_command == "verify":
                return store.evidence_verify(agent, args.evidence_id)
            if args.proof_command == "task-add":
                return store.proof_add(
                    agent, args.task_id, paths=args.paths,
                    build_id=args.build_id, game_generation=args.generation,
                    run_id=args.run_id, journal_path=args.journal,
                    event=args.event, field_predicate=args.field)
            if args.proof_command == "task-verify":
                return store.proof_verify(agent, args.proof_id)
            if args.proof_command == "exempt":
                return store.proof_exempt(
                    agent, args.task_id, args.reason, args.paths)
            if args.proof_command == "status":
                return store.proof_status()
            return store.evidence_list(args.issue)
        if command == "trace":
            return store.issue_trace(args.issue_id)
        if command == "activity":
            return store.activity_set(
                agent, task_id=args.task, issue_id=args.issue,
                phase=args.phase, activity=args.activity, paths=args.paths,
                build_id=args.build_id,
                game_generation=args.game_generation, run_id=args.run_id,
                blocker=args.blocker, next_step=args.next_step,
                wait_reason=args.wait_reason)
        if command == "time":
            if args.time_command == "report":
                by_issue = args.by_issue or not args.by_agent
                by_agent = args.by_agent or not args.by_issue
                return store.time_report(
                    by_issue=by_issue, by_agent=by_agent, limit=args.limit)
        if command == "work":
            if args.work_command == "start":
                return store.work_start(
                    agent, task_id=args.task, issue_id=args.issue,
                    message_id=args.message, notes=args.notes)
            if args.work_command == "phase":
                return store.work_phase(
                    agent, args.session_id, args.name,
                    wait_reason=args.wait_reason, build_id=args.build_id,
                    run_id=args.run_id, notes=args.notes)
            if args.work_command == "wait":
                return store.work_wait(
                    agent, args.phase, wait_reason=args.wait_reason,
                    build_id=args.build_id, run_id=args.run_id,
                    notes=args.notes)
            if args.work_command == "resume":
                return store.work_resume(agent, notes=args.notes)
            if args.work_command == "end":
                return store.work_end(
                    agent, args.session_id, state=args.state, notes=args.notes)
            if args.work_command == "status":
                return store.work_status(args.session_id)
            if args.work_command == "list":
                return store.work_list(agent=agent, active_only=args.active)
            return store.work_summary(agent=agent, issue_id=args.issue)
        if command == "board":
            return store.board(agent=agent)
        if command == "next":
            if args.mode == "waiting":
                return store.waiting_work(agent)
            return store.next_work(agent, claim=args.claim)
        if command == "observe":
            return store.observe_issue(args.issue_id, agent)
        if command == "wake-check":
            return store.wake_check(agent)
        if command == "build":
            if args.build_command == "request":
                snapshot_fingerprint = str(
                    getattr(args, "snapshot_fingerprint", "") or "")
                snapshot_source = ""
                if not snapshot_fingerprint:
                    try:
                        from devscripts.dev_loop.source_snapshot import (
                            source_snapshot_fingerprint,
                        )
                        info = source_snapshot_fingerprint(ROOT)
                        snapshot_fingerprint = str(
                            info.get("fingerprint") or "")
                        snapshot_source = str(info.get("source") or "")
                    except Exception as error:  # noqa: BLE001
                        snapshot_source = f"error:{type(error).__name__}"
                created = store.build_request(
                    agent, kind=args.kind, issue_id=args.issue,
                    base_generation=args.base_generation, paths=args.paths,
                    overlay_paths=args.overlay, priority=args.priority,
                    cohort=args.cohort, why=args.why,
                    expected_seconds=args.expected_seconds,
                    snapshot_fingerprint=snapshot_fingerprint,
                    snapshot_source=snapshot_source,
                    allow_redundant=bool(
                        getattr(args, "allow_redundant", False)))
                if not args.auto:
                    return created
                if created.get("duplicate") or created.get("rejected"):
                    return {"request": created.get("request", ""),
                            "existing_request_id": created.get(
                                "existing_request_id", ""),
                            "created": created, "auto": None,
                            "approved": False,
                            "reason": created.get("reason", "")}
                decision = store.build_auto_approve(
                    agent, created["request"], ttl_minutes=args.ttl_minutes,
                    dry_run=args.dry_run, simulate=args.simulate,
                    stale_minutes=args.stale_minutes,
                    max_cpu=args.max_cpu, min_ram_mb=args.min_ram_mb)
                return {"request": created["request"], "created": created,
                        "auto": decision,
                        "approved": bool(decision.get("applied"))}
            if args.build_command == "list":
                return store.build_list(status=args.status)
            if args.build_command == "owner":
                return store.build_owner(args.set)
            if args.build_command == "approve":
                return store.build_approve(
                    agent, args.request_id, reason=args.reason,
                    role=args.role)
            if args.build_command == "reject":
                return store.build_reject(
                    agent, args.request_id, reason=args.reason)
            if args.build_command == "release":
                return store.build_release(
                    agent, args.request_id, reason=args.reason)
            if args.build_command == "auto-approve":
                return store.build_auto_approve(
                    agent, args.request_id, ttl_minutes=args.ttl_minutes,
                    dry_run=args.dry_run, simulate=args.simulate,
                    ask_peers=not args.no_ask_peers,
                    no_response=args.no_response,
                    stale_minutes=args.stale_minutes,
                    max_cpu=args.max_cpu, min_ram_mb=args.min_ram_mb)
            if args.build_command == "policy":
                return store.build_policy(
                    agent, args.request_id, ttl_minutes=args.ttl_minutes,
                    stale_minutes=args.stale_minutes,
                    max_cpu=args.max_cpu, min_ram_mb=args.min_ram_mb,
                    simulate=args.simulate)
            if args.build_command == "window":
                if args.action == "begin":
                    return store.build_window_begin(
                        agent, args.reason, args.paths, args.request_id)
                if args.action == "end":
                    return store.build_window_end(agent, args.id)
                return {"windows": store.build_windows_active()}
            return store.build_wait(
                agent, args.request_id, args.reason, args.seconds)
        if command == "runtime":
            if args.runtime_command == "register":
                return store.runtime_register(
                    agent, args.runtime_id, cohort=args.cohort,
                    issue_id=args.issue, generation=args.generation,
                    dll_path=args.dll, dll_sha256=args.dll_sha,
                    run_id=args.run_id, server_pid=args.server_pid,
                    client_pids=args.client_pids,
                    server_journal=args.server_journal,
                    client_journals=args.client_journals, state=args.state)
            if args.runtime_command == "list":
                return store.runtime_list(agent=agent, state=args.state)
            return store.runtime_update(agent, args.runtime_id, args.state)
        if command == "conflict":
            if args.conflict_command == "list":
                return store.conflict_list(open_only=not args.all)
            return store.review_text(args.conflict_id)
        if command == "option":
            return store.option_add(agent, args.conflict_id, args.title,
                                    args.tradeoffs, args.patch)
        if command == "vote":
            return store.vote(agent, args.conflict_id, args.option_id,
                              args.rationale)
        if command == "decision":
            if args.decision_command == "list":
                return store.decisions(args.limit)
            return store.decision_record(
                agent, args.task_id, args.chosen, conflict_id=args.conflict,
                rationale=args.rationale, tradeoffs=args.tradeoffs,
                rejected=args.rejected, affected_paths=args.paths,
                dissent=args.dissent, supersedes=args.supersedes)
        if command == "shared":
            if args.shared_command == "begin":
                regions = _load_regions(args.regions)
                return store.shared_begin(agent, args.path, args.with_agents, regions)
            if args.shared_command == "accept":
                return store.shared_accept(agent, args.shared_id)
            return store.shared_end(agent, args.shared_id)
        if command == "edit":
            if args.edit_command == "begin":
                return store.edit_begin(
                    agent, args.path, region=args.region, known_hash=args.hash,
                    minutes=args.minutes, task_id=args.task)
            if args.edit_command == "propose":
                return store.edit_propose(
                    agent, args.path, args.region, args.patch, args.summary)
            if args.edit_command == "commit":
                return store.edit_commit(agent, args.path, new_hash=args.hash)
            return store.edit_abort(agent, args.path)
        if command == "proposal":
            if args.proposal_command == "create":
                return store.proposal_create(agent, args.to, args.path, args.patch)
            if args.proposal_command == "show":
                return store.proposal_show(args.proposal_id)
            if args.proposal_command == "apply":
                return store.proposal_apply(agent, args.proposal_id)
            return store.proposal_reject(agent, args.proposal_id, args.reason)
        if command == "halt":
            return store.halt(agent, args.reason)
        if command == "resume":
            return store.resume(agent)
        if command == "freeze":
            return store.freeze(agent, args.path, args.reason)
        if command == "unfreeze":
            return store.unfreeze(agent, args.path)
        if command == "guard":
            result = store.guard(agent, args.staged, args.paths)
            if not result["ok"]:
                raise CoordError("coordination guard blocked: " +
                                 json.dumps(result["blocked"]), 2)
            return result
        raise CoordError(f"unknown command {command}", 2)
    finally:
        store.close()


def _normalize_global_options(argv: list[str]) -> list[str]:
    """Allow --agent/--json/--root after a subcommand without model-specific syntax."""
    values = list(argv)
    hoisted: list[str] = []
    remaining: list[str] = []
    index = 0
    while index < len(values):
        token = values[index]
        if token in ("--agent", "--root"):
            if index + 1 >= len(values):
                remaining.append(token)
                break
            hoisted.extend([token, values[index + 1]])
            index += 2
            continue
        if token == "--json":
            hoisted.append(token)
            index += 1
            continue
        remaining.append(token)
        index += 1
    return hoisted + remaining


def main(argv: list[str] | None = None) -> int:
    parser = create_parser()
    arguments = _normalize_global_options(
        list(sys.argv[1:] if argv is None else argv))
    args = parser.parse_args(arguments)
    try:
        result = run(args)
        if (args.command == "issue" and
                getattr(args, "issue_command", "") == "brief" and
                getattr(args, "prompt", False) and isinstance(result, dict)):
            print(result.get("prompt", ""))
            return 0
        if (args.command == "issue" and
                getattr(args, "issue_command", "") == "render" and
                isinstance(result, dict)):
            if args.json:
                _print(result, True)
            elif result.get("written"):
                print(result["written"])
            else:
                print(result.get("markdown", ""))
            return 0
        _print(result, args.json)
        if args.command == "wake-check" and isinstance(result, dict):
            return int(result.get("exit_code") or 0)
        return 0
    except CoordError as error:
        print(f"[AGENT COORD] {error}", file=sys.stderr)
        return error.code
    except (OSError, ValueError, sqlite3.Error) as error:
        print(f"[AGENT COORD] {error}", file=sys.stderr)
        return 4


if __name__ == "__main__":
    raise SystemExit(main())

