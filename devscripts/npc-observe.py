#!/usr/bin/env python3
"""Build a compact NPC observation bundle from a run journal.

Why this exists: `npc.window` and the telemetry edge events answer where each
NPC is, what it is trying to do, and why it is stuck, but reading them from a
raw multi-hundred-MB journal is slow. This tool streams the existing reader
(`events-query.py`) once and writes a small bundle:

  summary.md        the story: per-actor route/cart/level state, suspects
  actors.csv        one row per living NPC for the last window
  topdown.txt       ASCII X/Y map with NPC dots and the payload cart
  topdown.html      the same map as a standalone SVG page
  route-profile.txt route distance vs height, showing who is above/below
  events-10s.jsonl  only the failure window (default last 10 s)

It reads journals only. It does not prove compilation, visuals, or gameplay
acceptance; a visible run remains the human check.

Examples:
  python devscripts/npc-observe.py 20261206_170635 --bundle .dev/bundles/170635
  python devscripts/npc-observe.py <run> --preset npc-stuck --slice-seconds 15
"""
from __future__ import annotations

import argparse
import fnmatch
import importlib.util
import json
import sys
from collections import deque
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

PRESETS = {
    "payload-cart": {"npc.*", "payload.*"},
    "npc-targeting": {"npc.window", "npc.target-decision", "npc.target-changed",
                      "npc.engage-summary"},
    "npc-stuck": {"npc.window", "npc.reversal", "npc.corner-stuck",
                  "npc.path-progress", "npc.telemetry-window"},
    "npc-combat": {"npc.window", "npc.engage-summary", "npc.fire-gate"},
}

FLAG_AT_CART = 1
FLAG_RETURNING = 2
FLAG_PATH_BLOCKED = 4
FLAG_TARGET_VISIBLE = 8
FLAG_TARGET_IN_LEASH = 16


def load_events_query():
    path = Path(__file__).resolve().parent / "events-query.py"
    spec = importlib.util.spec_from_file_location("events_query", path)
    if spec is None or spec.loader is None:
        raise SystemExit(f"cannot load {path}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def rows_to_dicts(cols: list[str], rows: list) -> list[dict]:
    out: list[dict] = []
    for row in rows:
        if isinstance(row, dict):
            out.append(row)
            continue
        if not isinstance(row, list):
            continue
        out.append({name: row[i] for i, name in enumerate(cols) if i < len(row)})
    return out


def as_float(value, fallback: float = float("nan")) -> float:
    try:
        return float(value)
    except (TypeError, ValueError):
        return fallback


def as_int(value, fallback: int = 0) -> int:
    try:
        return int(value)
    except (TypeError, ValueError):
        return fallback


def load_bundle_source(journals: list[Path]) -> dict:
    """Stream the journals once and keep only the observation facts."""
    events = load_events_query()
    source = {
        "window": None,          # (t, cols, rows)
        "window_count": 0,
        "cart_summary": None,    # (t, fields)
        "cart_trace": None,      # (t, fields)
        "telemetry": None,       # (t, fields)
        "edges": [],             # (t, name, fields)
        "trails": {},            # actor id -> list[(x, y)]
        "slice": deque(),        # bounded recent (t, name, record)
        "first_t": None,
        "last_t": None,
    }
    slice_seconds = 60
    for record, _length, name in events.iter_records(journals):
        t = record.get("t")
        t = float(t) if isinstance(t, (int, float)) else None
        fields = record.get("fields") or {}
        if t is not None:
            if source["first_t"] is None or t < source["first_t"]:
                source["first_t"] = t
            if source["last_t"] is None or t > source["last_t"]:
                source["last_t"] = t
            source["slice"].append((t, name, record))
            while (source["slice"] and
                   t - source["slice"][0][0] > slice_seconds):
                source["slice"].popleft()
            while len(source["slice"]) > 30000:
                source["slice"].popleft()
        if name == "npc.window":
            cols = fields.get("cols") or []
            rows = fields.get("rows") or []
            source["window"] = (t, cols, rows)
            source["window_count"] += 1
            for actor in rows_to_dicts(cols, rows):
                actor_id = as_int(actor.get("id"), -1)
                if actor_id < 0:
                    continue
                trail = source["trails"].setdefault(actor_id, [])
                trail.append((as_float(actor.get("x"), 0.0),
                              as_float(actor.get("y"), 0.0)))
                if len(trail) > 60:
                    del trail[0]
        elif name == "payload.cart-summary":
            source["cart_summary"] = (t, fields)
        elif name == "payload.cart-trace":
            source["cart_trace"] = (t, fields)
        elif name == "npc.telemetry-window":
            source["telemetry"] = (t, fields)
        elif name in (
            "npc.reversal",
            "npc.corner-stuck",
            "npc.target-decision",
            "npc.engage-summary",
            "npc.path-progress",
        ):
            source["edges"].append((t, name, fields))
    return source


def anchor_time(source: dict) -> float | None:
    candidates = []
    for wanted in ("npc.corner-stuck", "npc.reversal"):
        hits = [t for t, name, _ in source["edges"] if name == wanted and t]
        if hits:
            candidates.append(max(hits))
    if source["window"] and source["window"][0] is not None:
        candidates.append(source["window"][0])
    if not candidates:
        return source["last_t"]
    anchor = max(candidates)
    # A stale failure event must not hide the current window.
    if source["last_t"] is not None and anchor < source["last_t"] - 60.0:
        anchor = source["last_t"]
    return anchor


def actors_from_window(source: dict) -> list[dict]:
    if not source["window"]:
        return []
    _t, cols, rows = source["window"]
    return rows_to_dicts(cols or [], rows or [])


def suspects(actors: list[dict]) -> list[tuple[str, str]]:
    out: list[tuple[str, str]] = []
    for actor in actors:
        actor_id = as_int(actor.get("id"), -1)
        flags = as_int(actor.get("flags"), 0)
        reversals = as_int(actor.get("reversals_10s"), 0)
        dz = as_float(actor.get("dz"), 0.0)
        reasons = []
        if reversals >= 3:
            reasons.append(f"{reversals} reversals/10s")
        if flags & FLAG_PATH_BLOCKED:
            reasons.append("path blocked")
        if as_int(actor.get("blocked"), 0):
            reasons.append("blocked")
        if abs(dz) > 2.0:
            reasons.append(f"dz {dz:+.1f} m")
        if as_float(actor.get("route"), -1.0) < 0.0:
            reasons.append("no route projection")
        if reasons:
            out.append((f"npc {actor_id}", ", ".join(reasons)))
    return out


def write_actors_csv(path: Path, cols: list[str], rows: list) -> None:
    lines = [",".join(cols)]
    for row in rows:
        if isinstance(row, dict):
            values = [row.get(name, "") for name in cols]
        else:
            values = row
        lines.append(",".join(str(value) for value in values))
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def write_summary(path: Path, run_id: str, journals: list[Path],
                  source: dict, slice_seconds: int) -> None:
    actors = actors_from_window(source)
    lines = [f"# NPC observation bundle — run {run_id}", ""]
    lines.append(f"journals: {len(journals)}")
    for journal in journals:
        lines.append(f"- {journal}")
    if source["first_t"] is not None and source["last_t"] is not None:
        lines.append(
            f"window: {source['last_t'] - source['first_t']:.1f} s, "
            f"{source['window_count']} npc.window events")
    telemetry = source["telemetry"]
    if telemetry:
        fields = telemetry[1]
        lines.append(
            "journal budget: "
            f"{as_float(fields.get('bytes_per_minute'), 0.0):.2f} MB/min "
            f"(budget {as_float(fields.get('budget_mb_per_minute'), 0.0):.2f}, "
            f"exceeded={fields.get('budget_exceeded')})")
        top = fields.get("top_types") or []
        if top:
            lines.append("top types this window:")
            for entry in top[:5]:
                if isinstance(entry, dict):
                    lines.append(
                        f"- {entry.get('event')}: {as_int(entry.get('bytes'))} B")
    lines.append("")
    lines.append(f"## Actors (last npc.window, {len(actors)} living)")
    lines.append("")
    lines.append("| id | team | route | cart | dz | in_vol | goal | target | "
                 "target_dist | path_nodes | path_index | rev10 | net2 | flags |")
    lines.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for actor in sorted(actors, key=lambda a: as_int(a.get("id"), 0)):
        lines.append(
            "| {id} | {team} | {route} | {cart} | {dz} | {vol} | {goal} | "
            "{target} | {dist} | {pn} | {pi} | {rev} | {net} | {flags} |".format(
                id=as_int(actor.get("id")),
                team=as_int(actor.get("team")),
                route=f"{as_float(actor.get('route'), -1.0):.1f}",
                cart=f"{as_float(actor.get('cart'), -1.0):.1f}",
                dz=f"{as_float(actor.get('dz'), 0.0):+.2f}",
                vol=as_int(actor.get("in_volume")),
                goal=as_int(actor.get("goal")),
                target=as_int(actor.get("target")),
                dist=f"{as_float(actor.get('target_distance'), -1.0):.1f}",
                pn=as_int(actor.get("path_nodes")),
                pi=as_int(actor.get("path_index")),
                rev=as_int(actor.get("reversals_10s")),
                net=f"{as_float(actor.get('net_2s'), -1.0):.1f}",
                flags=as_int(actor.get("flags")),
            ))
    found = suspects(actors)
    lines.append("")
    lines.append("## Suspects")
    if not found:
        lines.append("- none in the last window")
    for name, reason in found:
        lines.append(f"- {name}: {reason}")
    edges = source["edges"]
    if edges:
        lines.append("")
        lines.append("## Change-edge events")
        counts: dict[str, int] = {}
        for _t, name, _fields in edges:
            counts[name] = counts.get(name, 0) + 1
        for name, count in sorted(counts.items()):
            lines.append(f"- {name}: {count}")
        last = edges[-1]
        lines.append(
            f"- last: {last[1]} t={last[0]} {json.dumps(last[2])[:300]}")
    lines.append("")
    lines.append(f"## Failure slice")
    lines.append(f"- events-10s.jsonl covers the last {slice_seconds} s "
                 f"ending at the selected anchor")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def grid_from_points(points: list[tuple[float, float]],
                     width: int = 64, height: int = 28):
    if not points:
        return None
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    min_x, max_x = min(xs), max(xs)
    min_y, max_y = min(ys), max(ys)
    if max_x - min_x < 1.0:
        max_x = min_x + 1.0
    if max_y - min_y < 1.0:
        max_y = min_y + 1.0
    cells = [[" "] * width for _ in range(height)]

    def project(x: float, y: float) -> tuple[int, int]:
        col = int((x - min_x) / (max_x - min_x) * (width - 1))
        row = int((max_y - y) / (max_y - min_y) * (height - 1))
        return max(0, min(width - 1, col)), max(0, min(height - 1, row))

    return cells, (min_x, max_x, min_y, max_y), project


def write_topdown_txt(path: Path, actors: list[dict], cart_xy, trails: dict
                      ) -> None:
    points = [(as_float(a.get("x"), 0.0), as_float(a.get("y"), 0.0))
              for a in actors]
    if cart_xy:
        points.append(cart_xy)
    built = grid_from_points(points)
    if built is None:
        path.write_text("(no actor positions)\n", encoding="utf-8")
        return
    cells, bounds, project = built
    for actor in actors:
        col, row = project(as_float(actor.get("x"), 0.0),
                           as_float(actor.get("y"), 0.0))
        cells[row][col] = "*"
    for actor_id, trail in trails.items():
        for x, y in trail[-20:]:
            col, row = project(x, y)
            if cells[row][col] == " ":
                cells[row][col] = "."
    if cart_xy:
        col, row = project(*cart_xy)
        cells[row][col] = "@"
    lines = ["NPC top-down map (x right, y up; * npc, @ cart, . trail)", ""]
    lines.extend("".join(row) for row in cells)
    lines.append("")
    lines.append(
        f"bounds x {bounds[0]:.1f}..{bounds[1]:.1f}  "
        f"y {bounds[2]:.1f}..{bounds[3]:.1f}")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def write_topdown_html(path: Path, actors: list[dict], cart_xy, run_id: str
                       ) -> None:
    points = [(as_float(a.get("x"), 0.0), as_float(a.get("y"), 0.0))
              for a in actors]
    if cart_xy:
        points.append(cart_xy)
    width, height = 900, 520
    if points:
        min_x = min(p[0] for p in points)
        max_x = max(p[0] for p in points)
        min_y = min(p[1] for p in points)
        max_y = max(p[1] for p in points)
    else:
        min_x, max_x, min_y, max_y = 0.0, 1.0, 0.0, 1.0
    if max_x - min_x < 1.0:
        max_x = min_x + 1.0
    if max_y - min_y < 1.0:
        max_y = min_y + 1.0

    def project(x: float, y: float) -> tuple[float, float]:
        px = 20.0 + (x - min_x) / (max_x - min_x) * (width - 40.0)
        py = height - 20.0 - (y - min_y) / (max_y - min_y) * (height - 40.0)
        return px, py

    parts = [
        "<!doctype html><html><head><meta charset='utf-8'>",
        f"<title>NPC top-down — {run_id}</title>",
        "<style>body{background:#0f1115;color:#e8e8e8;font-family:monospace}"
        "circle{fill:#61dafb}text{fill:#cfd8e3;font-size:11px}"
        "rect{fill:#ffb020}</style></head><body>",
        f"<h2>NPC top-down — {run_id}</h2>",
        f"<svg width='{width}' height='{height}'>",
    ]
    if cart_xy:
        px, py = project(*cart_xy)
        parts.append(f"<rect x='{px - 8:.1f}' y='{py - 8:.1f}' "
                     f"width='16' height='16'/>")
        parts.append(f"<text x='{px + 12:.1f}' y='{py + 4:.1f}'>cart</text>")
    for actor in actors:
        actor_id = as_int(actor.get("id"))
        px, py = project(as_float(actor.get("x"), 0.0),
                         as_float(actor.get("y"), 0.0))
        parts.append(f"<circle cx='{px:.1f}' cy='{py:.1f}' r='4'/>")
        parts.append(f"<text x='{px + 6:.1f}' y='{py - 6:.1f}'>{actor_id}</text>")
    parts.append("</svg></body></html>")
    path.write_text("\n".join(parts) + "\n", encoding="utf-8")


def write_route_profile(path: Path, actors: list[dict]) -> None:
    lines = ["route distance vs height (sorted by route)", ""]
    lines.append(f"{'id':>5}{'route':>10}{'dz':>9}{'cart':>9}"
                 f"{'in_vol':>8}{'blocked':>9}{'reversals':>10}")
    ordered = sorted(actors, key=lambda a: as_float(a.get("route"), 1e9))
    for actor in ordered:
        lines.append(
            f"{as_int(actor.get('id')):>5}"
            f"{as_float(actor.get('route'), -1.0):>10.1f}"
            f"{as_float(actor.get('dz'), 0.0):>+9.2f}"
            f"{as_float(actor.get('cart'), -1.0):>9.1f}"
            f"{as_int(actor.get('in_volume')):>8}"
            f"{as_int(actor.get('blocked')):>9}"
            f"{as_int(actor.get('reversals_10s')):>10}")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Build a compact NPC observation bundle from a run.")
    parser.add_argument("run", nargs="?",
                        help="run id, run directory, or events*.jsonl path")
    parser.add_argument("--bundle", required=True, help="output bundle directory")
    parser.add_argument("--preset", choices=sorted(PRESETS), default="payload-cart")
    parser.add_argument("--instance", choices=["all", "server"], default="server")
    parser.add_argument("--slice-seconds", type=int, default=10)
    args = parser.parse_args()

    events = load_events_query()
    journals = events.resolve_run(args.run)
    if not journals:
        print("no journals found for the requested run", file=sys.stderr)
        return 2
    if args.instance == "server":
        journals = [j for j in journals if "server" in j.parent.name] or journals

    source = load_bundle_source(journals)
    if not source["window"]:
        print("no npc.window event found; run a generation with the batched "
              "NPC telemetry", file=sys.stderr)
        return 2

    run_id = journals[-1].parent.parent.name
    bundle = Path(args.bundle)
    bundle.mkdir(parents=True, exist_ok=True)

    actors = actors_from_window(source)
    cols = source["window"][1] or []
    rows = source["window"][2] or []
    write_actors_csv(bundle / "actors.csv", cols, rows)

    cart_xy = None
    cart_fields = {}
    if source["cart_summary"]:
        cart_fields = source["cart_summary"][1]
        cart = cart_fields.get("cart")
        if isinstance(cart, list) and len(cart) >= 2:
            cart_xy = (as_float(cart[0]), as_float(cart[1]))
    elif source["cart_trace"]:
        cart_fields = source["cart_trace"][1]
        cart = cart_fields.get("cart_position")
        if isinstance(cart, list) and len(cart) >= 2:
            cart_xy = (as_float(cart[0]), as_float(cart[1]))

    write_summary(bundle / "summary.md", run_id, journals, source,
                  args.slice_seconds)
    write_topdown_txt(bundle / "topdown.txt", actors, cart_xy, source["trails"])
    write_topdown_html(bundle / "topdown.html", actors, cart_xy, run_id)
    write_route_profile(bundle / "route-profile.txt", actors)
    if cart_fields:
        (bundle / "cart-summary.json").write_text(
            json.dumps(cart_fields, indent=2) + "\n", encoding="utf-8")

    anchor = anchor_time(source)
    patterns = PRESETS[args.preset]
    if anchor is not None:
        start = anchor - args.slice_seconds
        with (bundle / "events-10s.jsonl").open("w", encoding="utf-8") as out:
            for t, name, record in source["slice"]:
                if t is None or t < start or t > anchor:
                    continue
                if not any(_match(name, pattern) for pattern in patterns):
                    continue
                out.write(json.dumps(record, separators=(",", ":")) + "\n")
    else:
        (bundle / "events-10s.jsonl").write_text("", encoding="utf-8")

    found = suspects(actors)
    print(f"bundle: {bundle}")
    print(f"run: {run_id}  journals: {len(journals)}  windows: "
          f"{source['window_count']}  actors: {len(actors)}")
    print(f"suspects: {len(found)}")
    for name, reason in found[:5]:
        print(f"  {name}: {reason}")
    return 0


def _match(name: str, pattern: str) -> bool:
    return fnmatch.fnmatchcase(name, pattern)


if __name__ == "__main__":
    raise SystemExit(main())
