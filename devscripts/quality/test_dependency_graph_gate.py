"""Focused tests for header fan-out and usage reports."""

from __future__ import annotations

import json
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


class CanonicalAttemptTests(unittest.TestCase):
    def test_attempt_uses_exact_object_depfile_and_reports_missing(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            objects = root / "build/game/objects/cache"
            objects.mkdir(parents=True)
            source = root / "src/a.cpp"
            source.parent.mkdir(parents=True)
            source.write_text("int main() { return 0; }\n", encoding="utf-8")
            exact = objects / "exact.d"
            exact.write_text("exact.o: src/a.cpp src/a.h\n", encoding="utf-8")
            orphan = objects / "orphan.d"
            orphan.write_text("orphan.o: src/a.cpp src/orphan.h\n", encoding="utf-8")
            timings = root / ".dev/build-timings"
            timings.mkdir(parents=True)
            attempt = timings / "game-dll-20261227T000000000000Z-test.jsonl"
            rows = [
                {"event": "translation_unit.completed", "path": "src/a.cpp",
                 "object_path": str(objects / "exact.o"),
                 "build_attempt_id": "attempt-test"},
                {"event": "translation_unit.completed", "path": "generated.cpp",
                 "object_path": str(objects / "missing.o"),
                 "build_attempt_id": "attempt-test"},
            ]
            attempt.write_text("\n".join(json.dumps(row) for row in rows) + "\n",
                               encoding="utf-8")
            with patch.object(dependency_graph, "ROOT", root):
                resolved = dependency_graph.resolve_attempt_path("latest")
                depfiles, info = dependency_graph.load_attempt_depfiles(resolved)
                graph = dependency_graph.build_graph(depfiles, {})
            self.assertEqual(resolved, attempt)
            self.assertEqual(depfiles, [exact])
            self.assertEqual(info["rows"], 2)
            self.assertEqual(info["missing_depfiles"], 1)
            self.assertEqual(info["duplicate_depfile_rows"], 0)
            self.assertEqual(list(graph["sources"]), ["src/a.cpp"])
            self.assertIn("src/a.h", graph["sources"]["src/a.cpp"]["dependencies"])
            self.assertNotIn("src/orphan.h", graph["sources"]["src/a.cpp"]["dependencies"])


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
