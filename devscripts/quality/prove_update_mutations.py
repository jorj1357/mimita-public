"""Run five isolated updater mutation proofs and require each proof to fail.

No shared source file is modified. Four launcher mutants use the test-root-only
`--mutant` hook compiled into the launcher artifact; the unsafe-restart mutant
uses the game test hook gated by launcher-provided root/mutant environment.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
QUALITY = ROOT / "devscripts" / "quality"
ROOT_ENV = ROOT / "devscripts"
for p in (ROOT_ENV, ROOT_ENV / "dev_loop", QUALITY):
    if str(p) not in sys.path:
        sys.path.insert(0, str(p))

from release_publishing import safe_error_text  # noqa: E402

LAUNCHER_MUTANTS = [
    ("signature_bypass", "Verify signature bypass", "invalid_signature_fail_closed_failed"),
    ("wrong_channel_selection", "Wrong channel selection", "auto_download_on_startup_check_failed"),
    ("ignore_auto_download", "Ignored auto-download preference", "auto_download_off_manual_accept_failed"),
    ("invalid_rollback", "Invalid rollback selection", "rollback_failed"),
]


def tail_error(proc: subprocess.CompletedProcess) -> str:
    lines = [line.strip() for line in ((proc.stdout or "") + "\n" + (proc.stderr or "")).splitlines()
             if line.strip()]
    for line in reversed(lines):
        if "RuntimeError" in line or "AssertionError" in line or "failed" in line.lower():
            return safe_error_text(line[-300:])
    return safe_error_text(lines[-1] if lines else f"exit {proc.returncode}")


def run_launcher_mutant(args, mutant: str, description: str) -> dict:
    work = ROOT / ".dev" / "update-mutations" / mutant
    evidence = ROOT / "docs" / "evidence" / "distribution" / f"20261227-mutant-{mutant}.json"
    if work.exists():
        import shutil
        shutil.rmtree(work, ignore_errors=True)
    env = os.environ.copy()
    env["MIMITA_PROOF_MUTANT"] = mutant
    cmd = [sys.executable, str(QUALITY / "prove_update_experience.py"),
           "--launcher", str(args.launcher), "--exe", str(args.exe),
           "--game-dll", str(args.game_dll), "--work", str(work),
           "--evidence-out", str(evidence)]
    started = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    proc = subprocess.run(cmd, cwd=str(ROOT), env=env, text=True, capture_output=True, timeout=420)
    return {
        "mutant": mutant, "description": description, "kind": "launcher-test-root-hook",
        "source": "launcher/updater_stage1.h", "proof": "devscripts/quality/prove_update_experience.py",
        "command": "MIMITA_PROOF_MUTANT=%s prove_update_experience.py --launcher ..." % mutant,
        "started_utc": started, "returncode": proc.returncode,
        "detected": proc.returncode != 0, "actual_failure": tail_error(proc),
        "expected_failing_step": next((step for mid, _, step in LAUNCHER_MUTANTS if mid == mutant), ""),
        "journal": str(work / "install-root" / "logs" / "distribution-events.jsonl"),
    }


def run_unsafe_restart(args) -> dict:
    work = ROOT / ".dev" / "update-mutations" / "unsafe_restart"
    evidence = ROOT / "docs" / "evidence" / "distribution" / "20261227-mutant-unsafe_restart.json"
    if work.exists():
        import shutil
        shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env.update({
        "MIMITA_TEST_UPDATE_MUTANT": "unsafe_restart",
        "MIMITA_INSTALL_ROOT": str(work),
        "MIMITA_TEST_UPDATE_ROOT": str(work),
    })
    cmd = [sys.executable, str(QUALITY / "prove_restart_deferral.py"),
           "--game-generation", str(args.game_generation), "--work", str(work),
           "--evidence-out", str(evidence)]
    started = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    proc = subprocess.run(cmd, cwd=str(ROOT), env=env, text=True, capture_output=True, timeout=420)
    failing = []
    if evidence.is_file():
        try:
            data = json.loads(evidence.read_text(encoding="utf-8"))
            for scenario in data.get("scenarios", []):
                for assertion in scenario.get("assertions") or []:
                    if assertion.get("passed") is False:
                        failing.append({
                            "scenario": scenario.get("name"),
                            "assertion_id": assertion.get("assertion_id"),
                            "expected": assertion.get("expected"),
                            "actual": assertion.get("actual"),
                        })
        except Exception:
            pass
    return {
        "mutant": "unsafe_restart", "description": "Unsafe restart during gameplay/editor use",
        "kind": "game-test-hook", "source": "src/engine/engine-tick.cpp",
        "proof": "devscripts/quality/prove_restart_deferral.py",
        "command": "MIMITA_TEST_UPDATE_MUTANT=unsafe_restart prove_restart_deferral.py --game-generation ...",
        "started_utc": started, "returncode": proc.returncode,
        "detected": proc.returncode != 0 and bool(failing),
        "expected_failing_step": "multiplayer_deferral A-NO-RESTART",
        "actual_failure": failing[0] if failing else tail_error(proc),
        "failing_assertions": failing,
        "journal": str(work / "multiplayer_deferral.log"),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--launcher", required=True, type=Path)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--game-dll", required=True, type=Path)
    parser.add_argument("--game-generation", required=True, type=int)
    parser.add_argument("--evidence-out", type=Path,
                        default=ROOT / "docs" / "evidence" / "distribution" /
                        "20261227-update-mutations-proof.json")
    args = parser.parse_args()
    args.launcher = args.launcher.resolve()
    args.exe = args.exe.resolve()
    args.game_dll = args.game_dll.resolve()
    results = []
    for mutant, description, _step in LAUNCHER_MUTANTS:
        print(f"running mutant {mutant}...", flush=True)
        results.append(run_launcher_mutant(args, mutant, description))
        print(f"  rc={results[-1]['returncode']} detected={results[-1]['detected']} {results[-1]['actual_failure']}")
    print("running mutant unsafe_restart...", flush=True)
    results.append(run_unsafe_restart(args))
    print(f"  rc={results[-1]['returncode']} detected={results[-1]['detected']} {results[-1]['actual_failure']}")
    proof = {
        "evidence_kind": "isolated-test-mutations-no-shared-source-edits",
        "launcher": str(args.launcher),
        "launcher_sha256": __import__("hashlib").sha256(args.launcher.read_bytes()).hexdigest(),
        "game_generation": args.game_generation,
        "game_dll": str(args.game_dll),
        "mutants": results,
        "all_detected": all(item["detected"] for item in results),
    }
    args.evidence_out.parent.mkdir(parents=True, exist_ok=True)
    args.evidence_out.write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"all_detected": proof["all_detected"],
                      "mutants": [(m["mutant"], m["detected"], m["returncode"]) for m in results]}, indent=2))
    return 0 if proof["all_detected"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
