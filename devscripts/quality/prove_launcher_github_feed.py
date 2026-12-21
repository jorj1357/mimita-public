"""Real launcher production-feed-resolver proof against a local mock GitHub API.

This uses the real installed launcher and game with a local test signing key
(no production credentials, no public GitHub release). It proves the
production GitHub Releases resolver path: API listing, draft/stable/unstable
filtering, signed manifest fetch, key_id/signature verification, archive
download/hash verification, staging, J prompt, restart, activation, and user
data preservation. Production publication itself remains separate and blocked
on authorization.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

from prove_launcher_real import (
    ROOT,
    Win,
    active_build,
    cleanup_root_processes,
    make_proof_texture,
    package,
    prepare_source,
    read_json,
    wait_for,
    wait_launcher,
    wait_ready,
)

sys.path.insert(0, str(ROOT / "devscripts"))
from release_manifest import generate_test_keypair, manifest_bytes  # noqa: E402
from release_publish import LocalReleaseFeed, ReleaseStore, publish_build  # noqa: E402


class MockGitHubState:
    def __init__(self, base: str):
        self.base = base
        self.releases: list[dict] = []
        self.assets: dict[str, bytes] = {}

    def add_release(self, build_id: str, commit: str, manifest: dict, archive: Path):
        archive_name = manifest["archive"]["asset_name"]
        manifest_name = "release-manifest.json"
        self.assets[f"/assets/{build_id}/{archive_name}"] = archive.read_bytes()
        self.assets[f"/assets/{build_id}/{manifest_name}"] = manifest_bytes(manifest)
        self.releases.append({
            "id": len(self.releases) + 100,
            "tag_name": build_id,
            "draft": False,
            "prerelease": True,
            "html_url": f"https://example.invalid/releases/{build_id}",
            "assets": [
                {"name": manifest_name, "size": len(manifest_bytes(manifest)),
                 "browser_download_url": self.base + f"/assets/{build_id}/{manifest_name}"},
                {"name": archive_name, "size": archive.stat().st_size,
                 "browser_download_url": self.base + f"/assets/{build_id}/{archive_name}"},
            ],
        })


def serve_mock_github(state: MockGitHubState) -> ThreadingHTTPServer:
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            parsed = urlparse(self.path)
            if parsed.path == "/repos/jorj1357/mimita-public/releases":
                payload = json.dumps(state.releases).encode("utf-8")
                self.send_response(200)
            elif parsed.path.startswith("/assets/"):
                payload = state.assets.get(parsed.path)
                if payload is None:
                    self.send_response(404); self.end_headers(); return
                self.send_response(200)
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
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server


def launch_github_launcher(launcher: Path, root: Path, key_path: Path, api_base: str):
    import os
    import subprocess
    args = [
        str(launcher), "--test-root", str(root), "--trusted-key", str(key_path),
        "--github-api-base", api_base, "--channel", "unstable", "--play",
        "--no-error-dialogs", "--startup-timeout-ms", "120000",
    ]
    env = os.environ.copy()
    env.pop("MIMITA_UPDATER_TEST_GAME", None)
    try:
        (root / "state" / "startup-ready.json").unlink()
    except FileNotFoundError:
        pass
    return subprocess.Popen(args, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--launcher", required=True, type=Path)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--game-dll", required=True, type=Path)
    parser.add_argument("--work", type=Path, default=None)
    parser.add_argument("--evidence-out", type=Path, default=None)
    args = parser.parse_args()
    launcher = args.launcher.resolve()
    work = (args.work or Path(tempfile.mkdtemp(prefix="mimita-gh-feed-proof-"))).resolve()
    if work.exists():
        shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    source = work / "source"
    prepare_source(ROOT, source, args.exe.resolve(), args.game_dll.resolve())
    private_key, public_key = generate_test_keypair()
    key_path = work / "test-public.pem"; key_path.write_bytes(public_key)
    trusted = {"test-key": public_key}
    store = ReleaseStore(work / "state.sqlite")
    feed = LocalReleaseFeed(work / "local-feed")
    proof = {
        "evidence_kind": "local-mock-github-api-real-launcher",
        "note": "Production feed resolver path with local test key/mock GitHub API; not production publication proof.",
        "work": str(work), "steps": [],
    }
    commits = {"A": "1" * 40, "B": "2" * 40}
    build_ids = {k: f"unstable-{v}" for k, v in commits.items()}
    archive_a, manifest_a = package(source, work / "pkg-a", build_ids["A"], commits["A"], ["Feed proof base A"])
    extra_rel = "assets/uitextures/github-feed-resolver-proof.png"
    make_proof_texture(source / extra_rel)
    archive_b, manifest_b = package(source, work / "pkg-b", build_ids["B"], commits["B"], ["Feed proof update B"])
    manifests = {}
    for label, archive, template in (("A", archive_a, manifest_a), ("B", archive_b, manifest_b)):
        published = publish_build(
            store, feed, template, archive, signing_key=private_key, key_id="test-key",
            trusted_keys=trusted, owner_token=f"feed-proof-{label}",
            evidence_path=str(work / f"evidence-{label}.json"),
            now="2026-12-21T06:00:00.000Z",
        )
        manifests[label] = published["manifest"]
    store.close()
    state = MockGitHubState("")
    state.assets[f"/assets/{build_ids['A']}/{manifest_a['archive']['asset_name']}"] = archive_a.read_bytes()
    state.assets[f"/assets/{build_ids['A']}/release-manifest.json"] = manifest_bytes(manifests["A"])
    state.assets[f"/assets/{build_ids['B']}/{manifest_b['archive']['asset_name']}"] = archive_b.read_bytes()
    state.assets[f"/assets/{build_ids['B']}/release-manifest.json"] = manifest_bytes(manifests["B"])
    server = serve_mock_github(state)
    state.add_release(build_ids["A"], commits["A"], manifests["A"], archive_a)
    # Draft and stable decoys must be ignored by the unstable resolver.
    draft_id = "unstable-" + "3" * 40
    state.releases.insert(0, {
        "id": 999, "tag_name": draft_id, "draft": True, "prerelease": True,
        "assets": [{"name": "release-manifest.json", "browser_download_url": state.base + "/assets/missing"}],
    })
    state.releases.insert(0, {
        "id": 998, "tag_name": "v9.9.9", "draft": False, "prerelease": False,
        "assets": [{"name": "release-manifest.json", "browser_download_url": state.base + "/assets/missing"}],
    })
    root = work / "install-root"
    import atexit
    atexit.register(cleanup_root_processes, root)
    cleanup_root_processes(root)
    try:
        # 1. Fresh install selects A from mock GitHub API.
        proc = launch_github_launcher(launcher, root, key_path, state.base)
        ready_a = wait_ready(root, build_ids["A"], 150.0)
        hwnd_a = wait_for(lambda: Win.find_game_hwnd(root), 10.0)
        if hwnd_a:
            Win.close(hwnd_a)
        rc_a = wait_launcher(proc)
        step_a = {"step": "github_feed_install_A", "ready": bool(ready_a), "window": bool(hwnd_a),
                  "returncode": rc_a, "active": active_build(root),
                  "pass": bool(ready_a and hwnd_a and active_build(root) == build_ids["A"] and rc_a == 0)}
        proof["steps"].append(step_a)
        if not step_a["pass"]:
            raise RuntimeError("fresh install A failed")
        # Seed user data in A to verify preservation across B activation.
        (root / "versions" / build_ids["A"] / "config" / "profiles.json").write_text(
            json.dumps({"profile": "github-feed-preserve"}), encoding="utf-8")
        (root / "versions" / build_ids["A"] / "saves").mkdir(exist_ok=True)
        (root / "versions" / build_ids["A"] / "saves" / "proof-save.json").write_text(
            json.dumps({"coins": 777777}), encoding="utf-8")
        # 2. Publish B in the mock feed; existing A client prompts J, stages, restarts, and activates B.
        state.add_release(build_ids["B"], commits["B"], manifests["B"], archive_b)
        proc = launch_github_launcher(launcher, root, key_path, state.base)
        ready_a2 = wait_ready(root, build_ids["A"], 150.0)
        available_b = wait_for(
            lambda: read_json(root / "state" / "update-state.json", {}).get("state") == "available"
            and read_json(root / "state" / "update-state.json", {}).get("build_id") == build_ids["B"],
            20.0,
        )
        hwnd_a2 = wait_for(lambda: Win.find_game_hwnd(root), 10.0)
        if available_b and hwnd_a2:
            Win.key(hwnd_a2, 0x4A)  # J
        staged_b = wait_for(
            lambda: read_json(root / "state" / "update-state.json", {}).get("state") == "staged"
            and read_json(root / "state" / "update-state.json", {}).get("build_id") == build_ids["B"],
            180.0,
        )
        ready_b = wait_ready(root, build_ids["B"], 150.0)
        hwnd_b = wait_for(lambda: Win.find_game_hwnd(root), 60.0)
        if hwnd_b:
            Win.close(hwnd_b)
        rc_b = wait_launcher(proc)
        bdir = root / "versions" / build_ids["B"]
        b_info = read_json(bdir / "build-info.json", {})
        user_ok = (read_json(bdir / "config" / "profiles.json", {}).get("profile") == "github-feed-preserve"
                   and read_json(bdir / "saves" / "proof-save.json", {}).get("coins") == 777777)
        asset_ok = ((bdir / extra_rel).is_file()
                    and hashlib.sha256((bdir / extra_rel).read_bytes()).hexdigest()
                    == hashlib.sha256((source / extra_rel).read_bytes()).hexdigest())
        journals = list((bdir / "logs").rglob("events.jsonl")) if (bdir / "logs").is_dir() else []
        journal_text = "\n".join(p.read_text(encoding="utf-8", errors="ignore") for p in journals)
        dist_events = root / "logs" / "distribution-events.jsonl"
        dist_text = dist_events.read_text(encoding="utf-8", errors="ignore") if dist_events.is_file() else ""
        step_b = {
            "step": "github_feed_update_A_to_B_J_restart",
            "ready_a": bool(ready_a2), "available_b": bool(available_b), "staged_b": bool(staged_b),
            "ready_b": bool(ready_b), "returncode": rc_b, "active": active_build(root),
            "build_info": b_info, "user_data_preserved": user_ok, "new_asset_present": asset_ok,
            "startup_ready_event": "distribution.startup.ready" in journal_text,
            "distribution_events": str(dist_events),
            "pass": bool(ready_a2 and available_b and staged_b and ready_b and rc_b == 0
                         and active_build(root) == build_ids["B"] and b_info.get("commit") == commits["B"]
                         and b_info.get("installed_sequence") == 2 and user_ok and asset_ok),
        }
        proof["steps"].append(step_b)
        proof["mock_feed"] = {
            "api_base": state.base, "repository": "jorj1357/mimita-public",
            "release_count_including_decoys": len(state.releases),
            "build_ids": build_ids, "commits": commits,
            "manifest_sha256": {
                "A": hashlib.sha256(manifest_bytes(manifests["A"])).hexdigest(),
                "B": hashlib.sha256(manifest_bytes(manifests["B"])).hexdigest(),
            },
        }
        proof["all_passed"] = all(s["pass"] for s in proof["steps"])
    finally:
        server.shutdown(); server.server_close()
    out = args.evidence_out or (work / "proof.json")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(proof, indent=2))
    return 0 if proof.get("all_passed") else 1


if __name__ == "__main__":
    sys.exit(main())
