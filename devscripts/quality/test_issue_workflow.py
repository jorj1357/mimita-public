"""End-to-end tests for the structured issue workflow.

Specs: docs/specs/dev-loop/issue-research-packets.md,
docs/specs/dev-loop/agent-issue-contract.md,
docs/specs/dev-loop/agent-context-contract.md.
"""

from __future__ import annotations

import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from devscripts.agent_coord import CoordError, CoordStore

REPO = Path(__file__).resolve().parents[2]
TEMP_ROOT = REPO / ".dev" / "tmp"


class IssueWorkflowTests(unittest.TestCase):
    def setUp(self) -> None:
        TEMP_ROOT.mkdir(parents=True, exist_ok=True)
        self.temporary = tempfile.TemporaryDirectory(
            prefix="issue-workflow-", dir=TEMP_ROOT)
        base = Path(self.temporary.name)
        self.root = base / "coord"
        self.repo = base / "repo"
        (self.repo / "src").mkdir(parents=True)
        (self.repo / "src" / "example.cpp").write_text(
            "// example\n"
            "void updateRope() {\n"
            "    int length = 20;\n"
            "}\n",
            encoding="utf-8", newline="\n")
        self.store = CoordStore(
            self.root, publish_docs=True, docs_root=base / "decisions",
            issue_docs_root=base / "issues", repo_root=self.repo)
        self.previous_root = os.environ.get("MIMITA_COORD_ROOT")
        os.environ["MIMITA_COORD_ROOT"] = str(self.root)
        self.store.begin("workflow-agent", "issue workflow tests")

    def tearDown(self) -> None:
        if self.previous_root is None:
            os.environ.pop("MIMITA_COORD_ROOT", None)
        else:
            os.environ["MIMITA_COORD_ROOT"] = self.previous_root
        self.store.close()
        self.temporary.cleanup()

    def complete_base_fields(self, issue_id: str) -> None:
        self.store.issue_context(
            "workflow-agent", issue_id,
            reproduction="Open the editor, add a 20m rope, press Play.",
            expected_behavior="The hanging sphere stops at the 20m rope limit.",
            acceptance="Pinned run shows rope.sample within 0.1m of 20m.",
            paths=["src/example.cpp"],
            evidence={"source": "test", "good_events": ["rope.sample"],
                      "bad_events": ["invalid_rope_endpoints"]},
            risk="Physics owner and persistence risk; rollback by removing the "
                 "rope preview only.",
            proof_expectation="Run the rope scenario and inspect editor.rope.sample.")

    def add_required_findings(self, issue_id: str, related_id: str) -> None:
        def add(section: str, body: str, data: dict | None = None,
                status: str = "observed") -> dict:
            return self.store.issue_finding_add(
                "workflow-agent", issue_id, section, body, status=status,
                data=data or {})

        add("interpretation", "The user wants a real physics rope between two "
            "authored parts, persisted and visible in Play Test.")
        add("user_experience", "First-person walkthrough: I select the anchored "
            "part, add an attachment, connect the rope to the hanging part, set "
            "20m, press Play, and watch the sphere swing while the rope holds.",
            {"walkthrough": ["select anchored part", "add attachment",
                             "connect rope", "set 20m", "press Play"]})
        add("related_issue", "Existing editor issue is the parent.",
            {"issue_id": related_id, "relation": "parent"})
        add("current_code", "updateRope is the current lead owner for length.",
            {"path": "src/example.cpp", "line": 2,
             "function": "updateRope", "purpose": "sets rope length",
             "call_chain": "editor command -> updateRope",
             "cause_status": "hypothesized"})
        add("missing_capability", "No verified persistence link is recorded yet.")
        add("hypothesis", "The authored length may not reach the physics owner.",
            {"claim_status": "hypothesized",
             "discriminating_check": "Run the rope scenario and compare "
                                     "editor.rope.sample length with the "
                                     "authored 20m value."})
        add("alternative", "Reuse the existing constraint owner instead of a "
            "render-only rope.",
            {"chosen": "reuse existing constraint owner",
             "rejected": ["render-only rope"], "risk": "medium",
             "rollback": "remove the rope preview path"})
        add("event", "rope.sample should report the constrained distance.",
            {"event_name": "editor.rope.sample", "path": "src/example.cpp",
             "line": 3, "expected": "within_limit=true distance<=20.1",
             "unexpected": "distance>20.1 or missing event",
             "run_identity": "generation and run_id", "debug_control":
             "existing scenario runner", "reuse": "editor.rope.sample"})
        add("external_reference", "No external reference is needed; this is an "
            "in-repo physics owner question.",
            {"not_needed_reason": "Existing MiMITA constraint owner is sufficient."})
        add("implementation", "Reuse the existing constraint owner and record "
            "rollback in the issue.",
            {"owner": "physics constraint owner", "dependencies": [],
             "risk": "medium", "rollback": "remove rope preview path",
             "progress": "research complete"})
        add("test", "Existing scenario test will assert the rope limit.",
            {"path": "src/example.cpp", "line": 2,
             "kind": "existing", "expected": "distance <= 20.1",
             "affected_behavior": "rope constraint", "evidence_level":
             "headless", "mutation_check": "force distance 21m and assert fail"})

    def test_multiline_intake_multiple_links_retry_and_later_report(self) -> None:
        quote = ("First line of the user report.\n\n"
                 "Second line with details.\n"
                 "Third line: do not paraphrase me.")
        first = self.store.issue_intake(
            "workflow-agent", "Rope report", quote=quote,
            source_ref="session:message-1", summary="initial report")
        issue_id = first["id"]
        context_id = first["context_id"]
        self.assertEqual(first["workflow_stage"], "intake")
        self.assertFalse(first["readiness"]["ready"])
        self.assertEqual(first["human_quote"], quote)
        self.assertTrue(context_id)
        replay = self.store.user_context_add(
            "workflow-agent", quote, source_ref="session:message-1")
        self.assertEqual(replay["context_id"], context_id)
        self.assertFalse(replay["created"])
        self.assertEqual(
            len(self.store.user_context_for_issue(issue_id)), 1)
        markdown = self.store.issue_render_markdown(issue_id)
        self.assertIn(quote, markdown)
        self.assertIn("## Original user reports", markdown)
        self.assertLess(markdown.index("## Original user reports"),
                        markdown.index("## Interpretation"))

        second = self.store.issue_add(
            "workflow-agent", "Related GUI report", quote="related report",
            summary="related", reproduction="repro", expected_behavior="exp",
            acceptance="acc", paths=["src/example.cpp"], evidence={"x": 1},
            risk="risk", proof_expectation="proof")
        self.store.user_context_link(
            "workflow-agent", context_id, second["id"], relation="related",
            reason="same user report affects the GUI issue")
        second_markdown = self.store.issue_render_markdown(second["id"])
        self.assertEqual(second_markdown.count("First line of the user report."), 1)
        self.assertIn(quote, second_markdown)
        self.assertIn("(related)", second_markdown)
        second_doc = (Path(self.temporary.name) / "issues" / "bug").glob(
            "*related-gui-report*.md")
        doc_text = next(second_doc).read_text(encoding="utf-8")
        self.assertIn(quote, doc_text)

        later = self.store.user_context_add(
            "workflow-agent", quote, source_ref="session:message-2")
        self.assertNotEqual(later["context_id"], context_id)
        self.store.user_context_link(
            "workflow-agent", later["context_id"], issue_id,
            reason="later repeated report")
        self.store.user_context_link(
            "workflow-agent", later["context_id"], issue_id,
            reason="retry should not duplicate")
        self.assertEqual(
            len(self.store.user_context_for_issue(issue_id)), 2)
        later_markdown = self.store.issue_render_markdown(issue_id)
        self.assertEqual(later_markdown.count("First line of the user report."), 2)
        self.assertIn(context_id, later_markdown)
        self.assertIn(later["context_id"], later_markdown)

        moved = self.store.user_context_move(
            "workflow-agent", later["context_id"], second["id"],
            "correction: belongs to the related GUI issue")
        self.assertEqual(moved["canonical_issue_id"], second["id"])
        self.assertEqual(
            len(self.store.user_context_for_issue(issue_id)), 1)
        correction = self.store.conn.execute(
            "SELECT * FROM user_context_corrections WHERE context_id=?",
            (later["context_id"],)).fetchone()
        self.assertIsNotNone(correction)
        self.assertEqual(correction["to_issue"], second["id"])

    def test_incomplete_intake_claim_gate_and_complete_cold_brief(self) -> None:
        issue = self.store.issue_intake(
            "workflow-agent", "Rope physics", quote="rope swings wrong",
            source_ref="session:rope-1", summary="rope issue")
        issue_id = issue["id"]
        self.complete_base_fields(issue_id)
        readiness = self.store.issue_readiness(issue_id)
        self.assertFalse(readiness["ready"])
        self.assertIn("research:interpretation", readiness["missing_evidence"])
        self.assertIn("research:current_code", readiness["missing_evidence"])
        claimed = self.store.next_work("workflow-agent", claim=True)
        self.assertTrue(claimed.get("not_ready"))
        self.assertEqual(self.store.issue_show(issue_id)["owner"], "")

        related = self.store.issue_add(
            "workflow-agent", "Parent editor issue", quote="parent",
            summary="parent", reproduction="repro", expected_behavior="exp",
            acceptance="acc", paths=["src/example.cpp"], evidence={"x": 1},
            risk="risk", proof_expectation="proof")
        with self.assertRaises(CoordError):
            self.store.issue_research_complete(
                "workflow-agent", issue_id, summary="too early")
        self.add_required_findings(issue_id, related["id"])
        with self.assertRaises(CoordError):
            self.store.issue_stage("workflow-agent", issue_id, "implementation")
        completed = self.store.issue_research_complete(
            "workflow-agent", issue_id, summary="owners and proof mapped")
        self.assertEqual(completed["workflow_stage"], "implementation")
        ready = self.store.issue_readiness(issue_id)
        self.assertTrue(ready["ready"], ready)
        self.assertEqual(ready["missing_evidence"], [])
        brief = self.store.issue_brief(issue_id, cold=True)
        self.assertEqual(brief["missing"], [])
        self.assertEqual(brief["missing_evidence"], [])
        self.assertIn("updateRope", brief["prompt"])
        self.assertIn("discriminating_check", brief["prompt"])
        self.assertIn("editor.rope.sample", brief["prompt"])
        self.assertIn("NEXT ACTION", brief["prompt"])
        self.assertIn("ORIGINAL USER REPORTS", brief["prompt"])
        markdown = self.store.issue_render_markdown(issue_id)
        self.assertIn("## Current code and owners", markdown)
        self.assertIn("updateRope", markdown)
        self.assertIn("## Tests", markdown)
        self.assertIn("mutation_check", markdown)

    def test_source_evidence_becomes_stale_and_superseded(self) -> None:
        issue = self.store.issue_intake(
            "workflow-agent", "Stale source", quote="rope evidence",
            source_ref="session:stale-1", summary="summary")
        issue_id = issue["id"]
        self.complete_base_fields(issue_id)
        related = self.store.issue_add(
            "workflow-agent", "Parent issue", quote="parent", summary="parent",
            reproduction="repro", expected_behavior="exp", acceptance="acc",
            paths=["src/example.cpp"], evidence={"x": 1}, risk="risk",
            proof_expectation="proof")
        self.add_required_findings(issue_id, related["id"])
        self.store.issue_research_complete(
            "workflow-agent", issue_id, summary="complete")
        self.assertTrue(self.store.issue_readiness(issue_id)["ready"])
        path = self.repo / "src" / "example.cpp"
        path.write_text(path.read_text(encoding="utf-8") + "// edited\n",
                        encoding="utf-8", newline="\n")
        readiness = self.store.issue_readiness(issue_id)
        self.assertFalse(readiness["ready"])
        self.assertTrue(any(item.startswith("stale_source:")
                            for item in readiness["missing_evidence"]))
        checked = self.store.issue_research_check("workflow-agent", issue_id)
        self.assertGreaterEqual(checked["counts"].get("stale", 0), 1)
        with self.assertRaises(CoordError):
            self.store.issue_stage("workflow-agent", issue_id, "gate1")
        stale_findings = [
            item for item in self.store.issue_finding_list(issue_id)
            if item["active"] and item["section"] in (
                "current_code", "event", "test")]
        self.assertEqual(len(stale_findings), 3)
        for old in stale_findings:
            line = 3 if old["section"] == "event" else 2
            self.store.issue_finding_add(
                "workflow-agent", issue_id, old["section"],
                "Re-inspected current source after edit.",
                data={"path": "src/example.cpp", "line": line,
                      "function": "updateRope"},
                supersedes=old["finding_id"])
        findings = {item["finding_id"]: item
                    for item in self.store.issue_finding_list(issue_id)}
        for old in stale_findings:
            self.assertFalse(findings[old["finding_id"]]["active"])
        self.assertTrue(self.store.issue_readiness(issue_id)["ready"])

    def test_gate1_requires_technical_review_and_gate2_human_review(self) -> None:
        issue = self.store.issue_intake(
            "workflow-agent", "Gate behavior", quote="gate behavior",
            source_ref="session:gate-1", summary="summary")
        issue_id = issue["id"]
        self.complete_base_fields(issue_id)
        related = self.store.issue_add(
            "workflow-agent", "Parent gate issue", quote="parent",
            summary="parent", reproduction="repro", expected_behavior="exp",
            acceptance="acc", paths=["src/example.cpp"], evidence={"x": 1},
            risk="risk", proof_expectation="proof")
        self.add_required_findings(issue_id, related["id"])
        self.store.issue_research_complete(
            "workflow-agent", issue_id, summary="complete")
        now = "2026-12-21T12:00:00.000Z"
        report = self.root / "regression.json"
        report.write_text('{"result":"pass"}\n', encoding="utf-8")
        with self.store.conn:
            self.store.conn.execute(
                "INSERT INTO issue_evidence(evidence_id,issue_id,proof_kind,"
                "build_generation,dll_sha256,runtime_id,run_id,matched_events,"
                "result,captured_by,created_utc,verified_utc) "
                "VALUES (?,?,?,?,?,?,?,?,?,?,?,?)",
                ("evidence-gate", issue_id, "integration", 7, "a" * 64,
                 "runtime-gate", "run-gate", '["rope.sample"]', "proven",
                 "workflow-agent", now, now))
        attempt = self.store.issue_attempt_add(
            "workflow-agent", issue_id, source="regression", result="pass",
            evidence_path=str(report))
        with self.assertRaises(CoordError):
            self.store.issue_milestone_level1(
                "workflow-agent", issue_id,
                runtime_evidence_id="evidence-gate",
                regression_attempt_id=attempt["id"])
        self.store.issue_finding_add(
            "workflow-agent", issue_id, "technical_review",
            "Gate 1 review complete with one accepted residual.",
            data={"verdict": "pass", "checks": {
                "evidence": "pass", "coverage": "pass",
                "duplication": "pass", "regressions": "pass",
                "efficiency": "pass"}, "unknowns": ["visible feel"]},
            status="pass")
        level1 = self.store.issue_milestone_level1(
            "workflow-agent", issue_id,
            runtime_evidence_id="evidence-gate",
            regression_attempt_id=attempt["id"])
        self.assertEqual(level1["level"], "level1")
        self.assertEqual(self.store.issue_show(issue_id)["workflow_stage"], "gate2")
        self.assertFalse(self.store.issue_readiness(issue_id)["ready"])
        self.assertIn("gate2_human_review",
                      self.store.issue_readiness(issue_id)["missing_evidence"])
        with self.assertRaises(CoordError):
            self.store.issue_milestone_human_accept(
                "workflow-agent", issue_id,
                runtime_evidence_id="evidence-gate",
                reviewer="workflow-agent", note="self approval")
        accepted = self.store.issue_milestone_human_accept(
            "workflow-agent", issue_id,
            runtime_evidence_id="evidence-gate", reviewer="human-owner",
            note="Observed the pinned run; rope holds at 20m.")
        self.assertEqual(accepted["level"], "level2")
        human = [item for item in self.store.issue_finding_list(issue_id)
                 if item["section"] == "human_review"]
        self.assertEqual(human[-1]["data"]["decision"], "accepted")
        closed = self.store.issue_close(
            "workflow-agent", issue_id, "rope holds", "evidence-gate")
        self.assertEqual(closed["state"], "done")
        self.assertEqual(closed["workflow_stage"], "closed")

    def test_research_packet_collects_verified_leads_and_refuses_overwrite(self) -> None:
        base = Path(self.temporary.name)
        quote_file = base / "quote.txt"
        quote = "Rope report line one.\n\nRope report line two."
        quote_file.write_text(quote, encoding="utf-8", newline="\n")
        out = base / "packet.md"
        json_out = base / "packet.json"
        missing_term = "zzzz_" + "no_such_term_zzzz"
        result = subprocess.run(
            [sys.executable, str(REPO / "devscripts" / "issue-research.py"),
             "--quote-file", str(quote_file),
             "--term", "Collected matches are unverified leads",
             "--term", missing_term,
             "--out", str(out), "--json-out", str(json_out)],
            cwd=REPO, capture_output=True, text=True, encoding="utf-8",
            errors="replace")
        self.assertEqual(result.returncode, 0, result.stderr)
        packet = out.read_text(encoding="utf-8")
        self.assertIn("Rope report line one.", packet)
        self.assertIn("Rope report line two.", packet)
        self.assertIn("issue-research.py:", packet)
        self.assertIn("function=`", packet)
        self.assertIn("file_sha256=", packet)
        self.assertIn("dirty=", packet)
        self.assertIn(f"{missing_term} (0 matching lines)", packet)
        self.assertIn("No matches in the searched paths.", packet)
        payload = json.loads(json_out.read_text(encoding="utf-8"))
        self.assertEqual(payload["quote"], quote)
        self.assertTrue(payload["commit"])
        self.assertTrue(payload["searches"][0]["matches"])
        match = payload["searches"][0]["matches"][0]
        for key in ("path", "line", "function", "commit", "collected_utc",
                    "file_sha256", "line_sha256", "dirty"):
            self.assertIn(key, match)
        second = subprocess.run(
            [sys.executable, str(REPO / "devscripts" / "issue-research.py"),
             "--quote-file", str(quote_file),
             "--term", "Collected matches",
             "--out", str(out)], cwd=REPO, capture_output=True, text=True,
            encoding="utf-8", errors="replace")
        self.assertNotEqual(second.returncode, 0)
        self.assertIn("refusing to overwrite", second.stderr)

    def test_ambiguous_recurrence_is_surfaced_for_review(self) -> None:
        self.store.user_context_add(
            "workflow-agent", "wall seam contact and wheel traction",
            source_ref="session:amb-1")
        added = self.store.user_context_add(
            "workflow-agent", "wheel side camera framing",
            source_ref="session:amb-2")
        check = added.get("recurrence_check") or {}
        self.assertIn(check.get("status"), {"review", "none", "match"})
        lint = self.store.user_context_lint()
        self.assertIn("ambiguous", lint)
        brain = self.store.brain_check("workflow-agent")
        self.assertIn("ambiguous_user_context", brain)


if __name__ == "__main__":
    unittest.main()
