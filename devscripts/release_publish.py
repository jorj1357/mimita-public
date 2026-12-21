"""Local publication pipeline, transactional channel sequencing, and outbox.

This module is the local/test equivalent of the production release relay and
publisher. It never stores production credentials and intentionally uses a
filesystem-backed release feed so tests can prove draft visibility, sequence
assignment, failure recovery, and Discord deduplication without public GitHub
publication.
"""

from __future__ import annotations

import copy
import hashlib
import json
import shutil
import sqlite3
import zipfile
from dataclasses import dataclass
from datetime import datetime, timedelta, timezone
from pathlib import Path
from typing import Any, Callable, Mapping

from release_inventory import ReleaseError, sha256_file, validate_archive_path
from release_manifest import (
    ManifestError,
    manifest_bytes,
    manifest_hash,
    sign_manifest,
    validate_manifest_shape,
    verify_manifest,
)


class PublishError(ValueError):
    """Raised when a release cannot be published."""


class PublishBusy(PublishError):
    """Raised when another publication owns the channel sequence lease."""


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")


def parse_utc(value: str) -> datetime:
    return datetime.fromisoformat(value.replace("Z", "+00:00"))


def _json_dump(value: Any) -> str:
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=False)


def verify_archive_contents(archive_path: Path, manifest: Mapping[str, Any]) -> None:
    """Verify archive paths, sizes, and hashes against the manifest inventory."""
    expected = {entry["path"]: entry for entry in manifest["files"]}
    with zipfile.ZipFile(archive_path, "r") as archive:
        names = [info.filename for info in archive.infolist() if not info.is_dir()]
        if len(names) != len(set(names)):
            raise PublishError("archive contains duplicate paths")
        if set(names) != set(expected):
            missing = sorted(set(expected) - set(names))
            extra = sorted(set(names) - set(expected))
            raise PublishError(f"archive inventory mismatch; missing={missing[:4]} extra={extra[:4]}")
        for name in names:
            validate_archive_path(name)
            data = archive.read(name)
            entry = expected[name]
            if len(data) != entry["size"]:
                raise PublishError(f"archive file size mismatch: {name}")
            if hashlib.sha256(data).hexdigest() != entry["sha256"]:
                raise PublishError(f"archive file hash mismatch: {name}")


class ReleaseStore:
    """SQLite publication state: sequence leases, releases, jobs, Discord outbox."""

    def __init__(self, path: Path):
        self.path = Path(path)
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self.db = sqlite3.connect(str(self.path), timeout=30.0)
        self.db.row_factory = sqlite3.Row
        self.db.execute("PRAGMA journal_mode=WAL")
        self.db.execute("PRAGMA synchronous=FULL")
        self._create_schema()

    def close(self) -> None:
        self.db.close()

    def _create_schema(self) -> None:
        self.db.executescript(
            """
            CREATE TABLE IF NOT EXISTS channel_state (
                channel TEXT PRIMARY KEY,
                last_published_sequence INTEGER NOT NULL DEFAULT 0,
                latest_build_id TEXT NOT NULL DEFAULT '',
                latest_manifest_hash TEXT NOT NULL DEFAULT '',
                updated_utc TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS pending_publications (
                channel TEXT PRIMARY KEY,
                build_id TEXT NOT NULL,
                sequence INTEGER NOT NULL,
                owner_token TEXT NOT NULL,
                status TEXT NOT NULL,
                expires_utc TEXT NOT NULL,
                manifest_json TEXT NOT NULL DEFAULT '',
                manifest_hash TEXT NOT NULL DEFAULT '',
                archive_sha256 TEXT NOT NULL DEFAULT '',
                evidence_path TEXT NOT NULL DEFAULT '',
                error TEXT NOT NULL DEFAULT '',
                updated_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS releases (
                build_id TEXT PRIMARY KEY,
                channel TEXT NOT NULL,
                commit_sha TEXT NOT NULL,
                sequence INTEGER NOT NULL,
                manifest_json TEXT NOT NULL,
                manifest_hash TEXT NOT NULL,
                archive_sha256 TEXT NOT NULL,
                published_utc TEXT NOT NULL,
                evidence_path TEXT NOT NULL DEFAULT ''
            );
            CREATE TABLE IF NOT EXISTS jobs (
                job_id TEXT PRIMARY KEY,
                commit_sha TEXT NOT NULL,
                channel TEXT NOT NULL,
                status TEXT NOT NULL,
                stage TEXT NOT NULL DEFAULT '',
                error TEXT NOT NULL DEFAULT '',
                evidence_path TEXT NOT NULL DEFAULT '',
                updated_utc TEXT NOT NULL
            );
            CREATE TABLE IF NOT EXISTS discord_outbox (
                build_id TEXT PRIMARY KEY,
                channel TEXT NOT NULL,
                payload_json TEXT NOT NULL,
                status TEXT NOT NULL DEFAULT 'pending',
                attempts INTEGER NOT NULL DEFAULT 0,
                next_attempt_utc TEXT NOT NULL,
                message_id TEXT NOT NULL DEFAULT '',
                last_error TEXT NOT NULL DEFAULT '',
                updated_utc TEXT NOT NULL
            );
            """
        )
        self.db.commit()

    def latest_sequence(self, channel: str) -> int:
        row = self.db.execute(
            "SELECT last_published_sequence FROM channel_state WHERE channel=?", (channel,)
        ).fetchone()
        return int(row["last_published_sequence"]) if row else 0

    def latest_build_id(self, channel: str) -> str:
        row = self.db.execute(
            "SELECT latest_build_id FROM channel_state WHERE channel=?", (channel,)
        ).fetchone()
        return str(row["latest_build_id"]) if row else ""

    def get_release(self, build_id: str) -> dict | None:
        row = self.db.execute("SELECT * FROM releases WHERE build_id=?", (build_id,)).fetchone()
        return dict(row) if row else None

    def get_pending(self, channel: str) -> dict | None:
        row = self.db.execute(
            "SELECT * FROM pending_publications WHERE channel=?", (channel,)
        ).fetchone()
        return dict(row) if row else None

    def reserve_sequence(
        self, channel: str, build_id: str, owner_token: str, now: str, lease_seconds: int = 300
    ) -> int:
        self.db.execute("BEGIN IMMEDIATE")
        try:
            pending = self.db.execute(
                "SELECT * FROM pending_publications WHERE channel=?", (channel,)
            ).fetchone()
            if pending and pending["status"] == "pending":
                if parse_utc(pending["expires_utc"]) > parse_utc(now):
                    raise PublishBusy(f"channel {channel} publication is busy: {pending['build_id']}")
                raise PublishBusy(f"channel {channel} has an unrecovered stale publication")
            row = self.db.execute(
                "SELECT last_published_sequence FROM channel_state WHERE channel=?", (channel,)
            ).fetchone()
            last = int(row["last_published_sequence"]) if row else 0
            candidate = last + 1
            expires = (parse_utc(now) + timedelta(seconds=lease_seconds)).isoformat(timespec="milliseconds").replace("+00:00", "Z")
            self.db.execute(
                """INSERT OR REPLACE INTO pending_publications
                   (channel, build_id, sequence, owner_token, status, expires_utc,
                    manifest_json, manifest_hash, archive_sha256, evidence_path, error, updated_utc)
                   VALUES (?, ?, ?, ?, 'pending', ?, '', '', '', '', '', ?)""",
                (channel, build_id, candidate, owner_token, expires, now),
            )
            self.db.commit()
            return candidate
        except Exception:
            self.db.rollback()
            raise

    def record_pending_manifest(
        self, owner_token: str, manifest: Mapping[str, Any], archive_sha256: str, evidence_path: str, now: str
    ) -> None:
        self.db.execute(
            """UPDATE pending_publications
               SET manifest_json=?, manifest_hash=?, archive_sha256=?, evidence_path=?, updated_utc=?
               WHERE owner_token=? AND status='pending'""",
            (
                _json_dump(manifest),
                manifest_hash(manifest),
                archive_sha256,
                evidence_path,
                now,
                owner_token,
            ),
        )
        self.db.commit()

    def finalize_publication(
        self,
        owner_token: str,
        manifest: Mapping[str, Any],
        archive_sha256: str,
        published_utc: str,
        evidence_path: str,
        discord_payload: Mapping[str, Any] | None,
    ) -> None:
        build_id = manifest["build_id"]
        channel = manifest["channel"]
        sequence = int(manifest["channel_sequence"])
        self.db.execute("BEGIN IMMEDIATE")
        try:
            pending = self.db.execute(
                "SELECT * FROM pending_publications WHERE channel=?", (channel,)
            ).fetchone()
            if not pending or pending["owner_token"] != owner_token or pending["status"] != "pending":
                raise PublishError("publication lease is not owned by this publisher")
            if pending["build_id"] != build_id or int(pending["sequence"]) != sequence:
                raise PublishError("publication lease does not match manifest")
            state = self.db.execute(
                "SELECT last_published_sequence FROM channel_state WHERE channel=?", (channel,)
            ).fetchone()
            last = int(state["last_published_sequence"]) if state else 0
            if sequence != last + 1:
                raise PublishError(f"sequence {sequence} is not next after {last}")
            digest = manifest_hash(manifest)
            self.db.execute(
                """INSERT OR REPLACE INTO releases
                   (build_id, channel, commit_sha, sequence, manifest_json, manifest_hash,
                    archive_sha256, published_utc, evidence_path)
                   VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)""",
                (
                    build_id,
                    channel,
                    manifest["commit"],
                    sequence,
                    _json_dump(manifest),
                    digest,
                    archive_sha256,
                    published_utc,
                    evidence_path,
                ),
            )
            self.db.execute(
                """INSERT INTO channel_state (channel, last_published_sequence, latest_build_id,
                                              latest_manifest_hash, updated_utc)
                   VALUES (?, ?, ?, ?, ?)
                   ON CONFLICT(channel) DO UPDATE SET
                     last_published_sequence=excluded.last_published_sequence,
                     latest_build_id=excluded.latest_build_id,
                     latest_manifest_hash=excluded.latest_manifest_hash,
                     updated_utc=excluded.updated_utc""",
                (channel, sequence, build_id, digest, published_utc),
            )
            self.db.execute(
                "UPDATE pending_publications SET status='published', updated_utc=? WHERE channel=?",
                (published_utc, channel),
            )
            if discord_payload is not None:
                self.db.execute(
                    """INSERT OR IGNORE INTO discord_outbox
                       (build_id, channel, payload_json, status, attempts, next_attempt_utc, updated_utc)
                       VALUES (?, ?, ?, 'pending', 0, ?, ?)""",
                    (build_id, channel, _json_dump(discord_payload), published_utc, published_utc),
                )
            self.db.commit()
        except Exception:
            self.db.rollback()
            raise

    def abort_publication(self, owner_token: str, error: str, now: str) -> None:
        self.db.execute(
            """UPDATE pending_publications
               SET status='failed', error=?, updated_utc=?
               WHERE owner_token=? AND status='pending'""",
            (error[:2000], now, owner_token),
        )
        self.db.commit()

    def record_job_failure(
        self, job_id: str, commit_sha: str, channel: str, stage: str, error: str,
        evidence_path: str, now: str | None = None
    ) -> None:
        now = now or utc_now()
        self.db.execute(
            """INSERT OR REPLACE INTO jobs
               (job_id, commit_sha, channel, status, stage, error, evidence_path, updated_utc)
               VALUES (?, ?, ?, 'failed', ?, ?, ?, ?)""",
            (job_id, commit_sha, channel, stage, error[:2000], evidence_path, now),
        )
        self.db.commit()

    def latest_job_failure(self) -> dict | None:
        row = self.db.execute(
            "SELECT * FROM jobs WHERE status='failed' ORDER BY updated_utc DESC LIMIT 1"
        ).fetchone()
        return dict(row) if row else None

    def enqueue_discord(self, build_id: str, channel: str, payload: Mapping[str, Any], now: str) -> bool:
        cursor = self.db.execute(
            """INSERT OR IGNORE INTO discord_outbox
               (build_id, channel, payload_json, status, attempts, next_attempt_utc, updated_utc)
               VALUES (?, ?, ?, 'pending', 0, ?, ?)""",
            (build_id, channel, _json_dump(payload), now, now),
        )
        self.db.commit()
        return cursor.rowcount > 0

    def claim_discord(self, now: str) -> dict | None:
        self.db.execute("BEGIN IMMEDIATE")
        try:
            row = self.db.execute(
                """SELECT * FROM discord_outbox
                   WHERE status='pending' AND next_attempt_utc <= ?
                   ORDER BY next_attempt_utc, build_id LIMIT 1""",
                (now,),
            ).fetchone()
            if not row:
                self.db.commit()
                return None
            self.db.execute(
                """UPDATE discord_outbox
                   SET status='sending', attempts=attempts+1, updated_utc=?
                   WHERE build_id=? AND status='pending'""",
                (now, row["build_id"]),
            )
            self.db.commit()
            result = dict(row)
            result["attempts"] = int(result["attempts"]) + 1
            result["status"] = "sending"
            return result
        except Exception:
            self.db.rollback()
            raise

    def mark_discord_sent(self, build_id: str, message_id: str, now: str) -> None:
        self.db.execute(
            """UPDATE discord_outbox
               SET status='sent', message_id=?, last_error='', updated_utc=?
               WHERE build_id=?""",
            (message_id, now, build_id),
        )
        self.db.commit()

    def mark_discord_failed(
        self, build_id: str, error: str, now: str, retry_delay_seconds: int, max_attempts: int
    ) -> None:
        row = self.db.execute(
            "SELECT attempts FROM discord_outbox WHERE build_id=?", (build_id,)
        ).fetchone()
        attempts = int(row["attempts"]) if row else max_attempts
        if attempts >= max_attempts:
            self.db.execute(
                """UPDATE discord_outbox
                   SET status='failed', last_error=?, updated_utc=?
                   WHERE build_id=?""",
                (error[:1000], now, build_id),
            )
        else:
            next_at = (
                parse_utc(now) + timedelta(seconds=retry_delay_seconds)
            ).isoformat(timespec="milliseconds").replace("+00:00", "Z")
            self.db.execute(
                """UPDATE discord_outbox
                   SET status='pending', last_error=?, next_attempt_utc=?, updated_utc=?
                   WHERE build_id=?""",
                (error[:1000], next_at, now, build_id),
            )
        self.db.commit()

    def reset_stale_discord_sending(self, now: str, stale_seconds: int = 120) -> None:
        cutoff = (parse_utc(now) - timedelta(seconds=stale_seconds)).isoformat(timespec="milliseconds").replace("+00:00", "Z")
        self.db.execute(
            """UPDATE discord_outbox
               SET status='pending', last_error='delivery interrupted', updated_utc=?
               WHERE status='sending' AND updated_utc <= ?""",
            (now, cutoff),
        )
        self.db.commit()

    def discord_rows(self) -> list[dict]:
        return [dict(r) for r in self.db.execute("SELECT * FROM discord_outbox ORDER BY build_id")]


@dataclass
class LocalReleaseFeed:
    """Filesystem mock of GitHub Releases with draft and published visibility."""

    root: Path

    def __post_init__(self) -> None:
        self.root = Path(self.root)
        (self.root / "drafts").mkdir(parents=True, exist_ok=True)
        (self.root / "published").mkdir(parents=True, exist_ok=True)
        (self.root / "assets").mkdir(parents=True, exist_ok=True)

    def _draft_path(self, build_id: str) -> Path:
        return self.root / "drafts" / f"{build_id}.json"

    def _published_path(self, build_id: str) -> Path:
        return self.root / "published" / f"{build_id}.json"

    def _asset_dir(self, build_id: str) -> Path:
        return self.root / "assets" / build_id

    def get_release(self, build_id: str) -> dict | None:
        for path, status in ((self._published_path(build_id), "published"), (self._draft_path(build_id), "draft")):
            if path.is_file():
                data = json.loads(path.read_text(encoding="utf-8"))
                data["status"] = status
                return data
        return None

    def create_draft(self, build_id: str, channel: str) -> dict:
        if self._published_path(build_id).is_file():
            raise PublishError(f"release already published: {build_id}")
        if self._draft_path(build_id).is_file():
            return json.loads(self._draft_path(build_id).read_text(encoding="utf-8"))
        self._asset_dir(build_id).mkdir(parents=True, exist_ok=True)
        record = {"build_id": build_id, "channel": channel, "assets": {}}
        self._draft_path(build_id).write_text(_json_dump(record), encoding="utf-8")
        return record

    def upload_asset(self, build_id: str, name: str, source: Path) -> None:
        validate_archive_path(name)
        if not self._draft_path(build_id).is_file():
            raise PublishError(f"cannot upload to missing draft: {build_id}")
        target = self._asset_dir(build_id) / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
        record = json.loads(self._draft_path(build_id).read_text(encoding="utf-8"))
        record["assets"][name] = {
            "size": target.stat().st_size,
            "sha256": sha256_file(target),
        }
        self._draft_path(build_id).write_text(_json_dump(record), encoding="utf-8")

    def publish(self, build_id: str, manifest: Mapping[str, Any], published_utc: str) -> dict:
        draft = self._draft_path(build_id)
        if not draft.is_file():
            raise PublishError(f"cannot publish missing draft: {build_id}")
        record = json.loads(draft.read_text(encoding="utf-8"))
        archive_name = manifest["archive"]["asset_name"]
        manifest_name = "release-manifest.json"
        manifest_bytes_value = manifest_bytes(manifest)
        for name, expected in (
            (archive_name, manifest["archive"]),
            (manifest_name, {"size": len(manifest_bytes_value), "sha256": hashlib.sha256(manifest_bytes_value).hexdigest()}),
        ):
            asset = record["assets"].get(name)
            if not asset:
                raise PublishError(f"required release asset missing: {name}")
            if asset["size"] != expected["size"] or asset["sha256"] != expected["sha256"]:
                raise PublishError(f"uploaded asset verification failed: {name}")
        record["manifest"] = dict(manifest)
        record["manifest_sha256"] = manifest_hash(manifest)
        record["published_utc"] = published_utc
        self._published_path(build_id).write_text(_json_dump(record), encoding="utf-8")
        draft.unlink()
        return record

    def delete_draft(self, build_id: str) -> None:
        draft = self._draft_path(build_id)
        if draft.is_file():
            draft.unlink()
        if not self._published_path(build_id).is_file():
            shutil.rmtree(self._asset_dir(build_id), ignore_errors=True)

    def verify_published(self, build_id: str, trusted_keys: Mapping[str, str | bytes]) -> dict:
        path = self._published_path(build_id)
        if not path.is_file():
            raise PublishError(f"release is not published: {build_id}")
        record = json.loads(path.read_text(encoding="utf-8"))
        manifest = record.get("manifest")
        if not isinstance(manifest, dict):
            raise PublishError("published release has no manifest")
        verify_manifest(manifest, trusted_keys)
        validate_manifest_shape(manifest)
        archive_path = self._asset_dir(build_id) / manifest["archive"]["asset_name"]
        if not archive_path.is_file():
            raise PublishError("published archive is missing")
        if archive_path.stat().st_size != manifest["archive"]["size"]:
            raise PublishError("published archive size mismatch")
        if sha256_file(archive_path) != manifest["archive"]["sha256"]:
            raise PublishError("published archive hash mismatch")
        verify_archive_contents(archive_path, manifest)
        return record

    def list_published(self, channel: str) -> list[dict]:
        releases = []
        for path in sorted((self.root / "published").glob("*.json")):
            record = json.loads(path.read_text(encoding="utf-8"))
            manifest = record.get("manifest", {})
            if manifest.get("channel") == channel:
                releases.append(record)
        releases.sort(key=lambda r: int(r["manifest"]["channel_sequence"]))
        return releases


def default_discord_payload(manifest: Mapping[str, Any], role_id: str = "") -> dict:
    prefix = f"<@&{role_id}> " if role_id else ""
    notes = "\n".join(f"- {line}" for line in manifest.get("notes", [])[:10])
    content = (
        f"{prefix}MiMITA {manifest['channel']} build published\n"
        f"Build: `{manifest['build_id']}`\n"
        f"Commit: `{manifest['commit'][:7]}`\n"
        f"Published by: {manifest.get('publisher', {}).get('login', 'unknown')}\n"
        f"UTC: {manifest['build_utc']}"
    )
    if notes:
        content += "\n" + notes
    return {"content": content, "build_id": manifest["build_id"], "channel": manifest["channel"]}


def publish_build(
    store: ReleaseStore,
    feed: LocalReleaseFeed,
    manifest_template: Mapping[str, Any],
    archive_path: Path,
    *,
    signing_key: str | bytes,
    key_id: str,
    trusted_keys: Mapping[str, str | bytes],
    owner_token: str,
    evidence_path: str = "",
    now: str | None = None,
    lease_seconds: int = 300,
    discord_payload: Mapping[str, Any] | None = None,
) -> dict:
    """Publish one build with transactional channel sequencing and recovery state."""
    now = now or utc_now()
    archive_path = Path(archive_path)
    channel = manifest_template.get("channel")
    build_id = manifest_template.get("build_id")
    if channel not in ("stable", "unstable"):
        raise PublishError("manifest has an unsupported channel")
    if not build_id:
        raise PublishError("manifest build_id is required")
    if channel == "unstable" and build_id != f"unstable-{manifest_template.get('commit')}":
        raise PublishError("unstable build_id must match unstable-<full-commit-sha>")
    if channel == "stable" and not str(build_id).startswith("v"):
        raise PublishError("stable build_id must start with v")
    existing = store.get_release(build_id)
    if existing:
        record = feed.verify_published(build_id, trusted_keys)
        return {"status": "already_published", "release": record, "manifest": record["manifest"]}
    if feed.get_release(build_id) and feed.get_release(build_id).get("status") == "published":
        # Recover an already published remote release without duplicating Discord.
        record = feed.verify_published(build_id, trusted_keys)
        manifest = record["manifest"]
        if not store.get_release(build_id):
            raise PublishError("remote release exists without local state; run publication recovery")
        return {"status": "already_published", "release": record, "manifest": manifest}

    if not archive_path.is_file():
        raise PublishError("archive not found")
    archive = manifest_template.get("archive")
    if not isinstance(archive, Mapping):
        raise PublishError("manifest archive metadata is missing")
    if archive.get("size") != archive_path.stat().st_size:
        raise PublishError("archive size does not match manifest")
    if archive.get("sha256") != sha256_file(archive_path):
        raise PublishError("archive sha256 does not match manifest")
    if archive.get("asset_name") != archive_path.name:
        raise PublishError("archive asset_name must match archive filename")
    verify_archive_contents(archive_path, manifest_template)

    sequence = store.reserve_sequence(channel, build_id, owner_token, now, lease_seconds)
    draft_created = False
    published = False
    try:
        manifest = copy.deepcopy(dict(manifest_template))
        manifest["channel_sequence"] = sequence
        manifest["previous_build_id"] = store.latest_build_id(channel)
        manifest = sign_manifest(manifest, signing_key, key_id)
        validate_manifest_shape(manifest)
        verify_manifest(manifest, trusted_keys)
        feed.create_draft(build_id, channel)
        draft_created = True
        store.record_pending_manifest(owner_token, manifest, archive["sha256"], evidence_path, now)
        feed.upload_asset(build_id, archive_path.name, archive_path)
        manifest_file = feed.root / "drafts" / f"{build_id}.release-manifest.json"
        manifest_file.write_bytes(manifest_bytes(manifest))
        try:
            feed.upload_asset(build_id, "release-manifest.json", manifest_file)
        finally:
            manifest_file.unlink(missing_ok=True)
        published_utc = now
        feed.publish(build_id, manifest, published_utc)
        published = True
        payload = discord_payload
        if payload is None:
            payload = default_discord_payload(manifest)
        store.finalize_publication(owner_token, manifest, archive["sha256"], published_utc, evidence_path, payload)
        return {"status": "published", "manifest": manifest, "manifest_sha256": manifest_hash(manifest)}
    except Exception as exc:
        if not published:
            if draft_created:
                feed.delete_draft(build_id)
            store.abort_publication(owner_token, str(exc), now)
        raise


def recover_publications(
    store: ReleaseStore,
    feed: LocalReleaseFeed,
    trusted_keys: Mapping[str, str | bytes],
    now: str | None = None,
) -> list[dict]:
    """Resolve interrupted publications without advancing sequence on failure."""
    now = now or utc_now()
    results: list[dict] = []
    rows = store.db.execute(
        "SELECT * FROM pending_publications WHERE status='pending'"
    ).fetchall()
    for row in rows:
        channel = row["channel"]
        build_id = row["build_id"]
        if parse_utc(row["expires_utc"]) > parse_utc(now):
            results.append({"build_id": build_id, "result": "lease_active"})
            continue
        remote = feed.get_release(build_id)
        if remote and remote.get("status") == "published":
            try:
                record = feed.verify_published(build_id, trusted_keys)
            except Exception as exc:
                store.abort_publication(row["owner_token"], f"published release verification failed: {exc}", now)
                results.append({"build_id": build_id, "result": "verification_failed"})
                continue
            manifest = record["manifest"]
            if manifest["channel"] != channel or int(manifest["channel_sequence"]) != int(row["sequence"]):
                store.abort_publication(row["owner_token"], "published release does not match pending sequence", now)
                results.append({"build_id": build_id, "result": "sequence_mismatch"})
                continue
            try:
                payload = default_discord_payload(manifest)
                store.finalize_publication(
                    row["owner_token"], manifest, manifest["archive"]["sha256"],
                    record.get("published_utc", now), row["evidence_path"], payload,
                )
                results.append({"build_id": build_id, "result": "finalized"})
            except Exception as exc:
                store.abort_publication(row["owner_token"], f"finalize failed: {exc}", now)
                results.append({"build_id": build_id, "result": "finalize_failed"})
        elif remote and remote.get("status") == "draft":
            feed.delete_draft(build_id)
            store.abort_publication(row["owner_token"], "interrupted draft removed during recovery", now)
            results.append({"build_id": build_id, "result": "draft_removed"})
        else:
            store.abort_publication(row["owner_token"], "interrupted publication had no remote release", now)
            results.append({"build_id": build_id, "result": "aborted"})
    return results


def deliver_discord(
    store: ReleaseStore,
    sender: Callable[[Mapping[str, Any]], str],
    *,
    now: str | None = None,
    max_attempts: int = 5,
    retry_delay_seconds: int = 30,
) -> int:
    """Drain due Discord outbox rows; sender returns a message id or raises."""
    now = now or utc_now()
    delivered = 0
    while True:
        row = store.claim_discord(now)
        if not row:
            break
        payload = json.loads(row["payload_json"])
        try:
            message_id = sender(payload)
        except Exception as exc:
            store.mark_discord_failed(row["build_id"], str(exc), now, retry_delay_seconds, max_attempts)
            continue
        store.mark_discord_sent(row["build_id"], str(message_id), now)
        delivered += 1
    return delivered


class MockDiscordSender:
    def __init__(self, fail_times: int = 0):
        self.fail_times = fail_times
        self.calls: list[dict] = []

    def __call__(self, payload: Mapping[str, Any]) -> str:
        self.calls.append(dict(payload))
        if self.fail_times > 0:
            self.fail_times -= 1
            raise RuntimeError("mock discord outage")
        return f"mock-message-{len(self.calls)}"


class DiscordWebhookSender:
    """Production HTTP webhook sender. URL comes from server-side secret env only."""

    def __init__(self, webhook_url: str, timeout_seconds: float = 10.0):
        if not webhook_url.startswith("https://") and not webhook_url.startswith("http://127.0.0.1"):
            raise PublishError("Discord webhook URL must be HTTPS (or loopback for local tests)")
        self.webhook_url = webhook_url
        self.timeout_seconds = timeout_seconds

    def __call__(self, payload: Mapping[str, Any]) -> str:
        import urllib.error
        import urllib.request
        body = json.dumps({"content": payload.get("content", "")}, ensure_ascii=False).encode("utf-8")
        request = urllib.request.Request(
            self.webhook_url, data=body, method="POST",
            headers={"Content-Type": "application/json", "User-Agent": "MiMITA-Release/1.0"})
        try:
            with urllib.request.urlopen(request, timeout=self.timeout_seconds) as response:
                raw = response.read().decode("utf-8", errors="replace")
                status = getattr(response, "status", 204)
        except urllib.error.HTTPError as error:
            raise RuntimeError(f"discord webhook HTTP {error.code}") from error
        except urllib.error.URLError as error:
            raise RuntimeError(f"discord webhook unavailable: {error.reason}") from error
        if status not in (200, 204):
            raise RuntimeError(f"discord webhook HTTP {status}")
        try:
            data = json.loads(raw) if raw.strip() else {}
            message_id = str(data.get("id") or "")
        except Exception:
            message_id = ""
        return message_id or f"discord-{payload.get('build_id', 'unknown')}"
