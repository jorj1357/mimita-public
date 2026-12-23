"""Focused tests for header fan-out and usage reports."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts.dependency_graph import evaluate_fanout  # noqa: E402
from devscripts import dependency_graph  # noqa: E402


def graph(*rows: tuple[str, int]) -> dict:
    return {"fan_in": [{"path": path, "dependents": count}
                       for path, count in rows]}


class HeaderFanoutGateTests(unittest.TestCase):
    def test_unlisted_wide_header_is_a_violation(self) -> None:
        result = evaluate_fanout(graph(("src/new-wide.h", 150)), limit=100)
        self.assertFalse(result["ok"])
        self.assertEqual(result["violations"][0]["path"], "src/new-wide.h")
        self.assertEqual(result["violations"][0]["reason"],
                         "fan-out exceeds limit without allowlist entry")

    def test_allowlisted_header_within_max_is_ok(self) -> None:
        result = evaluate_fanout(
            graph(("src/pch.h", 150)), limit=100,
            allowlist={"allow": [{"path": "src/pch.h", "max": 200}]})
        self.assertTrue(result["ok"])

    def test_allowlisted_header_growth_is_a_violation(self) -> None:
        result = evaluate_fanout(
            graph(("src/pch.h", 250)), limit=100,
            allowlist={"allow": [{"path": "src/pch.h", "max": 200}]})
        self.assertFalse(result["ok"])
        self.assertEqual(result["violations"][0]["reason"],
                         "fan-out exceeds allowlist maximum")

    def test_narrow_allowlist_entry_is_reported_stale_not_failed(self) -> None:
        result = evaluate_fanout(
            graph(("src/old-wide.h", 50)), limit=100,
            allowlist={"allow": [{"path": "src/old-wide.h", "max": 100}]})
        self.assertTrue(result["ok"])
        self.assertEqual(result["rows"][0]["status"], "stale")

    def test_under_limit_is_ok(self) -> None:
        result = evaluate_fanout(graph(("src/narrow.h", 20)), limit=100)
        self.assertTrue(result["ok"])


class HeaderUsageTests(unittest.TestCase):
    def test_direct_includes_and_declaration_mentions(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src/a").mkdir(parents=True)
            (root / "src/a/types.h").write_text(
                "struct Clip { int value; };\nstruct Other { int value; };\n",
                encoding="utf-8")
            (root / "src/a/use.cpp").write_text(
                '\n#include "types.h"\n// Other\nClip c;\nconst char* s = "Other";\n',
                encoding="utf-8")
            (root / "src/use.h").write_text(
                '#include "a/types.h"\nOther* p;\n', encoding="utf-8")
            graph = {"revision": "test", "stale_sources": [],
                     "reverse": {"src/a/types.h": ["src/a/use.cpp"]}}
            with patch.object(dependency_graph, "ROOT", root):
                report = dependency_graph.header_usage(graph, "src/a/types.h")
                inventory = dependency_graph.scan_include_usage({"src/a/types.h"})
                self.assertEqual(report, dependency_graph.header_usage(
                    graph, "src/a/types.h", inventory))
            self.assertEqual(report["affected_sources"], 1)
            self.assertEqual(report["direct_source_consumers"], 1)
            self.assertEqual(report["direct_header_consumers"], 1)
            rows = {row["path"]: row for row in report["consumers"]}
            self.assertEqual(rows["src/a/use.cpp"]["include_lines"], [2])
            self.assertEqual(rows["src/a/use.cpp"]["mentioned_declarations"], ["Clip"])
            self.assertEqual(rows["src/use.h"]["mentioned_declarations"], ["Other"])


if __name__ == "__main__":
    unittest.main()
