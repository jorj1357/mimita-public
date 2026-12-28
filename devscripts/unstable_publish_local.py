"""Local exact-commit Unstable publication flow (test/mock equivalent).

Consumes an authorized GitHub-style push event for refs/heads/unstable, extracts
the exact commit tree with `git archive` (no checkout/worktree), requires a
pinned build-identity record for that commit from the approved builder, packages
and signs the runtime, publishes into a local release feed with transactional
sequencing, records developer status/evidence, and enqueues/delivers one Discord
announcement through the durable outbox.

This is not production publication. Production credentials, webhook delivery,
GitHub release publishing, and the root dev-loop exact-commit build action are
separate integration points.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

DEVSCRIPTS = Path(__file__).resolve().parent
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))


def _load_packager():
    spec = importlib.util.spec_from_file_location("package_release", DEVSCRIPTS / "package-release.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


package_release = _load_packager()

from release_inventory import sha256_file  # noqa: E402
from release_publish import (  # noqa: E402
    LocalReleaseFeed,
    MockDiscordSender,
    PublishError,
    ReleaseStore,
    deliver_discord,
    publish_build,
)


def read_json(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def validate_push_event(
    event: dict,
    *,
    repository: str,
    branch: str = "unstable",
    allowed_actors: set[str] | None = None,
) -> str:
    """Validate an authorized push event and return the full commit SHA."""
    if not isinstance(event, dict):
        raise PublishError("push event must be a JSON object")
    if event.get("ref") != f"refs/heads/{branch}":
        raise PublishError(f"push event is not for refs/heads/{branch}")
    repo = event.get("repository") or {}
    if isinstance(repo, dict) and repository and repo.get("full_name") != repository:
        raise PublishError("push event repository does not match")
    commit = str(event.get("after") or event.get("commit") or "")
    if len(commit) != 40 or any(c not in "0123456789abcdefABCDEF" for c in commit):
        raise PublishError("push event has no full 40-hex commit")
    commit = commit.lower()
    if allowed_actors is not None:
        actor = ""
        sender = event.get("sender") or {}
        if isinstance(sender, dict):
            actor = str(sender.get("login") or "")
        if not actor:
            actor = str(event.get("pusher", {}).get("name") or event.get("actor") or "")
        if actor not in allowed_actors:
            raise PublishError(f"push actor is not authorized: {actor or '(missing)'}")
    deleted = bool(event.get("deleted"))
    if deleted:
        raise PublishError("branch deletion cannot publish a release")
    return commit


def commit_exists_on_branch(repo: Path, commit: str, branch: str) -> bool:
    try:
        subprocess.check_call(
            ["git", "-C", str(repo), "merge-base", "--is-ancestor", commit, f"refs/heads/{branch}"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return True
    except (OSError, subprocess.CalledProcessError):
        return False


def extract_commit_tree(repo: Path, commit: str, dest: Path) -> None:
    """Extract exact commit tree with git archive, never a checkout/worktree."""
    dest.mkdir(parents=True, exist_ok=True)
    archive = dest.parent / f"{dest.name}-{commit[:12]}.tar"
    subprocess.check_call(
        ["git", "-C", str(repo), "archive", "--format=tar", "-o", str(archive), commit])
    try:
        with tarfile.open(archive, "r") as tar:
            tar.extractall(dest)
    finally:
        archive.unlink(missing_ok=True)


def verify_build_identity(identity_path: Path, commit: str, exe: Path, dll: Path) -> dict:
    identity = read_json(identity_path)
    if str(identity.get("commit") or identity.get("revision") or "").lower() != commit:
        raise PublishError("build identity does not match pushed commit")
    if identity.get("executable_sha256") and identity["executable_sha256"] != sha256_file(exe):
        raise PublishError("pinned executable hash does not match build identity")
    if identity.get("game_dll_sha256") and identity["game_dll_sha256"] != sha256_file(dll):
        raise PublishError("pinned game DLL hash does not match build identity")
    return identity


def publish_push_locally(
    *,
    repo: Path,
    event_path: Path,
    build_identity_path: Path,
    executable: Path,
    game_dll: Path,
    work: Path,
    store: ReleaseStore,
    feed: LocalReleaseFeed,
    signing_key: str | bytes,
    key_id: str,
    trusted_keys: dict,
    repository: str,
    allowed_actors: set[str] | None = None,
    channel: str = "unstable",
    notes: list[str] | None = None,
    now: str | None = None,
    discord_sender=None,
) -> dict:
    event = read_json(event_path)
    commit = validate_push_event(event, repository=repository, branch="unstable", allowed_actors=allowed_actors)
    if not commit_exists_on_branch(repo, commit, "unstable"):
        raise PublishError("pushed commit is not on local unstable branch")
    identity = verify_build_identity(build_identity_path, commit, executable, game_dll)
    snapshot = work / "commit-snapshot"
    if snapshot.exists():
        shutil.rmtree(snapshot)
    extract_commit_tree(repo, commit, snapshot)
    sdk_runtime = repo / "discord_partner_sdk.dll"
    if sdk_runtime.is_file():
        shutil.copyfile(sdk_runtime, snapshot / sdk_runtime.name)
    # Build outputs are supplied only by the approved pinned build identity.
    shutil.copyfile(executable, snapshot / "mimita.exe")
    shutil.copyfile(game_dll, snapshot / "game.dll")
    notes = list(notes or [])
    build_id = f"unstable-{commit}"
    out_dir = work / "package"
    out_dir.mkdir(parents=True, exist_ok=True)
    pkg = package_release.package_release(
        source_root=snapshot, executable=snapshot / "mimita.exe", game_dll=snapshot / "game.dll",
        channel=channel, build_id=build_id, commit=commit, channel_sequence=1,
        publisher_login=str((event.get("sender") or {}).get("login") or "local-push"),
        notes=notes, game_generation=identity.get("game_generation"),
        game_revision=str(identity.get("game_dll_revision") or ""),
        build_utc=now or "2026-12-21T00:00:00.000Z",
        output=out_dir / "mimita-game.zip", manifest_output=out_dir / "release-manifest.json",
        verify_git=False, verify_references=False,
    )
    template = json.loads((out_dir / "release-manifest.json").read_text(encoding="utf-8"))
    published = publish_build(
        store, feed, template, Path(pkg["output"]), signing_key=signing_key, key_id=key_id,
        trusted_keys=trusted_keys, owner_token=f"push-{commit[:12]}",
        evidence_path=str(work / "evidence" / "publish.json"), now=now,
    )
    delivered = 0
    if discord_sender is not None:
        delivered = deliver_discord(store, discord_sender, now=now or "2026-12-21T00:00:00.000Z")
    status = {
        "commit": commit, "channel": channel, "build_id": build_id,
        "manifest_sha256": published.get("manifest_sha256"),
        "published": published.get("status") in ("published", "already_published"),
        "discord_delivered_now": delivered,
        "feed_manifest": str(feed.root / "published" / f"{build_id}.json"),
    }
    evidence_dir = work / "evidence"
    evidence_dir.mkdir(parents=True, exist_ok=True)
    (evidence_dir / "status.json").write_text(json.dumps(status, indent=2), encoding="utf-8")
    return status


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--event", type=Path, required=True)
    parser.add_argument("--build-identity", type=Path, required=True)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--game-dll", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--repository", required=True)
    parser.add_argument("--actor", action="append", default=[])
    parser.add_argument("--signing-key-file", type=Path, required=True)
    parser.add_argument("--key-id", required=True)
    parser.add_argument("--trusted-key-file", type=Path, required=True)
    parser.add_argument("--notes", action="append", default=[])
    args = parser.parse_args()
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    store = ReleaseStore(work / "release-state.sqlite")
    feed = LocalReleaseFeed(work / "feed")
    key = args.signing_key_file.read_bytes()
    trusted = {args.key_id: args.trusted_key_file.read_bytes()}
    sender = MockDiscordSender()
    result = publish_push_locally(
        repo=args.repo, event_path=args.event, build_identity_path=args.build_identity,
        executable=args.exe, game_dll=args.game_dll, work=work, store=store, feed=feed,
        signing_key=key, key_id=args.key_id, trusted_keys=trusted, repository=args.repository,
        allowed_actors=set(args.actor) if args.actor else None, notes=args.notes,
        discord_sender=sender,
    )
    print(json.dumps(result, indent=2))
    store.close()
    return 0 if result["published"] else 1


if __name__ == "__main__":
    sys.exit(main())
