"""Package a verified MiMITA release archive and signed manifest.

The archive is built from an explicit runtime allowlist and a clean source
snapshot. Signing private keys are read from an external path or environment
variable and are never written into the archive or manifest.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys
import zipfile
from datetime import datetime, timezone
from pathlib import Path

DEVSCRIPTS = Path(__file__).resolve().parent
if str(DEVSCRIPTS) not in sys.path:
    sys.path.insert(0, str(DEVSCRIPTS))

from release_inventory import (  # noqa: E402
    ReleaseError,
    collect_runtime_files,
    sha256_file,
    validate_archive_path,
    verify_source_commit,
)
from release_manifest import (  # noqa: E402
    ManifestError,
    manifest_bytes,
    manifest_hash,
    sign_manifest,
    validate_manifest_shape,
)

ROOT = Path(__file__).resolve().parents[1]


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")


def _read_key(value: str) -> bytes:
    if value.startswith("-----BEGIN"):
        return value.encode("utf-8")
    path = Path(value)
    if path.is_file():
        return path.read_bytes()
    env_name = value
    if env_name in os.environ:
        return os.environ[env_name].encode("utf-8")
    raise ReleaseError(f"signing key not found as path, PEM text, or environment variable: {value}")


def package_release(
    *,
    source_root: Path,
    executable: Path,
    game_dll: Path,
    channel: str,
    build_id: str,
    commit: str,
    channel_sequence: int,
    publisher_login: str,
    publisher_id: int | None = None,
    version: str | None = None,
    notes: list[str] | None = None,
    notes_url: str = "",
    platform: str = "windows-x64",
    compatibility: dict | None = None,
    game_generation: int | None = None,
    game_revision: str = "",
    build_utc: str | None = None,
    previous_build_id: str | None = None,
    output: Path | None = None,
    manifest_output: Path | None = None,
    signing_key: str | bytes | None = None,
    key_id: str | None = None,
    verify_git: bool = True,
    verify_references: bool = True,
) -> dict:
    if channel not in ("stable", "unstable"):
        raise ReleaseError(f"unsupported channel: {channel}")
    if len(commit) != 40:
        raise ReleaseError("release commit must be a full 40-character SHA")
    try:
        int(commit, 16)
    except ValueError as exc:
        raise ReleaseError("release commit must be hexadecimal") from exc
    if channel == "unstable" and build_id != f"unstable-{commit}":
        raise ReleaseError("unstable build_id must be unstable-<full-commit-sha>")
    if channel == "stable" and not build_id.startswith("v"):
        raise ReleaseError("stable build_id must start with v")
    if channel_sequence < 1:
        raise ReleaseError("channel_sequence must be positive")
    source_root = source_root.resolve()
    if verify_git:
        verify_source_commit(source_root, commit)
    if channel == "stable":
        expected_version = (source_root / "version.txt").read_text(encoding="utf-8").strip()
        if version is None:
            version = expected_version
        if version != expected_version:
            raise ReleaseError(f"version {version} does not match version.txt {expected_version}")
        config_version_path = source_root / "config" / "version.json"
        if config_version_path.is_file():
            config_version = json.loads(config_version_path.read_text(encoding="utf-8"))
            config_string = "{major}.{minor}.{patch}".format(**config_version)
            if config_string != version or config_version.get("prerelease"):
                raise ReleaseError("config/version.json must identify this final public release")
    elif version is not None:
        raise ReleaseError("unstable releases must not claim a stable version")

    output = (output or (ROOT / "dist" / f"mimita-game-{build_id}.zip")).resolve()
    manifest_output = (manifest_output or (output.parent / "release-manifest.json")).resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    manifest_output.parent.mkdir(parents=True, exist_ok=True)

    entries = collect_runtime_files(
        source_root,
        executable,
        game_dll=game_dll,
        game_generation=game_generation,
        game_revision=game_revision,
        verify_references=verify_references,
    )

    file_inventory = []
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for relative, path, payload in entries:
            safe = validate_archive_path(relative)
            if payload is None:
                data = path.read_bytes()
            else:
                data = payload
            archive.writestr(safe, data)
            file_inventory.append({
                "path": safe,
                "size": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
            })

    archive_sha = sha256_file(output)
    build_time = build_utc or utc_now()
    publisher = {"provider": "github", "login": publisher_login}
    if publisher_id is not None:
        publisher["id"] = int(publisher_id)
    if compatibility is None:
        compatibility = {
            "abi_version": 1,
            "game_dll_generation": game_generation,
            "game_dll_revision": game_revision,
            "host_revision": commit,
        }
    manifest = {
        "schema": 1,
        "channel": channel,
        "build_id": build_id,
        "commit": commit,
        "build_utc": build_time,
        "publisher": publisher,
        "channel_sequence": int(channel_sequence),
        "previous_build_id": previous_build_id or "",
        "platform": platform,
        "compatibility": compatibility,
        "notes": list(notes or []),
        "notes_url": notes_url,
        "archive": {
            "asset_name": output.name,
            "size": output.stat().st_size,
            "sha256": archive_sha,
        },
        "files": file_inventory,
    }
    if version is not None:
        manifest["version"] = version
    if signing_key is not None:
        if not key_id:
            raise ReleaseError("--key-id is required when signing")
        manifest = sign_manifest(manifest, _read_key(signing_key) if isinstance(signing_key, str) else signing_key, key_id)
    validate_manifest_shape(manifest, require_signature=signing_key is not None)
    manifest_output.write_bytes(manifest_bytes(manifest))
    return {
        "output": str(output),
        "manifest_output": str(manifest_output),
        "manifest": manifest,
        "manifest_sha256": manifest_hash(manifest),
        "archive_sha256": archive_sha,
        "archive_size": output.stat().st_size,
        "files": len(file_inventory),
    }


def _parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--channel", choices=("stable", "unstable"), default="stable")
    parser.add_argument("--version")
    parser.add_argument("--build-id")
    parser.add_argument("--commit")
    parser.add_argument("--source-root", type=Path, default=ROOT)
    parser.add_argument("--executable", required=True, type=Path)
    parser.add_argument("--game-dll", required=True, type=Path)
    parser.add_argument("--generation", type=int)
    parser.add_argument("--revision", default="")
    parser.add_argument("--channel-sequence", type=int, required=True)
    parser.add_argument("--previous-build-id", default="")
    parser.add_argument("--publisher-login", required=True)
    parser.add_argument("--publisher-id", type=int)
    parser.add_argument("--notes", action="append", default=[])
    parser.add_argument("--notes-file", type=Path)
    parser.add_argument("--notes-url", default="")
    parser.add_argument("--build-utc")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--manifest-output", type=Path)
    parser.add_argument("--signing-key", help="PEM path, PEM text, or environment variable name")
    parser.add_argument("--key-id")
    parser.add_argument("--no-verify-git", action="store_true")
    parser.add_argument("--no-verify-asset-refs", action="store_true")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = _parse_args(argv)
    source_root = args.source_root.resolve()
    commit = args.commit
    if not commit:
        try:
            import subprocess
            commit = subprocess.check_output(
                ["git", "-C", str(source_root), "rev-parse", "HEAD"], text=True
            ).strip()
        except Exception as exc:
            raise ReleaseError("--commit is required outside a git checkout") from exc
    if args.channel == "unstable":
        build_id = args.build_id or f"unstable-{commit}"
    else:
        version = args.version or (source_root / "version.txt").read_text(encoding="utf-8").strip()
        build_id = args.build_id or f"v{version}"
    notes = list(args.notes)
    if args.notes_file:
        for line in args.notes_file.read_text(encoding="utf-8").splitlines():
            line = line.strip()
            if line:
                notes.append(line.lstrip("- ").strip())
    result = package_release(
        source_root=source_root,
        executable=args.executable,
        game_dll=args.game_dll,
        channel=args.channel,
        build_id=build_id,
        commit=commit,
        channel_sequence=args.channel_sequence,
        publisher_login=args.publisher_login,
        publisher_id=args.publisher_id,
        version=args.version if args.channel == "stable" else None,
        notes=notes,
        notes_url=args.notes_url,
        game_generation=args.generation,
        game_revision=args.revision,
        build_utc=args.build_utc,
        previous_build_id=args.previous_build_id,
        output=args.output,
        manifest_output=args.manifest_output,
        signing_key=args.signing_key,
        key_id=args.key_id,
        verify_git=not args.no_verify_git,
        verify_references=not args.no_verify_asset_refs,
    )
    print(json.dumps({
        "output": result["output"],
        "manifest_output": result["manifest_output"],
        "manifest_sha256": result["manifest_sha256"],
        "archive_sha256": result["archive_sha256"],
        "archive_size": result["archive_size"],
        "files": result["files"],
    }, indent=2))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ReleaseError, ManifestError) as exc:
        print(f"release packaging failed: {exc}", file=sys.stderr)
        sys.exit(2)
