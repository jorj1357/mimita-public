"""GitHub push webhook receiver and durable local job queue.

Production deployment requires HTTPS termination and secret injection. Secrets
are read from environment variables and never written to jobs/logs. The local
HTTP handler is testable without production credentials.
"""

from __future__ import annotations

import hashlib
import hmac
import json
import os
import time
from pathlib import Path

from unstable_publish_local import validate_push_event


def verify_github_signature(body: bytes, header: str, secret: str) -> bool:
    if not secret or not header or not header.startswith("sha256="):
        return False
    expected = "sha256=" + hmac.new(secret.encode("utf-8"), body, hashlib.sha256).hexdigest()
    return hmac.compare_digest(expected, header)


def _atomic_write(path: Path, data: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(data, encoding="utf-8")
    os.replace(tmp, path)


class PushJobQueue:
    def __init__(self, root: Path):
        self.root = Path(root)
        self.pending = self.root / "pending"
        self.done = self.root / "done"

    def enqueue(self, event: dict, delivery_id: str) -> tuple[bool, str]:
        commit = validate_push_event(event, repository=str((event.get("repository") or {}).get("full_name") or ""))
        key_src = f"{delivery_id}:{commit}"
        key = hashlib.sha256(key_src.encode("utf-8")).hexdigest()[:32]
        marker = self.done / f"{key}.json"
        pending = self.pending / f"{key}.json"
        if marker.exists() or pending.exists():
            return False, str(pending if pending.exists() else marker)
        _atomic_write(pending, json.dumps({
            "delivery_id": delivery_id,
            "commit": commit,
            "event": event,
            "queued_unix": time.time(),
        }, indent=2, sort_keys=True))
        return True, str(pending)

    def claim_next(self) -> dict | None:
        if not self.pending.is_dir():
            return None
        for path in sorted(self.pending.glob("*.json")):
            try:
                record = json.loads(path.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                continue
            self.done.mkdir(parents=True, exist_ok=True)
            target = self.done / path.name
            try:
                os.replace(path, target)
            except OSError:
                continue
            record["job_path"] = str(target)
            return record
        return None


def handle_webhook(
    *,
    body: bytes,
    headers: dict[str, str],
    secret: str,
    queue: PushJobQueue,
    repository: str,
    allowed_actors: set[str],
    delivery_id: str = "",
) -> tuple[int, dict]:
    lower = {str(k).lower(): str(v) for k, v in headers.items()}
    if not verify_github_signature(body, lower.get("x-hub-signature-256", ""), secret):
        return 401, {"error": "invalid webhook signature"}
    if lower.get("x-github-event", "") not in ("", "push"):
        return 202, {"ignored": "not a push event"}
    try:
        event = json.loads(body.decode("utf-8"))
    except (UnicodeDecodeError, ValueError):
        return 400, {"error": "invalid JSON"}
    try:
        validate_push_event(event, repository=repository, branch="unstable", allowed_actors=allowed_actors)
    except Exception as error:
        return 403, {"error": str(error)}
    delivery = delivery_id or lower.get("x-github-delivery", "") or f"delivery-{time.time_ns()}"
    enqueued, path = queue.enqueue(event, delivery)
    return (202 if enqueued else 200), {"queued": enqueued, "job": Path(path).name}


def main() -> int:
    import argparse
    from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8787)
    parser.add_argument("--queue", type=Path, required=True)
    parser.add_argument("--repository", required=True)
    parser.add_argument("--allowed-actor", action="append", required=True)
    parser.add_argument("--secret-env", default="MIMITA_RELEASE_WEBHOOK_SECRET")
    parser.add_argument("--max-body-bytes", type=int, default=1024 * 1024)
    args = parser.parse_args()
    secret = os.environ.get(args.secret_env, "")
    if not secret:
        raise SystemExit(f"{args.secret_env} is required")
    queue = PushJobQueue(args.queue)
    allowed = set(args.allowed_actor)

    class Handler(BaseHTTPRequestHandler):
        def do_POST(self):
            try:
                length = int(self.headers.get("Content-Length", "0") or "0")
            except ValueError:
                length = -1
            if length < 0 or length > args.max_body_bytes:
                reply = json.dumps({"error": "request body too large or invalid"}).encode("utf-8")
                self.send_response(413)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(reply)))
                self.end_headers()
                self.wfile.write(reply)
                return
            body = self.rfile.read(length)
            code, reply = handle_webhook(
                body=body, headers=dict(self.headers), secret=secret, queue=queue,
                repository=args.repository, allowed_actors=allowed)
            payload = json.dumps(reply).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)

        def log_message(self, fmt, *values):
            # Never log request headers/body (may carry signatures).
            super().log_message("webhook %s", self.path)

    ThreadingHTTPServer((args.host, args.port), Handler).serve_forever()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
