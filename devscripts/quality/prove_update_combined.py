"""Combined real launcher -> real game -> Luau updater UI local proof.

Launcher installs signed A, launches the real game through a thin test wrapper
that supplies repository runtime assets in the version folder, then finds and
stages signed B from a mock GitHub feed while A runs. The Luau UI reports its
render, the game requests a safe auto-menu restart, and the launcher activates
B and launches it. Journals are joined by launcher_session_id/build IDs.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
QUALITY = ROOT / "devscripts" / "quality"
for p in (ROOT / "devscripts", QUALITY):
    if str(p) not in sys.path:
        sys.path.insert(0, str(p))

import prove_update_experience as pux  # noqa: E402
from release_manifest import generate_test_keypair  # noqa: E402
from release_publish import LocalReleaseFeed, ReleaseStore, publish_build  # noqa: E402
from prove_launcher_real import active_build, cleanup_root_processes  # noqa: E402


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--launcher", required=True, type=Path)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--game-dll", required=True, type=Path)
    parser.add_argument("--work", type=Path, default=ROOT / ".dev" / "combined-update-proof")
    parser.add_argument("--evidence-out", type=Path,
                        default=ROOT / "docs" / "evidence" / "distribution" / "20261227-combined-launcher-game-luau-proof.json")
    args = parser.parse_args()
    launcher = args.launcher.resolve()
    exe = args.exe.resolve()
    game_dll = args.game_dll.resolve()
    work = args.work.resolve()
    if work.exists():
        shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    source = work / "source"
    source.mkdir(parents=True)
    (source / "mimita.exe").write_bytes(exe.read_bytes())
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
    state = pux.MockFeed()
    server = pux.serve_feed(state)
    commits = {"A": "1" * 40, "B": "2" * 40}
    ids = {k: f"unstable-{v}" for k, v in commits.items()}
    archives, manifests = {}, {}
    for i, label in enumerate("AB"):
        archive, template = pux.package_channel(source, work / f"pkg-{label}", "unstable",
                                                ids[label], commits[label], i + 1, [f"Combined proof {label}"])
        published = publish_build(store, feed, template, archive, signing_key=private_key, key_id="test-key",
                                  trusted_keys=trusted, owner_token=f"combined-{label}",
                                  evidence_path=str(work / f"release-{label}.json"),
                                  now=f"2026-12-27T0{i + 1}:00:00.000Z")
        archives[label], manifests[label] = archive, published["manifest"]
    root = work / "install-root"
    cleanup_root_processes(root)
    pux.write_settings(root, "unstable", True, "auto_safe_menu")
    state.add_release(ids["A"], "unstable", manifests["A"], archives["A"])
    wrapper = QUALITY / "update_combined_game_wrapper.py"
    game_cmd = f'"{sys.executable}" "{wrapper}" "{ROOT}" "{exe}" "{game_dll}"'
    env = os.environ.copy()
    env.update({
        "MIMITA_UPDATER_TEST_GAME": game_cmd,
        "MIMITA_COMBINED_GAME_TIMEOUT": "55",
    })
    launch_args = [str(launcher), "--test-root", str(root), "--trusted-key", str(key_path),
                   "--github-api-base", state.base, "--play", "--no-error-dialogs",
                   "--startup-timeout-ms", "90000", "--check-interval-ms", "2000"]
    proc = subprocess.Popen(launch_args, cwd=str(ROOT), env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    # Wait until A is installed and running, then publish B while A is active.
    deadline = time.time() + 100
    while time.time() < deadline and active_build(root) != ids["A"]:
        if proc.poll() is not None:
            break
        time.sleep(0.25)
    # Give the real game a moment to start its frame loop before publishing B.
    time.sleep(8)
    state.add_release(ids["B"], "unstable", manifests["B"], archives["B"])
    try:
        rc = proc.wait(timeout=130)
    except subprocess.TimeoutExpired:
        proc.kill(); rc = 124
    ev = pux.read_events(root)
    launcher_session = ""
    for item in ev:
        if item.get("event") == "distribution.launcher.session.started":
            launcher_session = str((item.get("fields") or {}).get("launcher_session_id") or "")
    activated = [f for f in pux.event_fields(ev, "distribution.install.activated")]
    staged = [f for f in pux.event_fields(ev, "distribution.install.staged")]
    game_journal_paths = []
    game_events = []
    for version_dir in (root / "versions").glob("unstable-*"):
        logs = version_dir / "logs"
        if not logs.is_dir():
            continue
        for journal in logs.rglob("events.jsonl"):
            game_journal_paths.append(str(journal))
            for line in journal.read_text(encoding="utf-8", errors="ignore").splitlines():
                try:
                    record = json.loads(line)
                except ValueError:
                    continue
                if record.get("event", "").startswith("distribution."):
                    game_events.append({"journal": str(journal), "event": record.get("event"),
                                        "fields": record.get("fields") or {},
                                        "launcher_session_id": record.get("launcher_session_id", "")})
    ui_reports = [e for e in game_events if e["event"] == "distribution.ui.reported"]
    restart_requests = [e for e in game_events if e["event"] == "distribution.update.restart_requested"]
    proof = {
        "evidence_kind": "combined-local-signed-launcher-real-game-luau-ui",
        "launcher": str(launcher),
        "game_generation_dll": str(game_dll),
        "build_ids": ids,
        "install_root": str(root),
        "launcher_returncode": rc,
        "active_build": active_build(root),
        "launcher_session_id": launcher_session,
        "launcher_journal": str(root / "logs" / "distribution-events.jsonl"),
        "game_journals": game_journal_paths,
        "launcher_events": {"activated": activated, "staged": staged},
        "game_ui_reports": ui_reports[:12],
        "game_restart_requests": restart_requests[:4],
        "pass": bool(
            rc == 0 and active_build(root) == ids["B"]
            and any(a.get("active_build_id") == ids["B"] for a in activated)
            and any(s.get("candidate_build_id") == ids["B"] for s in staged)
            and any((r.get("fields") or {}).get("phase") in ("banner_shown", "settings_opened") for r in ui_reports)
            and any((r.get("fields") or {}).get("reason") == "safe_menu_auto" for r in restart_requests)
        ),
    }
    args.evidence_out.parent.mkdir(parents=True, exist_ok=True)
    args.evidence_out.write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: proof[k] for k in ("pass", "launcher_returncode", "active_build", "build_ids",
                                           "launcher_session_id", "game_journals")}, indent=2))
    try:
        server.shutdown(); server.server_close()
    except Exception:
        pass
    store.close()
    return 0 if proof["pass"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
