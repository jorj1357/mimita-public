"""Build/cache the isolated RL physics core and verification worker.

Invoked only by the root dev-loop game-build worker after the pinned
RocketSim/Bullet archive is available. There is no compiler fallback.
"""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import subprocess
import time


DRIVER_VERSION = "rl-physics-isolated-v1"
CORE_FLAGS = ("-std=gnu++20", "-O2", "-pipe")
CLI_LINK_LIBS = ("-lws2_32", "-lwinmm", "-lpthread",
                 "-static-libgcc", "-static-libstdc++")


class RLPhysicsTargetError(RuntimeError):
    pass


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def _write_identity(path: Path, data: dict) -> None:
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(data, indent=2, sort_keys=True),
                         encoding="utf-8")
    os.replace(temporary, path)


def ensure_rl_physics_target(*, repo_root: Path, compiler: str, jobs: int,
                             run_build_tool, progress,
                             rocketsim: dict) -> dict:
    repo_root = repo_root.resolve()
    compiler = str(Path(compiler).resolve())
    core_header = repo_root / "src" / "rl_physics" / "rl_physics_core.h"
    core_source = repo_root / "src" / "rl_physics" / "rl_physics_core.cpp"
    cli_source = repo_root / "src" / "rl_physics" / "rl_physics_cli.cpp"
    for path in (core_header, core_source, cli_source):
        if not path.is_file():
            raise RLPhysicsTargetError(f"RL physics source missing: {path}")

    rocketsim_library = Path(rocketsim["library"]).resolve()
    if not rocketsim_library.is_file():
        raise RLPhysicsTargetError(
            f"RocketSim archive missing: {rocketsim_library}")
    rocketsim_root = Path(
        rocketsim.get("rocketsim_root")
        or os.environ.get("MIMITA_ROCKETSIM_ROOT", r"C:\mimita-reference\rocketsim")
    ).resolve()
    include_args = [
        f"-I{repo_root / 'src'}",
        f"-idirafter{rocketsim_root / 'src'}",
        f"-idirafter{rocketsim_root / 'libsrc' / 'bullet3-3.24'}",
    ]
    core_identity = {
        "driver_version": DRIVER_VERSION,
        "sources": {
            "header_sha256": _sha256(core_header),
            "source_sha256": _sha256(core_source),
        },
        "rocketsim_library_sha256": rocketsim["library_sha256"],
        "compiler": compiler,
        "flags": list(CORE_FLAGS),
    }
    core_key = hashlib.sha256(json.dumps(
        core_identity, sort_keys=True, separators=(",", ":")
    ).encode("utf-8")).hexdigest()
    core_dir = repo_root / "build" / "rl-physics" / "core" / core_key
    archive = core_dir / "librl_physics_core.a"
    core_meta_path = core_dir / "core.json"
    core_cache_hit = False
    try:
        cached = json.loads(core_meta_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        cached = {}

    if (archive.is_file()
            and cached.get("cache_key") == core_key
            and cached.get("archive_sha256") == _sha256(archive)):
        core_cache_hit = True
        core_build_seconds = 0.0
    else:
        core_build_seconds = 0.0
        started = time.monotonic()
        core_dir.mkdir(parents=True, exist_ok=True)
        object_path = core_dir / "rl_physics_core.o"
        temporary_archive = core_dir / "librl_physics_core.a.tmp"
        if temporary_archive.exists():
            temporary_archive.unlink()
        progress.log(
            f"[RL-PHYSICS] building isolated core cache_key={core_key[:16]} "
            f"source={core_source.relative_to(repo_root).as_posix()}")
        compile_result = run_build_tool(
            [compiler, *CORE_FLAGS, *include_args, "-c", str(core_source),
             "-o", str(object_path)],
            cwd=str(repo_root), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True, tracked_compile=True)
        if compile_result.returncode != 0 or not object_path.is_file():
            raise RLPhysicsTargetError(
                "isolated RL physics core compile failed:\n"
                f"{(compile_result.stdout or '')[-5000:]}")
        archiver = str((Path(compiler).parent / "ar.exe").resolve())
        archive_result = run_build_tool(
            [archiver, "rcs", str(temporary_archive), str(object_path)],
            cwd=str(repo_root), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True)
        if archive_result.returncode != 0 or not temporary_archive.is_file():
            raise RLPhysicsTargetError(
                "isolated RL physics core archive failed:\n"
                f"{(archive_result.stdout or '')[-3000:]}")
        os.replace(temporary_archive, archive)
        core_build_seconds = round(time.monotonic() - started, 3)
        _write_identity(core_meta_path, {
            "cache_key": core_key,
            "archive_sha256": _sha256(archive),
            "identity": core_identity,
            "build_seconds": core_build_seconds,
        })

    cli_identity = {
        "driver_version": DRIVER_VERSION,
        "cli_sha256": _sha256(cli_source),
        "core_key": core_key,
        "core_archive_sha256": _sha256(archive),
        "link_libs": list(CLI_LINK_LIBS),
        "compiler": compiler,
    }
    cli_key = hashlib.sha256(json.dumps(
        cli_identity, sort_keys=True, separators=(",", ":")
    ).encode("utf-8")).hexdigest()
    cli_dir = repo_root / "build" / "rl-physics" / "worker" / cli_key
    cli_path = cli_dir / "rl_physics_cli.exe"
    cli_meta_path = cli_dir / "worker.json"
    cli_cache_hit = False
    try:
        cached_cli = json.loads(cli_meta_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        cached_cli = {}
    if (cli_path.is_file()
            and cached_cli.get("cache_key") == cli_key
            and cached_cli.get("cli_sha256") == _sha256(cli_path)):
        cli_cache_hit = True
        cli_build_seconds = 0.0
    else:
        cli_dir.mkdir(parents=True, exist_ok=True)
        cli_object = cli_dir / "rl_physics_cli.o"
        temporary_cli = cli_dir / "rl_physics_cli.exe.tmp"
        if temporary_cli.exists():
            temporary_cli.unlink()
        started = time.monotonic()
        progress.log(
            f"[RL-PHYSICS] building verification worker cache_key={cli_key[:16]}")
        compile_result = run_build_tool(
            [compiler, *CORE_FLAGS, *include_args, "-c", str(cli_source),
             "-o", str(cli_object)],
            cwd=str(repo_root), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True, tracked_compile=True)
        if compile_result.returncode != 0 or not cli_object.is_file():
            raise RLPhysicsTargetError(
                "RL physics verification worker compile failed:\n"
                f"{(compile_result.stdout or '')[-5000:]}")
        link_result = run_build_tool(
            [compiler, str(cli_object), str(archive),
             str(rocketsim_library), *CLI_LINK_LIBS,
             "-o", str(temporary_cli)],
            cwd=str(repo_root), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True)
        if link_result.returncode != 0 or not temporary_cli.is_file():
            raise RLPhysicsTargetError(
                "RL physics verification worker link failed:\n"
                f"{(link_result.stdout or '')[-5000:]}")
        os.replace(temporary_cli, cli_path)
        cli_build_seconds = round(time.monotonic() - started, 3)
        _write_identity(cli_meta_path, {
            "cache_key": cli_key,
            "identity": cli_identity,
            "cli_sha256": _sha256(cli_path),
            "build_seconds": cli_build_seconds,
        })

    return {
        "core_cache_key": core_key,
        "core_cache_hit": core_cache_hit,
        "core_archive": str(archive.relative_to(repo_root)),
        "core_archive_sha256": _sha256(archive),
        "core_build_seconds": core_build_seconds,
        "worker_cache_key": cli_key,
        "worker_cache_hit": cli_cache_hit,
        "worker": str(cli_path.relative_to(repo_root)),
        "worker_sha256": _sha256(cli_path),
        "worker_build_seconds": cli_build_seconds,
    }

def ensure_rl_rocketgpu_target(*, repo_root: Path, compiler: str, jobs: int,
                               run_build_tool, progress,
                               rocketgpu: dict | None) -> dict:
    """Build/cache the game-side RocketGPU simulation archive.

    Only the root dev-loop calls this. The pinned RocketGPU CPU archive is
    reused from the dependency cache; this target contains only the MiMITA
    adapter/facade and links against that archive at game link time.
    """
    repo_root = repo_root.resolve()
    compiler = str(Path(compiler).resolve())
    public_header = repo_root / "src" / "rl_physics" / "rl_simulation.h"
    sources = [
        repo_root / "src" / "rl_physics" / "rl_simulation.cpp",
        repo_root / "src" / "rl_physics" /
        ("rl_rocketgpu_simulation.cpp" if rocketgpu is not None
         else "rl_rocketgpu_simulation_stub.cpp"),
    ]
    for path in [public_header, *sources]:
        if not path.is_file():
            raise RLPhysicsTargetError(f"RL RocketGPU source missing: {path}")
    include_args = [f"-I{repo_root / 'src'}", f"-I{repo_root / 'include'}"]
    defines: list[str] = []
    rocketgpu_root = None
    if rocketgpu is not None:
        rocketgpu_root = Path(
            rocketgpu.get("rocketgpu_root")
            or os.environ.get("MIMITA_ROCKETGPU_ROOT",
                              r"C:\mimita-reference\rocketgpu")
        ).resolve()
        include_args.append(f"-idirafter{rocketgpu_root / 'include'}")
        defines = [
            f'-DMIMITA_ROCKETGPU_REVISION="{rocketgpu.get("revision", "")}"',
            f'-DMIMITA_ROCKETGPU_CACHE_KEY="{rocketgpu.get("cache_key", "")}"',
            '-DMIMITA_ROCKETGPU_LIBRARY_SHA256="'
            f'{rocketgpu.get("library_sha256", "")}"',
        ]
    flags = ("-std=gnu++17", "-O2", "-pipe")
    identity = {
        "driver_version": "rl-rocketgpu-simulation-v1",
        "sources": {
            str(path.relative_to(repo_root)).replace("\\", "/"):
                _sha256(path) for path in [public_header, *sources]
        },
        "rocketgpu_library_sha256": (
            rocketgpu.get("library_sha256") if rocketgpu else None),
        "rocketgpu_cache_key": (
            rocketgpu.get("cache_key") if rocketgpu else None),
        "compiler": compiler,
        "flags": list(flags),
        "defines": defines,
    }
    cache_key = hashlib.sha256(json.dumps(
        identity, sort_keys=True, separators=(",", ":")
    ).encode("utf-8")).hexdigest()
    target_dir = repo_root / "build" / "rl-physics" / "rocketgpu" / cache_key
    archive = target_dir / "librl_rocketgpu_simulation.a"
    meta_path = target_dir / "target.json"
    cache_hit = False
    build_seconds = 0.0
    try:
        cached = json.loads(meta_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        cached = {}
    if (archive.is_file() and cached.get("cache_key") == cache_key
            and cached.get("archive_sha256") == _sha256(archive)):
        cache_hit = True
    else:
        target_dir.mkdir(parents=True, exist_ok=True)
        objects = []
        started = time.monotonic()
        for source in sources:
            object_path = target_dir / (
                hashlib.sha256(str(source.relative_to(repo_root)).encode())
                .hexdigest()[:24] + ".o")
            progress.log(
                f"[RL-ROCKETGPU] compiling {source.relative_to(repo_root)} "
                f"cache_key={cache_key[:16]}")
            result = run_build_tool(
                [compiler, *flags, *defines, *include_args, "-c", str(source),
                 "-o", str(object_path)],
                cwd=str(repo_root), stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True, tracked_compile=True)
            if result.returncode != 0 or not object_path.is_file():
                raise RLPhysicsTargetError(
                    "RL RocketGPU simulation compile failed:\n"
                    f"{(result.stdout or '')[-5000:]}")
            objects.append(object_path)
        archiver = str((Path(compiler).parent / "ar.exe").resolve())
        temporary = target_dir / "librl_rocketgpu_simulation.a.tmp"
        if temporary.exists():
            temporary.unlink()
        result = run_build_tool(
            [archiver, "rcs", str(temporary), *[str(p) for p in objects]],
            cwd=str(repo_root), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True)
        if result.returncode != 0 or not temporary.is_file():
            raise RLPhysicsTargetError(
                "RL RocketGPU simulation archive failed:\n"
                f"{(result.stdout or '')[-3000:]}")
        os.replace(temporary, archive)
        build_seconds = round(time.monotonic() - started, 3)
        _write_identity(meta_path, {
            "cache_key": cache_key,
            "archive_sha256": _sha256(archive),
            "identity": identity,
            "build_seconds": build_seconds,
        })
    return {
        "cache_key": cache_key,
        "cache_hit": cache_hit,
        "archive": str(archive.relative_to(repo_root)),
        "archive_sha256": _sha256(archive),
        "build_seconds": build_seconds,
    }
