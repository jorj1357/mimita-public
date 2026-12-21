"""Tests for local exact-commit unstable publication flow."""

from __future__ import annotations

import hashlib
import hmac
import json
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEVSCRIPTS = ROOT / "devscripts"
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from release_inventory import sha256_file  # noqa: E402
from release_manifest import generate_test_keypair, verify_manifest  # noqa: E402
from release_publish import (  # noqa: E402
    DiscordWebhookSender,
    LocalReleaseFeed,
    MockDiscordSender,
    PublishError,
    ReleaseStore,
)
from release_webhook import PushJobQueue, handle_webhook, verify_github_signature  # noqa: E402
from release_builder import PinnedBuildAdapter, process_next_push_job  # noqa: E402
from unstable_publish_local import publish_push_locally, validate_push_event  # noqa: E402


def write(path: Path, data: bytes | str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if isinstance(data, str):
        path.write_text(data, encoding="utf-8")
    else:
        path.write_bytes(data)


def make_repo(root: Path) -> tuple[Path, str]:
    repo = root / "source-repo"
    write(repo / "version.txt", "2.0.8\n")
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
    subprocess.check_call(["git", "-C", str(repo), "commit", "-q", "-m", "build A"])
    commit = subprocess.check_output(["git", "-C", str(repo), "rev-parse", "HEAD"], text=True).strip()
    return repo, commit


class LocalUnstablePublicationTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.repo, self.commit = make_repo(self.root)
        self.exe = self.repo / "mimita.exe"
        self.dll = self.repo / "game.dll"
        self.private, self.public = generate_test_keypair()
        self.store = ReleaseStore(self.root / "state.sqlite")
        self.feed = LocalReleaseFeed(self.root / "feed")
        self.event_path = self.root / "push.event.json"
        self.event_path.write_text(json.dumps({
            "ref": "refs/heads/unstable",
            "after": self.commit,
            "repository": {"full_name": "test/mimita-public"},
            "sender": {"login": "authorized-dev"},
            "deleted": False,
        }), encoding="utf-8")
        self.identity = self.root / "build-identity.json"
        self.identity.write_text(json.dumps({
            "commit": self.commit,
            "executable_sha256": sha256_file(self.exe),
            "game_dll_sha256": sha256_file(self.dll),
            "game_dll_generation": 7,
            "game_dll_revision": "rev7",
        }), encoding="utf-8")

    def tearDown(self):
        self.store.close()
        self.tmp.cleanup()

    def publish(self, sender):
        return publish_push_locally(
            repo=self.repo, event_path=self.event_path, build_identity_path=self.identity,
            executable=self.exe, game_dll=self.dll, work=self.root / "work",
            store=self.store, feed=self.feed, signing_key=self.private, key_id="test-key",
            trusted_keys={"test-key": self.public}, repository="test/mimita-public",
            allowed_actors={"authorized-dev"}, notes=["Updated music"],
            now="2026-12-21T00:00:00.000Z", discord_sender=sender)

    def test_push_packages_exact_commit_signs_publishes_and_notifies_once(self):
        sender = MockDiscordSender()
        result = self.publish(sender)
        self.assertTrue(result["published"])
        self.assertEqual(result["build_id"], f"unstable-{self.commit}")
        manifest = json.loads((self.feed.root / "published" / f"unstable-{self.commit}.json").read_text(encoding="utf-8"))["manifest"]
        self.assertTrue(verify_manifest(manifest, {"test-key": self.public}))
        self.assertEqual(manifest["commit"], self.commit)
        self.assertEqual(manifest["channel"], "unstable")
        self.assertEqual(manifest["publisher"]["login"], "authorized-dev")
        self.assertEqual(len(sender.calls), 1)
        # Duplicate event does not allocate sequence or notify again.
        second = self.publish(sender)
        self.assertTrue(second["published"])
        self.assertEqual(len(sender.calls), 1)
        self.assertEqual(self.store.latest_sequence("unstable"), 1)
        self.assertEqual(len(self.store.discord_rows()), 1)

    def test_unauthorized_actor_wrong_ref_and_mismatched_identity_rejected(self):
        event = json.loads(self.event_path.read_text(encoding="utf-8"))
        bad_actor = dict(event, sender={"login": "other"})
        with self.assertRaises(PublishError):
            validate_push_event(bad_actor, repository="test/mimita-public", allowed_actors={"authorized-dev"})
        with self.assertRaises(PublishError):
            validate_push_event(dict(event, ref="refs/heads/main"), repository="test/mimita-public")
        bad_id = json.loads(self.identity.read_text(encoding="utf-8"))
        bad_id["commit"] = "0" * 40
        self.identity.write_text(json.dumps(bad_id), encoding="utf-8")
        with self.assertRaises(PublishError):
            self.publish(MockDiscordSender())
        self.assertEqual(self.store.latest_sequence("unstable"), 0)

    def test_commit_not_on_unstable_branch_rejected(self):
        subprocess.check_call(["git", "-C", str(self.repo), "checkout", "-q", "-b", "feature"])
        write(self.repo / "assets" / "music" / "song.mp3", b"ID3-feature-only")
        subprocess.check_call(["git", "-C", str(self.repo), "add", "."])
        subprocess.check_call(["git", "-C", str(self.repo), "commit", "-q", "-m", "feature"])
        feature = subprocess.check_output(["git", "-C", str(self.repo), "rev-parse", "HEAD"], text=True).strip()
        event = json.loads(self.event_path.read_text(encoding="utf-8"))
        event["after"] = feature
        self.event_path.write_text(json.dumps(event), encoding="utf-8")
        with self.assertRaises(PublishError):
            self.publish(MockDiscordSender())
        self.assertEqual(self.store.latest_sequence("unstable"), 0)


class WebhookAndDiscordTransportTests(unittest.TestCase):
    def test_signed_webhook_queues_once_and_rejects_bad_signature_or_actor(self):
        tmp = tempfile.TemporaryDirectory(); self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        queue = PushJobQueue(root / "queue")
        event = {
            "ref": "refs/heads/unstable", "after": "a" * 40,
            "repository": {"full_name": "jorj1357/mimita-public"},
            "sender": {"login": "authorized-dev"}, "deleted": False,
        }
        body = json.dumps(event).encode("utf-8")
        secret = "test-webhook-secret"
        sig = "sha256=" + hmac.new(secret.encode(), body, hashlib.sha256).hexdigest()
        headers = {"X-Hub-Signature-256": sig, "X-GitHub-Event": "push", "X-GitHub-Delivery": "delivery-1"}
        self.assertTrue(verify_github_signature(body, sig, secret))
        self.assertFalse(verify_github_signature(body, "sha256=" + "0" * 64, secret))
        code, reply = handle_webhook(body=body, headers=headers, secret=secret, queue=queue,
                                     repository="jorj1357/mimita-public", allowed_actors={"authorized-dev"})
        self.assertEqual(code, 202); self.assertTrue(reply["queued"])
        code, reply = handle_webhook(body=body, headers=headers, secret=secret, queue=queue,
                                     repository="jorj1357/mimita-public", allowed_actors={"authorized-dev"})
        self.assertEqual(code, 200); self.assertFalse(reply["queued"])
        job = queue.claim_next(); self.assertIsNotNone(job); self.assertEqual(job["commit"], "a" * 40)
        self.assertIsNone(queue.claim_next())
        bad_actor = json.dumps(dict(event, sender={"login": "intruder"})).encode()
        sig2 = "sha256=" + hmac.new(secret.encode(), bad_actor, hashlib.sha256).hexdigest()
        code, _ = handle_webhook(body=bad_actor, headers={"X-Hub-Signature-256": sig2, "X-GitHub-Event": "push"},
                                 secret=secret, queue=queue, repository="jorj1357/mimita-public",
                                 allowed_actors={"authorized-dev"})
        self.assertEqual(code, 403)
        code, _ = handle_webhook(body=body, headers={"X-Hub-Signature-256": "sha256=bad"},
                                 secret=secret, queue=queue, repository="jorj1357/mimita-public",
                                 allowed_actors={"authorized-dev"})
        self.assertEqual(code, 401)

    def test_discord_webhook_transport_sends_one_message(self):
        received = []
        class Handler(BaseHTTPRequestHandler):
            def do_POST(self):
                length = int(self.headers.get("Content-Length", "0"))
                received.append(json.loads(self.rfile.read(length).decode()))
                reply = json.dumps({"id": "msg-123"}).encode()
                self.send_response(200); self.send_header("Content-Length", str(len(reply))); self.end_headers()
                self.wfile.write(reply)
            def log_message(self, *args): pass
        server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        thread = threading.Thread(target=server.serve_forever, daemon=True); thread.start()
        self.addCleanup(server.shutdown); self.addCleanup(server.server_close)
        sender = DiscordWebhookSender(f"http://127.0.0.1:{server.server_address[1]}/webhook")
        message_id = sender({"content": "MiMITA unstable published", "build_id": "b1"})
        self.assertEqual(message_id, "msg-123")
        self.assertEqual(received, [{"content": "MiMITA unstable published"}])


class FakeGitHub:
    def __init__(self):
        self.next_id = 100
        self.releases = {}
        self.assets = {}
        self.fail_upload = False

    def create_draft_prerelease(self, **kwargs):
        rid = self.next_id; self.next_id += 1
        self.releases[rid] = {"id": rid, "draft": True, "prerelease": True, **kwargs}
        return {"id": rid}

    def upload_asset(self, release_id, path, asset_name=None):
        if self.fail_upload:
            raise RuntimeError("mock upload failed")
        data = Path(path).read_bytes()
        aid = self.next_id; self.next_id += 1
        asset = {"id": aid, "name": asset_name or Path(path).name, "size": len(data),
                 "digest": "sha256:" + hashlib.sha256(data).hexdigest(), "url": f"mock://{aid}"}
        self.assets[aid] = (data, asset)
        return asset

    def verify_asset(self, asset, expected_size, expected_sha256):
        if asset["size"] != expected_size or asset["digest"] != f"sha256:{expected_sha256}":
            raise RuntimeError("mock asset verification failed")

    def publish_release(self, release_id):
        self.releases[release_id]["draft"] = False
        return self.releases[release_id]

    def delete_release(self, release_id):
        self.releases.pop(release_id, None)


class ReleaseBuilderTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(); self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.repo, self.commit = make_repo(self.root)
        self.exe = self.repo / "mimita.exe"; self.dll = self.repo / "game.dll"
        self.private, self.public = generate_test_keypair()
        self.identity = self.root / "identity.json"
        self.identity.write_text(json.dumps({
            "commit": self.commit, "executable_sha256": sha256_file(self.exe),
            "game_dll_sha256": sha256_file(self.dll), "game_generation": 7,
            "game_dll_revision": "rev7"}), encoding="utf-8")
        self.store = ReleaseStore(self.root / "state.sqlite"); self.addCleanup(self.store.close)
        self.queue = PushJobQueue(self.root / "queue")
        self.event = {
            "ref": "refs/heads/unstable", "after": self.commit,
            "repository": {"full_name": "test/mimita-public"},
            "sender": {"login": "authorized-dev"}, "deleted": False}
        self.event_path = self.root / "event.json"
        self.event_path.write_text(json.dumps(self.event), encoding="utf-8")

    def run_job(self, fake, sender):
        body = self.event_path.read_bytes()
        sig = "sha256=" + hmac.new(b"secret", body, hashlib.sha256).hexdigest()
        handle_webhook(body=body, headers={"X-Hub-Signature-256": sig, "X-GitHub-Event": "push",
                                           "X-GitHub-Delivery": "d1"}, secret="secret",
                       queue=self.queue, repository="test/mimita-public",
                       allowed_actors={"authorized-dev"})
        return process_next_push_job(
            queue=self.queue, repo=self.repo,
            adapter=PinnedBuildAdapter(self.exe, self.dll, self.identity),
            store=self.store, github_client=fake, signing_key=self.private, key_id="test-key",
            trusted_keys={"test-key": self.public}, repository="test/mimita-public",
            allowed_actors={"authorized-dev"}, work_root=self.root / "work",
            now="2026-12-21T00:00:00.000Z", discord_sender=sender, notes=["Updated music"])

    def test_job_publishes_github_release_and_notifies_once(self):
        fake = FakeGitHub(); sender = MockDiscordSender()
        result = self.run_job(fake, sender)
        self.assertTrue(result["published"])
        self.assertEqual(len(fake.releases), 1)
        release = next(iter(fake.releases.values()))
        self.assertFalse(release["draft"]); self.assertTrue(release["prerelease"])
        self.assertEqual(release["tag"], f"unstable-{self.commit}")
        self.assertEqual(len(sender.calls), 1)
        self.assertEqual(self.store.latest_sequence("unstable"), 1)
        # Duplicate webhook creates no new job.
        body = self.event_path.read_bytes()
        sig = "sha256=" + hmac.new(b"secret", body, hashlib.sha256).hexdigest()
        code, reply = handle_webhook(body=body, headers={"X-Hub-Signature-256": sig,
                                                         "X-GitHub-Event": "push",
                                                         "X-GitHub-Delivery": "d1"}, secret="secret",
                                     queue=self.queue, repository="test/mimita-public",
                                     allowed_actors={"authorized-dev"})
        self.assertEqual(code, 200); self.assertFalse(reply["queued"])
        self.assertIsNone(process_next_push_job(
            queue=self.queue, repo=self.repo, adapter=PinnedBuildAdapter(self.exe, self.dll, self.identity),
            store=self.store, github_client=fake, signing_key=self.private, key_id="test-key",
            trusted_keys={"test-key": self.public}, repository="test/mimita-public",
            allowed_actors={"authorized-dev"}, work_root=self.root / "work",
            now="2026-12-21T00:01:00.000Z", discord_sender=sender))

    def test_upload_failure_deletes_draft_keeps_sequence_and_no_discord(self):
        fake = FakeGitHub(); fake.fail_upload = True; sender = MockDiscordSender()
        with self.assertRaises(Exception):
            self.run_job(fake, sender)
        self.assertEqual(fake.releases, {})
        self.assertEqual(self.store.latest_sequence("unstable"), 0)
        self.assertEqual(sender.calls, [])
        self.assertIsNotNone(self.store.latest_job_failure())


if __name__ == "__main__":
    unittest.main(verbosity=2)
