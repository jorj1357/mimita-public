"""Build/cache RocketGPU CPU and the isolated full-state verification worker.

Invoked only by the root dev-loop game-build worker. There is no compiler
fallback outside that callback.
"""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time

PINNED_REVISION = "506bb8ab02909beedaab4cf6e510e1b59254e197"
DRIVER_VERSION = "rocketgpu-cpu-fullstate-v1"
DEFAULT_SOURCE_ROOT = Path(r"C:\mimita-reference\rocketgpu")
BUILD_FLAGS = (
    "-std=gnu++17", "-O3", "-DNDEBUG", "-pipe",
    "-ffp-contract=off", "-fno-math-errno",
    "-march=native", "-fno-semantic-interposition",
)
LINK_LIBS = ("-lws2_32", "-lpthread", "-static-libgcc", "-static-libstdc++")
SOURCES = (
    "src/arena/mesh_loader.cpp",
    "src/rocketsim_compat.cpp",
    "src/rocketsim_compat_serialize.cpp",
    "src/rocketsim_compat_dev.cpp",
    "src/rocketsim_compat_devbatch.cpp",
    "src/rocketgpu_rlbotv5.cpp",
    "src/rocketgpu.cpp",
)


class RocketGPUDependencyError(RuntimeError):
    pass


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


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


def _source_identity(source_root: Path, cache_path: Path | None = None):
    from dependency_cache import source_tree_identity

    revision = subprocess.run(
        ["git", "-C", str(source_root), "rev-parse", "HEAD"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        check=False, **_hidden_subprocess_kwargs())
    if revision.returncode != 0 or revision.stdout.strip() != PINNED_REVISION:
        raise RocketGPUDependencyError(
            f"RocketGPU revision mismatch: {revision.stdout.strip()!r}, "
            f"expected {PINNED_REVISION}")
    status = subprocess.run(
        ["git", "-C", str(source_root), "status", "--porcelain", "--",
         "include", "src", "LICENSE", "NOTICE", "CMakeLists.txt"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        check=False, **_hidden_subprocess_kwargs())
    if status.returncode != 0 or status.stdout.strip():
        raise RocketGPUDependencyError(
            "pinned RocketGPU source files are dirty: " +
            (status.stdout or "")[-1200:])
    for name in ("LICENSE", "NOTICE", "CMakeLists.txt"):
        if not (source_root / name).is_file():
            raise RocketGPUDependencyError(
                f"required pinned RocketGPU file missing: {name}")
    sources = [source_root / rel for rel in SOURCES]
    for source in sources:
        if not source.is_file():
            raise RocketGPUDependencyError(
                f"RocketGPU source missing: {source}")
    hashed = sorted(
        {*sources,
         *source_root.joinpath("include").rglob("*.h"),
         *source_root.joinpath("include").rglob("*.hpp"),
         *source_root.joinpath("src").rglob("*.isph"),
         source_root / "LICENSE", source_root / "NOTICE",
         source_root / "CMakeLists.txt"},
        key=lambda p: p.as_posix().lower())
    source_hash, cache_hit = source_tree_identity(
        hashed, source_root, cache_path, PINNED_REVISION)
    return revision.stdout.strip(), source_hash, sources, cache_hit


def _cached_tool_version(tool, run_build_tool, cache_path: Path | None) -> str:
    from dependency_cache import tool_probe

    value, _ = tool_probe(
        cache_path, str(tool), "version",
        lambda: _tool_version(tool, run_build_tool))
    return value


def _cached_compiler_target(compiler: str, run_build_tool,
                            cache_path: Path | None) -> str:
    from dependency_cache import tool_probe

    def probe() -> str:
        result = run_build_tool(
            [compiler, "-dumpmachine"], stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True)
        if result.returncode != 0:
            raise RocketGPUDependencyError(
                f"could not identify MinGW target: "
                f"{(result.stdout or '')[-800:]}")
        return (result.stdout or "").strip()

    value, _ = tool_probe(cache_path, compiler, "dumpmachine", probe)
    return value


def _tool_version(tool, run_build_tool):
    result = run_build_tool(
        [tool, "--version"], stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, text=True)
    if result.returncode != 0:
        raise RocketGPUDependencyError(
            f"could not identify build tool {tool}: "
            f"{(result.stdout or '')[-800:]}")
    return (result.stdout or "").splitlines()[0][:240]


def ensure_rocketgpu_runtime(*, repo_root: Path, compiler: str, jobs: int,
                             run_build_tool, progress) -> dict:
    repo_root = repo_root.resolve()
    configured = os.environ.get("MIMITA_ROCKETGPU_ROOT", "").strip()
    source_root = Path(configured).expanduser().resolve() if configured else DEFAULT_SOURCE_ROOT
    if not source_root.is_dir():
        raise RocketGPUDependencyError(
            f"pinned RocketGPU checkout not found: {source_root}")
    root = repo_root / "build" / "dependencies" / "rocketgpu"
    probe_cache_path = repo_root / "build" / "dependencies" / "tool-probes.json"
    revision, source_hash, sources, source_identity_cache_hit = (
        _source_identity(source_root, root / "source-identity-cache.json"))
    compiler = str(Path(compiler).resolve())
    archiver = str((Path(compiler).parent / "ar.exe").resolve())
    if not Path(archiver).is_file():
        raise RocketGPUDependencyError(f"MinGW archiver missing: {archiver}")
    compiler_version = _cached_tool_version(
        compiler, run_build_tool, probe_cache_path)
    archiver_version = _cached_tool_version(
        archiver, run_build_tool, probe_cache_path)
    target = _cached_compiler_target(
        compiler, run_build_tool, probe_cache_path)
    if "mingw" not in target.lower():
        raise RocketGPUDependencyError(
            f"RocketGPU requires MinGW, found {target!r}")
    worker_source = repo_root / "devscripts" / "rocketgpu_fullstate_worker.cpp"
    if not worker_source.is_file():
        raise RocketGPUDependencyError(
            f"RocketGPU worker source missing: {worker_source}")
    identity = {
        "dependency": "RocketGPU",
        "revision": revision,
        "source_tree_sha256": source_hash,
        "compiler": compiler,
        "compiler_version": compiler_version,
        "archiver": archiver,
        "archiver_version": archiver_version,
        "target": target,
        "flags": list(BUILD_FLAGS),
        "driver_version": DRIVER_VERSION,
        "license_sha256": _sha256(source_root / "LICENSE"),
        "notice_sha256": _sha256(source_root / "NOTICE"),
    }
    key = hashlib.sha256(json.dumps(
        identity, sort_keys=True, separators=(",", ":")
    ).encode("utf-8")).hexdigest()
    cache_dir = root / key
    archive = cache_dir / "libRocketGPU.a"
    metadata_path = cache_dir / "dependency.json"
    try:
        cached = json.loads(metadata_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        cached = {}
    if (archive.is_file() and cached.get("key") == key
            and cached.get("archive_sha256") == _sha256(archive)):
        cache_hit = True
        dependency_seconds = 0.0
    else:
        cache_hit = False
        cache_dir.mkdir(parents=True, exist_ok=True)
        object_dir = cache_dir / "objects"
        object_dir.mkdir(parents=True, exist_ok=True)
        started = time.monotonic()
        include_flags = [f"-I{source_root / 'include'}"]

        def compile_one(source: Path):
            relative = source.relative_to(source_root).as_posix()
            object_name = hashlib.sha256(relative.encode()).hexdigest()[:24] + ".o"
            object_path = object_dir / object_name
            result = run_build_tool(
                [compiler, *BUILD_FLAGS, *include_flags, "-c", str(source),
                 "-o", str(object_path)],
                cwd=str(source_root), stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True, tracked_compile=True)
            if result.returncode != 0 or not object_path.is_file():
                raise RocketGPUDependencyError(
                    f"RocketGPU compile failed at {relative}:\n"
                    f"{(result.stdout or '')[-5000:]}")
            return object_path, relative

        objects = []
        with ThreadPoolExecutor(max_workers=max(1, min(jobs, 4))) as pool:
            futures = [pool.submit(compile_one, source) for source in sources]
            for future in as_completed(futures):
                object_path, relative = future.result()
                objects.append(object_path)
                progress.log(
                    f"[ROCKETGPU] compiled {len(objects)}/{len(sources)} "
                    f"(last={relative})")
        temp = cache_dir / "libRocketGPU.a.tmp"
        if temp.exists():
            temp.unlink()
        result = run_build_tool(
            [archiver, "rcs", str(temp), *[str(p) for p in sorted(objects)]],
            cwd=str(source_root), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True)
        if result.returncode != 0 or not temp.is_file():
            raise RocketGPUDependencyError(
                "RocketGPU archive failed:\n" +
                (result.stdout or "")[-3000:])
        os.replace(temp, archive)
        dependency_seconds = round(time.monotonic() - started, 3)
        metadata_path.write_text(json.dumps({
            "key": key, "archive_sha256": _sha256(archive),
            "identity": identity, "build_seconds": dependency_seconds,
        }, indent=2, sort_keys=True) + "\n", encoding="utf-8")

    library_hash = _sha256(archive)
    worker_identity = {
        "worker_sha256": _sha256(worker_source),
        "library_sha256": library_hash,
        "compiler": compiler,
        "flags": list(BUILD_FLAGS),
        "link_libs": list(LINK_LIBS),
        "driver_version": DRIVER_VERSION,
    }
    worker_key = hashlib.sha256(json.dumps(
        worker_identity, sort_keys=True, separators=(",", ":")
    ).encode("utf-8")).hexdigest()
    worker_dir = root / "worker" / worker_key
    worker_path = worker_dir / "rocketgpu_fullstate_worker.exe"
    worker_meta = worker_dir / "worker.json"
    try:
        cached_worker = json.loads(worker_meta.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        cached_worker = {}
    if (worker_path.is_file() and cached_worker.get("key") == worker_key
            and cached_worker.get("worker_sha256") == _sha256(worker_path)):
        worker_cache_hit = True
        worker_seconds = 0.0
    else:
        worker_cache_hit = False
        worker_dir.mkdir(parents=True, exist_ok=True)
        object_path = worker_dir / "rocketgpu_fullstate_worker.o"
        temp = worker_dir / "rocketgpu_fullstate_worker.exe.tmp"
        if temp.exists():
            temp.unlink()
        started = time.monotonic()
        include_flags = [f"-I{source_root / 'include'}", f"-I{repo_root / 'src'}"]
        result = run_build_tool(
            [compiler, *BUILD_FLAGS, *include_flags, "-c", str(worker_source),
             "-o", str(object_path)],
            cwd=str(repo_root), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True, tracked_compile=True)
        if result.returncode != 0:
            raise RocketGPUDependencyError(
                "RocketGPU worker compile failed:\n" +
                (result.stdout or "")[-5000:])
        result = run_build_tool(
            [compiler, str(object_path), str(archive), *LINK_LIBS,
             "-o", str(temp)],
            cwd=str(repo_root), stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True)
        if result.returncode != 0 or not temp.is_file():
            raise RocketGPUDependencyError(
                "RocketGPU worker link failed:\n" +
                (result.stdout or "")[-5000:])
        os.replace(temp, worker_path)
        worker_seconds = round(time.monotonic() - started, 3)
        worker_meta.write_text(json.dumps({
            "key": worker_key, "worker_sha256": _sha256(worker_path),
            "identity": worker_identity, "build_seconds": worker_seconds,
        }, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    progress.log(
        f"[ROCKETGPU] library={'cache-hit' if cache_hit else 'built'} "
        f"worker={'cache-hit' if worker_cache_hit else 'built'} "
        f"library_sha256={library_hash}")
    return {
        "revision": revision,
        "rocketgpu_root": str(source_root),
        "cache_key": key,
        "cache_hit": cache_hit,
        "source_identity_cache_hit": source_identity_cache_hit,
        "library": str(archive),
        "library_sha256": library_hash,
        "source_count": len(sources),
        "build_seconds": dependency_seconds,
        "worker": str(worker_path),
        "worker_sha256": _sha256(worker_path),
        "worker_cache_hit": worker_cache_hit,
        "worker_build_seconds": worker_seconds,
        "license_sha256": identity["license_sha256"],
        "notice_sha256": identity["notice_sha256"],
    }
