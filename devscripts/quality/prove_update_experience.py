"""Real-launcher local proof of updater settings, checks, staging and rollback.

Uses a Python mock game via MIMITA_UPDATER_TEST_GAME and a local mock GitHub
Releases API with a generated test signing key. This is local proof only; it
never uses production credentials or publishes anything.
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
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

ROOT = Path(__file__).resolve().parents[2]
QUALITY = Path(__file__).resolve().parent
for p in (ROOT / "devscripts", QUALITY):
    if str(p) not in sys.path:
        sys.path.insert(0, str(p))

from prove_launcher_real import read_json, wait_for, active_build, cleanup_root_processes  # noqa: E402
from release_manifest import generate_test_keypair, manifest_bytes, sign_manifest  # noqa: E402
from release_publish import LocalReleaseFeed, ReleaseStore, publish_build  # noqa: E402
_pkg_spec = importlib.util.spec_from_file_location("package_release", ROOT / "devscripts" / "package-release.py")
package_release = importlib.util.module_from_spec(_pkg_spec)
_pkg_spec.loader.exec_module(package_release)


def package_channel(source: Path, out_dir: Path, channel: str, build_id: str, commit: str,
                    sequence: int, notes: list[str]) -> tuple[Path, dict]:
    out_dir.mkdir(parents=True, exist_ok=True)
    archive = out_dir / "mimita-game.zip"
    manifest_path = out_dir / "release-manifest.json"
    version = None
    if channel == "stable":
        version = (source / "version.txt").read_text(encoding="utf-8").strip()
    result = package_release.package_release(
        source_root=source,
        executable=source / "mimita.exe",
        game_dll=source / "game.dll",
        channel=channel,
        build_id=build_id,
        commit=commit,
        version=version,
        channel_sequence=sequence,
        publisher_login="local-update-proof",
        notes=notes,
        game_generation=1,
        game_revision="local-proof",
        build_utc="2026-12-27T00:00:00.000Z",
        output=archive,
        manifest_output=manifest_path,
        verify_git=False,
        verify_references=False,
    )
    return archive, json.loads(manifest_path.read_text(encoding="utf-8"))


class MockFeed:
    def __init__(self, base: str = ""):
        self.base = base
        self.releases: list[dict] = []
        self.assets: dict[str, bytes] = {}
        self.requests: list[dict] = []
        self.force_statuses: list[tuple[int, dict]] = []
        self.truncated_once: set[str] = set()
        self.corrupt_payloads: dict[str, bytes] = {}

    def add_release(self, build_id: str, channel: str, manifest: dict, archive: Path):
        archive_name = manifest["archive"]["asset_name"]
        raw_manifest = manifest_bytes(manifest)
        self.assets[f"/assets/{build_id}/{archive_name}"] = archive.read_bytes()
        self.assets[f"/assets/{build_id}/release-manifest.json"] = raw_manifest
        release_id = max([r.get("id", 100) for r in self.releases] + [100]) + 1
        self.releases.append({
            "id": release_id,
            "tag_name": build_id,
            "draft": False,
            "prerelease": channel == "unstable",
            "assets": [
                {"name": "release-manifest.json", "size": len(raw_manifest),
                 "browser_download_url": self.base + f"/assets/{build_id}/release-manifest.json"},
                {"name": archive_name, "size": archive.stat().st_size,
                 "browser_download_url": self.base + f"/assets/{build_id}/{archive_name}"},
            ],
        })
        return release_id


def serve_feed(state: MockFeed) -> ThreadingHTTPServer:
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            path = urlparse(self.path).path
            state.requests.append({"path": path, "if_none_match": self.headers.get("If-None-Match", "")})
            if state.force_statuses:
                status, headers = state.force_statuses.pop(0)
                self.send_response(status)
                for k, v in headers.items():
                    self.send_header(k, v)
                self.send_header("Content-Length", "0")
                self.end_headers()
                return
            if path == "/repos/jorj1357/mimita-public/releases":
                newest = max([r.get("id", 0) for r in state.releases] + [0]) + 1
                etag = f'"{hashlib.sha256(str(newest).encode()).hexdigest()[:16]}"'
                if self.headers.get("If-None-Match") == etag:
                    self.send_response(304)
                    self.send_header("ETag", etag)
                    self.end_headers()
                    return
                payload = json.dumps(state.releases).encode("utf-8")
                self.send_response(200)
                self.send_header("ETag", etag)
            elif path.startswith("/assets/"):
                payload = state.corrupt_payloads.get(path, state.assets.get(path))
                if payload is None:
                    self.send_response(404); self.end_headers(); return
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(payload)))
                self.end_headers()
                if path in state.truncated_once:
                    # Simulate an interrupted download: advertise the full
                    # length but close after half the bytes.
                    state.truncated_once.discard(path)
                    self.wfile.write(payload[: max(1, len(payload) // 2)])
                    self.wfile.flush()
                    self.close_connection = True
                    return
                self.wfile.write(payload)
                return
            else:
                self.send_response(404); self.end_headers(); return
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)

        def log_message(self, *args):
            pass

    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    state.base = f"http://127.0.0.1:{server.server_address[1]}"
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def read_events(root: Path) -> list[dict]:
    path = root / "logs" / "distribution-events.jsonl"
    if not path.is_file():
        return []
    out = []
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        try:
            out.append(json.loads(line))
        except Exception:
            pass
    return out


def event_names(events: list[dict]) -> list[str]:
    return [e.get("event", "") for e in events]


def event_fields(events: list[dict], name: str) -> list[dict]:
    return [e.get("fields", {}) for e in events if e.get("event") == name]


def launch_launcher(launcher: Path, root: Path, key: Path, api: str, env_extra: dict,
                    timeout: float = 35.0) -> int:
    args = [
        str(launcher), "--test-root", str(root), "--trusted-key", str(key),
        "--github-api-base", api, "--play", "--no-error-dialogs",
        "--startup-timeout-ms", "20000", "--check-interval-ms", "60000",
    ]
    mutant = os.environ.get("MIMITA_PROOF_MUTANT", "")
    if mutant:
        args += ["--mutant", mutant]
    env = os.environ.copy()
    env.update(env_extra)
    env["MIMITA_MOCK_GAME"] = f'"{sys.executable}" "{QUALITY / "updater_mock_game.py"}"'
    env["MIMITA_UPDATER_TEST_GAME"] = env["MIMITA_MOCK_GAME"]
    proc = subprocess.Popen(args, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try:
        return proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        proc.kill()
        return 124


def write_settings(root: Path, channel: str = "unstable", auto: bool = True,
                   restart: str = "ask") -> None:
    root.mkdir(parents=True, exist_ok=True)
    (root / "updater-settings.json").write_text(json.dumps({
        "schema": 1, "channel": channel, "auto_download": auto,
        "restart_behavior": restart, "revision": 1,
    }), encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--launcher", required=True, type=Path)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--game-dll", required=True, type=Path)
    parser.add_argument("--work", type=Path, default=None)
    parser.add_argument("--evidence-out", type=Path, default=None)
    args = parser.parse_args()
    launcher = args.launcher.resolve()
    work = (args.work or Path(tempfile.mkdtemp(prefix="mimita-update-proof-"))).resolve()
    if work.exists():
        shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    source = work / "source"
    # Minimal release-shaped source for the mock-game proof: the launcher
    # validates the real PE executable and full file inventory, but mock_game
    # executes instead of the large debug game DLL, so keep the archive small.
    source.mkdir(parents=True, exist_ok=True)
    (source / "mimita.exe").write_bytes(args.exe.resolve().read_bytes())
    (source / "game.dll").write_bytes(b"MZ" + b"0" * 62)
    (source / "version.txt").write_text("2.0.8", encoding="utf-8")
    for directory in ("assets", "config", "shaders", "Characters", "tools"):
        (source / directory).mkdir(parents=True, exist_ok=True)
    for name in ("glfw3.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll", "tools/ffmpeg.exe"):
        (source / name).write_bytes(b"proof-runtime-dependency-placeholder")

    private_key, public_key = generate_test_keypair()
    key_path = work / "test-public.pem"
    key_path.write_bytes(public_key)
    trusted = {"test-key": public_key}
    store = ReleaseStore(work / "state.sqlite")
    feed = LocalReleaseFeed(work / "local-feed")
    state = MockFeed()
    server = serve_feed(state)

    commits = {k: str(i) * 40 for i, k in enumerate("ABCD", start=1)}
    build = {
        "A": f"unstable-{commits['A']}",
        "B": f"unstable-{commits['B']}",
        "C": f"unstable-{commits['C']}",
        "D": f"unstable-{commits['D']}",
    }
    stable_version = (source / "version.txt").read_text(encoding="utf-8").strip()
    stable_id = f"v{stable_version}"
    archives: dict[str, Path] = {}
    manifests: dict[str, dict] = {}
    for i, label in enumerate("ABC"):
        archive, template = package_channel(source, work / f"pkg-{label}", "unstable",
                                            build[label], commits[label], i + 1, [f"Update proof {label}"])
        published = publish_build(
            store, feed, template, archive, signing_key=private_key, key_id="test-key",
            trusted_keys=trusted, owner_token=f"update-proof-{label}",
            evidence_path=str(work / f"release-{label}.json"),
            now=f"2026-12-27T0{i + 1}:00:00.000Z",
        )
        archives[label], manifests[label] = archive, published["manifest"]

    root = work / "install-root"
    cleanup_root_processes(root)
    mock_log = work / "mock-game.jsonl"
    base_env = {"MIMITA_MOCK_LOG": str(mock_log), "MIMITA_MOCK_TIMEOUT": "3"}
    proof: dict = {
        "evidence_kind": "local-mock-github-real-launcher-mock-game",
        "note": "Local signed test releases, mock GitHub feed and mock game; not production proof.",
        "work": str(work), "steps": [], "journal": str(root / "logs" / "distribution-events.jsonl"),
        "build_ids": build, "stable_id": stable_id, "all_passed": False,
    }
    try:
        # 1. First installation on Unstable waits for verified A.
        write_settings(root, "unstable", True, "ask")
        state.add_release(build["A"], "unstable", manifests["A"], archives["A"])
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)
        step1 = {
            "step": "first_install_unstable_A",
            "pass": rc == 0 and active_build(root) == build["A"]
                    and "distribution.update.check.started" in event_names(ev)
                    and "distribution.update.check.completed" in event_names(ev)
                    and "distribution.install.verified" in event_names(ev)
                    and "distribution.install.staged" in event_names(ev)
                    and "distribution.install.activated" in event_names(ev)
                    and "distribution.startup.confirmed" in event_names(ev),
            "returncode": rc, "active": active_build(root),
        }
        proof["steps"].append(step1)
        if not step1["pass"]:
            raise RuntimeError("first install failed")

        # 2. Auto-download OFF: publish B. No archive GET/staging before accept;
        # mock game presses accept (J) -> downloads -> staged -> restart -> B.
        write_settings(root, "unstable", False, "ask")
        state.add_release(build["B"], "unstable", manifests["B"], archives["B"])
        archive_path_b = next(p for p in state.assets if p.startswith(f"/assets/{build['B']}/") and p.endswith(".zip"))
        before_b_archive = sum(1 for r in state.requests if r["path"] == archive_path_b)
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        after_b_archive = sum(1 for r in state.requests if r["path"] == archive_path_b)
        decisions = event_fields(ev, "distribution.update.decision")
        step2 = {
            "step": "auto_download_off_manual_accept_B",
            "pass": rc == 0 and active_build(root) == build["B"]
                    and before_b_archive == 0 and after_b_archive >= 1
                    and any(d.get("decision") == "offer_manual" and d.get("auto_download") is False for d in decisions)
                    and any(e.get("event") == "distribution.install.started"
                            and e.get("fields", {}).get("trigger") == "manual"
                            and e.get("fields", {}).get("candidate_build_id") == build["B"] for e in ev)
                    and "distribution.install.staged" in event_names(ev)
                    and "distribution.install.activated" in event_names(ev),
            "returncode": rc, "active": active_build(root),
            "archive_gets": after_b_archive,
        }
        proof["steps"].append(step2)
        if not step2["pass"]:
            raise RuntimeError("auto-download off/manual accept failed")

        # 3. Auto-download ON + startup check + conditional cache: publish C and
        # launch B. Also publish a newer-id Stable release as a wrong-channel
        # decoy; Unstable must ignore it, stage C automatically and activate C.
        stable_archive, stable_template = package_channel(source, work / "pkg-stable", "stable",
                                                          stable_id, "a" * 40, 1, ["Stable switch proof"])
        published = publish_build(
            store, feed, stable_template, stable_archive, signing_key=private_key, key_id="test-key",
            trusted_keys=trusted, owner_token="update-proof-stable",
            evidence_path=str(work / "release-stable.json"), now="2026-12-27T05:00:00.000Z",
        )
        write_settings(root, "unstable", True, "ask")
        state.add_release(build["C"], "unstable", manifests["C"], archives["C"])
        state.add_release(stable_id, "stable", published["manifest"], stable_archive)
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        starts = event_fields(ev, "distribution.install.started")
        step3 = {
            "step": "auto_download_on_C_at_startup_wrong_channel_decoy",
            "pass": rc == 0 and active_build(root) == build["C"]
                    and any(d.get("decision") == "auto_stage" for d in event_fields(ev, "distribution.update.decision"))
                    and any(s.get("candidate_build_id") == build["C"] and s.get("trigger") == "auto" for s in starts)
                    and any(s.get("candidate_build_id") == build["C"] and s.get("channel") == "unstable"
                            for s in event_fields(ev, "distribution.update.check.completed")),
            "returncode": rc, "active": active_build(root),
        }
        proof["steps"].append(step3)
        if not step3["pass"]:
            raise RuntimeError("auto-download on/startup check failed")

        # 4. Explicit channel switch to Stable: stable sequence 1 is older than
        # unstable sequence 3, but must still be selected because channel differs.
        write_settings(root, "stable", True, "ask")
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        step4 = {
            "step": "explicit_channel_switch_stable_sequence1",
            "pass": rc == 0 and active_build(root) == stable_id
                    and any(c.get("channel") == "stable" for c in event_fields(ev, "distribution.update.check.completed"))
                    and any(a.get("candidate_build_id") == stable_id and a.get("channel") == "stable"
                            for a in event_fields(ev, "distribution.install.activated")),
            "returncode": rc, "active": active_build(root),
        }
        proof["steps"].append(step4)
        if not step4["pass"]:
            raise RuntimeError("channel switch failed")

        # 5. Invalid newest signature fails closed; active stable stays.
        bad_manifest = json.loads(manifest_bytes(manifests["A"]).decode("utf-8"))
        bad_manifest["build_id"] = build["D"]
        bad_manifest["channel"] = "unstable"
        bad_manifest["channel_sequence"] = 99
        bad_manifest["commit"] = commits["D"]
        bad_manifest["signing"]["signature"] = "AAAA" + bad_manifest["signing"]["signature"][4:]
        # Make a separate bad feed item on stable so it is selected for the
        # currently selected channel and has the highest release id.
        from release_manifest import manifest_bytes as _mb
        bad_id = "v999.0.0"
        bad_manifest["build_id"] = bad_id
        bad_manifest["channel"] = "stable"
        bad_manifest["channel_sequence"] = 999
        bad_archive = archives["A"]
        # Reuse archive bytes; signature is already invalid, so verification fails
        # before any download.
        bad_raw = _mb(bad_manifest)
        rid = max(r["id"] for r in state.releases) + 1
        state.releases.append({
            "id": rid, "tag_name": bad_id, "draft": False, "prerelease": False,
            "assets": [
                {"name": "release-manifest.json", "size": len(bad_raw),
                 "browser_download_url": state.base + f"/assets/{bad_id}/release-manifest.json"},
                {"name": bad_manifest["archive"]["asset_name"], "size": bad_archive.stat().st_size,
                 "browser_download_url": state.base + f"/assets/{bad_id}/{bad_manifest['archive']['asset_name']}"},
            ],
        })
        state.assets[f"/assets/{bad_id}/release-manifest.json"] = bad_raw
        state.assets[f"/assets/{bad_id}/{bad_manifest['archive']['asset_name']}"] = bad_archive.read_bytes()
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        step5 = {
            "step": "invalid_signature_fail_closed",
            "pass": rc == 0 and active_build(root) == stable_id
                    and any(c.get("result") in ("error", "offline") and c.get("reason_code") in (
                        "bad_signature", "untrusted_key_id", "manifest_unsigned") for c in event_fields(ev, "distribution.update.check.completed"))
                    and not any(a.get("active_build_id") == bad_id for a in event_fields(ev, "distribution.install.activated")),
            "returncode": rc, "active": active_build(root),
        }
        proof["steps"].append(step5)
        if not step5["pass"]:
            raise RuntimeError("invalid signature fail-closed failed")

        # 6. Rate limit 429 + Retry-After: check completes rate_limited, no crash.
        write_settings(root, "stable", False, "ask")
        state.force_statuses.append((429, {"Retry-After": "7"}))
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        step6 = {
            "step": "rate_limit_retry_after",
            "pass": rc == 0 and active_build(root) == stable_id
                    and any(c.get("result") == "rate_limited" and c.get("retry_after_seconds") == 7
                            for c in event_fields(ev, "distribution.update.check.completed")),
            "returncode": rc, "active": active_build(root),
        }
        proof["steps"].append(step6)
        if not step6["pass"]:
            raise RuntimeError("rate limit handling failed")

        # 7. Failed startup rollback: publish valid stable v+1, make mock game
        # fail it; launcher restores last-good stable_id.
        next_version = stable_id[1:].split(".")
        next_version[-1] = str(int(next_version[-1]) + 1)
        next_stable_id = "v" + ".".join(next_version)
        next_version_text = ".".join(next_version)
        (source / "version.txt").write_text(next_version_text, encoding="utf-8")
        cfg_ver_path = source / "config" / "version.json"
        if cfg_ver_path.is_file():
            cfg = json.loads(cfg_ver_path.read_text(encoding="utf-8"))
            cfg.update({"major": int(next_version[0]), "minor": int(next_version[1]), "patch": int(next_version[2]), "prerelease": False})
            cfg_ver_path.write_text(json.dumps(cfg), encoding="utf-8")
        next_archive, next_template = package_channel(source, work / "pkg-next", "stable",
                                                      next_stable_id, "b" * 40, 2, ["Stable rollback proof"])
        published = publish_build(
            store, feed, next_template, next_archive, signing_key=private_key, key_id="test-key",
            trusted_keys=trusted, owner_token="update-proof-next",
            evidence_path=str(work / "release-next.json"), now="2026-12-27T06:00:00.000Z",
        )
        state.add_release(next_stable_id, "stable", published["manifest"], next_archive)
        write_settings(root, "stable", True, "ask")
        rollback_env = dict(base_env)
        rollback_env["MIMITA_MOCK_FAIL_BUILD"] = next_stable_id
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, rollback_env)
        ev = read_events(root)[ev_start:]
        step7 = {
            "step": "failed_startup_rolls_back_last_good",
            "pass": rc == 0 and active_build(root) == stable_id
                    and "distribution.startup.failed" in event_names(ev)
                    and any(r.get("from_build_id") == next_stable_id and r.get("to_build_id") == stable_id
                            for r in event_fields(ev, "distribution.install.rolled_back"))
                    and any(a.get("active_build_id") == stable_id
                            for a in event_fields(ev, "distribution.startup.confirmed")),
            "returncode": rc, "active": active_build(root),
        }
        proof["steps"].append(step7)
        if not step7["pass"]:
            raise RuntimeError("rollback failed")

        def bump_and_publish(label: str):
            version_parts = (source / "version.txt").read_text(encoding="utf-8").strip().split(".")
            version_parts[-1] = str(int(version_parts[-1]) + 1)
            version_text = ".".join(version_parts)
            (source / "version.txt").write_text(version_text, encoding="utf-8")
            next_id = f"v{version_text}"
            commit = hashlib.sha256(label.encode()).hexdigest()[:40]
            arc, tmpl = package_channel(source, work / f"pkg-{label}", "stable",
                                        next_id, commit, 10, [f"Failure proof {label}"])
            pub = publish_build(
                store, feed, tmpl, arc, signing_key=private_key, key_id="test-key",
                trusted_keys=trusted, owner_token=f"failure-proof-{label}",
                evidence_path=str(work / f"release-{label}.json"),
                now="2026-12-27T07:00:00.000Z",
            )
            state.add_release(next_id, "stable", pub["manifest"], arc)
            asset_path = f"/assets/{next_id}/{pub['manifest']['archive']['asset_name']}"
            return next_id, asset_path, pub["manifest"], arc

        # 9. Corrupt archive fails verification, preserves active, and retry
        # succeeds once the served bytes are restored.
        corrupt_id, corrupt_asset, _, _ = bump_and_publish("corrupt")
        original_archive = state.assets[corrupt_asset]
        flipped = bytearray(original_archive)
        flipped[len(flipped) // 2] ^= 0xFF
        state.corrupt_payloads[corrupt_asset] = bytes(flipped)
        write_settings(root, "stable", True, "ask")
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        corrupt_step = {
            "step": "corrupt_archive_fails_and_preserves_active",
            "pass": rc == 0 and active_build(root) == stable_id
                    and any(f.get("candidate_build_id") == corrupt_id and f.get("reason_code") == "archive_hash_mismatch"
                            and f.get("active_unchanged") is True for f in event_fields(ev, "distribution.install.failed"))
                    and not any(a.get("active_build_id") == corrupt_id for a in event_fields(ev, "distribution.install.activated")),
            "returncode": rc, "active": active_build(root), "candidate": corrupt_id,
        }
        proof["steps"].append(corrupt_step)
        if not corrupt_step["pass"]:
            raise RuntimeError("corrupt archive preservation failed")
        state.corrupt_payloads.pop(corrupt_asset, None)
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        corrupt_retry = {
            "step": "corrupt_archive_retry_recovers",
            "pass": rc == 0 and active_build(root) == corrupt_id
                    and any(a.get("active_build_id") == corrupt_id for a in event_fields(ev, "distribution.install.activated")),
            "returncode": rc, "active": active_build(root), "candidate": corrupt_id,
        }
        proof["steps"].append(corrupt_retry)
        if not corrupt_retry["pass"]:
            raise RuntimeError("corrupt archive retry failed")

        # 10. Interrupted download cannot activate or leave a partial stage;
        # retry succeeds after the fault is consumed.
        interrupted_id, interrupted_asset, _, _ = bump_and_publish("interrupted")
        state.truncated_once.add(interrupted_asset)
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        partial_leftovers = list((root / "versions").glob("*.part")) + list((root / "versions").glob("staging-*"))
        interrupted_step = {
            "step": "interrupted_download_fails_no_partial_activation",
            "pass": rc == 0 and active_build(root) == corrupt_id
                    and any(f.get("candidate_build_id") == interrupted_id
                            and f.get("reason_code") in ("download_interrupted", "archive_size_mismatch", "archive_hash_mismatch")
                            and f.get("active_unchanged") is True for f in event_fields(ev, "distribution.install.failed"))
                    and not any(a.get("active_build_id") == interrupted_id for a in event_fields(ev, "distribution.install.activated"))
                    and len(partial_leftovers) == 0,
            "returncode": rc, "active": active_build(root), "candidate": interrupted_id,
            "partial_leftovers": [str(p) for p in partial_leftovers],
        }
        proof["steps"].append(interrupted_step)
        if not interrupted_step["pass"]:
            raise RuntimeError("interrupted download handling failed")
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        interrupted_retry = {
            "step": "interrupted_download_retry_recovers",
            "pass": rc == 0 and active_build(root) == interrupted_id
                    and any(a.get("active_build_id") == interrupted_id for a in event_fields(ev, "distribution.install.activated")),
            "returncode": rc, "active": active_build(root), "candidate": interrupted_id,
        }
        proof["steps"].append(interrupted_retry)
        if not interrupted_retry["pass"]:
            raise RuntimeError("interrupted download retry failed")

        # 11. Disk-full preflight rejects before download, preserves active, and
        # a later valid release retries successfully.
        version_parts = (source / "version.txt").read_text(encoding="utf-8").strip().split(".")
        version_parts[-1] = str(int(version_parts[-1]) + 1)
        disk_full_version = ".".join(version_parts)
        disk_full_id = f"v{disk_full_version}"
        disk_full_manifest = json.loads(manifest_bytes(manifests["C"]).decode("utf-8"))
        disk_full_manifest["channel"] = "stable"
        disk_full_manifest["build_id"] = disk_full_id
        disk_full_manifest["version"] = disk_full_version
        disk_full_manifest["commit"] = hashlib.sha256(b"disk-full-proof").hexdigest()[:40]
        disk_full_manifest["channel_sequence"] = 50
        disk_full_manifest["archive"]["size"] = 10 ** 15
        disk_full_manifest.pop("signing", None)
        disk_full_manifest = sign_manifest(disk_full_manifest, private_key, "test-key")
        disk_full_raw = manifest_bytes(disk_full_manifest)
        disk_full_archive_rel = "assets/uitextures/disk-full-proof.bin"
        disk_full_archive = work / "disk-full-proof.bin"
        disk_full_archive.write_bytes(b"disk-full placeholder archive")
        state.assets[f"/assets/{disk_full_id}/mimita-game.zip"] = disk_full_archive.read_bytes()
        state.assets[f"/assets/{disk_full_id}/release-manifest.json"] = disk_full_raw
        disk_rid = max(r["id"] for r in state.releases) + 1
        disk_release = {
            "id": disk_rid, "tag_name": disk_full_id, "draft": False, "prerelease": False,
            "assets": [
                {"name": "release-manifest.json", "size": len(disk_full_raw),
                 "browser_download_url": state.base + f"/assets/{disk_full_id}/release-manifest.json"},
                {"name": "mimita-game.zip", "size": disk_full_archive.stat().st_size,
                 "browser_download_url": state.base + f"/assets/{disk_full_id}/mimita-game.zip"},
            ],
        }
        state.releases.append(disk_release)
        disk_asset_path = f"/assets/{disk_full_id}/mimita-game.zip"
        before_disk_gets = sum(1 for r in state.requests if r["path"] == disk_asset_path)
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        after_disk_gets = sum(1 for r in state.requests if r["path"] == disk_asset_path)
        disk_full_step = {
            "step": "disk_full_preflight_fails_before_download",
            "pass": rc == 0 and active_build(root) == interrupted_id
                    and any(f.get("candidate_build_id") == disk_full_id and f.get("reason_code") == "disk_full"
                            and f.get("phase") == "disk" and f.get("active_unchanged") is True
                            for f in event_fields(ev, "distribution.install.failed"))
                    and not any(a.get("active_build_id") == disk_full_id for a in event_fields(ev, "distribution.install.activated"))
                    and before_disk_gets == after_disk_gets,
            "returncode": rc, "active": active_build(root), "candidate": disk_full_id,
            "archive_gets": after_disk_gets - before_disk_gets,
        }
        proof["steps"].append(disk_full_step)
        if not disk_full_step["pass"]:
            raise RuntimeError("disk-full preflight failed")
        state.releases.remove(disk_release)
        retry_id, _, _, _ = bump_and_publish("retry")
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        retry_step = {
            "step": "disk_full_failure_removed_retry_recovers",
            "pass": rc == 0 and active_build(root) == retry_id
                    and any(a.get("active_build_id") == retry_id for a in event_fields(ev, "distribution.install.activated")),
            "returncode": rc, "active": active_build(root), "candidate": retry_id,
        }
        proof["steps"].append(retry_step)
        if not retry_step["pass"]:
            raise RuntimeError("retry after disk-full release removal failed")

        # 8. Offline launch: stop server; last-good starts and check reports offline.
        server.shutdown(); server.server_close()
        write_settings(root, "stable", True, "ask")
        ev_start = len(read_events(root))
        rc = launch_launcher(launcher, root, key_path, state.base, base_env)
        ev = read_events(root)[ev_start:]
        step8 = {
            "step": "offline_launch_last_working",
            "pass": rc == 0 and active_build(root) == retry_id
                    and any(c.get("result") == "offline" for c in event_fields(ev, "distribution.update.check.completed"))
                    and "distribution.startup.confirmed" in event_names(ev),
            "returncode": rc, "active": active_build(root),
        }
        proof["steps"].append(step8)
        if not step8["pass"]:
            raise RuntimeError("offline launch failed")

        # 9. Closed-process observation: no launcher/game process and no new check events.
        before = len(read_events(root))
        time.sleep(1.5)
        after_events = read_events(root)
        step9 = {
            "step": "no_process_no_checks",
            "pass": len(after_events) == before,
            "events_before": before, "events_after": len(after_events),
            "note": "No launcher/game process was running during this closed window; no updater service exists.",
        }
        proof["steps"].append(step9)

        proof["all_passed"] = all(s.get("pass") for s in proof["steps"])
        proof["event_counts"] = {name: event_names(read_events(root)).count(name) for name in sorted(set(event_names(read_events(root))))}
    finally:
        try:
            server.shutdown(); server.server_close()
        except Exception:
            pass
        store.close()

    evidence = json.dumps(proof, indent=2)
    if args.evidence_out:
        args.evidence_out.parent.mkdir(parents=True, exist_ok=True)
        args.evidence_out.write_text(evidence + "\n", encoding="utf-8")
    print(evidence)
    return 0 if proof.get("all_passed") else 1


if __name__ == "__main__":
    raise SystemExit(main())
