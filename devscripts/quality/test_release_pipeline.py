"""Unit and local-mock tests for Stage 1 release packaging and publication."""

from __future__ import annotations

import hashlib
import importlib.util
import json
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEVSCRIPTS = ROOT / "devscripts"
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from release_inventory import (  # noqa: E402
    ReleaseError,
    collect_runtime_files,
    find_missing_referenced_assets,
    is_lfs_pointer,
    validate_archive_path,
)
from release_manifest import (  # noqa: E402
    ManifestError,
    canonical_signed_bytes,
    generate_test_keypair,
    manifest_bytes,
    manifest_hash,
    sign_manifest,
    validate_manifest_shape,
    verify_manifest,
)
from release_publish import (  # noqa: E402
    LocalReleaseFeed,
    MockDiscordSender,
    PublishError,
    ReleaseStore,
    deliver_discord,
    publish_build,
    recover_publications,
    verify_archive_contents,
)

spec = importlib.util.spec_from_file_location("package_release", DEVSCRIPTS / "package-release.py")
package_release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(package_release)


def make_source(root: Path, *, prerelease: bool = False) -> None:
    (root / "assets" / "music").mkdir(parents=True, exist_ok=True)
    (root / "config" / "accounts").mkdir(parents=True, exist_ok=True)
    (root / "shaders").mkdir(exist_ok=True)
    (root / "Characters").mkdir(exist_ok=True)
    (root / "tools").mkdir(exist_ok=True)
    (root / "version.txt").write_text("2.0.8\n", encoding="utf-8")
    (root / "config" / "version.json").write_text(
        json.dumps({"major": 2, "minor": 0, "patch": 8, "prerelease": prerelease}),
        encoding="utf-8",
    )
    (root / "config" / "music.json").write_text(
        json.dumps({"track": "assets/music/song.mp3"}), encoding="utf-8"
    )
    (root / "config" / "accounts" / "secret.json").write_text(
        json.dumps({"token": "must-not-ship"}), encoding="utf-8"
    )
    (root / "assets" / "music" / "song.mp3").write_bytes(b"ID3-valid-test-mp3")
    (root / "assets" / "texture.png").write_bytes(b"PNG-test-texture")
    (root / "shaders" / "test.vert").write_text("void main() {}\n", encoding="utf-8")
    (root / "Characters" / "actor.json").write_text("{}", encoding="utf-8")
    for name in (
        "glfw3.dll",
        "libgcc_s_seh-1.dll",
        "libstdc++-6.dll",
        "libwinpthread-1.dll",
    ):
        (root / name).write_bytes(b"MZ-test-dll")
    (root / "tools" / "ffmpeg.exe").write_bytes(b"MZ-test-ffmpeg")
    (root / "mimita.exe").write_bytes(b"MZ-test-exe")
    (root / "game.dll").write_bytes(b"MZ-test-game-dll")


def make_manifest(commit: str, channel: str = "unstable", build_id: str | None = None) -> dict:
    return {
        "schema": 1,
        "channel": channel,
        "build_id": build_id or (f"unstable-{commit}" if channel == "unstable" else "v2.0.8"),
        "commit": commit,
        "build_utc": "2026-12-20T10:12:57.782Z",
        "publisher": {"provider": "github", "login": "tester", "id": 1},
        "channel_sequence": 1,
        "previous_build_id": "",
        "platform": "windows-x64",
        "compatibility": {"abi_version": 1, "game_dll_generation": 7, "game_dll_revision": "r", "host_revision": commit},
        "notes": ["Fixed map editor"],
        "notes_url": "",
        "archive": {"asset_name": "mimita-game.zip", "size": 1, "sha256": "0" * 64},
        "files": [{"path": "mimita.exe", "size": 1, "sha256": "0" * 64}],
    }


class ManifestSigningTests(unittest.TestCase):
    def test_canonical_bytes_exclude_only_signature_and_sort_keys(self):
        commit = "a" * 40
        manifest = make_manifest(commit)
        manifest["signing"] = {"algorithm": "ecdsa-p256-sha256", "key_id": "k1"}
        unsigned = canonical_signed_bytes(manifest)
        manifest["signing"]["signature"] = "ignored"
        self.assertEqual(unsigned, canonical_signed_bytes(manifest))
        self.assertNotIn(b"signature", unsigned)
        self.assertNotIn(b'": ', unsigned)
        self.assertNotIn(b", ", unsigned)
        self.assertTrue(unsigned.startswith(b'{"archive":'))
        self.assertEqual(manifest_hash(manifest), hashlib.sha256(unsigned).hexdigest())

    def test_sign_verify_and_tamper_rejection(self):
        private_pem, public_pem = generate_test_keypair()
        manifest = sign_manifest(make_manifest("a" * 40), private_pem, "test-key")
        validate_manifest_shape(manifest)
        self.assertTrue(verify_manifest(manifest, {"test-key": public_pem}))
        self.assertEqual(manifest["signing"]["algorithm"], "ecdsa-p256-sha256")
        tampered = json.loads(json.dumps(manifest))
        tampered["notes"].append("tampered")
        with self.assertRaises(ManifestError):
            verify_manifest(tampered, {"test-key": public_pem})
        with self.assertRaises(ManifestError):
            verify_manifest(manifest, {"other-key": public_pem})

    def test_manifest_file_bytes_round_trip(self):
        private_pem, public_pem = generate_test_keypair()
        manifest = sign_manifest(make_manifest("b" * 40), private_pem, "test-key")
        loaded = json.loads(manifest_bytes(manifest))
        self.assertTrue(verify_manifest(loaded, {"test-key": public_pem}))


class InventoryAndPackagingTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.source = self.root / "source"
        make_source(self.source)
        self.exe = self.source / "mimita.exe"
        self.dll = self.source / "game.dll"
        self.private_pem, self.public_pem = generate_test_keypair()

    def tearDown(self):
        self.tmp.cleanup()

    def test_inventory_rejects_lfs_pointer_and_excludes_user_data(self):
        (self.source / "assets" / "texture.png").write_bytes(
            b"version https://git-lfs.github.com/spec/v1\noid sha256:abc\nsize 3\n"
        )
        with self.assertRaises(ReleaseError):
            collect_runtime_files(self.source, self.exe, game_dll=self.dll, verify_references=False)
        self.assertTrue(is_lfs_pointer(self.source / "assets" / "texture.png"))
        (self.source / "assets" / "texture.png").write_bytes(b"PNG-test-texture")
        entries = collect_runtime_files(self.source, self.exe, game_dll=self.dll)
        paths = {path for path, _, _ in entries}
        self.assertIn("assets/music/song.mp3", paths)
        self.assertIn("build/game/game.dll", paths)
        self.assertIn("build/game/current.json", paths)
        self.assertNotIn("config/accounts/secret.json", paths)

    def test_unsafe_archive_paths_rejected(self):
        for bad in ("../evil.txt", "/absolute.txt", "C:/drive.txt", "a//b.txt", "a/./b.txt"):
            with self.assertRaises(ReleaseError):
                validate_archive_path(bad)
        self.assertEqual(validate_archive_path("assets\\music\\song.mp3"), "assets/music/song.mp3")

    def test_missing_referenced_asset_detected(self):
        (self.source / "assets" / "music" / "song.mp3").unlink()
        with self.assertRaises(ReleaseError) as ctx:
            collect_runtime_files(self.source, self.exe, game_dll=self.dll)
        self.assertIn("assets/music/song.mp3", str(ctx.exception))

    def test_package_unstable_archive_and_signed_manifest(self):
        result = package_release.package_release(
            source_root=self.source,
            executable=self.exe,
            game_dll=self.dll,
            channel="unstable",
            build_id="unstable-" + "c" * 40,
            commit="c" * 40,
            channel_sequence=3,
            publisher_login="tester",
            publisher_id=42,
            notes=["Changed MP3", "Added texture"],
            game_generation=7,
            game_revision="rev7",
            build_utc="2026-12-20T10:12:57.782Z",
            output=self.root / "out" / "mimita-game.zip",
            manifest_output=self.root / "out" / "release-manifest.json",
            signing_key=self.private_pem,
            key_id="test-key",
            verify_git=False,
        )
        manifest = json.loads((self.root / "out" / "release-manifest.json").read_text(encoding="utf-8"))
        self.assertTrue(verify_manifest(manifest, {"test-key": self.public_pem}))
        self.assertEqual(manifest["channel"], "unstable")
        self.assertEqual(manifest["commit"], "c" * 40)
        self.assertEqual(manifest["build_utc"], "2026-12-20T10:12:57.782Z")
        self.assertEqual(manifest["publisher"]["login"], "tester")
        self.assertEqual(manifest["channel_sequence"], 3)
        self.assertEqual(manifest["compatibility"]["game_dll_generation"], 7)
        archive_path = Path(result["output"])
        verify_archive_contents(archive_path, manifest)
        with zipfile.ZipFile(archive_path) as archive:
            names = set(archive.namelist())
            self.assertIn("build/game/game.dll", names)
            game_manifest = json.loads(archive.read("build/game/current.json"))
            self.assertEqual(game_manifest["dll"], "build/game/game.dll")
            self.assertNotIn("config/accounts/secret.json", names)
            self.assertIn("assets/music/song.mp3", names)

    def test_stable_rejects_prerelease_metadata(self):
        make_source(self.source, prerelease=True)
        with self.assertRaises(ReleaseError):
            package_release.package_release(
                source_root=self.source,
                executable=self.exe,
                game_dll=self.dll,
                channel="stable",
                build_id="v2.0.8",
                commit="d" * 40,
                channel_sequence=1,
                publisher_login="tester",
                version="2.0.8",
                output=self.root / "stable.zip",
                manifest_output=self.root / "stable-manifest.json",
                verify_git=False,
            )


class PublicationTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.source = self.root / "source"
        make_source(self.source)
        self.exe = self.source / "mimita.exe"
        self.dll = self.source / "game.dll"
        self.private_pem, self.public_pem = generate_test_keypair()
        self.trusted = {"test-key": self.public_pem}
        self.store = ReleaseStore(self.root / "state.sqlite")
        self.feed = LocalReleaseFeed(self.root / "github")

    def tearDown(self):
        self.store.close()
        self.tmp.cleanup()

    def package(self, commit_char: str, channel: str = "unstable", sequence: int = 1) -> tuple[Path, dict]:
        commit = commit_char * 40
        build_id = f"unstable-{commit}" if channel == "unstable" else f"v2.0.{int(commit_char, 16) % 9}"
        out = self.root / "out" / build_id / "mimita-game.zip"
        manifest_path = out.parent / "release-manifest.json"
        result = package_release.package_release(
            source_root=self.source,
            executable=self.exe,
            game_dll=self.dll,
            channel=channel,
            build_id=build_id,
            commit=commit,
            version="2.0.8" if channel == "stable" else None,
            channel_sequence=sequence,
            publisher_login="tester",
            notes=["Changed MP3"],
            game_generation=7,
            build_utc="2026-12-20T10:12:57.782Z",
            output=out,
            manifest_output=manifest_path,
            verify_git=False,
        )
        return Path(result["output"]), json.loads(manifest_path.read_text(encoding="utf-8"))

    def test_publish_assigns_transactional_sequence_and_signs(self):
        archive, template = self.package("a")
        result = publish_build(
            self.store, self.feed, template, archive,
            signing_key=self.private_pem, key_id="test-key", trusted_keys=self.trusted,
            owner_token="owner-1", now="2026-12-20T11:00:00.000Z",
        )
        self.assertEqual(result["status"], "published")
        manifest = result["manifest"]
        self.assertEqual(manifest["channel_sequence"], 1)
        self.assertEqual(manifest["previous_build_id"], "")
        self.assertTrue(verify_manifest(manifest, self.trusted))
        published = self.feed.verify_published(manifest["build_id"], self.trusted)
        self.assertEqual(published["manifest"]["channel_sequence"], 1)
        self.assertEqual(self.store.latest_sequence("unstable"), 1)
        rows = self.store.discord_rows()
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["status"], "pending")
        # Idempotent retry does not allocate another sequence or Discord row.
        again = publish_build(
            self.store, self.feed, template, archive,
            signing_key=self.private_pem, key_id="test-key", trusted_keys=self.trusted,
            owner_token="owner-2", now="2026-12-20T11:01:00.000Z",
        )
        self.assertEqual(again["status"], "already_published")
        self.assertEqual(self.store.latest_sequence("unstable"), 1)
        self.assertEqual(len(self.store.discord_rows()), 1)

    def test_second_build_increments_sequence_and_links_previous(self):
        archive_a, template_a = self.package("a")
        archive_b, template_b = self.package("b")
        first = publish_build(self.store, self.feed, template_a, archive_a, signing_key=self.private_pem,
                              key_id="test-key", trusted_keys=self.trusted, owner_token="o1",
                              now="2026-12-20T11:00:00.000Z")
        second = publish_build(self.store, self.feed, template_b, archive_b, signing_key=self.private_pem,
                               key_id="test-key", trusted_keys=self.trusted, owner_token="o2",
                               now="2026-12-20T11:05:00.000Z")
        self.assertEqual(second["manifest"]["channel_sequence"], 2)
        self.assertEqual(second["manifest"]["previous_build_id"], first["manifest"]["build_id"])
        self.assertEqual([r["manifest"]["channel_sequence"] for r in self.feed.list_published("unstable")], [1, 2])

    def test_draft_is_not_visible_until_publish(self):
        self.feed.create_draft("unstable-" + "a" * 40, "unstable")
        self.assertEqual(self.feed.list_published("unstable"), [])
        self.assertEqual(self.feed.get_release("unstable-" + "a" * 40)["status"], "draft")

    def test_upload_failure_aborts_sequence_and_keeps_previous_release(self):
        archive_a, template_a = self.package("a")
        archive_b, template_b = self.package("b")
        first = publish_build(self.store, self.feed, template_a, archive_a, signing_key=self.private_pem,
                              key_id="test-key", trusted_keys=self.trusted, owner_token="o1",
                              now="2026-12-20T11:00:00.000Z")
        original = self.feed.upload_asset
        def fail(build_id, name, source):
            raise RuntimeError("mock upload failure")
        self.feed.upload_asset = fail
        with self.assertRaises(RuntimeError):
            publish_build(self.store, self.feed, template_b, archive_b, signing_key=self.private_pem,
                          key_id="test-key", trusted_keys=self.trusted, owner_token="o2",
                          now="2026-12-20T11:05:00.000Z")
        self.feed.upload_asset = original
        self.assertEqual(self.store.latest_sequence("unstable"), 1)
        self.assertEqual(self.store.latest_build_id("unstable"), first["manifest"]["build_id"])
        self.assertIsNone(self.feed.get_release(template_b["build_id"]))
        self.assertEqual(len(self.feed.list_published("unstable")), 1)

    def test_interrupted_draft_recovery_does_not_advance_sequence(self):
        archive, template = self.package("a")
        candidate = self.store.reserve_sequence("unstable", template["build_id"], "owner", "2026-12-20T11:00:00.000Z", 10)
        self.assertEqual(candidate, 1)
        manifest = sign_manifest({**template, "channel_sequence": 1}, self.private_pem, "test-key")
        self.store.record_pending_manifest("owner", manifest, template["archive"]["sha256"], "", "2026-12-20T11:00:00.000Z")
        self.feed.create_draft(template["build_id"], "unstable")
        self.feed.upload_asset(template["build_id"], archive.name, archive)
        results = recover_publications(self.store, self.feed, self.trusted, "2026-12-20T11:01:00.000Z")
        self.assertEqual(results[0]["result"], "draft_removed")
        self.assertEqual(self.store.latest_sequence("unstable"), 0)
        self.assertIsNone(self.feed.get_release(template["build_id"]))

    def test_recovery_finalizes_already_published_remote_release_once(self):
        archive, template = self.package("a")
        candidate = self.store.reserve_sequence("unstable", template["build_id"], "owner", "2026-12-20T11:00:00.000Z", 10)
        manifest = sign_manifest({**template, "channel_sequence": candidate, "previous_build_id": ""}, self.private_pem, "test-key")
        self.store.record_pending_manifest("owner", manifest, template["archive"]["sha256"], "", "2026-12-20T11:00:00.000Z")
        self.feed.create_draft(template["build_id"], "unstable")
        self.feed.upload_asset(template["build_id"], archive.name, archive)
        manifest_file = self.root / "manifest.json"
        manifest_file.write_bytes(manifest_bytes(manifest))
        self.feed.upload_asset(template["build_id"], "release-manifest.json", manifest_file)
        self.feed.publish(template["build_id"], manifest, "2026-12-20T11:00:05.000Z")
        results = recover_publications(self.store, self.feed, self.trusted, "2026-12-20T11:01:00.000Z")
        self.assertEqual(results[0]["result"], "finalized")
        self.assertEqual(self.store.latest_sequence("unstable"), 1)
        self.assertEqual(len(self.store.discord_rows()), 1)
        # A second recovery pass does not duplicate the outbox row.
        recover_publications(self.store, self.feed, self.trusted, "2026-12-20T11:02:00.000Z")
        self.assertEqual(len(self.store.discord_rows()), 1)

    def test_busy_sequence_lease_rejects_concurrent_publication(self):
        self.store.reserve_sequence("unstable", "unstable-" + "a" * 40, "o1", "2026-12-20T11:00:00.000Z", 300)
        with self.assertRaises(PublishError):
            self.store.reserve_sequence("unstable", "unstable-" + "b" * 40, "o2", "2026-12-20T11:00:10.000Z", 300)

    def test_channels_have_independent_sequences(self):
        archive_a, template_a = self.package("a", channel="unstable")
        archive_b, template_b = self.package("b", channel="stable")
        r1 = publish_build(self.store, self.feed, template_a, archive_a, signing_key=self.private_pem,
                           key_id="test-key", trusted_keys=self.trusted, owner_token="o1",
                           now="2026-12-20T11:00:00.000Z")
        r2 = publish_build(self.store, self.feed, template_b, archive_b, signing_key=self.private_pem,
                           key_id="test-key", trusted_keys=self.trusted, owner_token="o2",
                           now="2026-12-20T11:05:00.000Z")
        self.assertEqual(r1["manifest"]["channel_sequence"], 1)
        self.assertEqual(r2["manifest"]["channel_sequence"], 1)
        self.assertEqual(self.store.latest_sequence("stable"), 1)
        self.assertEqual(self.store.latest_sequence("unstable"), 1)

    def test_corrupt_archive_and_wrong_signature_are_rejected(self):
        archive, template = self.package("a")
        bad_archive = self.root / "bad.zip"
        bad_archive.write_bytes(archive.read_bytes()[: len(archive.read_bytes()) // 2])
        bad_template = json.loads(json.dumps(template))
        bad_template["archive"] = {"asset_name": bad_archive.name, "size": bad_archive.stat().st_size,
                                   "sha256": hashlib.sha256(bad_archive.read_bytes()).hexdigest()}
        # Corrupt ZIP contents are rejected before a sequence is reserved.
        with self.assertRaises(Exception):
            publish_build(self.store, self.feed, bad_template, bad_archive, signing_key=self.private_pem,
                          key_id="test-key", trusted_keys=self.trusted, owner_token="o1",
                          now="2026-12-20T11:00:00.000Z")
        self.assertEqual(self.store.latest_sequence("unstable"), 0)
        # An untrusted signer key is rejected before publication.
        other_private, _ = generate_test_keypair()
        with self.assertRaises(Exception):
            publish_build(self.store, self.feed, template, archive, signing_key=other_private,
                          key_id="unknown-key", trusted_keys=self.trusted, owner_token="o2",
                          now="2026-12-20T11:00:01.000Z")
        self.assertEqual(self.store.latest_sequence("unstable"), 0)
        self.assertIsNone(self.feed.get_release(template["build_id"]))

    def test_failed_job_records_evidence_without_publication(self):
        self.store.record_job_failure("job-1", "a" * 40, "unstable", "test", "unit test failed",
                                      "https://example.invalid/evidence/job-1", "2026-12-20T11:00:00.000Z")
        failure = self.store.latest_job_failure()
        self.assertEqual(failure["stage"], "test")
        self.assertIn("evidence", failure["evidence_path"])
        self.assertEqual(self.store.latest_sequence("unstable"), 0)
        self.assertEqual(self.store.discord_rows(), [])

    def test_two_pinned_builds_change_add_and_remove_assets(self):
        # Build A: original MP3, texture, and an unused asset.
        (self.source / "assets" / "unused-old.txt").write_text("old asset\n", encoding="utf-8")
        archive_a, template_a = self.package("a")
        # Build B: changed MP3, added texture, removed unused asset.
        (self.source / "assets" / "music" / "song.mp3").write_bytes(b"ID3-updated-mp3-bytes")
        (self.source / "assets" / "added-texture.png").write_bytes(b"PNG-added-texture")
        (self.source / "assets" / "unused-old.txt").unlink()
        archive_b, template_b = self.package("b")
        first = publish_build(self.store, self.feed, template_a, archive_a, signing_key=self.private_pem,
                              key_id="test-key", trusted_keys=self.trusted, owner_token="o1",
                              now="2026-12-20T11:00:00.000Z")
        second = publish_build(self.store, self.feed, template_b, archive_b, signing_key=self.private_pem,
                               key_id="test-key", trusted_keys=self.trusted, owner_token="o2",
                               now="2026-12-20T11:05:00.000Z")
        self.assertEqual(first["manifest"]["channel_sequence"], 1)
        self.assertEqual(second["manifest"]["channel_sequence"], 2)
        record = self.feed.verify_published(template_b["build_id"], self.trusted)
        manifest = record["manifest"]
        files = {entry["path"]: entry for entry in manifest["files"]}
        self.assertIn("assets/music/song.mp3", files)
        self.assertIn("assets/added-texture.png", files)
        self.assertNotIn("assets/unused-old.txt", files)
        with zipfile.ZipFile(self.feed.root / "assets" / template_b["build_id"] / "mimita-game.zip") as archive:
            self.assertEqual(archive.read("assets/music/song.mp3"), b"ID3-updated-mp3-bytes")
            self.assertEqual(archive.read("assets/added-texture.png"), b"PNG-added-texture")
            self.assertNotIn("assets/unused-old.txt", archive.namelist())
        self.assertEqual([r["manifest"]["channel_sequence"] for r in self.feed.list_published("unstable")], [1, 2])

    def test_wrong_channel_and_wrong_build_id_rejected(self):
        archive, template = self.package("a")
        wrong = json.loads(json.dumps(template))
        wrong["build_id"] = "v2.0.8"
        with self.assertRaises(PublishError):
            publish_build(self.store, self.feed, wrong, archive, signing_key=self.private_pem,
                          key_id="test-key", trusted_keys=self.trusted, owner_token="o1",
                          now="2026-12-20T11:00:00.000Z")
        self.assertEqual(self.store.latest_sequence("unstable"), 0)


class DiscordOutboxTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.store = ReleaseStore(self.root / "state.sqlite")

    def tearDown(self):
        self.store.close()
        self.tmp.cleanup()

    def test_deduplicates_by_build_and_retries_until_sent(self):
        payload = {"content": "one", "build_id": "b1", "channel": "unstable"}
        self.assertTrue(self.store.enqueue_discord("b1", "unstable", payload, "2026-12-20T11:00:00.000Z"))
        self.assertFalse(self.store.enqueue_discord("b1", "unstable", payload, "2026-12-20T11:00:01.000Z"))
        sender = MockDiscordSender(fail_times=1)
        self.assertEqual(deliver_discord(self.store, sender, now="2026-12-20T11:00:02.000Z",
                                         retry_delay_seconds=30), 0)
        row = self.store.discord_rows()[0]
        self.assertEqual(row["status"], "pending")
        self.assertEqual(row["attempts"], 1)
        self.assertIn("mock discord outage", row["last_error"])
        # Not due yet.
        self.assertEqual(deliver_discord(self.store, sender, now="2026-12-20T11:00:10.000Z",
                                         retry_delay_seconds=30), 0)
        self.assertEqual(deliver_discord(self.store, sender, now="2026-12-20T11:00:40.000Z",
                                         retry_delay_seconds=30), 1)
        row = self.store.discord_rows()[0]
        self.assertEqual(row["status"], "sent")
        self.assertEqual(row["attempts"], 2)
        # Duplicate delivery drain sends nothing more.
        self.assertEqual(deliver_discord(self.store, sender, now="2026-12-20T11:02:00.000Z"), 0)
        self.assertEqual(len(sender.calls), 2)

    def test_exhausted_attempts_do_not_loop(self):
        self.store.enqueue_discord("b1", "unstable", {"content": "x"}, "2026-12-20T11:00:00.000Z")
        sender = MockDiscordSender(fail_times=10)
        now = "2026-12-20T11:00:00.000Z"
        for index in range(6):
            deliver_discord(self.store, sender, now=now, max_attempts=2, retry_delay_seconds=1)
            now = f"2026-12-20T11:00:{index + 2:02d}.000Z"
        row = self.store.discord_rows()[0]
        self.assertEqual(row["status"], "failed")
        self.assertEqual(row["attempts"], 2)


if __name__ == "__main__":
    unittest.main(verbosity=2)
