"""Builder service: claim verified GitHub push jobs and submit them to the root dev-loop.

The webhook receiver writes HMAC-verified push jobs into a durable queue. This
service consumes one job at a time only when its checkout is clean at the exact
pushed commit, records an authorized coordination build request, and asks the
running root dev-loop to execute its `release-build` action. The root dev-loop is
the only compiler and performs launcher build, packaging/signing, GitHub
publication, and Discord notification.

Secrets are read from environment variables only and are never logged.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

DEVSCRIPTS = Path(__file__).resolve().parent
ROOT = DEVSCRIPTS.parent
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from release_webhook import PushJobQueue  # noqa: E402
from unstable_publish_local import validate_push_event  # noqa: E402

RELEASE_AGENT = "release-builder"
RELEASE_ISSUE = "issue-0bff776475f1"


class ReleaseServiceError(RuntimeError):
    pass


def load_release_env(environ: dict[str, str] | None = None) -> dict:
    env = os.environ if environ is None else environ
    repository = (env.get("MIMITA_RELEASE_REPOSITORY") or "jorj1357/mimita-public").strip()
    actors = {item.strip() for item in (env.get("MIMITA_RELEASE_ALLOWED_ACTORS") or "").split(",") if item.strip()}
    return {
        "repository": repository,
        "allowed_actors": actors,
        "github_token": env.get("MIMITA_RELEASE_GITHUB_TOKEN", ""),
        "github_api_base": env.get("MIMITA_RELEASE_GITHUB_API_BASE", "https://api.github.com"),
        "github_upload_base": env.get("MIMITA_RELEASE_GITHUB_UPLOAD_BASE", "https://uploads.github.com"),
        "webhook_secret": env.get("MIMITA_RELEASE_WEBHOOK_SECRET", ""),
        "key_id": env.get("MIMITA_RELEASE_KEY_ID", ""),
        "signing_key_file": env.get("MIMITA_RELEASE_SIGNING_KEY_FILE", ""),
        "discord_webhook_url": env.get("MIMITA_RELEASE_DISCORD_WEBHOOK_URL", ""),
        "discord_role_id": env.get("MIMITA_RELEASE_DISCORD_ROLE_ID", ""),
        "dev_loop": env.get("MIMITA_RELEASE_DEV_LOOP", str(ROOT / "devscripts" / "dev-loop.py")),
    }


def validate_clean_exact_checkout(repo: Path, commit: str) -> None:
    repo = Path(repo)
    commit = str(commit or "").lower()
    if len(commit) != 40 or any(c not in "0123456789abcdef" for c in commit):
        raise ReleaseServiceError("release commit must be a full 40-hex SHA")
    try:
        head = subprocess.check_output(["git", "-C", str(repo), "rev-parse", "HEAD"], text=True).strip().lower()
    except (OSError, subprocess.CalledProcessError) as error:
        raise ReleaseServiceError(f"cannot inspect release checkout: {error}") from error
    if head != commit:
        raise ReleaseServiceError(f"release checkout HEAD {head} does not match pushed commit {commit}")
    status = subprocess.check_output(
        ["git", "-C", str(repo), "status", "--porcelain", "--untracked-files=normal"], text=True).strip()
    if status:
        raise ReleaseServiceError("release checkout is dirty or has untracked files; exact-commit build refused")


def _changed_paths(repo: Path, commit: str) -> list[str]:
    try:
        output = subprocess.check_output(
            ["git", "-C", str(repo), "diff-tree", "--root", "--no-commit-id", "--name-only", "-r", commit],
            text=True,
        )
    except (OSError, subprocess.CalledProcessError):
        return ["launcher/main.cpp"]
    paths = [line.strip() for line in output.splitlines() if line.strip()]
    return paths[:64] or ["launcher/main.cpp"]


def create_release_build_request(
    *, repo: Path, commit: str, requester: str = RELEASE_AGENT,
    coord_store=None,
) -> str:
    """File and auto-approve a coordination build request for one release commit."""
    if coord_store is None:
        from devscripts.agent_coord import CoordStore, CoordError
        store = CoordStore(publish_docs=False)
        own_store = True
    else:
        store = coord_store
        own_store = False
        CoordError = RuntimeError  # type: ignore[assignment]
    try:
        try:
            store.require_agent(requester)
        except CoordError:
            store.begin(requester, "Build and publish authorized unstable releases",
                        issue_id=RELEASE_ISSUE)
        created = store.build_request(
            requester, kind="integration", issue_id=RELEASE_ISSUE,
            paths=_changed_paths(repo, commit),
            why=f"Publish authorized unstable push {commit[:12]}",
            expected_seconds=300, allow_redundant=True,
        )
        if created.get("duplicate") and created.get("request"):
            existing_id = str(created["request"])
            row = store.conn.execute(
                "SELECT status FROM build_requests WHERE request_id=?", (existing_id,)
            ).fetchone()
            if row is not None and str(row["status"]) == "approved":
                return existing_id
            raise ReleaseServiceError(
                f"build request {existing_id} for the same snapshot is already {row['status'] if row else 'unknown'}")
        if created.get("rejected") or not created.get("request"):
            raise ReleaseServiceError(f"build request rejected: {created.get('reason') or 'unknown'}")
        request_id = str(created["request"])
        decision = store.build_auto_approve(
            requester, request_id, ttl_minutes=5.0, max_cpu=90.0, min_ram_mb=1024.0)
        if not decision.get("applied"):
            raise ReleaseServiceError(
                f"build request {request_id} requires approval: {decision.get('reason') or decision.get('status') or 'pending'}")
        return request_id
    finally:
        if own_store:
            store.close()


def _sync_checkout(repo: Path, commit: str) -> None:
    """Advance a clean builder checkout to the exact pushed commit."""
    status = subprocess.check_output(
        ["git", "-C", str(repo), "status", "--porcelain", "--untracked-files=normal"], text=True).strip()
    if status:
        raise ReleaseServiceError("release checkout is dirty or has untracked files; refusing to sync checkout")
    subprocess.check_call(["git", "-C", str(repo), "fetch", "origin", "unstable"])
    subprocess.check_call(["git", "-C", str(repo), "checkout", "--detach", commit])
    validate_clean_exact_checkout(repo, commit)


def submit_next_job(
    *,
    queue: PushJobQueue,
    repo: Path,
    config: dict,
    runner,
    state_root: Path,
    coord_store=None,
    sync_checkout: bool = False,
) -> dict | None:
    job = queue.claim_next()
    if job is None:
        return None
    delivery_id = str(job.get("delivery_id") or "")
    event = job.get("event") or {}
    state_root = Path(state_root)
    state_root.mkdir(parents=True, exist_ok=True)
    record_path = state_root / f"{delivery_id or 'job'}.json"

    def fail(message: str) -> dict:
        record = {
            "delivery_id": delivery_id, "status": "failed", "error": message,
            "job_path": job.get("job_path", ""), "utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        }
        record_path.write_text(json.dumps(record, indent=2), encoding="utf-8")
        return record

    try:
        commit = validate_push_event(
            event, repository=str(config.get("repository") or ""), branch="unstable",
            allowed_actors=set(config.get("allowed_actors") or []),
        )
        if sync_checkout:
            _sync_checkout(Path(repo), commit)
        else:
            validate_clean_exact_checkout(repo, commit)
        request_id = create_release_build_request(
            repo=Path(repo), commit=commit, requester=RELEASE_AGENT, coord_store=coord_store)
    except Exception as error:
        return fail(str(error))
    result = runner({
        "build_request": request_id,
        "release_commit": commit,
        "release_job": str(job.get("job_path") or ""),
        "agent": RELEASE_AGENT,
    })
    if isinstance(result, dict):
        accepted = bool(result.get("accepted", result.get("success", False)))
        error = str(result.get("error") or result.get("message") or "")
    else:
        accepted = bool(result)
        error = "" if accepted else "root dev-loop release-build request rejected"
    record = {
        "delivery_id": delivery_id, "commit": commit, "build_request": request_id,
        "job_path": job.get("job_path", ""), "status": "submitted" if accepted else "failed",
        "error": error, "utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
    }
    record_path.write_text(json.dumps(record, indent=2), encoding="utf-8")
    return record


def _default_runner(dev_loop_script: str, repo: Path):
    def run(payload: dict) -> dict:
        command = [
            sys.executable, dev_loop_script, "--request", "release-build",
            "--build-request", payload["build_request"],
            "--release-commit", payload["release_commit"],
            "--release-job", payload["release_job"],
            "--coord-agent", payload.get("agent", RELEASE_AGENT),
            "--no-dashboard",
        ]
        completed = subprocess.run(
            command, cwd=str(repo), capture_output=True, text=True, timeout=30.0)
        accepted = completed.returncode == 0
        message = (completed.stdout + "\n" + completed.stderr).strip()[-500:]
        return {"accepted": accepted, "message": message}
    return run


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--queue", type=Path, required=True)
    parser.add_argument("--repo", type=Path, default=ROOT)
    parser.add_argument("--state-root", type=Path, required=True)
    parser.add_argument("--once", action="store_true")
    parser.add_argument("--poll-seconds", type=float, default=5.0)
    parser.add_argument("--sync-checkout", action="store_true",
                        help="fetch/checkout the exact pushed commit on a clean builder checkout")
    args = parser.parse_args()
    config = load_release_env()
    if not config["allowed_actors"]:
        raise SystemExit("MIMITA_RELEASE_ALLOWED_ACTORS is required")
    queue = PushJobQueue(args.queue)
    runner = _default_runner(str(config["dev_loop"]), args.repo)
    while True:
        result = submit_next_job(
            queue=queue, repo=args.repo, config=config, runner=runner,
            state_root=args.state_root, sync_checkout=args.sync_checkout,
        )
        if result is not None:
            print(json.dumps(result, indent=2))
        if args.once:
            return 0 if result is None or result.get("status") == "submitted" else 1
        if result is None:
            time.sleep(max(0.2, args.poll_seconds))


if __name__ == "__main__":
    raise SystemExit(main())
