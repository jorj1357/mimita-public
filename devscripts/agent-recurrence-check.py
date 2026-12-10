"""Inspect a stored user context with the deterministic recurrence matcher."""

from __future__ import annotations

import argparse
import json

try:
    from agent_context_recurrence import check_recurrence
    from agent_coord import CoordStore
except ImportError:
    from devscripts.agent_context_recurrence import check_recurrence
    from devscripts.agent_coord import CoordStore


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Read-only lexical recurrence check for one user context")
    parser.add_argument("--context-id", required=True,
                        help="stored user-context ID to compare")
    parser.add_argument("--json", action="store_true",
                        help="emit JSON (the default is also JSON)")
    args = parser.parse_args()

    store = CoordStore(publish_docs=False)
    try:
        try:
            current = store._context_view(store._context_row(args.context_id))
        except Exception as exc:
            print(json.dumps({"error": str(exc)}, ensure_ascii=True))
            return 2
        prior = store.user_context_list(limit=500)
        result = check_recurrence(current, prior)
        print(json.dumps({
            "current_context_id": args.context_id,
            "event_journal": str(store.root / "events.jsonl"),
            "logged_at_intake": any(
                row.get("context_id") == args.context_id
                for row in _recent_recurrence_events(store, args.context_id)),
            "recurrence": result,
        }, ensure_ascii=True, sort_keys=True, indent=2))
        return 0
    finally:
        store.close()


def _recent_recurrence_events(store: CoordStore,
                              context_id: str) -> list[dict]:
    rows = store.conn.execute(
        "SELECT fields FROM events "
        "WHERE event='coord.user_context.recurrence_checked' "
        "AND fields LIKE ? ORDER BY seq DESC LIMIT 20",
        (f'%"context_id":"{context_id}"%',)).fetchall()
    result = []
    for row in rows:
        try:
            result.append(json.loads(row["fields"] or "{}"))
        except (TypeError, ValueError):
            continue
    return result


if __name__ == "__main__":
    raise SystemExit(main())
