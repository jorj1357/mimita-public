#!/usr/bin/env python3
"""Required events.jsonl word-match check for the in-game console toggle.

Spec: docs/specs/input/input-router.md#R-INPUT-CONSOLE-01 (issue-433863e8495b)

Why this exists
---------------
The user asked for a deterministic script, not an AI that might or might not
remember to look: after a run that toggles the console, this check MUST be
run against that run's ``events.jsonl`` and MUST pass before the behavior is
claimed. It word-matches the exact structured event names ``terminal.opened``
and ``terminal.closed`` (parsed JSON ``event`` field equality, never substring
search over raw lines) in the pinned run's client journal.

Pass condition (all must hold):
- a client ``events.jsonl`` exists for the run (fail closed otherwise);
- at least ``--cycles`` complete ``terminal.opened`` -> ``terminal.closed``
  pairs occur, in strict alternation opened, closed, opened, closed, ...;
- every additional ``--require EVENT`` word occurs at least
  ``--require-count`` times in the same journal set.

Exit codes: 0 = PASS, 1 = FAIL (first divergence printed), 2 = no journal.

Journal reading is owned by ``devscripts/measure-events.py``
(``resolve_run`` / ``build_identity`` / ``iter_events``); this script adds
only the required-check verdict, it does not re-parse journals itself.

Examples
--------
    # latest run in logs/
    python devscripts/check-terminal-events.py

    # one pinned run, two open/close cycles required (e.g. Main Menu + gameplay)
    python devscripts/check-terminal-events.py 20261209_192107 --cycles 2

    # a journal file directly, plus a generic required word
    python devscripts/check-terminal-events.py logs/2026-12-09/20261209_192107/client-01/events.jsonl --require input.host-key

    python devscripts/check-terminal-events.py --self-test
"""

from __future__ import annotations

import argparse
import importlib.util
import json
import math
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def load_measure_events():
    path = ROOT / "devscripts" / "measure-events.py"
    spec = importlib.util.spec_from_file_location("measure_events", path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module  # dataclasses resolve __module__ via sys.modules
    spec.loader.exec_module(module)
    return module


def collect_sequence(measure, identity) -> list[tuple[float, str]]:
    """Ordered (wall_ms, event_name) rows for terminal.* from client journals."""
    rows: list[tuple[float, str]] = []
    for row in measure.iter_events(identity, "client"):
        if row.name in ("terminal.opened", "terminal.closed"):
            rows.append((row.wall_ms, row.name))
    # Stable sort by wall time when timestamps parsed; file order breaks ties.
    rows.sort(key=lambda item: (math.isnan(item[0]), item[0]))
    return [(wall, name) for wall, name in rows]


def count_event(measure, identity, wanted: str) -> int:
    return sum(1 for row in measure.iter_events(identity, "client") if row.name == wanted)


def check_sequence(sequence: list[str], cycles: int) -> list[str]:
    """Return failure strings; empty list means the sequence check passed."""
    failures: list[str] = []
    expected = "terminal.opened"
    complete_cycles = 0
    for index, name in enumerate(sequence):
        if name != expected:
            failures.append(
                f"event #{index + 1}: expected {expected!r} (word match), found {name!r}"
            )
            return failures
        if expected == "terminal.opened":
            expected = "terminal.closed"
        else:
            expected = "terminal.opened"
            complete_cycles += 1
    if not sequence:
        failures.append("no terminal.opened/terminal.closed events in client journal")
    elif expected == "terminal.closed":
        failures.append("last terminal.opened has no following terminal.closed")
    if complete_cycles < cycles:
        failures.append(
            f"complete opened->closed cycles: {complete_cycles}, required: {cycles}"
        )
    return failures


def run_check(measure, run_arg: str | None, cycles: int, requires: list[str],
              require_count: int) -> int:
    identity = measure.resolve_run(run_arg)
    if identity is None:
        print("FAIL: no matching run journal found (run id, run directory, or events.jsonl required)")
        return 2
    client_journals = [p for p in identity.journals if p.parent.name.startswith("client")]
    if not client_journals:
        print(f"FAIL: run {identity.run_id} has no client events.jsonl (journals: "
              f"{[str(p) for p in identity.journals]})")
        return 2

    print(f"run: {identity.run_id}")
    print(f"generation: {identity.generation or '?'}")
    for journal in identity.journals:
        print(f"journal: {journal}")

    sequence = [name for _, name in collect_sequence(measure, identity)]
    failures = check_sequence(sequence, cycles)
    opened = sequence.count("terminal.opened")
    closed = sequence.count("terminal.closed")
    print(f"terminal.opened count: {opened}")
    print(f"terminal.closed count: {closed}")

    for wanted in requires:
        found = count_event(measure, identity, wanted)
        print(f"required {wanted!r} count: {found} (required >= {require_count})")
        if found < require_count:
            failures.append(
                f"required event {wanted!r}: found {found}, required >= {require_count}"
            )

    if failures:
        for failure in failures:
            print(f"FAIL: {failure}")
        return 1
    print("PASS: terminal.opened/terminal.closed word-match sequence verified in events.jsonl")
    return 0


def run_self_test(measure) -> int:
    with tempfile.TemporaryDirectory() as temp:
        run_dir = Path(temp) / "20260101_000000"
        (run_dir / "client-01").mkdir(parents=True)
        (run_dir / "run.json").write_text(
            json.dumps({"run_id": "20260101_000000", "mode": "selftest",
                        "build_identity": {"game_generation": 1}}),
            encoding="utf-8",
        )
        journal = run_dir / "client-01" / "events.jsonl"

        def write(names: list[str]) -> None:
            journal.write_text(
                "\n".join(
                    json.dumps({"event": name,
                                "wall_time": f"2026-01-01T00:00:{i + 1:02d}.000Z",
                                "fields": {"open": name.endswith("opened")}})
                    for i, name in enumerate(names)
                ) + "\n",
                encoding="utf-8",
            )

        good = ["terminal.opened", "terminal.closed", "terminal.opened", "terminal.closed"]
        write(good)
        identity = measure.build_identity(run_dir)
        seq = [n for _, n in collect_sequence(measure, identity)]
        assert seq == good, seq
        assert check_sequence(seq, 2) == [], check_sequence(seq, 2)
        assert check_sequence(seq, 3), "3 required cycles must fail on 2 complete cycles"

        write(["terminal.opened"])  # never closed
        seq = [n for _, n in collect_sequence(measure, identity)]
        assert check_sequence(seq, 1), "unclosed opened must fail"

        write(["terminal.closed", "terminal.opened"])  # wrong order
        seq = [n for _, n in collect_sequence(measure, identity)]
        assert check_sequence(seq, 1), "closed-first must fail"

        write([])  # empty journal
        seq = [n for _, n in collect_sequence(measure, identity)]
        assert check_sequence(seq, 1), "empty journal must fail closed"
    print("check-terminal-events self-test: PASS")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", nargs="?", help="run id, run directory, or events.jsonl (default: latest run)")
    parser.add_argument("--cycles", type=int, default=1,
                        help="required complete terminal.opened->terminal.closed cycles (default: 1)")
    parser.add_argument("--require", action="append", default=[],
                        help="additional exact event-name word that must occur (repeatable)")
    parser.add_argument("--require-count", type=int, default=1,
                        help="minimum occurrences for each --require event (default: 1)")
    parser.add_argument("--self-test", action="store_true", help="synthetic positive/negative round-trip")
    args = parser.parse_args(argv)
    if args.cycles < 1:
        parser.error("--cycles must be >= 1")
    measure = load_measure_events()
    if args.self_test:
        return run_self_test(measure)
    return run_check(measure, args.run, args.cycles, args.require, args.require_count)


if __name__ == "__main__":
    raise SystemExit(main())
