"""R-CODEX-TIMING-01 — Report observable time from selected Codex JSONL logs."""

import argparse
from collections import Counter, defaultdict
from datetime import datetime, timedelta, timezone
import json
from pathlib import Path
import re


def tool_label(payload):
    name = payload.get("name") or "unknown"
    if name == "exec":
        source = payload.get("input") or ""
        if isinstance(source, str):
            nested = sorted(set(re.findall(r"\btools\.(\w+)\s*\(", source)))
            if nested:
                return f"exec/{'+'.join(nested)}"
    return name


def timestamp(value):
    try:
        parsed = datetime.fromisoformat(value.replace("Z", "+00:00"))
        return parsed.astimezone(timezone.utc) if parsed.tzinfo else None
    except (AttributeError, TypeError, ValueError):
        return None


def union_ms(intervals):
    total = 0
    end = None
    for start, stop in sorted(intervals):
        if end is None or start > end:
            total += (stop - start).total_seconds() * 1000
        elif stop > end:
            total += (stop - end).total_seconds() * 1000
        end = max(end, stop) if end else stop
    return round(total)


def report(path, day=None):
    turns = []
    gaps = Counter()
    active = None
    calls = {}
    intervals = []
    tools = defaultdict(list)
    with path.open(encoding="utf-8") as stream:
        for line in stream:
            try:
                record = json.loads(line)
            except ValueError:
                gaps["invalid_json"] += 1
                continue
            payload = record.get("payload") or {}
            if not isinstance(payload, dict):
                continue
            kind = payload.get("type")
            when = timestamp(record.get("timestamp"))
            if record.get("type") == "event_msg" and kind == "task_started":
                if active is not None:
                    gaps["incomplete_turn"] += 1
                active = when
                calls = {}
                intervals = []
                tools = defaultdict(list)
            elif active is not None and kind in ("custom_tool_call", "function_call"):
                if when and payload.get("call_id"):
                    calls[payload["call_id"]] = (when, tool_label(payload))
            elif active is not None and kind in (
                    "custom_tool_call_output", "function_call_output"):
                call = calls.pop(payload.get("call_id"), None)
                if call and when and when >= call[0]:
                    start, name = call
                    intervals.append((start, when))
                    tools[name].append((start, when))
                else:
                    gaps["unpaired_output"] += 1
            elif record.get("type") == "event_msg" and kind == "task_complete":
                duration = payload.get("duration_ms")
                if active is None or not when or not isinstance(duration, (int, float)):
                    gaps["incomplete_turn"] += 1
                    active = None
                    continue
                if calls:
                    gaps["unpaired_call"] += len(calls)
                # Completion timestamps and reported duration define the turn window.
                begin = when - timedelta(milliseconds=max(0, duration))

                def clipped(items):
                    return [(max(a, begin), min(b, when)) for a, b in items
                            if max(a, begin) < min(b, when)]

                tool_ms = union_ms(clipped(intervals))
                if day is None or begin.date().isoformat() == day:
                    turns.append({
                        "turn_id": payload.get("turn_id"),
                        "started": begin.isoformat(),
                        "duration_ms": round(duration),
                        "tool_elapsed_ms": tool_ms,
                        "unattributed_ms": max(0, round(duration) - tool_ms),
                        "unpaired_calls": len(calls),
                        "tool_calls": [
                            {"name": name, "started": a.isoformat(),
                             "elapsed_ms": round((b - a).total_seconds() * 1000)}
                            for name, items in sorted(tools.items()) for a, b in clipped(items)
                        ],
                        "tools": {
                            name: {"calls": len(clipped(items)), "sum_ms": sum(
                                round((b - a).total_seconds() * 1000) for a, b in clipped(items))}
                            for name, items in sorted(tools.items())
                        },
                    })
                active = None
    if active is not None:
        gaps["incomplete_turn"] += 1
    return {"file": str(path), "turns": turns, "gaps": dict(gaps)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="+", help="Explicit Codex session JSONL files")
    parser.add_argument("--date", help="Filter by turn start date in UTC (YYYY-MM-DD)")
    parser.add_argument("--json", action="store_true", help="Print detailed turn records")
    parser.add_argument("--timeline", action="store_true", help="Show each turn and its longest tool calls")
    args = parser.parse_args()
    results = [report(path, args.date) for path in args.logs]
    if args.json:
        print(json.dumps(results, indent=2))
        return
    for result in results:
        turns = result["turns"]
        print(f"\n{result['file']}")
        for field in ("duration_ms", "tool_elapsed_ms", "unattributed_ms"):
            seconds = sum(turn[field] for turn in turns) / 1000
            print(f"  {field.removesuffix('_ms')}: {seconds:.2f} s")
        print(f"  completed turns: {len(turns)}; gaps: {result['gaps']}")
        names = defaultdict(list)
        for turn in turns:
            for name, values in turn["tools"].items():
                names[name].append(values)
        for name, values in sorted(names.items()):
            print(f"  {name}: {sum(v['calls'] for v in values)} calls, "
                  f"{sum(v['sum_ms'] for v in values) / 1000:.2f} s")
        if args.timeline:
            for turn in turns:
                print(f"  {turn['started']}  turn {turn['duration_ms'] / 1000:.2f} s, "
                      f"tools {turn['tool_elapsed_ms'] / 1000:.2f} s, "
                      f"unattributed {turn['unattributed_ms'] / 1000:.2f} s")
                for call in sorted(turn["tool_calls"], key=lambda c: c["elapsed_ms"], reverse=True)[:3]:
                    print(f"    {call['started']}  {call['name']}  "
                          f"{call['elapsed_ms'] / 1000:.2f} s")
    print("\nTool time is elapsed time, including waits. Unattributed time may "
          "include model work and scheduling. Tool totals can overlap.")


if __name__ == "__main__":
    main()
