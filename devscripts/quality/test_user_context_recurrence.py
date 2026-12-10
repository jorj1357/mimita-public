"""Focused tests for user-context recurrence surfacing.

Spec: docs/specs/dev-loop/agent-context-contract.md (User-context bus and
2026-12-09 decision entries). A replay with the same stable source_ref is one
occurrence; a distinct source_ref is a new occurrence even when the words are
identical; an issue-level recurrence summary is surfaced by issue brief,
context add/link/move returns, and sync brain_check.
"""

from __future__ import annotations

import os
import tempfile
import unittest
from pathlib import Path

try:
    from devscripts.agent_coord import CoordError, CoordStore
except ModuleNotFoundError:
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from devscripts.agent_coord import CoordError, CoordStore

REPO = Path(__file__).resolve().parents[2]
TEMP_ROOT = REPO / ".dev" / "tmp"


class UserContextRecurrenceTests(unittest.TestCase):
    def setUp(self) -> None:
        TEMP_ROOT.mkdir(parents=True, exist_ok=True)
        self.temporary = tempfile.TemporaryDirectory(
            prefix="agent-coord-recurrence-", dir=TEMP_ROOT)
        self.root = Path(self.temporary.name) / "coord"
        self.store = CoordStore(self.root, publish_docs=True)
        self.store.docs_root = self.root / "decisions"
        self.store.issue_docs_root = self.root / "issues"
        self.previous_root = os.environ.get("MIMITA_COORD_ROOT")
        os.environ["MIMITA_COORD_ROOT"] = str(self.root)
        self.store.begin("recurrence-agent", "recurrence tests")

    def tearDown(self) -> None:
        if self.previous_root is None:
            os.environ.pop("MIMITA_COORD_ROOT", None)
        else:
            os.environ["MIMITA_COORD_ROOT"] = self.previous_root
        self.store.close()
        self.temporary.cleanup()

    def add_issue(self, title: str, quote: str) -> dict:
        return self.store.issue_add(
            "recurrence-agent", title, quote=quote, summary=title,
            reproduction="test reproduction",
            expected_behavior="test expected behavior",
            acceptance="test acceptance", paths=["AGENTS.md"],
            risk="test risk", proof_expectation="test proof",
            evidence={"test": True}, kind="improvement", source="user")

    def issue_doc(self, issue: dict) -> str:
        path = Path(issue["doc_path"])
        if not path.is_absolute():
            path = REPO / path
        return path.read_text(encoding="utf-8")

    def test_same_source_ref_counts_once_distinct_ref_counts_again(self) -> None:
        issue = self.add_issue("Recurrence counting", "initial user words")
        issue_id = issue["id"]
        self.assertEqual(
            self.store.issue_user_context_recurrence(
                issue_id)["linked_user_message_count"], 1)

        first = self.store.user_context_add(
            "recurrence-agent", "same words again", session="s",
            source_ref="s:1", issue_id=issue_id)
        self.assertTrue(first["created"])
        replay = self.store.user_context_add(
            "recurrence-agent", "same words again", session="s",
            source_ref="s:1", issue_id=issue_id)
        self.assertFalse(replay["created"])
        self.assertEqual(replay["context_id"], first["context_id"])

        # A distinct message is a new occurrence even with identical words.
        distinct = self.store.user_context_add(
            "recurrence-agent", "same words again", session="s",
            source_ref="s:2", issue_id=issue_id)
        self.assertTrue(distinct["created"])
        self.assertNotEqual(distinct["context_id"], first["context_id"])

        recurrence = self.store.issue_user_context_recurrence(issue_id)
        self.assertEqual(recurrence["linked_user_message_count"], 3)
        self.assertEqual(
            set(recurrence["recent_context_ids"]),
            {first["context_id"], distinct["context_id"],
             recurrence["recent_context_ids"][0]})

    def test_source_ref_reuse_and_wrong_issue_retry_fail_loudly(self) -> None:
        issue = self.add_issue("Recurrence guards", "guard initial words")
        other = self.add_issue("Other guards", "other initial words")
        self.store.user_context_add(
            "recurrence-agent", "guarded words", session="s",
            source_ref="s:guard", issue_id=issue["id"])

        with self.assertRaises(CoordError) as raised:
            self.store.user_context_add(
                "recurrence-agent", "different words", session="s",
                source_ref="s:guard")
        self.assertIn("already used for a different user message",
                      str(raised.exception))

        with self.assertRaises(CoordError) as raised:
            self.store.user_context_add(
                "recurrence-agent", "guarded words", session="s",
                source_ref="s:guard", issue_id=other["id"])
        self.assertIn("context move", str(raised.exception))

    def test_recurrence_surfaces_in_brief_returns_and_sync(self) -> None:
        issue = self.add_issue("Recurrence surfaces", "surface initial words")
        issue_id = issue["id"]
        added = self.store.user_context_add(
            "recurrence-agent", "surface me", session="s",
            source_ref="s:surface-1", issue_id=issue_id)
        self.assertEqual(
            added["issue_context_recurrence"]["linked_user_message_count"], 2)

        unlinked = self.store.user_context_add(
            "recurrence-agent", "link surface later", session="s",
            source_ref="s:surface-2")
        linked = self.store.user_context_link(
            "recurrence-agent", unlinked["context_id"], issue_id,
            reason="test link")
        self.assertEqual(
            linked["issue_context_recurrence"]["linked_user_message_count"], 3)

        brief = self.store.issue_brief(issue_id)
        self.assertEqual(
            brief["issue"]["user_context_recurrence"]
            ["linked_user_message_count"], 3)
        self.assertIn("USER CONTEXT RECURRENCE", brief["prompt"])
        self.assertIn(added["context_id"], brief["prompt"])

        other = self.add_issue("Move target", "move target initial")
        moved = self.store.user_context_move(
            "recurrence-agent", unlinked["context_id"], other["id"],
            "test move")
        self.assertEqual(
            moved["issue_context_recurrence"]["issue_id"], other["id"])
        self.assertEqual(
            moved["issue_context_recurrence"]["linked_user_message_count"], 2)
        self.assertEqual(
            self.store.issue_user_context_recurrence(
                issue_id)["linked_user_message_count"], 2)

        # Fresh linked activity is in the latest contexts, so the sync
        # brain_check carries both issues' recurrence summaries.
        self.store.user_context_add(
            "recurrence-agent", "fresh surface words", session="s",
            source_ref="s:surface-3", issue_id=issue_id)
        sync = self.store.sync("recurrence-agent")
        by_issue = {row["issue_id"]: row for row in
                    sync["brain_check"]["user_context_recurrence"]}
        self.assertEqual(
            by_issue[issue_id]["linked_user_message_count"], 3)
        self.assertIn("inspect",
                      sync["brain_check"]["instructions"])

    def test_sync_recurrence_includes_current_activity_issue(self) -> None:
        # Spec: an issue must not disappear from brain_check recurrence
        # merely because more than five newer unrelated contexts arrived.
        target = self.add_issue("Current issue", "current initial words")
        self.store.user_context_add(
            "recurrence-agent", "current follow-up", session="s",
            source_ref="s:current-1", issue_id=target["id"])
        other = self.add_issue("Newer noise", "noise initial words")
        for index in range(6):
            self.store.user_context_add(
                "recurrence-agent", f"noise {index}", session="s",
                source_ref=f"s:noise-{index}", issue_id=other["id"])
        self.store.user_context_ack("recurrence-agent")
        self.store.activity_set(
            "recurrence-agent", issue_id=target["id"], phase="working",
            activity="recurrence current-issue test",
            paths=["AGENTS.md"], next_step="verify brain_check")
        sync = self.store.sync("recurrence-agent")
        by_issue = {row["issue_id"]: row for row in
                    sync["brain_check"]["user_context_recurrence"]}
        self.assertIn(target["id"], by_issue)
        self.assertEqual(
            by_issue[target["id"]]["linked_user_message_count"], 2)

    def test_primary_link_appends_once_issue_creation_does_not_duplicate(
            self) -> None:
        issue = self.add_issue("Append once", "append initial words")
        issue_id = issue["id"]
        doc = self.issue_doc(issue)
        # The immutable human report is the first occurrence; creation must
        # not add a second User context entry for the same quote.
        self.assertEqual(doc.count("append initial words"), 1)
        self.assertNotIn("<!-- user-context:", doc)

        first = self.store.user_context_add(
            "recurrence-agent", "append me once", session="s",
            source_ref="s:append-1", issue_id=issue_id)
        marker = f"<!-- user-context:{first['context_id']} -->"
        self.store.user_context_add(
            "recurrence-agent", "append me once", session="s",
            source_ref="s:append-1", issue_id=issue_id)
        self.assertEqual(self.issue_doc(issue).count(marker), 1)

        later = self.store.user_context_add(
            "recurrence-agent", "link appends too", session="s",
            source_ref="s:append-2")
        later_marker = f"<!-- user-context:{later['context_id']} -->"
        self.store.user_context_link(
            "recurrence-agent", later["context_id"], issue_id,
            reason="test link append")
        self.store.user_context_link(
            "recurrence-agent", later["context_id"], issue_id,
            reason="test link append replay")
        self.assertEqual(self.issue_doc(issue).count(later_marker), 1)


if __name__ == "__main__":
    unittest.main()
