"""Release builder: webhook job -> exact commit -> package/sign -> GitHub draft/publish -> Discord.

Production build execution is injected through a build adapter so the root
dev-loop remains the only compiler. Tests use a pinned fixture adapter and fake
GitHub client; production uses CleanCheckoutDevLoopAdapter plus
GitHubReleasesClient and DiscordWebhookSender.
"""

from __future__ import annotations

import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

DEVSCRIPTS = Path(__file__).resolve().parent
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from release_inventory import sha256_file  # noqa: E402
from release_manifest import manifest_bytes, manifest_hash, sign_manifest, validate_manifest_shape, verify_manifest  # noqa: E402
from release_publish import (  # noqa: E402
    PublishError,
    ReleaseStore,
    default_discord_payload,
    deliver_discord,
    parse_utc,
    utc_now,
    verify_archive_contents,
)
from github_release_client import GitHubReleaseError  # noqa: E402
from release_webhook import PushJobQueue  # noqa: E402
from unstable_publish_local import (  # noqa: E402
    extract_commit_tree,
    validate_push_event,
    verify_build_identity,
)

_package_spec = None


def _packager():
    global _package_spec
    if _package_spec is None:
        import importlib.util
        spec = importlib.util.spec_from_file_location("package_release", DEVSCRIPTS / "package-release.py")
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        _package_spec = module
    return _package_spec


class ReleaseBuildError(RuntimeError):
    pass


class PinnedBuildAdapter:
    """Test adapter returning a pinned exact-commit build identity."""

    def __init__(self, executable: Path, game_dll: Path, identity_path: Path):
        self.executable = Path(executable)
        self.game_dll = Path(game_dll)
        self.identity_path = Path(identity_path)

    def build(self, commit: str, work: Path) -> dict:
        verify_build_identity(self.identity_path, commit, self.executable, self.game_dll)
        return {
            "executable": self.executable,
            "game_dll": self.game_dll,
            "identity": json.loads(self.identity_path.read_text(encoding="utf-8")),
        }


class CleanCheckoutDevLoopAdapter:
    """Validate a clean exact-commit checkout before requesting the root dev-loop.

    The actual compile is submitted through the root dev-loop build queue by the
    deployment wrapper (`release_builder_cli`); this adapter fails closed if the
    checkout is not the exact pushed commit or is dirty.
    """

    def __init__(self, repo: Path):
        self.repo = Path(repo)

    def build(self, commit: str, work: Path) -> dict:
        head = subprocess.check_output(["git", "-C", str(self.repo), "rev-parse", "HEAD"], text=True).strip()
        if head != commit:
            raise ReleaseBuildError(f"release builder HEAD {head} does not match pushed commit {commit}")
        dirty = subprocess.check_output(
            ["git", "-C", str(self.repo), "status", "--porcelain", "--untracked-files=no"], text=True).strip()
        if dirty:
            raise ReleaseBuildError("release builder checkout is dirty; exact-commit release build refused")
        raise ReleaseBuildError(
            "exact-commit dev-loop release build action is not yet installed; use the approved root dev-loop builder service")


def publish_manifest_to_github(
    *,
    store: ReleaseStore,
    client,
    manifest_template: dict,
    archive_path: Path,
    launcher_path: Path | None = None,
    signing_key: str | bytes,
    key_id: str,
    trusted_keys: dict,
    owner_token: str,
    now: str,
    discord_payload: dict | None = None,
    discord_role_id: str = "",
    evidence_path: str = "",
) -> dict:
    channel = manifest_template.get("channel")
    build_id = manifest_template.get("build_id")
    commit = manifest_template.get("commit")
    if channel != "unstable" or build_id != f"unstable-{commit}":
        raise PublishError("GitHub unstable publisher requires unstable-<full-commit-sha>")
    existing = store.get_release(build_id)
    if existing:
        return {"status": "already_published", "manifest": json.loads(existing["manifest_json"])}
    archive_path = Path(archive_path)
    if not archive_path.is_file():
        raise PublishError("archive not found")
    if archive_path.stat().st_size != manifest_template["archive"]["size"] or \
            sha256_file(archive_path) != manifest_template["archive"]["sha256"]:
        raise PublishError("archive size/hash does not match manifest")
    verify_archive_contents(archive_path, manifest_template)
    sequence = store.reserve_sequence(channel, build_id, owner_token, now)
    release_id = None
    published = False
    try:
        manifest = dict(manifest_template)
        if launcher_path is not None:
            launcher_path = Path(launcher_path)
            if not launcher_path.is_file() or launcher_path.stat().st_size == 0:
                raise PublishError("launcher artifact is missing or empty")
            manifest["launcher"] = {
                "asset_name": "MimitaLauncher.exe",
                "size": launcher_path.stat().st_size,
                "sha256": sha256_file(launcher_path),
            }
        manifest["channel_sequence"] = sequence
        manifest["previous_build_id"] = store.latest_build_id(channel)
        manifest = sign_manifest(manifest, signing_key, key_id)
        validate_manifest_shape(manifest)
        verify_manifest(manifest, trusted_keys)
        release = client.create_draft_prerelease(
            tag=build_id, commit=commit, name=f"MiMITA unstable {commit[:7]}",
            body="\n".join(manifest.get("notes", [])) or "MiMITA unstable build")
        release_id = int(release["id"])
        archive_asset = client.upload_asset(release_id, archive_path, manifest["archive"]["asset_name"])
        client.verify_asset(archive_asset, manifest["archive"]["size"], manifest["archive"]["sha256"])
        if launcher_path is not None:
            launcher_asset = client.upload_asset(release_id, launcher_path, manifest["launcher"]["asset_name"])
            client.verify_asset(launcher_asset, manifest["launcher"]["size"], manifest["launcher"]["sha256"])
        manifest_path = Path(archive_path).parent / "release-manifest.json"
        manifest_bytes_value = manifest_bytes(manifest)
        manifest_path.write_bytes(manifest_bytes_value)
        manifest_asset = client.upload_asset(release_id, manifest_path, "release-manifest.json")
        client.verify_asset(manifest_asset, len(manifest_bytes_value), hashlib.sha256(manifest_bytes_value).hexdigest())
        client.publish_release(release_id)
        published = True
        payload = discord_payload or default_discord_payload(manifest, discord_role_id)
        store.finalize_publication(owner_token, manifest, manifest["archive"]["sha256"], now, evidence_path, payload)
        return {"status": "published", "manifest": manifest, "manifest_sha256": manifest_hash(manifest),
                "release_id": release_id, "release_url": release.get("html_url", "")}
    except Exception as error:
        if not published:
            if release_id is not None:
                try:
                    client.delete_release(release_id)
                except Exception:
                    pass
            store.abort_publication(owner_token, str(error), now)
        raise


def package_and_publish_built_commit(
    *,
    repo: Path,
    commit: str,
    executable: Path,
    game_dll: Path,
    launcher_path: Path | None = None,
    identity: dict,
    event: dict,
    notes: list[str],
    store: ReleaseStore,
    github_client,
    signing_key: str | bytes,
    key_id: str,
    trusted_keys: dict,
    work: Path,
    now: str,
    discord_sender=None,
    discord_role_id: str = "",
    require_clean_checkout: bool = True,
) -> dict:
    """Package built artifacts from the exact commit tree and publish one release."""
    repo = Path(repo)
    work = Path(work)
    commit = str(commit or "").lower()
    if require_clean_checkout:
        head = subprocess.check_output(["git", "-C", str(repo), "rev-parse", "HEAD"], text=True).strip().lower()
        if head != commit:
            raise ReleaseBuildError(f"checkout HEAD {head} does not match pushed commit {commit}")
        dirty = subprocess.check_output(
            ["git", "-C", str(repo), "status", "--porcelain", "--untracked-files=normal"], text=True).strip()
        if dirty:
            raise ReleaseBuildError("release builder checkout is dirty; exact-commit release build refused")
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True, exist_ok=True)
    snapshot = work / "commit-snapshot"
    extract_commit_tree(repo, commit, snapshot)
    # Pinned local toolchain runtime DLLs are builder dependencies (not source
    # files tracked in Git). Stage them beside the exact-commit tree when the
    # build host provides them; the signed manifest records their hashes.
    for runtime_dep in ("glfw3.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll", "discord_partner_sdk.dll"):
        source_dep = repo / runtime_dep
        target_dep = snapshot / runtime_dep
        if not target_dep.is_file() and source_dep.is_file():
            shutil.copyfile(source_dep, target_dep)
    if not Path(executable).is_file() or not Path(game_dll).is_file():
        raise ReleaseBuildError("built executable or game DLL is missing")
    if identity.get("commit") and str(identity["commit"]).lower() != commit:
        raise ReleaseBuildError("build identity commit differs from pushed commit")
    if identity.get("executable_sha256") and identity["executable_sha256"] != sha256_file(Path(executable)):
        raise ReleaseBuildError("built executable hash differs from build identity")
    if identity.get("game_dll_sha256") and identity["game_dll_sha256"] != sha256_file(Path(game_dll)):
        raise ReleaseBuildError("built game DLL hash differs from build identity")
    shutil.copyfile(executable, snapshot / "mimita.exe")
    shutil.copyfile(game_dll, snapshot / "game.dll")
    out_dir = work / "package"
    out_dir.mkdir(parents=True, exist_ok=True)
    build_id = f"unstable-{commit}"
    pkg = _packager().package_release(
        source_root=snapshot, executable=snapshot / "mimita.exe", game_dll=snapshot / "game.dll",
        channel="unstable", build_id=build_id, commit=commit, channel_sequence=1,
        publisher_login=str((event.get("sender") or {}).get("login") or "release-builder"),
        publisher_id=((event.get("sender") or {}).get("id")),
        notes=list(notes or []), game_generation=identity.get("game_generation") or identity.get("game_dll_generation"),
        game_revision=str(identity.get("game_dll_revision") or ""), build_utc=now,
        output=out_dir / "mimita-game.zip", manifest_output=out_dir / "release-manifest.json",
        verify_git=False, verify_references=False,
    )
    template = json.loads((out_dir / "release-manifest.json").read_text(encoding="utf-8"))
    evidence_path = work / "evidence.json"
    result = publish_manifest_to_github(
        store=store, client=github_client, manifest_template=template,
        archive_path=Path(pkg["output"]), launcher_path=launcher_path, signing_key=signing_key, key_id=key_id,
        trusted_keys=trusted_keys, owner_token=f"push-{commit[:12]}", now=now,
        discord_role_id=discord_role_id, evidence_path=str(evidence_path),
    )
    delivered = deliver_discord(store, discord_sender, now=now) if discord_sender is not None else 0
    status = {
        "commit": commit, "channel": "unstable", "build_id": build_id,
        "published": result.get("status") in ("published", "already_published"),
        "manifest_sha256": result.get("manifest_sha256"),
        "release_id": result.get("release_id"),
        "release_url": result.get("release_url", ""),
        "discord_delivered_now": delivered,
        "evidence_path": str(evidence_path),
    }
    work.mkdir(parents=True, exist_ok=True)
    (work / "result.json").write_text(json.dumps(status, indent=2), encoding="utf-8")
    return status


def recover_github_publications(
    store: ReleaseStore,
    client,
    trusted_keys: dict,
    *,
    now: str | None = None,
    discord_role_id: str = "",
) -> list[dict]:
    """Recover interrupted GitHub publications without duplicating sequences/Discord."""
    from release_manifest import verify_manifest

    now = now or utc_now()
    results: list[dict] = []
    rows = store.db.execute("SELECT * FROM pending_publications WHERE status='pending'").fetchall()
    for row in rows:
        build_id = row["build_id"]
        channel = row["channel"]
        owner_token = row["owner_token"]
        if parse_utc(row["expires_utc"]) > parse_utc(now):
            results.append({"build_id": build_id, "result": "lease_active"})
            continue
        try:
            release = client.get_release_by_tag(build_id)
        except Exception as error:
            results.append({"build_id": build_id, "result": "lookup_failed", "error": str(error)})
            continue
        if not release:
            store.abort_publication(owner_token, "interrupted publication has no GitHub release", now)
            results.append({"build_id": build_id, "result": "aborted"})
            continue
        release_id = int(release.get("id") or 0)
        if release.get("draft"):
            try:
                client.delete_release(release_id)
            except Exception as error:
                results.append({"build_id": build_id, "result": "draft_delete_failed", "error": str(error)})
                continue
            store.abort_publication(owner_token, "interrupted GitHub draft removed during recovery", now)
            results.append({"build_id": build_id, "result": "draft_removed"})
            continue
        assets = release.get("assets") or []
        manifest_asset = next((a for a in assets if str(a.get("name") or "") == "release-manifest.json"), None)
        if manifest_asset is None:
            store.abort_publication(owner_token, "published GitHub release has no manifest asset", now)
            results.append({"build_id": build_id, "result": "missing_manifest"})
            continue
        try:
            manifest = json.loads(client.download_asset_bytes(manifest_asset).decode("utf-8"))
            validate_manifest_shape(manifest)
            verify_manifest(manifest, trusted_keys)
            archive_name = manifest["archive"]["asset_name"]
            archive_asset = next((a for a in assets if str(a.get("name") or "") == archive_name), None)
            if archive_asset is None:
                raise GitHubReleaseError(f"published GitHub release missing archive {archive_name}")
            client.verify_asset(archive_asset, manifest["archive"]["size"], manifest["archive"]["sha256"])
            if "launcher" in manifest:
                launcher = manifest["launcher"]
                asset = next((a for a in assets if a.get("name") == launcher["asset_name"]), None)
                if asset is None:
                    raise GitHubReleaseError("published GitHub release missing launcher")
                client.verify_asset(asset, launcher["size"], launcher["sha256"])
            if manifest["channel"] != channel or manifest["build_id"] != build_id:
                raise GitHubReleaseError("published manifest channel/build mismatch")
            if int(manifest["channel_sequence"]) != int(row["sequence"]):
                raise GitHubReleaseError("published manifest sequence differs from lease")
        except Exception as error:
            store.abort_publication(owner_token, f"recovery verification failed: {error}", now)
            results.append({"build_id": build_id, "result": "verification_failed", "error": str(error)})
            continue
        try:
            payload = default_discord_payload(manifest, discord_role_id)
            store.finalize_publication(
                owner_token, manifest, manifest["archive"]["sha256"],
                now, row["evidence_path"], payload,
            )
            results.append({"build_id": build_id, "result": "finalized",
                            "manifest_sha256": manifest_hash(manifest)})
        except Exception as error:
            store.abort_publication(owner_token, f"finalize failed: {error}", now)
            results.append({"build_id": build_id, "result": "finalize_failed", "error": str(error)})
    return results


def process_next_push_job(
    *,
    queue: PushJobQueue,
    repo: Path,
    adapter,
    store: ReleaseStore,
    github_client,
    signing_key: str | bytes,
    key_id: str,
    trusted_keys: dict,
    repository: str,
    allowed_actors: set[str],
    work_root: Path,
    now: str,
    discord_sender=None,
    discord_role_id: str = "",
    notes: list[str] | None = None,
) -> dict | None:
    job = queue.claim_next()
    if job is None:
        return None
    event = job["event"]
    commit = validate_push_event(event, repository=repository, branch="unstable", allowed_actors=allowed_actors)
    work = Path(work_root) / commit[:12]
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True, exist_ok=True)
    try:
        built = adapter.build(commit, work)
        executable = Path(built["executable"])
        game_dll = Path(built["game_dll"])
        identity = built["identity"]
        status = package_and_publish_built_commit(
            repo=repo, commit=commit, executable=executable, game_dll=game_dll,
            identity=identity, event=event, notes=list(notes or []), store=store,
            github_client=github_client, signing_key=signing_key, key_id=key_id,
            trusted_keys=trusted_keys, work=work, now=now,
            discord_sender=discord_sender, discord_role_id=discord_role_id,
            require_clean_checkout=True,
        )
        status["job_path"] = job.get("job_path")
        return status
    except Exception as error:
        store.record_job_failure(job.get("delivery_id") or commit[:12], commit, "unstable",
                                 "build_or_publish", str(error), str(work / "evidence.json"), now)
        (work / "error.json").write_text(json.dumps({"commit": commit, "error": str(error)}, indent=2), encoding="utf-8")
        raise
