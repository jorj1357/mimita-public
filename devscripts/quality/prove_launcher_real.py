"""Real installed Windows launcher/game proof for Stage 1.

Packages real mimita.exe + game.dll with the repository runtime assets into
local signed releases A, B, and failing C, then drives the built launcher and
the real game window via keyboard/window messages.

Evidence is local-feed/test-key proof, not production publication proof.
"""

from __future__ import annotations

import argparse
import ctypes
import ctypes.wintypes as wt
import hashlib
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from PIL import Image, ImageGrab

ROOT = Path(__file__).resolve().parents[2]
DEVSCRIPTS = ROOT / "devscripts"
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from release_manifest import generate_test_keypair  # noqa: E402
from release_publish import LocalReleaseFeed, ReleaseStore, publish_build  # noqa: E402

spec = importlib.util.spec_from_file_location("package_release", DEVSCRIPTS / "package-release.py")
package_release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(package_release)

user32 = ctypes.windll.user32
kernel32 = ctypes.windll.kernel32
WM_CLOSE = 0x0010
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101
VK_J = 0x4A
VK_K = 0x4B
PROCESS_QUERY_LIMITED_INFORMATION = 0x1000


def hardlink_tree(src: Path, dst: Path) -> None:
    def copy_file(s: str, d: str) -> str:
        os.link(s, d)
        return d
    shutil.copytree(src, dst, copy_function=copy_file, dirs_exist_ok=True)


def prepare_source(repo: Path, target: Path, exe: Path, dll: Path) -> None:
    hardlink_tree(repo / "assets", target / "assets")
    hardlink_tree(repo / "config", target / "config")
    hardlink_tree(repo / "shaders", target / "shaders")
    hardlink_tree(repo / "Characters", target / "Characters")
    (target / "tools").mkdir(parents=True, exist_ok=True)
    os.link(repo / "tools" / "ffmpeg.exe", target / "tools" / "ffmpeg.exe")
    for name in ("glfw3.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll", "version.txt"):
        os.link(repo / name, target / name)
    # Local working-tree copies can contain zero-byte placeholder assets omitted
    # from tracked source; unlink only the hardlinked proof copy, never the repo.
    for directory in ("assets", "config", "shaders", "Characters"):
        for path in (target / directory).rglob("*"):
            if path.is_file() and path.stat().st_size == 0:
                path.unlink()
    shutil.copyfile(exe, target / "mimita.exe")
    shutil.copyfile(dll, target / "game.dll")


def make_proof_texture(path: Path) -> None:
    # Distinctive pattern so a window screenshot can prove the actual texture drew.
    img = Image.new("RGB", (128, 128), (255, 0, 255))
    for y in range(128):
        for x in range(128):
            if ((x // 16) + (y // 16)) % 2 == 0:
                img.putpixel((x, y), (0, 255, 255))
    path.parent.mkdir(parents=True, exist_ok=True)
    img.save(path, format="PNG")


def package(source: Path, out_dir: Path, build_id: str, commit: str, notes: list[str]) -> tuple[Path, dict]:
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
        publisher_login="local-real-proof",
        notes=notes,
        game_generation=1,
        game_revision="real-proof",
        build_utc="2026-12-21T00:00:00.000Z",
        output=archive,
        manifest_output=manifest_path,
        verify_git=False,
        verify_references=False,
    )
    return archive, json.loads(manifest_path.read_text(encoding="utf-8"))


class Win:
    @staticmethod
    def _image_path(pid: int) -> str:
        h = kernel32.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
        if not h:
            return ""
        try:
            buf = ctypes.create_unicode_buffer(4096)
            size = wt.DWORD(4096)
            if not kernel32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(size)):
                return ""
            return buf.value
        finally:
            kernel32.CloseHandle(h)

    @classmethod
    def find_game_hwnd(cls, root: Path) -> int:
        root_norm = str(root).lower()
        found = []
        user32.GetClassNameW = user32.GetClassNameW
        @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
        def callback(hwnd, _lparam):
            if not user32.IsWindowVisible(hwnd):
                return True
            pid = wt.DWORD(0)
            user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
            if pid.value:
                image = cls._image_path(pid.value).lower()
                if image.startswith(root_norm) and "\\versions\\" in image and image.endswith("\\mimita.exe"):
                    cls_buf = ctypes.create_unicode_buffer(128)
                    user32.GetClassNameW(hwnd, cls_buf, 128)
                    title_buf = ctypes.create_unicode_buffer(256)
                    user32.GetWindowTextW(hwnd, title_buf, 256)
                    left, top, right, bottom = cls.rect(hwnd)
                    area = max(0, right - left) * max(0, bottom - top)
                    found.append((0 if cls_buf.value.upper().startswith("GLFW") else 1, -area, hwnd))
            return True
        user32.EnumWindows(callback, 0)
        found.sort()
        return found[0][2] if found else 0

    @staticmethod
    def rect(hwnd: int) -> tuple[int, int, int, int]:
        rc = wt.RECT()
        user32.GetWindowRect(hwnd, ctypes.byref(rc))
        return rc.left, rc.top, rc.right, rc.bottom

    @staticmethod
    def key(hwnd: int, vk: int) -> None:
        scan = user32.MapVirtualKeyW(vk, 0)
        lparam_down = 1 | (scan << 16)
        lparam_up = 1 | (scan << 16) | (1 << 30) | (1 << 31)
        user32.SetForegroundWindow(hwnd)
        time.sleep(0.1)
        # WM_KEYDOWN is the GLFW/Win32 key callback path.
        user32.PostMessageW(hwnd, WM_KEYDOWN, vk, lparam_down)
        time.sleep(0.08)
        user32.PostMessageW(hwnd, WM_KEYUP, vk, lparam_up)
        time.sleep(0.08)
        # Also inject through the desktop input queue for GLFW polling paths.
        KEYEVENTF_KEYUP = 0x0002
        user32.keybd_event(vk, scan, 0, 0)
        time.sleep(0.08)
        user32.keybd_event(vk, scan, KEYEVENTF_KEYUP, 0)

    @staticmethod
    def close(hwnd: int) -> None:
        user32.PostMessageW(hwnd, WM_CLOSE, 0, 0)

    @staticmethod
    def screenshot(hwnd: int, path: Path) -> None:
        left, top, right, bottom = Win.rect(hwnd)
        img = ImageGrab.grab(bbox=(left, top, right, bottom))
        img.save(path, format="PNG")


def read_json(path: Path, default=None):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except Exception:
        return default


def wait_for(predicate, timeout: float, interval: float = 0.2):
    deadline = time.time() + timeout
    while time.time() < deadline:
        value = predicate()
        if value:
            return value
        time.sleep(interval)
    return None


def active_build(root: Path) -> str:
    try:
        return (root / "active-version.txt").read_text(encoding="utf-8").strip()
    except Exception:
        return ""


def cleanup_root_processes(root: Path) -> None:
    """Kill only proof-owned processes launched from this isolated install root."""
    ps = (
        "Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -like "
        + "'" + str(root).replace("'", "''") + "*' } | ForEach-Object { "
        "Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }"
    )
    subprocess.run(["powershell", "-NoProfile", "-Command", ps], capture_output=True, text=True)


def launch_launcher(launcher: Path, root: Path, feed: Path | None, key_path: Path, env_extra: dict | None = None):
    args = [str(launcher), "--test-root", str(root), "--trusted-key", str(key_path),
            "--channel", "unstable", "--play", "--no-error-dialogs", "--startup-timeout-ms", "120000"]
    if feed is not None:
        args += ["--release-feed", str(feed)]
    env = os.environ.copy()
    env.pop("MIMITA_UPDATER_TEST_GAME", None)
    if env_extra:
        env.update(env_extra)
    try:
        (root / "state" / "startup-ready.json").unlink()
    except FileNotFoundError:
        pass
    return subprocess.Popen(args, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)


def wait_ready(root: Path, build_id: str, timeout: float = 150.0) -> bool:
    deadline = time.time() + timeout
    last = None
    while time.time() < deadline:
        doc = read_json(root / "state" / "startup-ready.json", {})
        if doc != last:
            print(f"[proof] startup-ready seen: {doc} want={build_id}", flush=True)
            last = doc
        if isinstance(doc, dict) and doc.get("build_id") == build_id:
            return True
        time.sleep(0.2)
    return False


def wait_launcher(proc: subprocess.Popen, timeout: float = 240.0) -> int:
    try:
        return proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        proc.kill()
        return -9


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--launcher", required=True, type=Path)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--game-dll", required=True, type=Path)
    parser.add_argument("--work", type=Path, default=None)
    args = parser.parse_args()
    launcher = args.launcher.resolve()
    work = (args.work or Path(tempfile.mkdtemp(prefix="mimita-real-updater-"))).resolve()
    if work.exists():
        shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    source = work / "source"
    prepare_source(ROOT, source, args.exe.resolve(), args.game_dll.resolve())
    key_private, key_public = generate_test_keypair()
    key_path = work / "test-public.pem"
    key_path.write_bytes(key_public)
    trusted = {"local-test-key": key_public}
    store = ReleaseStore(work / "release-state.sqlite")
    feed = LocalReleaseFeed(work / "feed")
    proof = {"evidence_kind": "local-feed-test-key-real-windows", "work": str(work), "steps": []}

    commits = {"A": "a" * 40, "B": "b" * 40, "C": "c" * 40}
    build_ids = {k: f"unstable-{v}" for k, v in commits.items()}
    # Build A.
    (source / "assets" / "unused-proof-old.txt").write_text("old asset removed in B\n", encoding="utf-8")
    archive_a, manifest_a = package(source, work / "pkg-a", build_ids["A"], commits["A"], ["Build A base"])
    # Build B: changed main-menu MP3, added/used texture, removed unused asset.
    menu_mp3 = source / "assets" / "music" / "mainmenu" / "jorj1357-mimita-theme-v1.mp3"
    alt_mp3 = source / "assets" / "fister" / "sounds" / "crack.mp3"
    if menu_mp3.exists() and alt_mp3.exists():
        menu_mp3.unlink()
        shutil.copyfile(alt_mp3, menu_mp3)
    new_tex_rel = "assets/uitextures/update-proof-texture.png"
    make_proof_texture(source / new_tex_rel)
    menu_cfg = source / "config" / "gui" / "main-menu.json"
    cfg = json.loads(menu_cfg.read_text(encoding="utf-8"))
    cfg.setdefault("elements", {}).setdefault("coverImage", {})["backgroundImage"] = new_tex_rel
    menu_cfg.unlink()
    menu_cfg.write_text(json.dumps(cfg, indent=2), encoding="utf-8")
    (source / "assets" / "unused-proof-old.txt").unlink()
    archive_b, manifest_b = package(source, work / "pkg-b", build_ids["B"], commits["B"], ["Updated menu music", "Added textured cover", "Removed old asset"])
    # Build C: real executable but invalid game.dll, so verified C fails startup.
    (source / "game.dll").unlink()
    (source / "game.dll").write_bytes(b"not-a-valid-game-dll")
    archive_c, manifest_c = package(source, work / "pkg-c", build_ids["C"], commits["C"], ["Build C intentionally fails startup"])
    published = {}
    for label, archive, template in (("A", archive_a, manifest_a), ("B", archive_b, manifest_b), ("C", archive_c, manifest_c)):
        published[label] = publish_build(
            store, feed, template, archive, signing_key=key_private, key_id="local-test-key",
            trusted_keys=trusted, owner_token=f"proof-{label}",
            evidence_path=str(work / f"evidence-{label}.json"),
            now="2026-12-21T00:00:00.000Z")["manifest"]
    feeds = {label: feed.root / "published" / f"{build_ids[label]}.json" for label in ("A", "B", "C")}
    root = work / "install-root"
    import atexit
    atexit.register(cleanup_root_processes, root)
    cleanup_root_processes(root)

    # 1. Clean install A.
    proc = launch_launcher(launcher, root, feeds["A"], key_path)
    ok = wait_ready(root, build_ids["A"])
    hwnd = wait_for(lambda: Win.find_game_hwnd(root), 10.0)
    if ok and hwnd:
        Win.close(hwnd)
    rc = wait_launcher(proc)
    proof["steps"].append({"step": "install_A_real_game", "ready": ok, "window": bool(hwnd), "returncode": rc,
                           "active": active_build(root), "pass": ok and bool(hwnd) and active_build(root) == build_ids["A"]})
    if not proof["steps"][-1]["pass"]:
        (work / "proof.json").write_text(json.dumps(proof, indent=2), encoding="utf-8")
        print(json.dumps(proof, indent=2)); return 1

    # User data in A.
    (root / "versions" / build_ids["A"] / "config" / "profiles.json").write_text(json.dumps({"profile": "real-preserve"}), encoding="utf-8")
    (root / "versions" / build_ids["A"] / "saves").mkdir(exist_ok=True)
    (root / "versions" / build_ids["A"] / "saves" / "proof-save.json").write_text(json.dumps({"coins": 424242}), encoding="utf-8")

    # 2. A -> B through J prompt and safe restart.
    proc = launch_launcher(launcher, root, feeds["B"], key_path)
    ready_a = wait_ready(root, build_ids["A"])
    avail_b = wait_for(lambda: read_json(root / "state" / "update-state.json", {}).get("state") == "available"
                       and read_json(root / "state" / "update-state.json", {}).get("build_id") == build_ids["B"], 15.0)
    hwnd_a = wait_for(lambda: Win.find_game_hwnd(root), 5.0)
    if avail_b and hwnd_a:
        Win.key(hwnd_a, VK_J)
    staged_b = wait_for(lambda: read_json(root / "state" / "update-state.json", {}).get("state") == "staged"
                        and read_json(root / "state" / "update-state.json", {}).get("build_id") == build_ids["B"], 180.0)
    ready_b = wait_ready(root, build_ids["B"], 150.0)
    hwnd_b = wait_for(lambda: Win.find_game_hwnd(root), 60.0)
    shot = work / "main-menu-B.png"
    if hwnd_b:
        time.sleep(1.5)
        Win.screenshot(hwnd_b, shot)
        Win.close(hwnd_b)
    rc = wait_launcher(proc)
    bdir = root / "versions" / build_ids["B"]
    b_info = read_json(bdir / "build-info.json", {})
    mp3_ok = menu_mp3.exists() and (bdir / "assets" / "music" / "mainmenu" / "jorj1357-mimita-theme-v1.mp3").is_file() \
        and hashlib.sha256((bdir / "assets" / "music" / "mainmenu" / "jorj1357-mimita-theme-v1.mp3").read_bytes()).hexdigest() == hashlib.sha256(menu_mp3.read_bytes()).hexdigest()
    tex_ok = (bdir / new_tex_rel).is_file()
    shot_ok = False
    if shot.is_file():
        img = Image.open(shot).convert("RGB")
        pixels = list(img.getdata())
        magenta = sum(1 for r, g, b in pixels if r > 200 and g < 80 and b > 200)
        cyan = sum(1 for r, g, b in pixels if r < 80 and g > 200 and b > 200)
        shot_ok = magenta > 500 and cyan > 500
    user_ok = read_json(bdir / "config" / "profiles.json", {}).get("profile") == "real-preserve" and \
        read_json(bdir / "saves" / "proof-save.json", {}).get("coins") == 424242
    journals = list((bdir / "logs").rglob("events.jsonl")) if (bdir / "logs").is_dir() else []
    journal_text = "\n".join(p.read_text(encoding="utf-8", errors="ignore") for p in journals)
    music_event = "music.track.started" in journal_text and "jorj1357-mimita-theme-v1.mp3" in journal_text
    ready_event = "distribution.startup.ready" in journal_text
    proof["steps"].append({"step": "update_A_to_B_J_restart", "ready_a": ready_a, "available_b": bool(avail_b),
                           "staged_b": bool(staged_b), "ready_b": ready_b, "returncode": rc,
                           "active": active_build(root), "build_info": b_info, "mp3_hash_ok": mp3_ok,
                           "texture_file_ok": tex_ok, "texture_screenshot_ok": shot_ok,
                           "user_data_preserved": user_ok, "music_load_event": music_event,
                           "startup_ready_event": ready_event, "journal_paths": [str(p) for p in journals],
                           "screenshot": str(shot),
                           "pass": False})
    proof["steps"][-1]["pass"] = bool(ready_a and avail_b and staged_b and ready_b and active_build(root) == build_ids["B"]
                                      and mp3_ok and tex_ok and user_ok and shot_ok and music_event and ready_event)
    if not proof["steps"][-1]["pass"]:
        (work / "proof.json").write_text(json.dumps(proof, indent=2), encoding="utf-8")
        print(json.dumps(proof, indent=2)); return 1

    # 3. Failed C: B -> C via J, C cannot start, launcher rolls back to B.
    proc = launch_launcher(launcher, root, feeds["C"], key_path)
    ready_b = wait_ready(root, build_ids["B"])
    avail_c = wait_for(lambda: read_json(root / "state" / "update-state.json", {}).get("state") == "available"
                       and read_json(root / "state" / "update-state.json", {}).get("build_id") == build_ids["C"], 15.0)
    hwnd_b = wait_for(lambda: Win.find_game_hwnd(root), 5.0)
    if avail_c and hwnd_b:
        Win.key(hwnd_b, VK_J)
    staged_c = wait_for(lambda: read_json(root / "state" / "update-state.json", {}).get("state") == "staged"
                        and read_json(root / "state" / "update-state.json", {}).get("build_id") == build_ids["C"], 180.0)
    rolled = wait_for(lambda: (root / "state" / "quarantine.txt").is_file()
                      and (root / "state" / "quarantine.txt").read_text(encoding="utf-8").strip() == build_ids["C"], 180.0)
    ready_b2 = wait_ready(root, build_ids["B"], 150.0)
    hwnd_b2 = wait_for(lambda: Win.find_game_hwnd(root), 60.0)
    if hwnd_b2:
        Win.close(hwnd_b2)
    rc = wait_launcher(proc)
    save_ok = read_json(root / "versions" / build_ids["B"] / "saves" / "proof-save.json", {}).get("coins") == 424242
    proof["steps"].append({"step": "failed_C_auto_rollback_B", "ready_b": ready_b, "available_c": bool(avail_c),
                           "staged_c": bool(staged_c), "quarantined": bool(rolled), "ready_b_after": ready_b2,
                           "returncode": rc, "active": active_build(root), "save_preserved": save_ok,
                           "pass": bool(ready_b and avail_c and staged_c and rolled and ready_b2 and active_build(root) == build_ids["B"] and save_ok)})

    # 4. Offline startup uses B.
    proc = launch_launcher(launcher, root, None, key_path)
    ready_off = wait_ready(root, build_ids["B"], 150.0)
    hwnd_off = wait_for(lambda: Win.find_game_hwnd(root), 60.0)
    if hwnd_off:
        Win.close(hwnd_off)
    rc = wait_launcher(proc)
    proof["steps"].append({"step": "offline_start_B", "ready": ready_off, "returncode": rc,
                           "active": active_build(root),
                           "pass": bool(ready_off and active_build(root) == build_ids["B"])})

    # 5. Directly launching the installed mimita.exe hands off to the installed
    # launcher and starts the active build without a loop.
    launcher_dir = root / "launcher"
    launcher_dir.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(launcher, launcher_dir / "MimitaLauncher.exe")
    (launcher_dir / "install-config.json").write_text(
        json.dumps({"install_dir": str(root)}), encoding="utf-8")
    direct_to_exe = root / "versions" / build_ids["B"] / "mimita.exe"
    env_direct = os.environ.copy()
    for key in ("MIMITA_UPDATER_TEST_GAME", "MIMITA_LAUNCHER_HANDOFF"):
        env_direct.pop(key, None)
    env_direct["MIMITA_INSTALL_ROOT"] = str(root)
    try:
        (root / "state" / "startup-ready.json").unlink()
    except FileNotFoundError:
        pass
    direct = subprocess.run([str(direct_to_exe)], env=env_direct, capture_output=True, text=True, timeout=30)
    ready_direct = wait_ready(root, build_ids["B"], 150.0)
    hwnd_direct = wait_for(lambda: Win.find_game_hwnd(root), 60.0)
    if hwnd_direct:
        time.sleep(0.5)
        Win.close(hwnd_direct)
    gone = wait_for(lambda: not Win.find_game_hwnd(root), 30.0)
    time.sleep(1.0)
    proof["steps"].append({"step": "direct_launch_handoff_B", "returncode": direct.returncode,
                           "ready": ready_direct, "window": bool(hwnd_direct), "window_closed": bool(gone),
                           "active": active_build(root),
                           "pass": bool(direct.returncode == 0 and ready_direct and hwnd_direct and gone
                                        and active_build(root) == build_ids["B"])})

    proof["all_passed"] = all(s["pass"] for s in proof["steps"])
    (work / "proof.json").write_text(json.dumps(proof, indent=2), encoding="utf-8")
    print(json.dumps(proof, indent=2))
    store.close()
    return 0 if proof["all_passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
