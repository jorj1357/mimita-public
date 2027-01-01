"""Production release publishing integration tests (local mock GitHub/HTTP).

These tests exercise the real HTTP GitHub Releases client against a loopback
mock server plus the webhook -> builder-service -> root dev-loop release helper
contract. No production credentials or public GitHub access are used.
"""

from __future__ import annotations

import hashlib
import hmac
import importlib.util
import json
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

ROOT = Path(__file__).resolve().parents[2]
DEVSCRIPTS = ROOT / "devscripts"
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from github_release_client import GitHubReleaseError, GitHubReleasesClient  # noqa: E402
import release_builder  # noqa: E402
from release_builder import (  # noqa: E402
    package_and_publish_built_commit,
    publish_manifest_to_github,
    recover_github_publications,
)
from release_inventory import sha256_file  # noqa: E402
from release_manifest import generate_test_keypair, verify_manifest  # noqa: E402
from release_publish import ReleaseStore, MockDiscordSender  # noqa: E402
from release_service import submit_next_job  # noqa: E402
from release_webhook import PushJobQueue, handle_webhook  # noqa: E402
from dev_loop import release_build  # noqa: E402


def write(path: Path, data: bytes | str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if isinstance(data, str):
        path.write_text(data, encoding="utf-8")
    else:
        path.write_bytes(data)


def make_repo(root: Path, public_key: bytes) -> tuple[Path, str]:
    repo = root / "source-repo"
    write(repo / "version.txt", "2.0.8\n")
    write(repo / "config/distribution/trusted-keys.json", json.dumps({
        "schema": 1, "trusted_keys": {"test-key": public_key.decode("utf-8")},
    }))
    write(repo / "config" / "music.json", json.dumps({"track": "assets/music/song.mp3"}))
    write(repo / "assets" / "music" / "song.mp3", b"ID3-valid-test-mp3")
    write(repo / "shaders" / "test.vert", "void main(){}\n")
    write(repo / "Characters" / "actor.json", "{}")
    for name in ("glfw3.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll"):
        write(repo / name, b"MZ-runtime")
    write(repo / "tools" / "ffmpeg.exe", b"MZ-ffmpeg")
    write(repo / "mimita.exe", b"MZ-test-exe")
    write(repo / "game.dll", b"MZ-test-game-dll")
    subprocess.check_call(["git", "init", "-q", str(repo)])
    subprocess.check_call(["git", "-C", str(repo), "config", "user.email", "test@example.invalid"])
    subprocess.check_call(["git", "-C", str(repo), "config", "user.name", "Test"])
    subprocess.check_call(["git", "-C", str(repo), "checkout", "-q", "-b", "unstable"])
    subprocess.check_call(["git", "-C", str(repo), "add", "."])
    subprocess.check_call(["git", "-C", str(repo), "commit", "-q", "-m", "Build A\n\nUpdated music"])
    commit = subprocess.check_output(["git", "-C", str(repo), "rev-parse", "HEAD"], text=True).strip()
    return repo, commit


class FakeGitHub:
    def __init__(self):
        self.next_id = 100
        self.releases = {}
        self.assets = {}
        self.fail_upload = False
        self.fail_publish = False
        self.requests = []

    def create_draft_prerelease(self, **kwargs):
        rid = self.next_id; self.next_id += 1
        self.releases[rid] = {
            "id": rid, "draft": True, "prerelease": True, "assets": [],
            "html_url": f"https://example.invalid/releases/{rid}",
            "tag_name": kwargs.get("tag_name") or kwargs.get("tag"),
            "target_commitish": kwargs.get("commit") or kwargs.get("target_commitish"),
            "name": kwargs.get("name", ""), "body": kwargs.get("body", ""),
        }
        return {"id": rid, "html_url": self.releases[rid]["html_url"]}

    def upload_asset(self, release_id, path, asset_name=None):
        if self.fail_upload:
            raise GitHubReleaseError("mock upload failed")
        data = Path(path).read_bytes()
        aid = self.next_id; self.next_id += 1
        asset = {
            "id": aid, "name": asset_name or Path(path).name, "size": len(data),
            "digest": "sha256:" + hashlib.sha256(data).hexdigest(),
            "url": f"mock://asset/{aid}",
        }
        self.assets[aid] = data
        self.releases[release_id]["assets"].append(asset)
        return asset

    def verify_asset(self, asset, expected_size, expected_sha256):
        if int(asset.get("size", -1)) != expected_size or asset.get("digest") != f"sha256:{expected_sha256}":
            raise GitHubReleaseError("mock asset verification failed")

    def publish_release(self, release_id):
        if self.fail_publish:
            raise GitHubReleaseError("mock publish failed")
        self.releases[release_id]["draft"] = False
        return self.releases[release_id]

    def delete_release(self, release_id):
        self.releases.pop(release_id, None)

    def get_release_by_tag(self, tag):
        for release in self.releases.values():
            if release.get("tag_name") == tag:
                return release
        return None

    def download_asset_bytes(self, asset):
        data = self.assets.get(int(asset["id"]))
        if data is None:
            raise GitHubReleaseError("mock asset missing")
        return data


class GitHubHttpClientTests(unittest.TestCase):
    def setUp(self):
        self.requests = []
        self.releases = {}
        self.assets = {}
        self.fail_upload = False
        test = self

        class Handler(BaseHTTPRequestHandler):
            def _body(self):
                length = int(self.headers.get("Content-Length", "0") or "0")
                return self.rfile.read(length) if length else b""

            def _reply(self, code, payload):
                data = json.dumps(payload).encode("utf-8") if payload is not None else b""
                self.send_response(code)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                if data:
                    self.wfile.write(data)

            def do_POST(self):
                body = self._body()
                parsed = urlparse(self.path)
                test.requests.append((self.command, parsed.path, self.headers.get("Authorization")))
                if parsed.path == "/api/repos/test/mimita-public/releases":
                    payload = json.loads(body.decode("utf-8"))
                    rid = len(test.releases) + 1
                    test.releases[rid] = {
                        "id": rid, "draft": True, "prerelease": True, "assets": [],
                        "html_url": f"https://example.invalid/releases/{rid}",
                        **payload,
                    }
                    self._reply(201, test.releases[rid])
                    return
                if parsed.path.startswith("/upload/repos/test/mimita-public/releases/") and parsed.path.endswith("/assets"):
                    if test.fail_upload:
                        self._reply(500, {"message": "upload failed"})
                        return
                    release_id = int(parsed.path.split("/")[6])
                    name = parse_qs(parsed.query).get("name", ["asset"])[0]
                    aid = 1000 + len(test.assets)
                    test.assets[aid] = body
                    asset = {
                        "id": aid, "name": name, "size": len(body),
                        "digest": "sha256:" + hashlib.sha256(body).hexdigest(),
                        "url": f"http://127.0.0.1:{test.port}/api/assets/{aid}",
                    }
                    test.releases[release_id]["assets"].append(asset)
                    self._reply(201, asset)
                    return
                self._reply(404, {"message": "not found"})

            def do_PATCH(self):
                body = self._body()
                parsed = urlparse(self.path)
                test.requests.append((self.command, parsed.path, self.headers.get("Authorization")))
                if parsed.path.startswith("/api/repos/test/mimita-public/releases/"):
                    rid = int(parsed.path.rsplit("/", 1)[1])
                    payload = json.loads(body.decode("utf-8"))
                    test.releases[rid].update(payload)
                    self._reply(200, test.releases[rid])
                    return
                self._reply(404, {"message": "not found"})

            def do_GET(self):
                parsed = urlparse(self.path)
                test.requests.append((self.command, parsed.path, self.headers.get("Authorization")))
                if parsed.path.startswith("/api/assets/"):
                    aid = int(parsed.path.rsplit("/", 1)[1])
                    data = test.assets[aid]
                    self.send_response(200)
                    self.send_header("Content-Type", "application/octet-stream")
                    self.send_header("Content-Length", str(len(data)))
                    self.end_headers()
                    self.wfile.write(data)
                    return
                self._reply(404, {"message": "not found"})

            def do_DELETE(self):
                parsed = urlparse(self.path)
                test.requests.append((self.command, parsed.path, self.headers.get("Authorization")))
                if parsed.path.startswith("/api/repos/test/mimita-public/releases/"):
                    rid = int(parsed.path.rsplit("/", 1)[1])
                    test.releases.pop(rid, None)
                    self.send_response(204)
                    self.end_headers()
                    return
                self._reply(404, {"message": "not found"})

            def log_message(self, *args):
                pass

        self.server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.port = self.server.server_address[1]
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()

    def client(self):
        base = f"http://127.0.0.1:{self.port}"
        return GitHubReleasesClient(
            "test/mimita-public", "test-token-never-logged",
            api_base=base + "/api", upload_base=base + "/upload")

    def test_draft_upload_verify_publish_and_cleanup(self):
        tmp = tempfile.TemporaryDirectory(); self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        artifact = root / "mimita-game.zip"; artifact.write_bytes(b"zip-bytes")
        manifest = root / "release-manifest.json"; manifest.write_bytes(b"{\"manifest\":true}")
        client = self.client()
        release = client.create_draft_prerelease(tag="unstable-" + "a" * 40, commit="a" * 40,
                                                name="MiMITA unstable", body="notes")
        rid = int(release["id"])
        a1 = client.upload_asset(rid, artifact, "mimita-game.zip")
        client.verify_asset(a1, len(b"zip-bytes"), hashlib.sha256(b"zip-bytes").hexdigest())
        a2 = client.upload_asset(rid, manifest, "release-manifest.json")
        client.verify_asset(a2, manifest.stat().st_size, sha256_file(manifest))
        published = client.publish_release(rid)
        self.assertFalse(published["draft"])
        self.assertTrue(all(auth == "Bearer test-token-never-logged" for _, _, auth in self.requests))
        # Upload failure surfaces HTTP status without exposing the token.
        self.fail_upload = True
        draft = client.create_draft_prerelease(tag="unstable-" + "b" * 40, commit="b" * 40,
                                               name="MiMITA unstable", body="")
        with self.assertRaises(GitHubReleaseError) as ctx:
            client.upload_asset(int(draft["id"]), artifact, "mimita-game.zip")
        self.assertIn("GitHub HTTP 500", str(ctx.exception))
        self.assertNotIn("test-token-never-logged", str(ctx.exception))
        client.delete_release(int(draft["id"]))
        self.assertNotIn(int(draft["id"]), self.releases)

    def test_download_asset_verifies_digest_and_detects_mismatch(self):
        client = self.client()
        release = client.create_draft_prerelease(tag="unstable-" + "c" * 40, commit="c" * 40,
                                                name="MiMITA unstable", body="")
        rid = int(release["id"])
        tmp = tempfile.TemporaryDirectory(); self.addCleanup(tmp.cleanup)
        path = Path(tmp.name) / "asset.bin"; path.write_bytes(b"asset-content")
        asset = client.upload_asset(rid, path, "asset.bin")
        self.assertEqual(client.download_asset_bytes(asset), b"asset-content")
        tampered = dict(asset, digest="sha256:" + "0" * 64)
        with self.assertRaises(GitHubReleaseError):
            client.download_asset_bytes(tampered)


class ReleaseServiceAndDevLoopBuildTests(unittest.TestCase):
    def setUp(self):
        # Local integration fixtures are not Windows PE files.
        self.signer = patch(
            "dev_loop.release_build.sign_windows_release",
            side_effect=lambda *, executable, game_dll, launcher, **_: (executable, game_dll, launcher),
        )
        self.signer.start()
        self.addCleanup(self.signer.stop)
        self.tmp = tempfile.TemporaryDirectory(); self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.private, self.public = generate_test_keypair()
        self.repo, self.commit = make_repo(self.root, self.public)
        self.exe = self.repo / "mimita.exe"
        self.dll = self.repo / "game.dll"
        self.key_path = self.root / "signing-key.pem"; self.key_path.write_bytes(self.private)
        self.event = {
            "ref": "refs/heads/unstable", "after": self.commit,
            "repository": {"full_name": "test/mimita-public"},
            "sender": {"login": "authorized-dev"},
            "commits": [{"message": "Updated menu music"}],
            "deleted": False,
        }
        self.event_path = self.root / "push-event.json"
        self.event_path.write_text(json.dumps(self.event), encoding="utf-8")
        self.queue = PushJobQueue(self.root / "queue")

    def job_record(self, delivery_id="delivery-1", event=None):
        body = json.dumps(event or self.event).encode("utf-8")
        secret = "test-secret"
        sig = "sha256=" + hmac.new(secret.encode(), body, hashlib.sha256).hexdigest()
        code, reply = handle_webhook(
            body=body,
            headers={"X-Hub-Signature-256": sig, "X-GitHub-Event": "push",
                     "X-GitHub-Delivery": delivery_id},
            secret=secret, queue=self.queue, repository="test/mimita-public",
            allowed_actors={"authorized-dev"},
        )
        self.assertEqual(code, 202)
        self.assertTrue(reply["queued"])
        return json.loads((self.root / "queue" / "pending" / Path(reply["job"]).name).read_text(encoding="utf-8"))

    def test_duplicate_delivery_claims_once_and_service_submits_exact_commit(self):
        first = self.job_record()
        # Duplicate webhook event is not queued twice.
        body = json.dumps(self.event).encode("utf-8")
        sig = "sha256=" + hmac.new(b"test-secret", body, hashlib.sha256).hexdigest()
        code, reply = handle_webhook(
            body=body, headers={"X-Hub-Signature-256": sig, "X-GitHub-Event": "push",
                                "X-GitHub-Delivery": "delivery-1"},
            secret="test-secret", queue=self.queue, repository="test/mimita-public",
            allowed_actors={"authorized-dev"})
        self.assertEqual(code, 200); self.assertFalse(reply["queued"])
        submitted = []
        from release_service import create_release_build_request
        # Use a lightweight fake coordination store to avoid mutating shared brain.
        class FakeStore:
            def __init__(self):
                self.requests = {}
            def require_agent(self, agent): return {"agent": agent}
            def build_request(self, agent, **kwargs):
                rid = "build-request-test1"; self.requests[rid] = {"status": "proposed"}
                return {"request": rid, "status": "proposed"}
            def build_auto_approve(self, agent, request_id, **kwargs):
                self.requests[request_id]["status"] = "approved"
                return {"applied": True, "status": "approved"}
            conn = property(lambda self: self)
            def execute(self, sql, params=()):
                class Row(dict):
                    def __getitem__(self, key): return self.get(key)
                status = self.requests.get(params[0], {}).get("status", "missing")
                return type("Cursor", (), {"fetchone": lambda _self: Row(status=status)})()
        fake_store = FakeStore()
        result = submit_next_job(
            queue=self.queue, repo=self.repo,
            config={"repository": "test/mimita-public", "allowed_actors": {"authorized-dev"}},
            runner=lambda payload: (submitted.append(payload) or {"accepted": True}),
            state_root=self.root / "service-state", coord_store=fake_store,
        )
        self.assertEqual(result["status"], "submitted")
        self.assertEqual(submitted[0]["release_commit"], self.commit)
        self.assertEqual(submitted[0]["build_request"], "build-request-test1")
        self.assertEqual(submitted[0]["agent"], "release-builder")
        # Duplicate job files cannot be claimed again.
        self.assertIsNone(submit_next_job(
            queue=self.queue, repo=self.repo,
            config={"repository": "test/mimita-public", "allowed_actors": {"authorized-dev"}},
            runner=lambda payload: {"accepted": True}, state_root=self.root / "service-state",
            coord_store=fake_store))

    def test_service_rejects_dirty_checkout_or_wrong_actor_before_build(self):
        self.job_record()
        write(self.repo / "assets" / "music" / "untracked.mp3", b"dirty")
        result = submit_next_job(
            queue=self.queue, repo=self.repo,
            config={"repository": "test/mimita-public", "allowed_actors": {"authorized-dev"}},
            runner=lambda payload: {"accepted": True}, state_root=self.root / "state",
        )
        self.assertEqual(result["status"], "failed")
        self.assertIn("dirty", result["error"])
        # Unauthorized actor is rejected at the webhook ingress.
        bad_event = dict(self.event, sender={"login": "intruder"})
        body = json.dumps(bad_event).encode("utf-8")
        sig = "sha256=" + hmac.new(b"test-secret", body, hashlib.sha256).hexdigest()
        code, _ = handle_webhook(
            body=body, headers={"X-Hub-Signature-256": sig, "X-GitHub-Event": "push",
                                "X-GitHub-Delivery": "delivery-2"},
            secret="test-secret", queue=PushJobQueue(self.root / "queue2"),
            repository="test/mimita-public", allowed_actors={"authorized-dev"})
        self.assertEqual(code, 403)

    def config(self):
        return {
            "repository": "test/mimita-public", "allowed_actors": ["authorized-dev"],
            "github_token": "test-token", "github_api_base": "http://127.0.0.1/",
            "github_upload_base": "http://127.0.0.1/upload",
            "key_id": "test-key", "signing_key_file": str(self.key_path),
            "discord_webhook_url": "", "discord_role_id": "role-1",
            "state_db": str(self.root / "release-state.sqlite"),
            "discord_sender": MockDiscordSender(),
        }

    def prepared_descriptor(self, request_id="build-request-release1"):
        job_path = self.root / "claimed-job.json"
        job_path.write_text(json.dumps({
            "delivery_id": "delivery-1", "commit": self.commit, "event": self.event,
        }), encoding="utf-8")
        config = self.config()
        # Skip credential validation for prepare in this fixture (no token network).
        config["github_token"] = "test-token"
        return release_build.prepare_release_build(
            repo=self.repo, request_id=request_id, requester="release-builder",
            commit=self.commit, job_path=job_path, config=config,
            work_root=self.root / "release-work")

    def test_release_key_must_match_reviewed_launcher_key(self):
        _, other_public = generate_test_keypair()
        write(self.repo / "config/distribution/trusted-keys.json", json.dumps({
            "schema": 1, "trusted_keys": {"test-key": other_public.decode("utf-8")},
        }))
        with self.assertRaisesRegex(RuntimeError, "differs from the reviewed launcher public key"):
            release_build._trusted_keys(self.config(), self.repo)

    def test_root_release_build_publishes_exact_commit_with_role_ping_and_no_duplicate(self):
        descriptor = self.prepared_descriptor()
        build_result = {
            "success": True, "generation": 7, "dll": "game.dll",
            "snapshot_fingerprint": "snap7", "build_attempt_id": "game-dll-test",
        }
        fake = FakeGitHub()
        sender = MockDiscordSender()
        updates = []
        config = self.config()
        launcher = self.root / "MimitaLauncher.exe"
        launcher.write_bytes(b"MZ-test-launcher")
        launcher_result = {"success": True, "artifact": str(launcher), "sha256": sha256_file(launcher)}
        status = release_build.publish_release_build(
            repo=self.repo, descriptor=descriptor, build_result=build_result,
            launcher_result=launcher_result,
            config=config, now="2026-12-21T05:00:00.000Z",
            coord_update=lambda rid, status, **fields: updates.append((rid, status, fields)),
            github_client=fake, discord_sender=sender,
        )
        self.assertEqual(status["status"], "published")
        self.assertEqual(len(fake.releases), 1)
        release = next(iter(fake.releases.values()))
        self.assertFalse(release["draft"]); self.assertTrue(release["prerelease"])
        self.assertEqual(release["tag_name"], f"unstable-{self.commit}")
        launcher_asset = next(a for a in release["assets"] if a["name"] == "MimitaLauncher.exe")
        self.assertEqual(launcher_asset["digest"], "sha256:" + launcher_result["sha256"])
        manifest_asset = next(a for a in release["assets"] if a["name"] == "release-manifest.json")
        manifest = json.loads(fake.download_asset_bytes(manifest_asset))
        self.assertEqual(manifest["launcher"]["sha256"], launcher_result["sha256"])
        self.assertTrue(verify_manifest(manifest, {"test-key": self.public}))
        self.assertEqual(len(sender.calls), 1)
        self.assertIn("<@&role-1>", sender.calls[0]["content"])
        self.assertIn(f"unstable-{self.commit}", sender.calls[0]["content"])
        self.assertEqual(updates[-1][1], "published")
        # Evidence records launcher artifact and manifest hash without secrets.
        result_path = Path(descriptor["work_dir"]) / "result.json"
        text = result_path.read_text(encoding="utf-8")
        self.assertIn("manifest_sha256", text)
        self.assertNotIn("test-token", text)
        self.assertNotIn("PRIVATE KEY", text)
        # Duplicate root publication returns already_published and does not notify twice.
        updates.clear()
        second = release_build.publish_release_build(
            repo=self.repo, descriptor=descriptor, build_result=build_result,
            launcher_result=launcher_result, config=config,
            now="2026-12-21T05:01:00.000Z",
            coord_update=lambda rid, status, **fields: updates.append((rid, status, fields)),
            github_client=fake, discord_sender=sender,
        )
        self.assertEqual(second["status"], "published")
        self.assertEqual(len(fake.releases), 1)
        self.assertEqual(len(sender.calls), 1)

    def test_failed_upload_or_launcher_never_advances_sequence_or_notifies(self):
        descriptor = self.prepared_descriptor("build-request-release2")
        build_result = {
            "success": True, "generation": 7, "dll": "game.dll",
            "snapshot_fingerprint": "snap7", "build_attempt_id": "game-dll-test",
        }
        # Launcher build failure blocks publication.
        sender = MockDiscordSender()
        failed_launcher = release_build.run_after_game_build(
            repo=self.repo, request_id=descriptor["request_id"], build_result=build_result,
            config=self.config(),
            launcher_builder=lambda rid: {"success": False, "error": "launcher compile failed"},
            github_client=FakeGitHub(), discord_sender=sender,
        )
        self.assertEqual(failed_launcher["status"], "failed")
        self.assertEqual(sender.calls, [])
        store = ReleaseStore(Path(self.config()["state_db"]))
        try:
            self.assertEqual(store.latest_sequence("unstable"), 0)
            self.assertEqual(store.discord_rows(), [])
        finally:
            store.close()
        # GitHub upload failure deletes draft, leaves sequence and Discord empty.
        fake = FakeGitHub(); fake.fail_upload = True
        status = release_build.publish_release_build(
            repo=self.repo, descriptor=descriptor, build_result=build_result,
            launcher_result={"success": True}, config=self.config(),
            now="2026-12-21T05:02:00.000Z",
            github_client=fake, discord_sender=sender,
        )
        self.assertEqual(status["status"], "failed")
        self.assertEqual(fake.releases, {})
        self.assertEqual(sender.calls, [])
        store = ReleaseStore(Path(self.config()["state_db"]))
        try:
            self.assertEqual(store.latest_sequence("unstable"), 0)
            self.assertIsNotNone(store.latest_job_failure())
        finally:
            store.close()

    def test_prepare_rejects_wrong_commit_and_dirty_checkout(self):
        job_path = self.root / "claimed-job.json"
        job_path.write_text(json.dumps({"delivery_id": "d", "event": self.event}), encoding="utf-8")
        with self.assertRaises(Exception):
            release_build.prepare_release_build(
                repo=self.repo, request_id="r1", requester="release-builder",
                commit="0" * 40, job_path=job_path, config=self.config(),
                work_root=self.root / "work")
        write(self.repo / "assets" / "music" / "dirty.mp3", b"dirty")
        with self.assertRaises(Exception):
            release_build.prepare_release_build(
                repo=self.repo, request_id="r2", requester="release-builder",
                commit=self.commit, job_path=job_path, config=self.config(),
                work_root=self.root / "work")

    def test_interrupted_github_publication_recovery_finalizes_once(self):
        store = ReleaseStore(self.root / "recovery-state.sqlite")
        self.addCleanup(store.close)
        fake = FakeGitHub()
        snapshot = self.root / "recovery-snapshot"
        snapshot.mkdir(parents=True)
        with open(snapshot / "c.tar", "wb") as archive_handle:
            subprocess.check_call(["git", "-C", str(self.repo), "archive", self.commit], stdout=archive_handle)
        import tarfile
        with tarfile.open(snapshot / "c.tar") as tar:
            tar.extractall(snapshot, filter="data")
        (snapshot / "c.tar").unlink()
        packaged = release_builder._packager().package_release(
            source_root=snapshot, executable=snapshot / "mimita.exe",
            game_dll=snapshot / "game.dll", channel="unstable",
            build_id=f"unstable-{self.commit}", commit=self.commit, channel_sequence=1,
            publisher_login="authorized-dev", notes=["Recovery test"],
            game_generation=7, game_revision="snap7",
            build_utc="2026-12-21T05:03:00.000Z",
            output=snapshot / "mimita-game.zip",
            manifest_output=snapshot / "release-manifest.json",
            verify_git=False, verify_references=False,
        )
        template = json.loads((snapshot / "release-manifest.json").read_text(encoding="utf-8"))
        original_finalize = store.finalize_publication

        def crash_before_finalize(*args, **kwargs):
            raise RuntimeError("simulated crash after GitHub publish before local finalize")

        store.finalize_publication = crash_before_finalize
        with self.assertRaises(RuntimeError):
            publish_manifest_to_github(
                store=store, client=fake, manifest_template=template,
                archive_path=Path(packaged["output"]), signing_key=self.private,
                key_id="test-key", trusted_keys={"test-key": self.public},
                owner_token="owner-recover", now="2026-12-21T05:03:00.000Z",
                discord_role_id="role-1", evidence_path=str(self.root / "evidence.json"),
            )
        store.finalize_publication = original_finalize
        self.assertEqual(len(fake.releases), 1)
        self.assertEqual(store.latest_sequence("unstable"), 0)
        self.assertIsNotNone(store.get_pending("unstable"))
        recovered = recover_github_publications(
            store, fake, {"test-key": self.public},
            now="2026-12-21T05:10:00.000Z", discord_role_id="role-1")
        self.assertEqual([row["result"] for row in recovered], ["finalized"])
        self.assertEqual(len(fake.releases), 1)
        self.assertEqual(store.latest_sequence("unstable"), 1)
        self.assertEqual(len(store.discord_rows()), 1)
        self.assertIn("<@&role-1>", store.discord_rows()[0]["payload_json"])
        again = recover_github_publications(
            store, fake, {"test-key": self.public}, now="2026-12-21T05:11:00.000Z")
        self.assertEqual(again, [])
        # Interrupted draft recovery removes draft and does not advance sequence.
        draft = fake.create_draft_prerelease(
            tag=f"unstable-{'d' * 40}", commit="d" * 40, name="draft", body="")
        store.reserve_sequence("unstable", f"unstable-{'d' * 40}", "owner-draft",
                               "2026-12-21T05:12:00.000Z", lease_seconds=1)
        draft_recovery = recover_github_publications(
            store, fake, {"test-key": self.public}, now="2026-12-21T05:20:00.000Z")
        self.assertEqual([row["result"] for row in draft_recovery], ["draft_removed"])
        self.assertNotIn(int(draft["id"]), fake.releases)
        self.assertEqual(store.latest_sequence("unstable"), 1)


if __name__ == "__main__":
    unittest.main(verbosity=2)
