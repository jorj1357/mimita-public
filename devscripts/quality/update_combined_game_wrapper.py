"""Test wrapper: run the real game inside a launcher-managed version folder.

Used only by the local combined launcher -> game -> Luau proof. It overlays
the repository's runtime asset directories and pinned game DLL into the
version folder supplied by the launcher, then starts the real executable so
the launcher handshake/update-state contract and Luau updater UI run for real.
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path


def junction_or_copy(source: Path, target: Path) -> None:
    if target.exists() or target.is_symlink():
        if target.is_dir() and not target.is_symlink():
            shutil.rmtree(target, ignore_errors=True)
        else:
            target.unlink(missing_ok=True)
    if source.is_dir():
        subprocess.run(["cmd", "/c", "mklink", "/J", str(target), str(source)],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
        if not target.exists():
            shutil.copytree(source, target, dirs_exist_ok=True)
    else:
        shutil.copyfile(source, target)


def main() -> int:
    if len(sys.argv) < 4:
        return 2
    repo = Path(sys.argv[1]).resolve()
    real_exe = Path(sys.argv[2]).resolve()
    generation_dll = Path(sys.argv[3]).resolve()
    cwd = Path.cwd()
    game_dir = cwd / "build" / "game"
    game_dir.mkdir(parents=True, exist_ok=True)
    dll_target = game_dir / "game.dll"
    if dll_target.exists():
        dll_target.unlink(missing_ok=True)
    try:
        os.link(generation_dll, dll_target)
    except OSError:
        shutil.copyfile(generation_dll, dll_target)
    for directory in ("assets", "config", "shaders", "Characters"):
        junction_or_copy(repo / directory, cwd / directory)
    (cwd / "tools").mkdir(exist_ok=True)
    for name in ("glfw3.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll"):
        if (repo / name).is_file():
            shutil.copyfile(repo / name, cwd / name)
    if (repo / "tools" / "ffmpeg.exe").is_file():
        shutil.copyfile(repo / "tools" / "ffmpeg.exe", cwd / "tools" / "ffmpeg.exe")
    # The real game logs under logs/ in its working directory for this proof.
    timeout = float(os.environ.get("MIMITA_COMBINED_GAME_TIMEOUT", "70"))
    proc = subprocess.Popen([str(real_exe)], cwd=str(cwd), env=os.environ.copy())
    deadline = time.time() + timeout
    while time.time() < deadline:
        code = proc.poll()
        if code is not None:
            return code
        time.sleep(0.2)
    proc.terminate()
    try:
        proc.wait(timeout=5)
    except subprocess.TimeoutExpired:
        proc.kill()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
