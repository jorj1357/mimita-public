"""R-STREAM-HIGHLIGHTS-01. Run ClipForge stream discovery and review."""
from __future__ import annotations

import argparse
import json
import os
import shutil
import time
from pathlib import Path

from automation.stream_highlights import connect, discover_file, event, load_config, render_clip, scan
from automation.stream_publish import refresh_status, schedule
from automation.stream_review import start_review


def main() -> int:
    example = Path(__file__).with_name("stream-config.example.json")
    user_config = Path(os.environ.get("LOCALAPPDATA", str(Path.home()))) / "MiMITA" / "stream-highlights" / "config.json"
    parser = argparse.ArgumentParser(description="MiMITA stream highlights")
    parser.add_argument("--config", type=Path, default=user_config if user_config.exists() else example)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("init", help="Create your editable local configuration")
    scan_parser = commands.add_parser("scan", help="Discover and render finished recordings once")
    scan_parser.add_argument("--file", type=Path, help="Process this local video only")
    scan_parser.add_argument("--no-render", action="store_true")
    for name in ("watch", "serve"):
        command = commands.add_parser(name)
        command.add_argument("--port", type=int, default=8765)
    commands.add_parser("list", help="Print the clip ledger as JSON")
    commands.add_parser("ledger", help="Print sources, clips and events as JSON")
    for name in ("render", "approve", "refresh", "retry"):
        command = commands.add_parser(name)
        command.add_argument("id")
        if name == "render":
            command.add_argument("--no-music", action="store_true")
    command = commands.add_parser("schedule")
    command.add_argument("id")
    command.add_argument("--when", required=True, help="ISO 8601 timestamp with timezone")
    command = commands.add_parser("link-post", help="Link a manually reconciled Metricool post")
    command.add_argument("id")
    command.add_argument("post_id")
    args = parser.parse_args()
    if args.command == "init":
        user_config.parent.mkdir(parents=True, exist_ok=True)
        if user_config.exists():
            print(f"Configuration already exists: {user_config}")
        else:
            shutil.copyfile(example, user_config)
            print(f"Created {user_config}")
        return 0
    config = load_config(args.config)
    if args.command == "scan":
        source_id = None
        if args.file:
            with connect(config) as db:
                source_id = discover_file(db, args.file)
            if not source_id:
                raise ValueError("Source could not be read")
            config = dict(config, folders=[], feeds=[])
        scan(config, render=not args.no_render, feeds=not bool(args.file), only_source=source_id)
    elif args.command in {"watch", "serve"}:
        server = start_review(config, args.port)
        try:
            if args.command == "serve":
                while True:
                    time.sleep(3600)
            else:
                next_feed = 0
                next_status = 0
                while True:
                    config.update(load_config(args.config))
                    now = time.monotonic()
                    fetch = now >= next_feed
                    try:
                        scan(config, feeds=fetch)
                    except Exception as exc:
                        print(f"[R-STREAM-HIGHLIGHTS-01] scan.failed {exc}", flush=True)
                    if fetch:
                        next_feed = now + max(60, config.get("feed_interval_seconds", 900))
                    if now >= next_status:
                        with connect(config) as db:
                            pending = db.execute("SELECT id FROM clips WHERE post_id IS NOT NULL "
                                "AND state IN ('scheduled','scheduled_unverified')").fetchall()
                            for clip in pending:
                                try:
                                    refresh_status(db, clip["id"], config)
                                except Exception as exc:
                                    print(f"[R-STREAM-HIGHLIGHTS-01] status.failed {clip['id']} {exc}", flush=True)
                        next_status = now + 300
                    time.sleep(max(10, config.get("scan_interval_seconds", 60)))
        except KeyboardInterrupt:
            pass
        finally:
            server.shutdown()
            server.server_close()
    else:
        with connect(config) as db:
            if args.command == "list":
                print(json.dumps([dict(row) for row in db.execute(
                    "SELECT clips.*,sources.path AS source_path FROM clips JOIN sources "
                    "ON sources.id=clips.source_id ORDER BY clips.updated DESC")], indent=2))
            elif args.command == "ledger":
                print(json.dumps({table: [dict(row) for row in db.execute(f"SELECT * FROM {table}")]
                                  for table in ("sources", "clips", "events")}, indent=2, ensure_ascii=False))
            elif args.command == "render":
                if args.no_music:
                    with db:
                        changed = db.execute("UPDATE clips SET music_id=-1 WHERE id=? "
                            "AND state IN ('candidate','render_failed','rendered','approved')", (args.id,)).rowcount
                        if not changed:
                            raise ValueError("Clip cannot be changed")
                render_clip(db, args.id, config)
            elif args.command == "approve":
                with db:
                    changed = db.execute("UPDATE clips SET state='approved',updated=? "
                                         "WHERE id=? AND state='rendered'", (time.time(), args.id)).rowcount
                    if not changed:
                        raise ValueError("Only rendered clips can be approved")
                    event(db, "clip.approved", args.id)
            elif args.command == "schedule":
                schedule(db, args.id, args.when, config)
            elif args.command == "refresh":
                refresh_status(db, args.id, config)
            elif args.command == "retry":
                with db:
                    source = db.execute("UPDATE sources SET state='discovered',error='' "
                                        "WHERE id=? AND state IN ('failed','analyzing')", (args.id,)).rowcount
                    clip = db.execute("UPDATE clips SET state='candidate',error='' "
                                      "WHERE id=? AND state IN ('render_failed','rendering')", (args.id,)).rowcount
                    if not source and not clip:
                        raise ValueError("No failed source or render with that ID")
            elif args.command == "link-post":
                with db:
                    changed = db.execute("UPDATE clips SET post_id=?,state='scheduled_unverified' "
                                         "WHERE id=? AND state='uncertain'", (args.post_id, args.id)).rowcount
                    if not changed:
                        raise ValueError("Only uncertain posts can be linked")
                refresh_status(db, args.id, config)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
