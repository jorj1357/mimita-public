"""Local Windows launcher updater proof with mock game IPC.

Proves launcher mechanics only (signed manifests, channel selection, staging,
activation, handshake, J/K commands, rollback, offline launch, user-data copy).
It uses a Python mock game via MIMITA_UPDATER_TEST_GAME and is labeled local
mock, not MiMITA gameplay/runtime proof.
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
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEVSCRIPTS = ROOT / "devscripts"
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from release_inventory import sha256_file  # noqa: E402
from release_manifest import generate_test_keypair  # noqa: E402
from release_publish import LocalReleaseFeed, ReleaseStore, publish_build  # noqa: E402

spec = importlib.util.spec_from_file_location("package_release", DEVSCRIPTS / "package-release.py")
package_release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(package_release)


def make_fixture(source: Path, exe: Path, dll: Path) -> None:
    (source / "assets" / "music").mkdir(parents=True, exist_ok=True)
    (source / "config" / "accounts").mkdir(parents=True, exist_ok=True)
    for name in ("shaders", "Characters", "tools"):
        (source / name).mkdir(exist_ok=True)
    (source / "version.txt").write_text("2.0.8\n", encoding="utf-8")
    (source / "config" / "music.json").write_text(json.dumps({"track": "assets/music/song.mp3"}), encoding="utf-8")
    (source / "assets" / "music" / "song.mp3").write_bytes(b"ID3-build-A-music")
    (source / "assets" / "texture-a.png").write_bytes(b"PNG-build-A-texture")
    for name in ("glfw3.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll"):
        (source / name).write_bytes(b"MZ-runtime-" + name.encode())
    (source / "tools" / "ffmpeg.exe").write_bytes(b"MZ-ffmpeg")
    (source / "shaders" / "test.vert").write_text("void main() {}\n", encoding="utf-8")
    (source / "Characters" / "actor.json").write_text("{}", encoding="utf-8")
    shutil.copyfile(exe, source / "mimita.exe")
    shutil.copyfile(dll, source / "game.dll")


def package_build(source: Path, out_dir: Path, build_id: str, commit: str, notes: list[str]) -> tuple[Path, dict]:
    out_dir.mkdir(parents=True, exist_ok=True)
    archive = out_dir / "mimita-game.zip"
    manifest_path = out_dir / "release-manifest.json"
    result = package_release.package_release(
        source_root=source,
        executable=source / "mimita.exe",
        game_dll=source / "game.dll",
        channel="unstable",
        build_id=build_id,
        commit=commit,
        channel_sequence=1,
        publisher_login="local-mock",
        notes=notes,
        game_generation=1,
        game_revision="local-mock",
        build_utc="2026-12-20T10:12:57.782Z",
        output=archive,
        manifest_output=manifest_path,
        verify_git=False,
        verify_references=True,
    )
    return archive, json.loads(manifest_path.read_text(encoding="utf-8"))


def run_launcher(launcher: Path, root: Path, feed: Path | None, key_path: Path, env_extra: dict, timeout: int = 60, channel: str = "unstable") -> subprocess.CompletedProcess:
    args = [str(launcher), "--test-root", str(root), "--trusted-key", str(key_path),
            "--channel", channel, "--play", "--no-error-dialogs", "--startup-timeout-ms", "3000"]
    if feed is not None:
        args += ["--release-feed", str(feed)]
    env = os.environ.copy()
    env.update(env_extra)
    return subprocess.run(args, env=env, capture_output=True, text=True, timeout=timeout)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--launcher", required=True, type=Path)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--game-dll", required=True, type=Path)
    parser.add_argument("--work", type=Path, default=None)
    args = parser.parse_args()
    launcher = args.launcher.resolve()
    work = (args.work or Path(tempfile.mkdtemp(prefix="mimita-updater-proof-"))).resolve()
    if work.exists():
        shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    source = work / "source"
    make_fixture(source, args.exe.resolve(), args.game_dll.resolve())
    key_private, key_public = generate_test_keypair()
    key_path = work / "test-public.pem"
    key_path.write_bytes(key_public)
    private_path = work / "test-private.pem"
    private_path.write_bytes(key_private)
    trusted = {"local-test-key": key_public}
    store = ReleaseStore(work / "release-state.sqlite")
    feed = LocalReleaseFeed(work / "feed")
    proof = {"evidence_kind": "local-mock", "work": str(work), "steps": []}

    # Build A, B, C packages.
    commits = {"A": "a" * 40, "B": "b" * 40, "C": "c" * 40}
    build_ids = {k: f"unstable-{v}" for k, v in commits.items()}
    archive_a, manifest_a = package_build(source, work / "pkg-a", build_ids["A"], commits["A"], ["Build A music and texture"])
    (source / "assets" / "music" / "song.mp3").write_bytes(b"ID3-build-B-updated-music")
    (source / "assets" / "texture-b-added.png").write_bytes(b"PNG-build-B-added-texture")
    archive_b, manifest_b = package_build(source, work / "pkg-b", build_ids["B"], commits["B"], ["Updated music", "Added texture"])
    (source / "assets" / "music" / "song.mp3").write_bytes(b"ID3-build-C-music")
    archive_c, manifest_c = package_build(source, work / "pkg-c", build_ids["C"], commits["C"], ["Build C intentionally fails startup"])
    published = {}
    for label, archive, template in (("A", archive_a, manifest_a), ("B", archive_b, manifest_b), ("C", archive_c, manifest_c)):
        result = publish_build(store, feed, template, archive,
                               signing_key=key_private, key_id="local-test-key", trusted_keys=trusted,
                               owner_token=f"proof-{label}", evidence_path=str(work / f"evidence-{label}.json"),
                               now="2026-12-20T11:00:00.000Z")
        published[label] = result["manifest"]
    feed_paths = {label: feed.root / "published" / f"{build_ids[label]}.json" for label in ("A", "B", "C")}

    root = work / "install-root"
    mock_log = work / "mock-game.jsonl"
    mock_cmd = f'"{sys.executable}" "{ROOT / "devscripts" / "quality" / "updater_mock_game.py"}"'
    base_env = {"MIMITA_UPDATER_TEST_GAME": mock_cmd, "MIMITA_MOCK_LOG": str(mock_log), "MIMITA_MOCK_TIMEOUT": "20"}

    # 1. Clean install A.
    shutil.rmtree(root, ignore_errors=True)
    r = run_launcher(launcher, root, feed_paths["A"], key_path, {**base_env, "MIMITA_MOCK_EXIT_BUILD": build_ids["A"]})
    active = (root / "active-version.txt").read_text(encoding="utf-8").strip() if (root / "active-version.txt").is_file() else ""
    proof["steps"].append({"step": "install_A", "returncode": r.returncode, "active": active,
                           "pass": r.returncode == 0 and active == build_ids["A"]})
    if active != build_ids["A"]:
        proof["error"] = f"install A failed: rc={r.returncode} stderr={r.stderr[-500:]}"
        (work / "proof.json").write_text(json.dumps(proof, indent=2), encoding="utf-8")
        print(json.dumps(proof, indent=2)); return 1

    # User data in A.
    user_cfg = root / "versions" / build_ids["A"] / "config" / "profiles.json"
    user_cfg.write_text(json.dumps({"profile": "preserve-me", "build": "A"}), encoding="utf-8")
    user_save = root / "versions" / build_ids["A"] / "saves" / "slot1.json"
    user_save.parent.mkdir(parents=True, exist_ok=True)
    user_save.write_text(json.dumps({"coins": 98765, "build": "A"}), encoding="utf-8")

    # 2. A -> B: mock accepts J, launcher stages while running, mock exits, launcher activates B.
    # The relaunched B exits immediately after writing its startup handshake.
    r = run_launcher(launcher, root, feed_paths["B"], key_path,
                     {**base_env, "MIMITA_MOCK_EXIT_BUILD": build_ids["B"]})
    active = (root / "active-version.txt").read_text(encoding="utf-8").strip()
    b_dir = root / "versions" / build_ids["B"]
    b_info = json.loads((b_dir / "build-info.json").read_text(encoding="utf-8")) if (b_dir / "build-info.json").is_file() else {}
    b_mp3 = (b_dir / "assets" / "music" / "song.mp3").read_bytes() if (b_dir / "assets" / "music" / "song.mp3").is_file() else b""
    b_tex = (b_dir / "assets" / "texture-b-added.png").read_bytes() if (b_dir / "assets" / "texture-b-added.png").is_file() else b""
    preserved_cfg = json.loads((b_dir / "config" / "profiles.json").read_text(encoding="utf-8")) if (b_dir / "config" / "profiles.json").is_file() else {}
    preserved_save = json.loads((b_dir / "saves" / "slot1.json").read_text(encoding="utf-8")) if (b_dir / "saves" / "slot1.json").is_file() else {}
    proof["steps"].append({"step": "update_A_to_B", "returncode": r.returncode, "active": active,
                           "build_info": b_info, "mp3_updated": b_mp3 == b"ID3-build-B-updated-music",
                           "texture_added": b_tex == b"PNG-build-B-added-texture",
                           "user_config_preserved": preserved_cfg.get("profile") == "preserve-me",
                           "user_save_preserved": preserved_save.get("coins") == 98765,
                           "pass": r.returncode == 0 and active == build_ids["B"] and b_mp3 == b"ID3-build-B-updated-music" and b_tex == b"PNG-build-B-added-texture" and preserved_cfg.get("profile") == "preserve-me" and preserved_save.get("coins") == 98765})

    # 3. Failed C: B accepts update, exits, C fails handshake, launcher rolls back to B.
    r = run_launcher(launcher, root, feed_paths["C"], key_path,
                     {**base_env, "MIMITA_MOCK_FAIL_BUILD": build_ids["C"]})
    active = (root / "active-version.txt").read_text(encoding="utf-8").strip()
    b_save_after = json.loads((root / "versions" / build_ids["B"] / "saves" / "slot1.json").read_text(encoding="utf-8")) if (root / "versions" / build_ids["B"] / "saves" / "slot1.json").is_file() else {}
    quarantine = (root / "state" / "quarantine.txt").read_text(encoding="utf-8").strip() if (root / "state" / "quarantine.txt").is_file() else ""
    proof["steps"].append({"step": "failed_C_rollback_B", "returncode": r.returncode, "active": active,
                           "quarantine": quarantine, "user_save_preserved": b_save_after.get("coins") == 98765,
                           "pass": active == build_ids["B"] and quarantine == build_ids["C"] and b_save_after.get("coins") == 98765})

    # 4. Offline startup with no feed uses active B.
    r = run_launcher(launcher, root, None, key_path, {**base_env, "MIMITA_MOCK_EXIT_BUILD": build_ids["B"]})
    active = (root / "active-version.txt").read_text(encoding="utf-8").strip()
    proof["steps"].append({"step": "offline_startup", "returncode": r.returncode, "active": active,
                           "pass": r.returncode == 0 and active == build_ids["B"]})

    # 5. K dismisses B; a newer build C prompts and installs.
    kroot = work / "dismiss-root"
    r = run_launcher(launcher, kroot, feed_paths["A"], key_path,
                     {**base_env, "MIMITA_MOCK_EXIT_BUILD": build_ids["A"]})
    install_ok = r.returncode == 0 and (kroot / "active-version.txt").is_file()
    r = run_launcher(launcher, kroot, feed_paths["B"], key_path,
                     {**base_env, "MIMITA_MOCK_DISMISS_BUILD": build_ids["B"],
                      "MIMITA_MOCK_EXIT_AFTER_DISMISS": "1"})
    dismissed = json.loads((kroot / "state" / "dismissed.json").read_text(encoding="utf-8")) if (kroot / "state" / "dismissed.json").is_file() else {}
    active_after_dismiss = (kroot / "active-version.txt").read_text(encoding="utf-8").strip() if (kroot / "active-version.txt").is_file() else ""
    r2 = run_launcher(launcher, kroot, feed_paths["C"], key_path,
                      {**base_env, "MIMITA_MOCK_EXIT_BUILD": build_ids["C"]})
    active_after_newer = (kroot / "active-version.txt").read_text(encoding="utf-8").strip() if (kroot / "active-version.txt").is_file() else ""
    proof["steps"].append({"step": "K_dismiss_B_then_newer_C", "returncode": r2.returncode,
                           "dismissed": dismissed.get("build_id"), "active_after_dismiss": active_after_dismiss,
                           "active_after_newer": active_after_newer,
                           "pass": install_ok and dismissed.get("build_id") == build_ids["B"]
                                   and active_after_dismiss == build_ids["A"] and active_after_newer == build_ids["C"]
                                   and r2.returncode == 0})

    # 6. Security negatives: wrong channel, invalid signature, corrupt archive.
    neg_root = work / "negative-root-wrong-channel"
    r = run_launcher(launcher, neg_root, feed_paths["A"], key_path, base_env, channel="stable")
    false_source = not (neg_root / "active-version.txt").is_file()
    proof["steps"].append({"step": "reject_wrong_channel", "returncode": r.returncode, "no_active": false_source,
                           "pass": r.returncode != 0 and false_source})

    bad_feed = work / "feed-bad-signature"
    bad_feed.mkdir(parents=True, exist_ok=True)
    shutil.copytree(feed.root / "assets", bad_feed / "assets", dirs_exist_ok=True)
    tampered = json.loads(feed_paths["A"].read_text(encoding="utf-8"))
    tampered["manifest"]["notes"].append("tampered after signing")
    bad_published = bad_feed / "published"
    bad_published.mkdir(parents=True, exist_ok=True)
    (bad_published / f"{build_ids['A']}.json").write_text(json.dumps(tampered), encoding="utf-8")
    neg_root = work / "negative-root-bad-signature"
    r = run_launcher(launcher, neg_root, bad_published / f"{build_ids['A']}.json", key_path, base_env)
    proof["steps"].append({"step": "reject_invalid_signature", "returncode": r.returncode,
                           "no_active": not (neg_root / "active-version.txt").is_file(),
                           "pass": r.returncode != 0 and not (neg_root / "active-version.txt").is_file()})

    corrupt_feed = work / "feed-corrupt-archive"
    corrupt_feed.mkdir(parents=True, exist_ok=True)
    shutil.copytree(feed.root / "assets", corrupt_feed / "assets", dirs_exist_ok=True)
    (corrupt_feed / "published").mkdir(parents=True, exist_ok=True)
    shutil.copyfile(feed_paths["A"], corrupt_feed / "published" / f"{build_ids['A']}.json")
    cpath = corrupt_feed / "assets" / build_ids["A"] / "mimita-game.zip"
    cpath.write_bytes(cpath.read_bytes() + b"corrupt")
    neg_root = work / "negative-root-corrupt-archive"
    r = run_launcher(launcher, neg_root, corrupt_feed / "published" / f"{build_ids['A']}.json", key_path, base_env)
    proof["steps"].append({"step": "reject_corrupt_archive", "returncode": r.returncode,
                           "no_active": not (neg_root / "active-version.txt").is_file(),
                           "pass": r.returncode != 0 and not (neg_root / "active-version.txt").is_file()})

    proof["all_passed"] = all(step["pass"] for step in proof["steps"])
    proof["hashes"] = {label: {"build_id": build_ids[label], "manifest_sha256": hashlib.sha256((feed.root / "published" / f"{build_ids[label]}.json").read_bytes()).hexdigest()} for label in ("A", "B", "C")}
    proof["mock_log"] = str(mock_log)
    (work / "proof.json").write_text(json.dumps(proof, indent=2), encoding="utf-8")
    print(json.dumps(proof, indent=2))
    store.close()
    return 0 if proof["all_passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
