"""Tests for the deterministic user-context lexical matcher."""

import unittest
import tempfile
from pathlib import Path

from devscripts.agent_context_recurrence import check_recurrence
from devscripts.agent_coord import CoordStore


def context(context_id: str, quote: str, *, issue_id: str = "issue-alpha",
            source_ref: str = "", created_utc: str = "2026-12-09T00:00:00Z"):
    return {
        "context_id": context_id,
        "quote": quote,
        "source": "user",
        "source_ref": source_ref,
        "canonical_issue_id": issue_id,
        "created_utc": created_utc,
    }


class AgentContextRecurrenceTests(unittest.TestCase):
    def test_normalized_identical_quote_is_a_match(self):
        previous = context("ctx-old", "Wheels pushed out to the side!")
        current = context("ctx-new", "WHEELS pushed out, to the side")

        result = check_recurrence(current, [previous])

        self.assertEqual(result["status"], "match")
        self.assertEqual(result["prior_match_count"], 1)
        self.assertEqual(result["mention_count"], 2)
        self.assertEqual(result["matches"][0]["context_id"], "ctx-old")

    def test_near_word_match_handles_plural_and_one_typo(self):
        previous = context(
            "ctx-old", "Push wheels out to the sides")
        current = context(
            "ctx-new", "Push wheeles out to the side")

        result = check_recurrence(current, [previous])

        self.assertEqual(result["status"], "match")
        self.assertTrue(any(term.startswith("wheel")
                            for term in result["matches"][0]["shared_terms"]))

    def test_normalized_token_sequence_matches_despite_punctuation(self):
        previous = context("ctx-old", "Track every ball snap and its reason.")
        current = context("ctx-new", "TRACK every ball snap, and its reason!")

        result = check_recurrence(current, [previous])

        self.assertEqual(result["status"], "match")
        self.assertEqual(result["matches"][0]["score"], 1.0)

    def test_sentence_segment_finds_repeat_inside_long_dictation(self):
        previous = context(
            "ctx-old", "Track every ball correction snap and record its reason")
        current = context(
            "ctx-new",
            "Camera has improved. Track every ball correction snap and record "
            "the reason the server changes its position. Also adjust boost alpha.")

        result = check_recurrence(current, [previous])

        self.assertEqual(result["status"], "match")
        self.assertEqual(result["prior_match_count"], 1)

    def test_single_generic_shared_word_does_not_count(self):
        previous = context("ctx-old", "wall collision at the arena seam")
        current = context("ctx-new", "camera wall framing and angle")

        result = check_recurrence(current, [previous])

        self.assertEqual(result["status"], "none")
        self.assertEqual(result["prior_match_count"], 0)
        self.assertEqual(result["mention_count"], 1)

    def test_review_candidate_is_not_counted_as_confirmed(self):
        previous = context("ctx-old", "wall seam contact and wheel traction")
        current = context("ctx-new", "wheel side camera framing")

        result = check_recurrence(current, [previous])

        self.assertIn(result["status"], {"review", "none"})
        self.assertEqual(result["prior_match_count"], 0)
        self.assertEqual(result["mention_count"], 1)

    def test_same_source_reference_is_excluded(self):
        previous = context("ctx-old", "ball corrections need reasons",
                           source_ref="session:message-1")
        current = context("ctx-new", "ball corrections need reasons",
                          source_ref="session:message-1")

        result = check_recurrence(current, [previous])

        self.assertEqual(result["status"], "none")
        self.assertEqual(result["prior_match_count"], 0)

    def test_replay_is_not_a_new_occurrence(self):
        result = check_recurrence(context("ctx-one", "wall seam"), [],
                                  is_new=False)

        self.assertEqual(result["status"], "replay")
        self.assertFalse(result["new_occurrence"])
        self.assertEqual(result["mention_count"], 0)

    def test_intake_writes_one_recurrence_event_and_replay_writes_none(self):
        dev_root = Path(__file__).resolve().parents[2] / ".dev"
        with tempfile.TemporaryDirectory(prefix="recurrence-test-",
                                         dir=dev_root) as directory:
            store = CoordStore(Path(directory), publish_docs=False)
            try:
                first = store.user_context_add(
                    "recurrence-test", "Track every ball snap and reason",
                    source_ref="test-session:message-1")
                replay = store.user_context_add(
                    "recurrence-test", "Track every ball snap and reason",
                    source_ref="test-session:message-1")
                self.assertEqual(first["recurrence_check"]["status"], "none")
                self.assertEqual(replay["recurrence_check"]["status"], "replay")
                events = store.conn.execute(
                    "SELECT event, fields FROM events "
                    "WHERE event='coord.user_context.recurrence_checked'"
                ).fetchall()
                self.assertEqual(len(events), 1)
                journal = (Path(directory) / "events.jsonl").read_text(
                    encoding="utf-8")
                self.assertIn("coord.user_context.recurrence_checked", journal)
                self.assertIn(first["context_id"], journal)
            finally:
                store.close()


if __name__ == "__main__":
    unittest.main()
