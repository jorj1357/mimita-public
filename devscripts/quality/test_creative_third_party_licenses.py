"""Focused tests for C15 external reuse/licensing decision and notices checker.

Pure documentation/JSON tests only: they do not build, download, or integrate
any external library. Mutations prove the checker rejects missing notices,
unrecorded candidates, GPL integration approval, missing owner gates and
missing local license/notice paths.
"""
from __future__ import annotations

import copy
import importlib.util
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "devscripts"))


def _load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


LIC = _load("creative_license_checker_tests", ROOT / "devscripts" / "check-third-party-licenses.py")


class LicenseCheckerTests(unittest.TestCase):
    def setUp(self) -> None:
        self.decisions = json.loads(LIC.DEFAULT_DECISIONS.read_text(encoding="utf-8"))
        self.ledger = json.loads(LIC.DEFAULT_LEDGER.read_text(encoding="utf-8"))
        self.notices = LIC.DEFAULT_NOTICES.read_text(encoding="utf-8")
        self.readme = LIC.DEFAULT_README.read_text(encoding="utf-8")
        self._tmp = tempfile.TemporaryDirectory()
        self.tmp = Path(self._tmp.name)

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def check_with(self, decisions=None, ledger=None, notices=None, readme=None) -> dict:
        d = self.tmp / "decisions.json"
        l = self.tmp / "ledger.json"
        n = self.tmp / "notices.md"
        r = self.tmp / "README.md"
        d.write_text(json.dumps(self.decisions if decisions is None else decisions), encoding="utf-8")
        l.write_text(json.dumps(self.ledger if ledger is None else ledger), encoding="utf-8")
        n.write_text(self.notices if notices is None else notices, encoding="utf-8")
        r.write_text(self.readme if readme is None else readme, encoding="utf-8")
        return LIC.check(d, l, n, r, ROOT)

    def test_default_decision_and_notices_pass(self) -> None:
        report = LIC.check()
        self.assertTrue(report["passed"], report["failures"])
        self.assertEqual(report["candidate_count"], 16)
        self.assertIn("C15-GATE-FFMPEG-BINARY-REDISTRIBUTION", report["owner_gates"])
        self.assertIn("C15-GATE-LGPL-DYNAMIC", report["owner_gates"])
        self.assertEqual(report["approved_candidates"], ["miniaudio"])

    def test_notices_exist_and_readme_link_resolves(self) -> None:
        self.assertTrue(LIC.DEFAULT_NOTICES.is_file())
        self.assertIn("docs/third-party-licenses.md", self.readme)
        self.assertIn("ffmpeg.exe", self.notices)
        self.assertIn("external subprocess", self.notices)
        self.assertIn("GPL", self.notices)
        self.assertIn("MIT License", self.notices)

    def test_candidate_sets_match_ledger(self) -> None:
        ledger_names = {item["candidate"] for item in self.ledger["external_reuse"]}
        self.assertEqual(set(self.decisions["candidates"]), ledger_names)

    def test_missing_notice_token_rejected(self) -> None:
        notices = self.notices.replace("ffmpeg.exe", "removed-binary")
        self.assertFalse(self.check_with(notices=notices)["passed"])

    def test_missing_readme_link_rejected(self) -> None:
        self.assertFalse(self.check_with(readme="# no notices link")["passed"])

    def test_missing_candidate_decision_rejected(self) -> None:
        decisions = copy.deepcopy(self.decisions)
        del decisions["candidates"]["Automerge"]
        report = self.check_with(decisions=decisions)
        self.assertFalse(report["passed"])
        self.assertTrue(any("Automerge" in failure for failure in report["failures"]))

    def test_extra_candidate_not_in_ledger_rejected(self) -> None:
        decisions = copy.deepcopy(self.decisions)
        decisions["candidates"]["NewUnverifiedLib"] = {
            "license": "MIT", "decision": "deferred_optional_compatible",
            "approved_for_integration": False, "obligations": "x",
        }
        report = self.check_with(decisions=decisions)
        self.assertFalse(report["passed"])
        self.assertTrue(any("NewUnverifiedLib" in failure for failure in report["failures"]))

    def test_gpl_candidate_cannot_be_approved(self) -> None:
        decisions = copy.deepcopy(self.decisions)
        decisions["candidates"]["aubio"]["approved_for_integration"] = True
        self.assertFalse(self.check_with(decisions=decisions)["passed"])
        decisions = copy.deepcopy(self.decisions)
        decisions["candidates"]["Blender"]["decision"] = "deferred_optional_compatible"
        self.assertFalse(self.check_with(decisions=decisions)["passed"])

    def test_ffmpeg_and_mlt_require_owner_gate(self) -> None:
        decisions = copy.deepcopy(self.decisions)
        decisions["candidates"]["FFmpeg"]["owner_gate"] = False
        self.assertFalse(self.check_with(decisions=decisions)["passed"])
        decisions = copy.deepcopy(self.decisions)
        decisions["candidates"]["FFmpeg"]["approved_for_integration"] = True
        self.assertFalse(self.check_with(decisions=decisions)["passed"])
        decisions = copy.deepcopy(self.decisions)
        decisions["candidates"]["MLT"]["owner_gate"] = False
        self.assertFalse(self.check_with(decisions=decisions)["passed"])

    def test_missing_owner_gate_or_policy_rejected(self) -> None:
        decisions = copy.deepcopy(self.decisions)
        decisions["owner_gates"] = [g for g in decisions["owner_gates"]
                                    if g["gate_id"] != "C15-GATE-LGPL-DYNAMIC"]
        self.assertFalse(self.check_with(decisions=decisions)["passed"])
        decisions = copy.deepcopy(self.decisions)
        decisions["policy"]["new_dependency_default"] = "allow_all"
        self.assertFalse(self.check_with(decisions=decisions)["passed"])

    def test_missing_local_component_path_rejected(self) -> None:
        decisions = copy.deepcopy(self.decisions)
        decisions["local_components"].append({
            "name": "ghost", "path": "external/does-not-exist/LICENSE",
            "license": "MIT", "decision": "existing_dependency_reuse",
        })
        self.assertFalse(self.check_with(decisions=decisions)["passed"])

    def test_missing_ledger_candidate_rejected(self) -> None:
        ledger = copy.deepcopy(self.ledger)
        ledger["external_reuse"] = [x for x in ledger["external_reuse"] if x["candidate"] != "Yjs"]
        self.assertFalse(self.check_with(ledger=ledger)["passed"])

    def test_malformed_json_rejected(self) -> None:
        report = LIC.check(self.tmp / "missing.json", LIC.DEFAULT_LEDGER,
                           LIC.DEFAULT_NOTICES, LIC.DEFAULT_README, ROOT)
        self.assertFalse(report["passed"])


if __name__ == "__main__":
    unittest.main()
