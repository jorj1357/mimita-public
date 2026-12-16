#!/usr/bin/env python3
"""Verify that a clean archive of HEAD contains the Vehicle Match implementation,
model assets and runtime dependencies, and preserves all Vehicle Match scenarios.

The check exports HEAD with `git archive` into a temporary directory (so no
untracked or working-tree files leak in), validates required files and hashes,
and checks that the ordinary-path scenarios do not inject development project
commands. It does not invoke a compiler or dev-loop build; it proves the clean
source/assets dependency closure used by the preserved generation-1334 baseline
and can run anywhere Python 3 is available.
"""
from __future__ import annotations

import argparse
import hashlib
import io
import json
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

REQUIRED_FILES = [
    "config/models/whiskers_v5.json",
    "config/models/whiskers_fault_test.json",
    "config/gamemodes/vehicle_match.json",
    "config/onlinemodes.json",
    "config/gui/gamemode-meta-gui.json",
    "config/luau/capabilities.json",
    "devscripts/dev-profiles/vehicle-match.json",
    "devscripts/dev-launch-modes.json",
    "scripts/modes/vehicle_match/init.luau",
    "scripts/modes/whiskers_adapter.luau",
    "devscripts/experiments/vehicle_ai/generate_luau_adapter.py",
    "devscripts/vehicle_match_perf.py",
    "devscripts/vehicle_match_verify.py",
    "devscripts/vehicle_match_multiplayer.py",
    "devscripts/vehicle_match_mutations.py",
    "devscripts/vehicle_match_adaptation.py",
    "devscripts/scenarios/vehicle_ai_normal_play_v1.json",
    "devscripts/scenarios/vehicle_ai_teams_v1.json",
    "devscripts/scenarios/vehicle_ai_whiskers_v1.json",
    "devscripts/scenarios/vehicle_match_playable_v1.json",
    "devscripts/scenarios/vehicle_match_perf_0bot_v1.json",
    "devscripts/scenarios/vehicle_match_perf_1v1_v1.json",
    "devscripts/scenarios/vehicle_match_team_behavior_2v2_v1.json",
    "devscripts/scenarios/vehicle_match_team_behavior_3v3_v1.json",
    "devscripts/scenarios/vehicle_match_state_v1.json",
    "devscripts/scenarios/vehicle_match_soak_v1.json",
    "devscripts/scenarios/vehicle_match_score_1v1_v1.json",
    "devscripts/scenarios/vehicle_match_score_2v2_v1.json",
    "devscripts/scenarios/vehicle_match_score_3v3_v1.json",
    "devscripts/scenarios/vehicle_match_save_1v1_v1.json",
    "devscripts/scenarios/vehicle_match_save_2v2_v1.json",
    "devscripts/scenarios/vehicle_match_save_3v3_v1.json",
    "devscripts/scenarios/vehicle_match_full_match_v1.json",
    "devscripts/scenarios/vehicle_match_inference_failure_v1.json",
    "devscripts/scenarios/vehicle_match_adapt_a_v1.json",
    "devscripts/scenarios/vehicle_match_adapt_b_v1.json",
    "devscripts/scenarios/vehicle_match_spectator_v1.json",
    "third_party/onnxruntime/LICENSE",
    "third_party/onnxruntime/include/onnxruntime_c_api.h",
    "third_party/onnxruntime/include/onnxruntime_ep_c_api.h",
    "third_party/onnxruntime/windows-x64/onnxruntime.dll",
    "third_party/onnxruntime/windows-x64/onnxruntime_providers_shared.dll",
]

RUNTIME_DLL_SHA = "e6abe8b3fe7eb38e0424fa366eb7edac2090ac2d211592c26d674f928b44f785"
RUNTIME_PROVIDERS_SHA = "1647771b4593c729df99a4a86e66aad6a77c9e6e3c8efd97322ef42ef9b1cc0b"


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def load_archive(commit: str) -> tuple[str, dict[str, bytes]]:
    rev = subprocess.check_output(
        ["git", "rev-parse", commit], cwd=ROOT, text=True).strip()
    raw = subprocess.check_output(
        ["git", "archive", "--format=tar", rev], cwd=ROOT)
    files: dict[str, bytes] = {}
    with tarfile.open(fileobj=io.BytesIO(raw), mode="r:") as tf:
        for member in tf.getmembers():
            if not member.isfile():
                continue
            name = member.name
            if name.startswith("./"):
                name = name[2:]
            extracted = tf.extractfile(member)
            if extracted is None:
                continue
            files[name] = extracted.read()
    return rev, files


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--commit", default="HEAD")
    ap.add_argument("--out", default="")
    args = ap.parse_args()

    rev, files = load_archive(args.commit)
    missing_required = [p for p in REQUIRED_FILES if p not in files]
    missing_scenarios = sorted(
        p for p in files
        if p.startswith("devscripts/scenarios/")
        and ("vehicle_ai_" in p or "vehicle_match_" in p)
        and p.endswith(".json")
    )

    manifest = json.loads(files["config/models/whiskers_v5.json"])
    model_path = manifest["model"]["file"]
    if model_path not in files:
        missing_required.append(model_path)
        model_bytes = b""
    else:
        model_bytes = files[model_path]
    model_sha = sha256_bytes(model_bytes) if model_bytes else ""
    model_sha_ok = model_sha == manifest["model"]["sha256"]

    license_path = manifest["license"]["license_file"]
    license_ok = license_path in files and bool(files[license_path])

    action_path = manifest["action_table"]["file"]
    action_ok = action_path in files and sha256_bytes(files[action_path]) == manifest["action_table"]["sha256"]

    runtime_sha = sha256_bytes(files.get("third_party/onnxruntime/windows-x64/onnxruntime.dll", b"")) \
        if "third_party/onnxruntime/windows-x64/onnxruntime.dll" in files else ""
    providers_sha = sha256_bytes(files.get("third_party/onnxruntime/windows-x64/onnxruntime_providers_shared.dll", b"")) \
        if "third_party/onnxruntime/windows-x64/onnxruntime_providers_shared.dll" in files else ""
    runtime_ok = runtime_sha == RUNTIME_DLL_SHA and providers_sha == RUNTIME_PROVIDERS_SHA

    onlinemodes_ok = "vehicle_match" in files.get("config/onlinemodes.json", b"").decode("utf-8", "replace")
    vehicle_match_script = files.get("scripts/modes/vehicle_match/init.luau", b"").decode("utf-8", "replace")
    match_script_ok = "vehicle.match.phase" in vehicle_match_script or "mode.commit" in vehicle_match_script
    normal_play = json.loads(files.get("devscripts/scenarios/vehicle_ai_normal_play_v1.json", b"{}"))
    normal_commands = []
    for section in ("setup", "steps"):
        for item in normal_play.get(section, []) or []:
            if isinstance(item, dict) and item.get("command"):
                normal_commands.append(str(item.get("command")))
    ordinary_path_ok = all(c not in ("luau_vehicle_demo", "luau_project") for c in normal_commands)
    perf_0bot = json.loads(files.get("devscripts/scenarios/vehicle_match_perf_0bot_v1.json", b"{}"))
    perf_0bot_ok = perf_0bot.get("id") == "vehicle_match_perf_0bot_v1"

    checks = {
        "required_files_present": not missing_required,
        "model_onnx_hash_matches_manifest": model_sha_ok,
        "model_license_present": license_ok,
        "action_table_hash_matches_manifest": action_ok,
        "onnx_runtime_dlls_present_with_expected_hashes": runtime_ok,
        "vehicle_match_online_mode_registered": onlinemodes_ok,
        "vehicle_match_script_present": match_script_ok,
        "ordinary_path_scenario_has_no_manual_project_injection": ordinary_path_ok,
        "perf_0bot_scenario_present": perf_0bot_ok,
        "scenarios_present_count": len(missing_scenarios),
    }
    passed = all(v is True for k, v in checks.items() if k != "scenarios_present_count")

    report = {
        "schema": "mimita.vehicle_ai.clean_checkout_verification.v1",
        "commit": rev,
        "archive_file_count": len(files),
        "checks": checks,
        "missing_required": missing_required,
        "model_onnx": model_path,
        "model_onnx_sha256": model_sha,
        "runtime_dll_sha256": runtime_sha,
        "runtime_providers_sha256": providers_sha,
        "vehicle_scenarios": missing_scenarios,
        "passed": passed,
        "note": "git-archive clean HEAD verification; runtime DLLs are tracked under third_party/onnxruntime/windows-x64; build still runs only through root dev-loop",
    }
    text = json.dumps(report, indent=1) + "\n"
    if args.out:
        out = Path(args.out)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text, encoding="utf-8")
    print(text, end="")
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
