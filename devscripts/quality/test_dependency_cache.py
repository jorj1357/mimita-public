"""Focused tests for stat-stamped external dependency identity caches."""

from __future__ import annotations

import os
from pathlib import Path
import tempfile
import unittest
import unittest.mock

from devscripts import dependency_cache


class DependencyCacheTests(unittest.TestCase):
    def test_source_identity_reuses_until_stat_revision_age_or_force_changes(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "src" / "a.cpp"
            header = root / "include" / "a.h"
            source.parent.mkdir(parents=True)
            header.parent.mkdir(parents=True)
            source.write_text("int a;\n", encoding="utf-8")
            header.write_text("#pragma once\n", encoding="utf-8")
            cache_path = root / "cache.json"
            files = [source, header]

            first, hit = dependency_cache.source_tree_identity(
                files, root, cache_path, "rev1")
            self.assertFalse(hit)
            second, hit = dependency_cache.source_tree_identity(
                files, root, cache_path, "rev1")
            self.assertTrue(hit)
            self.assertEqual(first, second)

            changed, hit = dependency_cache.source_tree_identity(
                files, root, cache_path, "rev2")
            self.assertFalse(hit)
            # The cache key includes revision; the content digest does not.
            self.assertEqual(first, changed)

            stat = source.stat()
            os.utime(source, ns=(stat.st_atime_ns, stat.st_mtime_ns + 2_000_000_000))
            changed_content, hit = dependency_cache.source_tree_identity(
                files, root, cache_path, "rev1")
            self.assertFalse(hit)
            # Same bytes only changes the stamp identity, not the content hash.
            self.assertEqual(first, changed_content)

            expired, hit = dependency_cache.source_tree_identity(
                files, root, cache_path, "rev1", max_age_seconds=-1.0)
            self.assertFalse(hit)
            self.assertEqual(changed_content, expired)

            forced, hit = dependency_cache.source_tree_identity(
                files, root, cache_path, "rev1", max_age_seconds=-1.0)
            self.assertFalse(hit)
            with unittest.mock.patch.dict(
                    os.environ, {"MIMITA_DEPENDENCY_FORCE_REHASH": "1"}):
                forced, hit = dependency_cache.source_tree_identity(
                    files, root, cache_path, "rev1")
            self.assertFalse(hit)
            self.assertEqual(changed_content, forced)

    def test_tool_probe_reuses_until_executable_stat_changes(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            tool = root / "probe-tool.exe"
            tool.write_bytes(b"tool-v1")
            cache_path = root / "probes.json"
            calls = []

            def runner() -> str:
                calls.append("run")
                return "version-1"

            value, hit = dependency_cache.tool_probe(
                cache_path, str(tool), "version", runner)
            self.assertFalse(hit)
            self.assertEqual("version-1", value)
            value2, hit = dependency_cache.tool_probe(
                cache_path, str(tool), "version", runner)
            self.assertTrue(hit)
            self.assertEqual(value, value2)
            self.assertEqual(1, len(calls))

            tool.write_bytes(b"tool-v2-longer")
            stat = tool.stat()
            os.utime(tool, ns=(stat.st_atime_ns, stat.st_mtime_ns + 2_000_000_000))
            value3, hit = dependency_cache.tool_probe(
                cache_path, str(tool), "version",
                lambda: (calls.append("run"), "version-2")[1])
            self.assertFalse(hit)
            self.assertEqual("version-2", value3)
            self.assertEqual(2, len(calls))


if __name__ == "__main__":
    unittest.main()
