"""Build/cache the pinned RocketSim + Bullet static dependency.

This module has no command-line entry point. It is imported only by the root
dev-loop game-build worker, which supplies the approved compiler runner.
"""

from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time
from typing import Callable


PINNED_REVISION = "c2baacb8f4b441dd8505e63c2aeb5a1679b60b02"
DRIVER_VERSION = "rocketsim-static-cache-v1"
BUILD_FLAGS = ("-std=gnu++20", "-O2", "-pipe")
DEFAULT_SOURCE_ROOT = Path(r"C:\mimita-reference\rocketsim")


class RocketSimDependencyError(RuntimeError):
    pass


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def _tool_version(tool: str, run_tool: Callable) -> str:
    result = run_tool([tool, "--version"], stdout=subprocess.PIPE,
                      stderr=subprocess.STDOUT, text=True)
    if result.returncode != 0:
        raise RocketSimDependencyError(
            f"could not identify build tool {tool}: {(result.stdout or '')[-800:]}")
    return (result.stdout or "").splitlines()[0][:240]


def _hidden_subprocess_kwargs() -> dict:
    if os.name != "nt":
        return {}
    startupinfo = subprocess.STARTUPINFO()
    startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startupinfo.wShowWindow = 0
    return {
        "creationflags": getattr(subprocess, "CREATE_NO_WINDOW", 0),
        "startupinfo": startupinfo,
        "close_fds": True,
    }


def _source_identity(source_root: Path,
                     cache_path: Path | None = None
                     ) -> tuple[str, str, list[Path], bool]:
    from dependency_cache import source_tree_identity

    git = subprocess.run(
        ["git", "-C", str(source_root), "rev-parse", "HEAD"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        check=False, **_hidden_subprocess_kwargs())
    if git.returncode != 0:
        raise RocketSimDependencyError(
            f"RocketSim source is not a Git checkout: {(git.stdout or '')[-800:]}")
    revision = git.stdout.strip()
    if revision != PINNED_REVISION:
        raise RocketSimDependencyError(
            f"RocketSim revision mismatch: expected {PINNED_REVISION}, found {revision}")
    status = subprocess.run(
        ["git", "-C", str(source_root), "status", "--porcelain", "--",
         "src", "libsrc", "CMakeLists.txt", "LICENSE"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        check=False, **_hidden_subprocess_kwargs())
    if status.returncode != 0 or status.stdout.strip():
        raise RocketSimDependencyError(
            "pinned RocketSim source files are dirty; refusing to build an "
            f"unidentified library: {(status.stdout or '')[-1000:]}")

    bullet = source_root / "libsrc" / "bullet3-3.24"
    license_files = [source_root / "CMakeLists.txt", source_root / "LICENSE",
                     bullet / "LICENSE.txt", bullet / "VERSION"]
    for path in license_files:
        if not path.is_file():
            raise RocketSimDependencyError(f"required pinned dependency file missing: {path}")
    sources = sorted(
        [*source_root.joinpath("src").rglob("*.cpp"),
         *bullet.rglob("*.cpp")],
        key=lambda path: path.as_posix().lower())
    if not sources:
        raise RocketSimDependencyError("pinned RocketSim/Bullet source list is empty")

    hashed_files = sorted(
        {*sources,
         *[path for suffix in ("*.h", "*.hpp", "*.inl")
           for path in source_root.joinpath("src").rglob(suffix)],
         *[path for suffix in ("*.h", "*.hpp", "*.inl")
           for path in bullet.rglob(suffix)],
         *license_files},
        key=lambda path: path.as_posix().lower())
    source_hash, cache_hit = source_tree_identity(
        hashed_files, source_root, cache_path, revision)
    return revision, source_hash, sources, cache_hit


def _cached_tool_version(tool: str, run_tool: Callable,
                         cache_path: Path | None) -> str:
    from dependency_cache import tool_probe

    def probe() -> str:
        return _tool_version(tool, run_tool)

    value, _ = tool_probe(cache_path, tool, "version", probe)
    return value


def _cached_compiler_target(compiler: str, run_tool: Callable,
                            cache_path: Path | None) -> str:
    from dependency_cache import tool_probe

    def probe() -> str:
        result = run_tool(
            [compiler, "-dumpmachine"], stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True)
        if result.returncode != 0:
            raise RocketSimDependencyError(
                "could not identify MinGW target: "
                f"{(result.stdout or '')[-800:]}")
        return (result.stdout or "").strip()

    target, _ = tool_probe(cache_path, compiler, "dumpmachine", probe)
    return target


def ensure_rocketsim_library(*, repo_root: Path, compiler: str, jobs: int,
                              run_build_tool: Callable, progress) -> dict:
    """Return a verified cached archive, compiling it through the caller.

    The root dev-loop worker provides `run_build_tool`; there is intentionally
    no subprocess/CLI fallback that could bypass build approval.
    """
    configured_root = os.environ.get("MIMITA_ROCKETSIM_ROOT", "").strip()
    source_root = (Path(configured_root).expanduser() if configured_root
                   else DEFAULT_SOURCE_ROOT)
    source_root = source_root.resolve()
    if not source_root.is_dir():
        raise RocketSimDependencyError(
            f"pinned RocketSim checkout not found: {source_root}; set "
            "MIMITA_ROCKETSIM_ROOT to the existing pinned checkout")

    dependency_root = repo_root / "build" / "dependencies" / "rocketsim"
    probe_cache_path = repo_root / "build" / "dependencies" / "tool-probes.json"
    revision, source_hash, sources, source_identity_cache_hit = (
        _source_identity(source_root,
                         dependency_root / "source-identity-cache.json"))
    compiler = str(Path(compiler).resolve())
    archiver = str((Path(compiler).parent / "ar.exe").resolve())
    if not Path(archiver).is_file():
        raise RocketSimDependencyError(f"MinGW archiver missing: {archiver}")
    compiler_version = _cached_tool_version(
        compiler, run_build_tool, probe_cache_path)
    archiver_version = _cached_tool_version(
        archiver, run_build_tool, probe_cache_path)
    target = _cached_compiler_target(
        compiler, run_build_tool, probe_cache_path)
    if "mingw" not in target.lower():
        raise RocketSimDependencyError(
            f"configured compiler is not a MinGW target compiler: {target!r}")
    if "x86_64" not in target.lower():
        raise RocketSimDependencyError(
            f"RocketSim integration requires x86_64 MinGW, found {target!r}")

    identity = {
        "dependency": "RocketSim",
        "rocketsim_revision": revision,
        "source_tree_sha256": source_hash,
        "bullet_version": "3.24",
        "compiler": compiler,
        "compiler_version": compiler_version,
        "archiver": archiver,
        "archiver_version": archiver_version,
        "target": target,
        "flags": list(BUILD_FLAGS),
        "driver_version": DRIVER_VERSION,
    }
    identity_bytes = json.dumps(identity, sort_keys=True,
                                separators=(",", ":")).encode("utf-8")
    cache_key = hashlib.sha256(identity_bytes).hexdigest()
    cache_dir = dependency_root / cache_key
    archive = cache_dir / "libRocketSim.a"
    metadata_path = cache_dir / "dependency.json"
    include_dir = dependency_root / "include"
    identity_header = include_dir / "rocketsim-build-identity.h"

    try:
        cached = json.loads(metadata_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        cached = {}
    if (archive.is_file() and cached.get("cache_key") == cache_key and
            cached.get("library_sha256") == _sha256(archive)):
        cache_hit = True
        build_seconds = 0.0
    else:
        cache_hit = False
        cache_dir.mkdir(parents=True, exist_ok=True)
        object_dir = cache_dir / "objects"
        object_dir.mkdir(parents=True, exist_ok=True)
        compile_started = time.monotonic()
        progress.log(
            f"[ROCKETSIM] building pinned static library revision={revision[:12]} "
            f"sources={len(sources)} cache_key={cache_key[:16]} "
            f"flags={' '.join(BUILD_FLAGS)}")
        include_flags = [f"-I{source_root / 'src'}",
                         f"-I{source_root / 'libsrc' / 'bullet3-3.24'}"]

        def compile_one(source: Path) -> tuple[Path, str]:
            relative = source.relative_to(source_root).as_posix()
            object_name = hashlib.sha256(relative.encode("utf-8")).hexdigest()[:24] + ".o"
            object_path = object_dir / object_name
            command = [compiler, *BUILD_FLAGS, *include_flags,
                       "-c", str(source), "-o", str(object_path)]
            result = run_build_tool(
                command, cwd=str(source_root), stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True, tracked_compile=True)
            if result.returncode != 0:
                raise RocketSimDependencyError(
                    f"RocketSim/Bullet compile failed at {relative}:\n"
                    f"{(result.stdout or '')[-5000:]}")
            return object_path, relative

        object_paths: list[Path] = []
        failures: list[str] = []
        worker_count = max(1, min(int(jobs), 4))
        with ThreadPoolExecutor(max_workers=worker_count) as pool:
            futures = [pool.submit(compile_one, source) for source in sources]
            for future in as_completed(futures):
                try:
                    object_path, relative = future.result()
                    object_paths.append(object_path)
                    if len(object_paths) == len(sources) or len(object_paths) % 10 == 0:
                        progress.log(
                            f"[ROCKETSIM] compiled {len(object_paths)}/{len(sources)} "
                            f"(last={relative})")
                except Exception as error:  # preserve the first TU/error exactly
                    failures.append(str(error))
                    for pending in futures:
                        pending.cancel()
                    break
        if failures:
            raise RocketSimDependencyError(failures[0])
        if len(object_paths) != len(sources):
            raise RocketSimDependencyError(
                f"RocketSim object count mismatch: {len(object_paths)}/{len(sources)}")

        temporary_archive = cache_dir / "libRocketSim.a.tmp"
        if temporary_archive.exists():
            temporary_archive.unlink()
        archive_command = [archiver, "rcs", str(temporary_archive),
                           *[str(path) for path in sorted(object_paths)]]
        archive_result = run_build_tool(
            archive_command, cwd=str(source_root), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True)
        if archive_result.returncode != 0 or not temporary_archive.is_file():
            raise RocketSimDependencyError(
                "RocketSim static archive failed: "
                f"{(archive_result.stdout or '')[-3000:]}")
        os.replace(temporary_archive, archive)
        build_seconds = round(time.monotonic() - compile_started, 3)
        cache_hit = False

    library_hash = _sha256(archive)
    include_dir.mkdir(parents=True, exist_ok=True)
    header_contents = (
        "#pragma once\n"
        f'#define MIMITA_ROCKETSIM_GIT_REVISION "{revision}"\n'
        f'#define MIMITA_ROCKETSIM_CACHE_KEY "{cache_key}"\n'
        f'#define MIMITA_ROCKETSIM_LIBRARY_SHA256 "{library_hash}"\n'
        '#define MIMITA_BULLET_VERSION "3.24"\n'
    )
    if not identity_header.is_file() or identity_header.read_text(encoding="utf-8") != header_contents:
        temporary_header = identity_header.with_suffix(".h.tmp")
        temporary_header.write_text(header_contents, encoding="utf-8", newline="\n")
        os.replace(temporary_header, identity_header)

    result = {
        **identity,
        "cache_key": cache_key,
        "library": str(archive),
        "library_sha256": library_hash,
        "cache_hit": cache_hit,
        "source_identity_cache_hit": source_identity_cache_hit,
        "source_count": len(sources),
        "build_seconds": build_seconds,
        "identity_header": str(identity_header),
    }
    result["generated_utc"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    metadata_tmp = metadata_path.with_suffix(".json.tmp")
    metadata_tmp.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n",
                            encoding="utf-8")
    os.replace(metadata_tmp, metadata_path)
    progress.log(
        f"[ROCKETSIM] archive={'cache-hit' if cache_hit else 'built'} "
        f"key={cache_key[:16]} sha256={library_hash} seconds={build_seconds}")
    return result
