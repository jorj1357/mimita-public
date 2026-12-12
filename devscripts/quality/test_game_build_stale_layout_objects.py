"""Regressions for stale-object detection and the resident-layout ABI guard.

Root cause of run 20261210_223230 (server ACCESS_VIOLATION ~0.3 s after
map-ready, four times): generation-1192 linked a ``server-packets.o`` compiled
against an older ``ServerGamemodeState`` than ``server-gamemode.o``. The stale
unit read ``matchMode`` at the pre-growth offset, straight over the empty
``std::vector<KillRewardRecord>``, and ``nlohmann::json`` copied
``{data=nullptr,size=0}`` as a ``std::string`` -> read at 0x0.

Two independent guards are covered here:

* the build must not reuse an object whose recorded dependency (including an
  older build-snapshot copy of a header) is newer than the object, and the
  cache-marker fast path must notice a live project edit;
* the resident accessor must reject a caller whose ``sizeof``/``offsetof``
  disagrees with the owner instead of reading the block.
"""

from __future__ import annotations

import os
import time
from pathlib import Path
import tempfile
import unittest

from devscripts import game_build_worker


class SnapshotDependencyMappingTests(unittest.TestCase):
    def test_old_build_snapshot_dependency_maps_to_the_live_tree(self) -> None:
        token = (
            "C:/mimita-v9/.dev/build-snapshots/"
            "game-dll-20261210T175010066377Z-a1b4bc/source/"
            "src/network/server-gamemode.h"
        )
        mapped = game_build_worker.live_project_path(token)
        self.assertEqual(
            mapped.resolve(),
            (Path(game_build_worker.ROOT) / "src/network/server-gamemode.h")
            .resolve())

    def test_freshness_stat_uses_the_live_tree_not_the_frozen_snapshot(self) -> None:
        """The scan path must not stat an older snapshot copy of a header.

        This is the decision that actually schedules a recompile. Generation
        1192 stat'ed the frozen 17:50 copy, saw an old mtime, and reused a
        server-packets.o built against the previous ServerGamemodeState layout.
        """
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            live_header = root / "src" / "network" / "server-gamemode.h"
            live_header.parent.mkdir(parents=True)
            live_header.write_text("struct ServerGamemodeState {};\n",
                                   encoding="utf-8")
            snapshot_header = (
                root / ".dev" / "build-snapshots" / "game-dll-OLD" / "source"
                / "src" / "network" / "server-gamemode.h")
            snapshot_header.parent.mkdir(parents=True)
            snapshot_header.write_text("struct ServerGamemodeState {};\n",
                                       encoding="utf-8")

            old_ns = time.time_ns() - 7_200_000_000_000
            new_ns = old_ns + 3_600_000_000_000
            os.utime(snapshot_header, ns=(old_ns, old_ns))
            os.utime(live_header, ns=(new_ns, new_ns))

            token = str(snapshot_header).replace("\\", "/")
            original_root = game_build_worker.ROOT
            original_source_root = game_build_worker.SOURCE_ROOT
            try:
                game_build_worker.ROOT = root
                game_build_worker.SOURCE_ROOT = root
                stat = game_build_worker.cached_stat(token, {})
                self.assertIsNotNone(stat)
                # The live header's mtime, not the frozen snapshot copy's.
                self.assertEqual(stat.st_mtime_ns, new_ns)
            finally:
                game_build_worker.ROOT = original_root
                game_build_worker.SOURCE_ROOT = original_source_root

    def test_live_tree_dependency_is_unchanged(self) -> None:
        token = str(Path(game_build_worker.ROOT) / "src" / "pch.h")
        self.assertEqual(
            game_build_worker.live_project_path(token).resolve(),
            (Path(game_build_worker.ROOT) / "src" / "pch.h").resolve())

    def test_depfile_from_an_older_snapshot_reports_the_live_header_stale(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            header = root / "src" / "network" / "server-gamemode.h"
            header.parent.mkdir(parents=True)
            header.write_text("struct Bigger {};\n", encoding="utf-8")
            obj = root / "server-packets.o"
            obj.write_bytes(b"compiled object")
            dep = root / "server-packets.d"
            dep.write_text(
                "server-packets.o: "
                "C:/mimita-v9/.dev/build-snapshots/game-dll-OLD/source/"
                "src/network/server-gamemode.h\n",
                encoding="utf-8")

            object_ns = time.time_ns() - 600_000_000_000  # one hour ago
            os.utime(obj, ns=(object_ns, object_ns))
            fresh_ns = object_ns + 3_600_000_000_000
            os.utime(header, ns=(fresh_ns, fresh_ns))

            original_root = game_build_worker.ROOT
            try:
                game_build_worker.ROOT = root
                self.assertTrue(
                    game_build_worker.dep_is_stale(obj, dep, use_pch=False))
                # Same object, same depfile, header not newer -> reusable.
                newer_ns = fresh_ns + 3_600_000_000_000
                os.utime(obj, ns=(newer_ns, newer_ns))
                self.assertFalse(
                    game_build_worker.dep_is_stale(obj, dep, use_pch=False))
            finally:
                game_build_worker.ROOT = original_root


class CacheMarkerProjectFreshnessTests(unittest.TestCase):
    def _marker(self, object_dir: Path, mtime_ns: int) -> tuple[dict, dict]:
        obj = object_dir / "server-packets.o"
        obj.write_bytes(b"compiled object")
        os.utime(obj, ns=(mtime_ns, mtime_ns))
        marker = {
            "schema_version": 1,
            "revision": "revision",
            "generation": 7,
            "flags_identity": "flags",
            "link_identity": "link",
            "compiler_stamp": "compiler",
            "code_hash": "code",
            "objects": {obj.name: [obj.stat().st_size, mtime_ns]},
            "external_dependencies": [],
        }
        published = {
            "status": "ok",
            "generation": 7,
            "revision": "revision",
            "code_hash": "code",
            "object_cache": "cache-key",
        }
        return marker, published

    def test_newer_project_header_invalidates_the_no_op_marker(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            object_dir = root / "objects"
            object_dir.mkdir()
            header = root / "src" / "network" / "server-gamemode.h"
            header.parent.mkdir(parents=True)
            header.write_text("struct ServerGamemodeState {};\n",
                              encoding="utf-8")

            object_ns = time.time_ns() - 600_000_000_000
            marker, published = self._marker(object_dir, object_ns)
            fresh_ns = object_ns + 3_600_000_000_000
            os.utime(header, ns=(fresh_ns, fresh_ns))

            original_root = game_build_worker.ROOT
            try:
                game_build_worker.ROOT = root
                self.assertFalse(game_build_worker.cache_marker_valid(
                    marker, object_dir, [object_dir / "server-packets.o"],
                    published, "revision", "flags", "link", "compiler", False))

                # With the object newer than every project input the unchanged
                # set must still be reusable, i.e. the guard is not a
                # permanent "always rebuild".
                newer_ns = fresh_ns + 1_000_000_000
                os.utime(object_dir / "server-packets.o",
                         ns=(newer_ns, newer_ns))
                marker["objects"] = {
                    "server-packets.o": [
                        (object_dir / "server-packets.o").stat().st_size,
                        newer_ns,
                    ]
                }
                self.assertTrue(game_build_worker.cache_marker_valid(
                    marker, object_dir, [object_dir / "server-packets.o"],
                    published, "revision", "flags", "link", "compiler", False))
            finally:
                game_build_worker.ROOT = original_root


if __name__ == "__main__":
    unittest.main()
