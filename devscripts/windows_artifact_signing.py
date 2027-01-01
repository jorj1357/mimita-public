"""Timestamp and verify release copies using Azure Artifact Signing.

R-UPDATE-AUTO-01: Windows signatures are applied before release hashes are made.
The signing identity is supplied by the publisher's Azure credential environment.
"""

from __future__ import annotations

import shutil
import subprocess
from pathlib import Path


def signing_config(environ: dict[str, str]) -> dict[str, str]:
    return {
        "signtool": environ.get("MIMITA_WINDOWS_SIGNTOOL", ""),
        "dlib": environ.get("MIMITA_ARTIFACT_SIGNING_DLIB", ""),
        "metadata": environ.get("MIMITA_ARTIFACT_SIGNING_METADATA", ""),
    }


def sign_windows_release(
    *, executable: Path, game_dll: Path, launcher: Path, output: Path,
    config: dict,
) -> tuple[Path, Path, Path]:
    """Sign copies of the game, DLL and launcher, failing before publication."""
    paths = []
    for field in ("signtool", "dlib", "metadata"):
        path = Path(str(config.get(field) or ""))
        if not path.is_file():
            raise RuntimeError(f"Azure Windows signing {field} path is missing or invalid")
        paths.append(path.resolve())
    signtool, dlib, metadata = paths
    output.mkdir(parents=True, exist_ok=True)
    signed = []
    for source, name in ((executable, "mimita.exe"), (game_dll, "game.dll"),
                         (launcher, "MimitaLauncher.exe")):
        destination = output / name
        shutil.copyfile(source, destination)
        commands = (
            ("sign", [str(signtool), "sign", "/fd", "SHA256", "/tr",
                      "http://timestamp.acs.microsoft.com", "/td", "SHA256",
                      "/dlib", str(dlib), "/dmdf", str(metadata), str(destination)]),
            ("verify", [str(signtool), "verify", "/pa", "/all", "/tw", str(destination)]),
        )
        for phase, command in commands:
            try:
                result = subprocess.run(command, capture_output=True, timeout=180, check=False)
            except (OSError, subprocess.TimeoutExpired) as error:
                raise RuntimeError(f"Windows signing {phase} failed for {name}") from error
            if result.returncode != 0:
                raise RuntimeError(f"Windows signing {phase} failed for {name} (exit {result.returncode})")
        signed.append(destination)
    return signed[0], signed[1], signed[2]
