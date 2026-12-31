"""Summarize a real RPG spawner playtest journal. Pass a run directory or JSONL file."""
import argparse
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("journal", type=Path)
    parser.add_argument("--spawner", default="goblin-spawner")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    paths = ([args.journal] if args.journal.is_file() else
             sorted(args.journal.glob("client-*/events*.jsonl")) +
             sorted(args.journal.glob("server-*/events*.jsonl")))
    rows, native, spawned, states = [], set(), set(), set()
    violations = []
    cap_seen = False
    for path in paths:
        with path.open(encoding="utf-8", errors="replace") as journal:
            for line in journal:
                if '"monster-spawner.' not in line and '"luau.actor.spawn"' not in line:
                    continue
                try:
                    event = json.loads(line)
                except ValueError:
                    continue
                fields = event.get("fields", {})
                if event.get("event") == "luau.actor.spawn":
                    native.add((fields.get("script_id"), fields.get("actor")))
                elif event.get("event") == "luau.script.event":
                    data = fields.get("fields", {})
                    if data.get("spawner") != args.spawner:
                        continue
                    name = fields.get("name")
                    if name == "monster-spawner.status":
                        states.add(data.get("status"))
                        if data.get("status") == "at_limit" and data.get("living") == data.get("limit"):
                            cap_seen = True
                        rows.append((event.get("wall_time", ""),
                                     f'{data.get("status")} | {data.get("living")}/{data.get("limit")} living | '
                                     f'{data.get("nearest_distance", -1):.1f} m / {data.get("radius")} m'))
                    elif name == "monster-spawner.spawned":
                        if data.get("living", 0) > data.get("limit", 0):
                            violations.append(f"NPC {data.get('actor')} exceeded the living limit")
                        key = (fields.get("script_id"), data.get("actor"))
                        spawned.add(key)
                        rows.append((event.get("wall_time", ""),
                                     f'NPC {data.get("actor")} spawned | {data.get("living")}/{data.get("limit")} living'))
    confirmed = spawned & native
    lines = [f"# Spawner proof: {args.spawner}", "",
             f"Journal: {args.journal}",
             f"Native-confirmed spawns: {len(confirmed)} / {len(spawned)} reported",
             f"States observed: {', '.join(sorted(str(s) for s in states)) or 'none'}",
             f"Cap observed: {cap_seen}",
             f"Limit violations: {len(violations)}", "",
             *[f"- {time}  {message}" for time, message in rows]]
    report = "\n".join(lines) + "\n"
    print(report, end="")
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(report, encoding="utf-8")
    return 0 if confirmed == spawned and confirmed and cap_seen and not violations and {"outside", "active", "at_limit"} <= states else 1


if __name__ == "__main__":
    raise SystemExit(main())
