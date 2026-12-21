"""Regression tests for non-blocking build output and progress recording."""

from __future__ import annotations

import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
if str(ROOT / "devscripts") not in sys.path:
    sys.path.insert(0, str(ROOT / "devscripts"))

from devscripts.dev_loop import game_build
from devscripts import game_build_worker


class BlockingStream:
    def __init__(self) -> None:
        self.entered = threading.Event()
        self.release = threading.Event()
        self.writes: list[str] = []

    def write(self, text: str) -> int:
        self.entered.set()
        self.release.wait(timeout=10.0)
        self.writes.append(text)
        return len(text)

    def flush(self) -> None:
        pass


class GameBuildStdoutRecoveryTests(unittest.TestCase):
    def test_full_output_queue_never_blocks_producer(self) -> None:
        stream = BlockingStream()
        output = game_build_worker.NonBlockingOutput(stream, max_lines=2)
        self.assertTrue(output.emit("blocker", wait=False))
        self.assertTrue(stream.entered.wait(1.0))
        started = time.monotonic()
        accepted = sum(1 for index in range(20)
                       if output.emit(f"line-{index}", wait=False))
        elapsed = time.monotonic() - started
        self.assertLess(elapsed, 0.5)
        self.assertLess(accepted, 20)
        self.assertGreater(output.dropped, 0)
        stream.release.set()
        self.assertTrue(output.flush(timeout=2.0))

    def test_progress_record_continues_when_stdout_consumer_stalls(self) -> None:
        stream = BlockingStream()
        output = game_build_worker.NonBlockingOutput(stream, max_lines=1)
        self.assertTrue(output.emit("blocker", wait=False))
        self.assertTrue(stream.entered.wait(1.0))
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            progress = game_build_worker.Progress(
                root, "revision-test", 10, 1, "below_normal",
                root / "cache", 0,
                context={
                    "build_attempt_id": "attempt-stdout-test",
                    "attempt_started_monotonic": time.monotonic(),
                    "timing_path": str(root / "timing.jsonl"),
                },
                output=output,
            )
            try:
                progress.set_phase("compile", pending=1)
                started = time.perf_counter()
                progress.start_source("src/example.cpp")
                progress.record(
                    "compiled", "src/example.cpp", 12.5, "",
                    started_utc="2026-12-20T00:00:00.000Z",
                    object_path=str(root / "example.o"))
                elapsed = time.perf_counter() - started
                self.assertLess(elapsed, 1.0)
                self.assertEqual(progress.data["compiled"], 1)
                self.assertEqual(progress.data["last_completed_path"],
                                 "src/example.cpp")
                self.assertEqual(progress.data["last_completion_status"], "compiled")
                self.assertTrue(progress.data["last_completed_utc"])
                saved = __import__("json").loads(
                    (root / "progress.json").read_text(encoding="utf-8"))
                self.assertEqual(saved["compiled"], 1)
                self.assertEqual(saved["last_completed_path"], "src/example.cpp")
            finally:
                stream.release.set()
                progress.stop_heartbeat.set()
                output.flush(timeout=2.0)

    def test_worker_pipe_is_drained_while_output_callback_blocks(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            marker = Path(temp) / "child-finished"
            script = (
                "import sys\n"
                "for index in range(5000):\n"
                "    print('x' * 180)\n"
                "open(sys.argv[1], 'w', encoding='utf-8').write('done')\n"
            )
            first_output = threading.Event()
            release = threading.Event()

            def blocked_output(_line: str) -> None:
                first_output.set()
                release.wait(timeout=10.0)

            result: dict[str, int] = {}
            thread = threading.Thread(target=lambda: result.setdefault(
                "code", game_build._run_checked(
                    ROOT, [sys.executable, "-c", script, str(marker)],
                    blocked_output, timeout=30.0)), daemon=True)
            thread.start()
            self.assertTrue(first_output.wait(3.0))
            deadline = time.monotonic() + 5.0
            while time.monotonic() < deadline and not marker.exists():
                time.sleep(0.05)
            self.assertTrue(marker.exists(),
                            "child blocked writing while callback was stalled")
            release.set()
            thread.join(timeout=10.0)
            self.assertFalse(thread.is_alive())
            self.assertEqual(result.get("code"), 0)


if __name__ == "__main__":
    unittest.main()
