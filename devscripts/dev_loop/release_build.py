"""Exact-commit release build support for the root dev-loop.

The dev-loop owns all compilation and publication. This module prepares a
descriptor for an approved exact-commit release request, then packages/signs
the built artifacts from the exact commit tree, publishes the GitHub prerelease
through the draft/upload/verify flow, and enqueues one Discord notification.
"""

from __future__ import annotations

import json
import os
import shutil
import sys
import time
from pathlib import Path

DEVSCRIPTS = Path(__file__).resolve().parents[1]
ROOT = DEVSCRIPTS.parent
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

import release_builder  # noqa: E402
from github_release_client import GitHubReleasesClient  # noqa: E402
from release_inventory import sha256_file  # noqa: E402
from release_publish import ReleaseStore  # noqa: E402
from release_service import validate_clean_exact_checkout  # noqa: E402
from unstable_publish_local import validate_push_event  # noqa: E402
from windows_artifact_signing import sign_windows_release, signing_config  # noqa: E402


def _utc_now() -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())


def load_env_config(environ: dict[str, str] | None = None) -> dict:
    env = os.environ if environ is None else environ
    actors = [item.strip() for item in (env.get("MIMITA_RELEASE_ALLOWED_ACTORS") or "").split(",") if item.strip()]
    return {
        "repository": (env.get("MIMITA_RELEASE_REPOSITORY") or "jorj1357/mimita-public").strip(),
        "allowed_actors": actors,
        "github_token": env.get("MIMITA_RELEASE_GITHUB_TOKEN", ""),
        "github_api_base": env.get("MIMITA_RELEASE_GITHUB_API_BASE", "https://api.github.com"),
        "github_upload_base": env.get("MIMITA_RELEASE_GITHUB_UPLOAD_BASE", "https://uploads.github.com"),
        "key_id": env.get("MIMITA_RELEASE_KEY_ID", ""),
        "signing_key_file": env.get("MIMITA_RELEASE_SIGNING_KEY_FILE", ""),
        "windows_signing": signing_config(env),
        "discord_webhook_url": env.get("MIMITA_RELEASE_DISCORD_WEBHOOK_URL", ""),
        "discord_role_id": env.get("MIMITA_RELEASE_DISCORD_ROLE_ID", ""),
        "state_db": env.get("MIMITA_RELEASE_STATE_DB", str(ROOT / ".dev" / "release-publish-state.sqlite")),
    }


def validate_release_config(repo: Path, config: dict) -> list[str]:
    errors: list[str] = []
    if not str(config.get("github_token") or "").strip():
        errors.append("MIMITA_RELEASE_GITHUB_TOKEN is required")
    if not str(config.get("key_id") or "").strip():
        errors.append("MIMITA_RELEASE_KEY_ID is required")
    key_file = str(config.get("signing_key_file") or "").strip()
    if not key_file:
        errors.append("MIMITA_RELEASE_SIGNING_KEY_FILE is required")
    else:
        try:
            key_path = Path(key_file).resolve()
            repo_path = Path(repo).resolve()
            if key_path == repo_path or repo_path in key_path.parents:
                errors.append("MIMITA_RELEASE_SIGNING_KEY_FILE must be outside the repository")
            elif not key_path.is_file():
                errors.append("MIMITA_RELEASE_SIGNING_KEY_FILE does not exist")
        except OSError as error:
            errors.append(f"MIMITA_RELEASE_SIGNING_KEY_FILE is invalid: {error}")
    if not config.get("allowed_actors"):
        errors.append("MIMITA_RELEASE_ALLOWED_ACTORS is required")
    return errors


def _public_key_from_private(private_pem: bytes) -> bytes:
    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric import ec
    key = serialization.load_pem_private_key(private_pem, password=None)
    if not isinstance(key, ec.EllipticCurvePrivateKey) or not isinstance(key.curve, ec.SECP256R1):
        raise RuntimeError("release signing key must be ECDSA P-256")
    return key.public_key().public_bytes(
        serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo)


def _trusted_keys(config: dict, repo: Path) -> tuple[bytes, dict]:
    key_file = Path(str(config.get("signing_key_file") or ""))
    private_pem = key_file.read_bytes()
    public_pem = _public_key_from_private(private_pem)
    key_id = str(config.get("key_id") or "release")
    try:
        keys = json.loads((Path(repo) / "config/distribution/trusted-keys.json").read_text(encoding="utf-8"))["trusted_keys"]
        reviewed = str(keys[key_id]).encode("utf-8")
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise RuntimeError("release signing key is not in the reviewed launcher trust configuration") from error
    if reviewed.strip() != public_pem.strip():
        raise RuntimeError("release signing key differs from the reviewed launcher public key")
    return private_pem, {key_id: public_pem}


def _descriptor_path(repo: Path, request_id: str) -> Path:
    return Path(repo) / ".dev" / "release-builds" / f"{request_id}.json"


def load_descriptor(repo: Path, request_id: str) -> dict | None:
    path = _descriptor_path(repo, request_id)
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None


def prepare_release_build(
    *, repo: Path, request_id: str, requester: str, commit: str,
    job_path: Path, config: dict, work_root: Path | None = None,
) -> dict:
    repo = Path(repo)
    commit = str(commit or "").lower()
    errors = validate_release_config(repo, config)
    if errors:
        raise RuntimeError("; ".join(errors))
    validate_clean_exact_checkout(repo, commit)
    job_path = Path(job_path)
    try:
        job = json.loads(job_path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        raise RuntimeError(f"cannot read release job: {error}") from error
    event = job.get("event") or job
    event_commit = validate_push_event(
        event, repository=str(config.get("repository") or ""), branch="unstable",
        allowed_actors=set(config.get("allowed_actors") or []))
    if event_commit != commit:
        raise RuntimeError(f"release job commit {event_commit} differs from requested commit {commit}")
    notes = []
    for item in event.get("commits") or []:
        if isinstance(item, dict):
            message = str(item.get("message") or "").splitlines()
            if message and message[0].strip():
                notes.append(message[0].strip())
    work_dir = (Path(work_root) if work_root else repo / ".dev" / "release-work") / request_id
    work_dir.mkdir(parents=True, exist_ok=True)
    descriptor = {
        "request_id": request_id,
        "requester": requester,
        "commit": commit,
        "delivery_id": str(job.get("delivery_id") or ""),
        "event": event,
        "job_path": str(job_path),
        "work_dir": str(work_dir),
        "repository": str(config.get("repository") or ""),
        "notes": notes,
        "created_utc": _utc_now(),
    }
    path = _descriptor_path(repo, request_id)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(descriptor, indent=2), encoding="utf-8")
    return descriptor


def _result_path(descriptor: dict) -> Path:
    return Path(descriptor["work_dir"]) / "result.json"


def _write_result(descriptor: dict, status: dict) -> None:
    path = _result_path(descriptor)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(status, indent=2), encoding="utf-8")


def publish_release_build(
    *, repo: Path, descriptor: dict, build_result: dict, launcher_result: dict,
    config: dict, now: str | None = None, coord_update=None,
    github_client=None, discord_sender=None, windows_signer=None,
) -> dict:
    now = now or _utc_now()
    request_id = str(descriptor.get("request_id") or "")
    commit = str(descriptor.get("commit") or "")
    store = ReleaseStore(Path(str(config.get("state_db") or (Path(repo) / ".dev" / "release-publish-state.sqlite"))))
    try:
        if not build_result or not build_result.get("success"):
            raise RuntimeError(str((build_result or {}).get("error") or "game build failed"))
        if not launcher_result or not launcher_result.get("success"):
            raise RuntimeError(str((launcher_result or {}).get("error") or "launcher build failed"))
        launcher_path = Path(str(launcher_result.get("artifact") or ""))
        if not launcher_path.is_file() or sha256_file(launcher_path) != launcher_result.get("sha256"):
            raise RuntimeError("launcher artifact missing or hash differs from build result")
        private_pem, trusted = _trusted_keys(config, repo)
        if github_client is None:
            github_client = GitHubReleasesClient(
                str(config.get("repository") or "jorj1357/mimita-public"),
                str(config.get("github_token") or ""),
                api_base=str(config.get("github_api_base") or "https://api.github.com"),
                upload_base=str(config.get("github_upload_base") or "https://uploads.github.com"))
        if discord_sender is None:
            if str(config.get("discord_webhook_url") or "").strip():
                from release_publish import DiscordWebhookSender
                discord_sender = DiscordWebhookSender(str(config["discord_webhook_url"]))
            else:
                from release_publish import MockDiscordSender
                discord_sender = MockDiscordSender()
        executable = Path(repo) / "mimita.exe"
        game_dll_path = str(build_result.get("dll") or "")
        game_dll = Path(game_dll_path) if game_dll_path else Path(repo) / "game.dll"
        if not game_dll.is_absolute():
            game_dll = Path(repo) / game_dll
        if not executable.is_file():
            # Fall back to the latest published EXE artifact identity path.
            identity = build_result.get("build_identity") or {}
            executable = Path(str(identity.get("executable") or (Path(repo) / "mimita.exe")))
        signer = windows_signer or sign_windows_release
        executable, game_dll, launcher_path = signer(
            executable=executable, game_dll=game_dll, launcher=launcher_path,
            output=Path(descriptor["work_dir"]) / "windows-signed",
            config=config.get("windows_signing") or {},
        )
        identity = {
            "commit": commit,
            "game_generation": build_result.get("generation") or build_result.get("game_generation"),
            "game_dll_revision": build_result.get("snapshot_fingerprint") or build_result.get("revision") or "",
            "executable_sha256": sha256_file(executable),
            "game_dll_sha256": sha256_file(game_dll),
        }
        status = release_builder.package_and_publish_built_commit(
            repo=Path(repo), commit=commit, executable=executable, game_dll=game_dll,
            launcher_path=launcher_path, identity=identity, event=descriptor.get("event") or {}, notes=list(descriptor.get("notes") or []),
            store=store, github_client=github_client, signing_key=private_pem,
            key_id=str(config.get("key_id") or ""), trusted_keys=trusted,
            work=Path(descriptor["work_dir"]), now=now, discord_sender=discord_sender,
            discord_role_id=str(config.get("discord_role_id") or ""), require_clean_checkout=False,
        )
        result = {
            "status": "published" if status.get("published") else "failed",
            "request_id": request_id,
            "commit": commit,
            "build_id": status.get("build_id"),
            "manifest_sha256": status.get("manifest_sha256"),
            "release_id": status.get("release_id"),
            "release_url": status.get("release_url", ""),
            "discord_delivered_now": status.get("discord_delivered_now", 0),
            "generation": build_result.get("generation"),
            "launcher_sha256": sha256_file(launcher_path),
        }
        _write_result(descriptor, result)
        if coord_update:
            coord_update(request_id, result["status"], wait_reason="", manifest_sha256=result["manifest_sha256"],
                         build_attempt_id=str(build_result.get("build_attempt_id") or ""),
                         generation=int(build_result.get("generation") or 0))
        return result
    except Exception as error:
        store.record_job_failure(
            descriptor.get("delivery_id") or request_id, commit, "unstable",
            "release_publish", str(error), str(_result_path(descriptor)), now)
        result = {"status": "failed", "request_id": request_id, "commit": commit,
                  "error": str(error), "generation": (build_result or {}).get("generation")}
        _write_result(descriptor, result)
        if coord_update:
            coord_update(request_id, "failed", wait_reason=str(error)[:200],
                         build_attempt_id=str((build_result or {}).get("build_attempt_id") or ""),
                         generation=int((build_result or {}).get("generation") or 0))
        return result
    finally:
        store.close()


def run_after_game_build(
    *, repo: Path, request_id: str, build_result: dict, config: dict,
    launcher_builder, coord_update=None, github_client=None, discord_sender=None,
    now: str | None = None,
) -> dict:
    descriptor = load_descriptor(Path(repo), request_id)
    if not descriptor:
        return {"status": "failed", "request_id": request_id, "error": "release descriptor missing"}
    if not build_result or not build_result.get("success"):
        error = str((build_result or {}).get("error") or "game build failed")
        store = ReleaseStore(Path(str(config.get("state_db") or (Path(repo) / ".dev" / "release-publish-state.sqlite"))))
        try:
            store.record_job_failure(descriptor.get("delivery_id") or request_id,
                                     str(descriptor.get("commit") or ""), "unstable",
                                     "game_build", error, str(_result_path(descriptor)), now or _utc_now())
        finally:
            store.close()
        result = {"status": "failed", "request_id": request_id, "error": error}
        _write_result(descriptor, result)
        if coord_update:
            coord_update(request_id, "failed", wait_reason=error[:200])
        return result
    try:
        launcher_result = launcher_builder(request_id)
    except Exception as error:
        launcher_result = {"success": False, "error": str(error)}
    if not isinstance(launcher_result, dict) or not launcher_result.get("success"):
        error = str((launcher_result or {}).get("error") or "launcher build failed")
        store = ReleaseStore(Path(str(config.get("state_db") or (Path(repo) / ".dev" / "release-publish-state.sqlite"))))
        try:
            store.record_job_failure(descriptor.get("delivery_id") or request_id,
                                     str(descriptor.get("commit") or ""), "unstable",
                                     "launcher_build", error, str(_result_path(descriptor)), now or _utc_now())
        finally:
            store.close()
        result = {"status": "failed", "request_id": request_id, "error": error,
                  "generation": build_result.get("generation")}
        _write_result(descriptor, result)
        if coord_update:
            coord_update(request_id, "failed", wait_reason=error[:200],
                         generation=int(build_result.get("generation") or 0))
        return result
    return publish_release_build(
        repo=repo, descriptor=descriptor, build_result=build_result,
        launcher_result=launcher_result, config=config, now=now,
        coord_update=coord_update, github_client=github_client, discord_sender=discord_sender)


def recover_interrupted_publications(*, repo: Path, config: dict, now: str | None = None) -> list[dict]:
    store = ReleaseStore(Path(str(config.get("state_db") or (Path(repo) / ".dev" / "release-publish-state.sqlite"))))
    try:
        private_pem, trusted = _trusted_keys(config, repo)
        client = GitHubReleasesClient(
            str(config.get("repository") or "jorj1357/mimita-public"),
            str(config.get("github_token") or ""),
            api_base=str(config.get("github_api_base") or "https://api.github.com"),
            upload_base=str(config.get("github_upload_base") or "https://uploads.github.com"))
        return release_builder.recover_github_publications(
            store, client, trusted, now=now,
            discord_role_id=str(config.get("discord_role_id") or ""))
    finally:
        store.close()


def validate_release_build(repo: Path, commit: str, request: dict) -> tuple[bool, str]:
    """Compatibility admission helper used by older dev-loop tests."""
    if len(str(commit or "")) != 40:
        return False, "release-build rejected: --release-commit must be a full 40-hex SHA"
    if not request or str(request.get("status") or "") not in ("approved", "queued"):
        return False, "release-build rejected: build request is not approved"
    try:
        validate_clean_exact_checkout(Path(repo), str(commit).lower())
    except Exception as error:
        return False, f"release-build rejected: {error}"
    return True, f"release-build admitted for exact commit {commit}"
