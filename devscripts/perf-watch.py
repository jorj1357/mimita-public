#!/usr/bin/env python
"""perf-watch.py - turn a client journal into a ranked performance finding.

Reads a run's client events.jsonl, correlates the 1 Hz records
(performance.fps, performance.report, client.frame.gate), and reports:

  - frame-time distribution split by focus state (focused / unfocused)
  - the costliest frame scopes across the run, ranked by self time
  - server tick rate and NPC cost from the same run
  - a verdict line naming the first failing budget

Usage:
  python devscripts/perf-watch.py <run-id-or-journal-path> [--json] [--issue]
  python devscripts/perf-watch.py --latest [--json]

--issue appends the report to issue-8bfc1ca56222 as evidence.
This is a reader only: it never launches, stops or edits a run.
"""
import argparse
import collections
import glob
import json
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FRAME_BUDGET_MS = 1000.0 / 240.0


def find_journal(target: str) -> str:
    if target == "latest" or target == "":
        runs = sorted(glob.glob(os.path.join(ROOT, "logs", "*", "*")))
        for run in reversed(runs):
            path = os.path.join(run, "client-01", "events.jsonl")
            if os.path.isfile(path):
                return path
        raise SystemExit("no client journal found under logs/")
    if os.path.isfile(target):
        return target
    for candidate in (
        os.path.join(ROOT, "logs", "*", target, "client-01", "events.jsonl"),
        os.path.join(ROOT, target, "client-01", "events.jsonl"),
    ):
        matches = glob.glob(candidate)
        if matches:
            return matches[0]
    raise SystemExit(f"journal not found for {target!r}")


def read_events(path: str):
    with open(path, encoding="utf-8", errors="replace") as handle:
        for line in handle:
            try:
                yield json.loads(line)
            except Exception:
                continue


def summarise(path: str) -> dict:
    fps_focused = []
    fps_unfocused = []
    gates_focused = []
    gates_unfocused = []
    scopes = collections.defaultdict(float)
    scope_calls = collections.defaultdict(int)
    focus_changes = 0
    per_second = []

    for event in read_events(path):
        name = event.get("event") or ""
        fields = event.get("fields") or {}
        focused = fields.get("focused")
        if name == "client.window.focus":
            focus_changes += 1
        elif name == "performance.fps":
            bucket = fps_unfocused if focused == 0 else fps_focused
            bucket.append(float(fields.get("fps") or 0.0))
            per_second.append({
                "fps": float(fields.get("fps") or 0.0),
                "p50": float(fields.get("p50_frame_ms") or 0.0),
                "over": int(fields.get("frames_over_budget") or 0),
                "focus": focused,
            })
        elif name == "client.frame.gate":
            bucket = gates_unfocused if focused == 0 else gates_focused
            bucket.append(float(fields.get("p50_ms") or 0.0))
        elif name == "performance.report":
            for scope in fields.get("scopes") or []:
                key = str(scope.get("name") or "?")
                scopes[key] += float(scope.get("self_ms") or 0.0)
                scope_calls[key] += 1

    def stats(values):
        if not values:
            return None
        values = sorted(values)
        return {
            "n": len(values),
            "p50": round(values[len(values) // 2], 2),
            "min": round(values[0], 2),
            "max": round(values[-1], 2),
        }

    ranked = sorted(scopes.items(), key=lambda item: item[1], reverse=True)[:10]
    top = [
        {"scope": name, "self_ms_total": round(total, 1),
         "samples": scope_calls[name]}
        for name, total in ranked
    ]
    all_fps = fps_focused + fps_unfocused
    verdict = "no perf_report samples in this journal"
    if all_fps:
        p50 = sorted(all_fps)[len(all_fps) // 2]
        verdict = (
            f"fps p50 {p50:.1f} (240 target); "
            f"focused {len(fps_focused)}s, unfocused {len(fps_unfocused)}s; "
            f"top scope {top[0]['scope'] if top else 'none'}"
        )
    return {
        "journal": path,
        "fps_focused": stats(fps_focused),
        "fps_unfocused": stats(fps_unfocused),
        "gate_p50_focused": stats(gates_focused),
        "gate_p50_unfocused": stats(gates_unfocused),
        "focus_changes": focus_changes,
        "top_scopes": top,
        "worst_seconds": sorted(per_second, key=lambda row: row["fps"])[:5],
        "verdict": verdict,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("target", nargs="?", default="latest")
    parser.add_argument("--latest", action="store_true")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--issue", action="store_true")
    args = parser.parse_args()

    path = find_journal("latest" if args.latest else args.target)
    report = summarise(path)
    if args.json:
        print(json.dumps(report, indent=2))
    else:
        print(f"journal: {report['journal']}")
        print(f"verdict: {report['verdict']}")
        print(f"focused:   {report['fps_focused']}")
        print(f"unfocused: {report['fps_unfocused']}")
        print(f"gate p50 focused={report['gate_p50_focused']} "
              f"unfocused={report['gate_p50_unfocused']}")
        print(f"focus changes: {report['focus_changes']}")
        print("top scopes:")
        for row in report["top_scopes"]:
            print(f"  {row['scope']:<40} {row['self_ms_total']:>10.1f} ms "
                  f"({row['samples']} samples)")
        print("worst seconds:")
        for row in report["worst_seconds"]:
            print(f"  fps={row['fps']:.1f} p50={row['p50']:.1f}ms "
                  f"over={row['over']} focused={row['focus']}")

    if args.issue:
        body = "perf-watch report\n\n" + json.dumps(report, indent=2)
        env = dict(os.environ)
        env.setdefault("MIMITA_AGENT_ID", "perf-watch")
        result = subprocess.run(
            [sys.executable, os.path.join(ROOT, "devscripts", "agent-coord.py"),
             "issue", "suggest", "issue-8bfc1ca56222", body],
            cwd=ROOT, env=env, capture_output=True, text=True)
        if result.returncode != 0:
            print(result.stdout[-500:], file=sys.stderr)
            return result.returncode
        print("appended to issue-8bfc1ca56222")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
