"""Focused checks for R-BUILD-HEADER-COST-01."""

import runpy
import unittest
from pathlib import Path

REPORT = runpy.run_path(str(Path(__file__).resolve().parents[1] / "build-report.py"))


class HeaderRebuildCostTests(unittest.TestCase):
    def test_exclusive_shared_direct_and_unknown_work(self):
        attempt = {"worker_metrics": {"changed_headers": ["a.h", "b.h"]}}
        events = [
            {"event": "translation_unit.completed", "path": path,
             "status": "compiled", "compile_invoked": True,
             "compile_duration_ms": duration, "header_cost_dependencies": deps,
             "header_cost_direct_source": direct}
            for path, duration, deps, direct in [
                ("one.cpp", 100, ["a.h"], False),
                ("two.cpp", 200, ["a.h", "b.h"], False),
                ("three.cpp", 300, ["b.h"], True),
                ("four.cpp", 400, None, False),
                ("five.cpp", 500, [], False),
            ]
        ]
        units = REPORT["translation_unit_rows"](events)
        cost = REPORT["header_cost_for_attempt"](attempt, units)
        self.assertEqual(cost["headers"]["a.h"]["exclusive_ms"], 100)
        self.assertEqual(cost["headers"]["b.h"]["exclusive_ms"], 0)
        self.assertEqual(cost["headers"]["a.h"]["shared_ms"], 200)
        self.assertEqual(cost["coverage"], {"direct_sources": 1,
            "unattributed_sources": 1, "unknown_sources": 1,
            "shared_sources": 1, "shared_ms": 200})
        history = REPORT["header_cost_history"]([
            {"success": True, "_header_cost": cost},
            {"success": False, "_header_cost": cost},
        ])
        self.assertEqual(history["headers"][0]["path"], "a.h")
        self.assertEqual(history["headers"][0]["changed_attempts"], 1)
        self.assertEqual(history["coverage"]["failed_attempts_excluded"], 1)

    def test_legacy_records_do_not_invent_cost(self):
        units = REPORT["translation_unit_rows"]([{
            "event": "translation_unit.completed", "path": "old.cpp",
            "status": "compiled", "seconds": 10}])
        cost = REPORT["header_cost_for_attempt"](
            {"worker_metrics": {"changed_headers": ["old.h"]}}, units)
        self.assertEqual(cost["coverage"]["unknown_sources"], 1)
        self.assertEqual(cost["headers"]["old.h"]["exclusive_ms"], 0)


if __name__ == "__main__":
    unittest.main()
