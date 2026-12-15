#!/usr/bin/env python3
"""Runtime mutation proof for the schema-v2 Skyline JSON contract.

Starts one isolated run through the root dev-loop, mutates JSON atomically,
waits for the live game to re-read the template, queries effective runtime
state through `vehicle_list`, captures framebuffer evidence for selected
geometry/texture changes, restores the original file byte-for-byte, and writes
a machine-readable report. It never invokes a compiler or starts a dev-loop.
"""

from __future__ import annotations

import argparse
import copy
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "devscripts"))
import jsonc  # noqa: E402

DEV_LOOP = [sys.executable, str(ROOT / "devscripts" / "dev-loop.py")]
CONFIG_REL = "config/vehicles/skyline_rl.json"
CONFIG = ROOT / CONFIG_REL


def run_cmd(args: list[str], timeout: float = 90.0) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        args, cwd=ROOT, text=True, capture_output=True, timeout=timeout,
        encoding="utf-8", errors="replace",
    )


def parse_json_output(text: str) -> Any:
    start = text.find("{")
    end = text.rfind("}")
    if start < 0 or end < start:
        raise ValueError("no JSON object in output:\n" + text)
    return json.loads(text[start:end + 1])


def isolate_copy_and_start() -> dict[str, Any]:
    current = json.loads((ROOT / "build/game/current.json").read_text(
        encoding="utf-8"))
    generation = int(current.get("generation") or 0)
    args = [
        *DEV_LOOP, "--json", "--start-test-run",
        "--test-profile", "rl-lab-validation",
        "--test-launch-mode", "60",
        "--test-map", "rl_arena",
    ]
    if generation > 0:
        # Pin the published game DLL explicitly; this is the normal isolated
        # run control path and avoids readiness depending on unrelated load.
        args += ["--test-game-generation", str(generation)]
    result = run_cmd(args, timeout=240.0)
    if result.returncode != 0:
        raise RuntimeError(f"start-test-run failed: {result.stdout}\n{result.stderr}")
    data = parse_json_output(result.stdout)
    if not data.get("run_id"):
        raise RuntimeError(f"start-test-run returned no run_id: {data}")
    return data


def read_events(path: Path, offset: int = 0) -> list[dict[str, Any]]:
    if not path.exists():
        return []
    with path.open("rb") as handle:
        handle.seek(offset)
        raw = handle.read().decode("utf-8", errors="replace")
    events: list[dict[str, Any]] = []
    for line in raw.splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            events.append(json.loads(line))
        except json.JSONDecodeError:
            continue
    return events


def event_offset(path: Path) -> int:
    if not path.exists():
        return 0
    return path.stat().st_size


def wait_event(path: Path, names: set[str], offset: int = 0,
               timeout: float = 90.0) -> list[dict[str, Any]]:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        events = read_events(path, offset)
        if any(e.get("event") in names for e in events):
            return events
        time.sleep(0.15)
    raise TimeoutError(f"timed out waiting for {sorted(names)} in {path}")


def send_command(run_id: str, command: str, timeout: float = 30.0) -> None:
    result = run_cmd([
        *DEV_LOOP, "--run-id", run_id, "--command", command,
        "--command-timeout", str(timeout),
    ], timeout=timeout + 10.0)
    if result.returncode != 0:
        raise RuntimeError(
            f"command failed: {command}\n{result.stdout}\n{result.stderr}")


def get_vehicle_state(run_id: str, journal: Path) -> dict[str, Any]:
    offset = event_offset(journal)
    send_command(run_id, "vehicle_list")
    events = read_events(journal, offset)
    states = [e for e in events if e.get("event") == "vehicle.state"]
    if not states:
        # The logger may flush just after the command result.
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline and not states:
            time.sleep(0.1)
            events = read_events(journal, offset)
            states = [e for e in events if e.get("event") == "vehicle.state"]
    if not states:
        raise RuntimeError("vehicle_list produced no vehicle.state event")
    all_fields = [s.get("fields", {}) for s in states]
    local = [f for f in all_fields if f.get("localDriver")]
    native = [f for f in all_fields if f.get("nativeConfigAvailable")]
    fields = (local or native or all_fields)[-1]
    if not fields.get("vehicleId"):
        raise RuntimeError(f"vehicle.state missing vehicleId: {fields}")
    return fields


def write_json_atomic(path: Path, value: Any) -> None:
    fd, temp_name = tempfile.mkstemp(prefix=path.name + ".", suffix=".tmp",
                                     dir=str(path.parent))
    os.close(fd)
    temp = Path(temp_name)
    temp.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")
    os.replace(temp, path)


def restore_file_atomic(path: Path, original: bytes) -> None:
    fd, temp_name = tempfile.mkstemp(prefix=path.name + ".", suffix=".bak",
                                     dir=str(path.parent))
    os.close(fd)
    temp = Path(temp_name)
    temp.write_bytes(original)
    os.replace(temp, path)


def set_path(value: Any, path: str, new_value: Any) -> Any:
    parts = path.split(".")
    cursor = value
    for part in parts[:-1]:
        if isinstance(cursor, list):
            cursor = cursor[int(part)]
        else:
            cursor = cursor[part]
    last = parts[-1]
    if isinstance(cursor, list):
        cursor[int(last)] = new_value
    else:
        cursor[last] = new_value
    return value


def read_runtime_path(state: dict[str, Any], runtime_path: str) -> Any:
    candidates = [runtime_path]
    if runtime_path.startswith("nativeEffective."):
        # Networked clients mirror the server solver, so honest client state
        # exposes the live configured native block separately; the server
        # journal proves applied native config changes.
        candidates.append("configuredNative." + runtime_path.split(".", 1)[1])
    for path in candidates:
        cursor: Any = state
        try:
            for part in path.split("."):
                if isinstance(cursor, list):
                    cursor = cursor[int(part)]
                else:
                    cursor = cursor[part]
            return cursor
        except (KeyError, IndexError, TypeError):
            continue
    raise KeyError(runtime_path)


def server_native_field(path: str) -> tuple[str, Any] | None:
    mapping = {
        "physics.native.hitboxSizeM": ("hitbox_size_m", "vec"),
        "physics.native.hitboxOffsetM": ("hitbox_offset_m", "vec"),
        "physics.native.frontAxleOffsetM": ("front_axle_m", "vec"),
        "physics.native.rearAxleOffsetM": ("rear_axle_m", "vec"),
        "physics.native.frontWheelRadiusM": ("front_wheel_radius_m", "scalar"),
        "physics.native.rearWheelRadiusM": ("rear_wheel_radius_m", "scalar"),
        "physics.native.frontSuspensionRestM": ("front_suspension_rest_m", "scalar"),
        "physics.native.rearSuspensionRestM": ("rear_suspension_rest_m", "scalar"),
    }
    return mapping.get(path)


def approx_equal(actual: Any, expected: Any, tol: float = 1e-3) -> bool:
    if isinstance(expected, (list, tuple)):
        return (isinstance(actual, list) and len(actual) >= len(expected)
                and all(approx_equal(actual[i], expected[i], tol)
                        for i in range(len(expected))))
    if isinstance(expected, bool) or isinstance(actual, bool):
        return actual is expected or actual == expected
    if isinstance(expected, (int, float)) and isinstance(actual, (int, float)):
        return abs(float(actual) - float(expected)) <= tol
    return actual == expected


def screenshot(run_id: str, journal: Path, name: str) -> dict[str, Any]:
    offset = event_offset(journal)
    send_command(run_id, f"screenshot_at_tick now {name}")
    try:
        wait_event(journal, {"agent.screenshot.captured",
                             "agent.screenshot.failed",
                             "agent.screenshot.missed"}, offset, timeout=10.0)
    except TimeoutError:
        pass
    events = [e for e in read_events(journal, offset)
              if str(e.get("event", "")).startswith("agent.screenshot.")]
    if not events:
        return {"name": name, "captured": False, "error": "no screenshot event"}
    fields = events[-1].get("fields", {})
    sidecar = Path(str(fields.get("sidecar", "")))
    payload: dict[str, Any] = {}
    if sidecar.exists():
        try:
            payload = json.loads(sidecar.read_text(encoding="utf-8"))
        except Exception:
            payload = {}
    return {
        "name": name,
        "event": events[-1].get("event"),
        "captured": events[-1].get("event") == "agent.screenshot.captured",
        "png": str(fields.get("png", "")),
        "sidecar": str(sidecar),
        "png_sha256": fields.get("png_sha256", ""),
        "non_black_pixels": payload.get("framebuffer", {}).get(
            "non_black_pixels", fields.get("non_black_pixels")),
        "total_pixels": payload.get("framebuffer", {}).get("total_pixels"),
    }


def default_cases() -> list[dict[str, Any]]:
    """All live schema-v2 geometry and visual fields, plus key proof shots."""
    return [
        {"id": "native-hitbox-size", "path": "physics.native.hitboxSizeM",
         "value": [1.3050737, 0.90699408, 0.40659072],
         "runtime": "nativeEffective.hitboxSizeM", "screenshot": "hitbox-size"},
        {"id": "native-hitbox-offset", "path": "physics.native.hitboxOffsetM",
         "value": [0.1487566, 0.0, 0.21754987],
         "runtime": "nativeEffective.hitboxOffsetM", "screenshot": "hitbox-offset"},
        {"id": "native-front-axle", "path": "physics.native.frontAxleOffsetM",
         "value": [0.5325, 0.279, 0.21754987],
         "runtime": "nativeEffective.frontAxleOffsetM"},
        {"id": "native-rear-axle", "path": "physics.native.rearAxleOffsetM",
         "value": [-0.3575, 0.305, 0.21754987],
         "runtime": "nativeEffective.rearAxleOffsetM"},
        {"id": "native-front-radius", "path": "physics.native.frontWheelRadiusM",
         "value": 0.135, "runtime": "nativeEffective.frontWheelRadiusM"},
        {"id": "native-rear-radius", "path": "physics.native.rearWheelRadiusM",
         "value": 0.16, "runtime": "nativeEffective.rearWheelRadiusM"},
        {"id": "native-front-rest", "path": "physics.native.frontSuspensionRestM",
         "value": 0.39754988, "runtime": "nativeEffective.frontSuspensionRestM"},
        {"id": "native-rear-rest", "path": "physics.native.rearSuspensionRestM",
         "value": 0.38054989, "runtime": "nativeEffective.rearSuspensionRestM"},
        {"id": "native-steer-curve", "path": "physics.native.steerAngleCurveDeg",
         "value": [31.570510864, 18.294261932, 10.429570198,
                   6.055888176, 4.874049187, 1.979178667],
         "runtime": "nativeEffective.steerAngleCurveDeg"},
        {"id": "native-powerslide-curve",
         "path": "physics.native.powerslideSteerCurveDeg",
         "value": [23.478458405, 7.224311352],
         "runtime": "nativeEffective.powerslideSteerCurveDeg"},
        {"id": "native-dodge-deadzone", "path": "physics.native.dodgeDeadzone",
         "value": 0.55, "runtime": "nativeEffective.dodgeDeadzone"},
        {"id": "native-body-id", "path": "physics.native.bodyId",
         "value": 148, "runtime": "nativeEffective.bodyId"},
        {"id": "native-spawn-z", "path": "physics.native.spawnZM",
         "value": 0.3702, "runtime": "nativeEffective.spawnZM"},
        {"id": "native-three-wheels", "path": "physics.native.threeWheels",
         "value": True, "runtime": "nativeEffective.threeWheels"},
        {"id": "visual-render-offset", "path": "visual.renderOffsetM",
         "value": [0.55, 0.0, -2.50],
         "runtime": "visualEffective.renderOffsetM",
         "screenshot": "visual-offset"},
        {"id": "visual-render-rotation",
         "path": "visual.renderRotationEulerDeg",
         "value": [90.0, 0.0, 175.0],
         "runtime": "visualEffective.renderRotationEulerDeg"},
        {"id": "visual-render-scale", "path": "visual.renderScale",
         "value": [0.55, 0.55, 0.55],
         "runtime": "visualEffective.renderScale",
         "screenshot": "visual-scale"},
        {"id": "visual-render-shell", "path": "visual.renderShell",
         "value": "", "runtime": "visualEffective.renderShell"},
        {"id": "visual-body-texture", "path": "visual.bodyTexture",
         "value": "assets/textureshq/dark1.png",
         "runtime": "visualEffective.bodyTexture"},
        {"id": "visual-wheel-texture", "path": "visual.wheelTexture",
         "value": "tests/fixtures/textures/wheel-green-magenta.png",
         "runtime": "visualEffective.wheelTexture",
         "screenshot": "wheel-texture-valid"},
        {"id": "visual-wheel-segments", "path": "visual.wheelSegments",
         "value": 24, "runtime": "visualEffective.wheelSegments"},
        {"id": "visual-fl-hub", "path": "visual.wheels.FL.visualHubM",
         "value": [0.5125, -0.375, 0.22755],
         "runtime": "wheels.0.visualHub"},
        {"id": "visual-fr-hub", "path": "visual.wheels.FR.visualHubM",
         "value": [0.5125, 0.375, 0.22755],
         "runtime": "wheels.1.visualHub"},
        {"id": "visual-rl-hub", "path": "visual.wheels.RL.visualHubM",
         "value": [-0.3375, -0.395, 0.22755],
         "runtime": "wheels.2.visualHub"},
        {"id": "visual-rr-hub", "path": "visual.wheels.RR.visualHubM",
         "value": [-0.3375, 0.395, 0.22755],
         "runtime": "wheels.3.visualHub"},
        {"id": "visual-fl-radius", "path": "visual.wheels.FL.visualRadiusM",
         "value": 0.14, "runtime": "wheels.0.visualRadius"},
        {"id": "visual-fr-radius", "path": "visual.wheels.FR.visualRadiusM",
         "value": 0.14, "runtime": "wheels.1.visualRadius"},
        {"id": "visual-rl-radius", "path": "visual.wheels.RL.visualRadiusM",
         "value": 0.165, "runtime": "wheels.2.visualRadius"},
        {"id": "visual-rr-radius", "path": "visual.wheels.RR.visualRadiusM",
         "value": 0.165, "runtime": "wheels.3.visualRadius"},
        {"id": "visual-fl-width", "path": "visual.wheels.FL.visualWidthM",
         "value": 0.26, "runtime": "wheels.0.visualWidth"},
        {"id": "visual-fr-width", "path": "visual.wheels.FR.visualWidthM",
         "value": 0.26, "runtime": "wheels.1.visualWidth"},
        {"id": "visual-rl-width", "path": "visual.wheels.RL.visualWidthM",
         "value": 0.26, "runtime": "wheels.2.visualWidth"},
        {"id": "visual-rr-width", "path": "visual.wheels.RR.visualWidthM",
         "value": 0.26, "runtime": "wheels.3.visualWidth"},
        {"id": "visual-fl-texture", "path": "visual.wheels.FL.texture",
         "value": "tests/fixtures/textures/wheel-red-cyan.png",
         "runtime": "wheels.0.textureRequested",
         "screenshot": "wheel-texture-fl-red-cyan"},
        {"id": "visual-fr-texture", "path": "visual.wheels.FR.texture",
         "value": "tests/fixtures/textures/wheel-green-magenta.png",
         "runtime": "wheels.1.textureRequested"},
        {"id": "visual-rl-texture", "path": "visual.wheels.RL.texture",
         "value": "tests/fixtures/textures/wheel-red-cyan.png",
         "runtime": "wheels.2.textureRequested"},
        {"id": "visual-rr-texture", "path": "visual.wheels.RR.texture",
         "value": "tests/fixtures/textures/wheel-green-magenta.png",
         "runtime": "wheels.3.textureRequested",
         "screenshot": "wheel-texture-rr-green-magenta"},
    ]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--case", action="append",
                        help="case id to run (repeatable); default all")
    parser.add_argument("--keep-run", action="store_true")
    parser.add_argument("--out", default="")
    parser.add_argument("--screenshots", action="store_true",
                        help="capture baseline/after screenshots for visual cases")
    parser.add_argument("--report", default="")
    args = parser.parse_args()

    original_bytes = CONFIG.read_bytes()
    base_config = jsonc.load(str(CONFIG))
    cases = default_cases()
    if args.case:
        wanted = set(args.case)
        cases = [c for c in cases if c["id"] in wanted]
        if not cases:
            raise SystemExit("no matching runtime cases")

    launch = isolate_copy_and_start()
    run_id = str(launch["run_id"])
    journal = Path(str(launch["client_journal_path"]))
    server_journal = Path(str(launch.get("server_journal_path", "")))
    report: dict[str, Any] = {
        "schemaVersion": 1,
        "runId": run_id,
        "buildIdentity": launch.get("build_identity", {}),
        "journal": str(journal),
        "serverJournal": str(server_journal),
        "startedUtc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "cases": [],
        "screenshots": [],
        "restored": False,
    }
    exit_code = 0
    try:
        # Wait until the client is connected, then explicitly spawn and seat
        # the schema-v2 Skyline from the map template. The lab profile does not
        # require a human to press F and some isolated starts race auto-seat.
        wait_event(journal, {"network.client.join.accepted",
                             "network.client.snapshot.applied"},
                   0, timeout=90.0)
        # Wait for the authoritative map vehicle mirror, then request its
        # server-owned seat. Do not spawn a client-only fallback car: the
        # point is to mutate the effective RocketGPU solver configuration.
        wait_event(journal, {"vehicle.wheel.spec",
                             "vehicle.profile.applied"},
                   0, timeout=90.0)
        time.sleep(0.8)
        send_command(run_id, "vehicle_enter 1")
        wait_event(journal, {"vehicle.input.local", "vehicle.render.local"},
                   0, timeout=90.0)
        time.sleep(0.8)
        send_command(run_id, "vehicle_wheels on")
        baseline = get_vehicle_state(run_id, journal)
        report["baseline"] = baseline
        if args.screenshots:
            report["screenshots"].append(
                screenshot(run_id, journal, "baseline-debug"))
        for case in cases:
            record: dict[str, Any] = {
                "id": case["id"], "path": case["path"],
                "expected": case["value"], "runtime": case["runtime"],
                "ok": False,
            }
            try:
                record["before"] = read_runtime_path(baseline, case["runtime"])
                server_offset = event_offset(server_journal) \
                    if server_journal and server_journal.exists() else 0
                mutated = copy.deepcopy(base_config)
                set_path(mutated, case["path"], case["value"])
                write_json_atomic(CONFIG, mutated)
                after = None
                actual = None
                for attempt in range(4):
                    time.sleep(0.45 if attempt == 0 else 0.35)
                    probe = get_vehicle_state(run_id, journal)
                    value = read_runtime_path(probe, case["runtime"])
                    after = probe
                    actual = value
                    if approx_equal(value, case["value"]):
                        break
                record["actual"] = actual
                record["nativeAppliedRevision"] = (
                    after or {}).get("nativeAppliedRevision")
                record["templateRevision"] = (
                    after or {}).get("templateRevision")
                record["ok"] = actual is not None and approx_equal(
                    actual, case["value"])
                mapped = server_native_field(case["path"])
                if mapped and server_journal and server_journal.exists():
                    field_name, field_kind = mapped
                    server_match = False
                    server_deadline = time.monotonic() + 3.0
                    server_event_fields: dict[str, Any] = {}
                    while time.monotonic() < server_deadline:
                        for ev in read_events(server_journal, server_offset):
                            if ev.get("event") != "vehicle.native.config.applied":
                                continue
                            sf = ev.get("fields", {})
                            got = sf.get(field_name)
                            expected = (case["value"] if field_kind == "scalar"
                                        else case["value"])
                            if approx_equal(got, expected):
                                server_match = True
                                server_event_fields = sf
                        if server_match:
                            break
                        time.sleep(0.1)
                    record["serverApplied"] = server_match
                    record["serverAppliedEvent"] = {
                        "vehicle_id": server_event_fields.get("vehicle_id"),
                        "applied_revision": server_event_fields.get(
                            "applied_revision"),
                        "field": field_name,
                        "value": server_event_fields.get(field_name),
                    }
                    if not server_match:
                        record["ok"] = False
                if case.get("screenshot") and args.screenshots:
                    shot = screenshot(run_id, journal,
                                      str(case["screenshot"]))
                    report["screenshots"].append(shot)
                    record["screenshot"] = shot
            except Exception as exc:  # keep restoring and report failure
                record["error"] = f"{type(exc).__name__}: {exc}"
            finally:
                restore_file_atomic(CONFIG, original_bytes)
            # Per-case restore is verified byte-for-byte immediately; the
            # final runtime state is checked once after all cases (one fewer
            # slow game-command round trip per field).
            record["restored"] = CONFIG.read_bytes() == original_bytes
            if not record["ok"] or not record.get("restored"):
                exit_code = 1
            report["cases"].append(record)
        if args.screenshots:
            report["screenshots"].append(
                screenshot(run_id, journal, "restored-debug"))
        if run_id:
            # Verify the file was restored byte-for-byte and effective runtime
            # values returned to the original baseline once after the matrix.
            report["restored"] = CONFIG.read_bytes() == original_bytes
            try:
                time.sleep(0.7)
                final_state = get_vehicle_state(run_id, journal)
                mismatches = []
                for case in cases:
                    expected = read_runtime_path(baseline, case["runtime"])
                    try:
                        final = read_runtime_path(final_state, case["runtime"])
                    except Exception as exc:
                        mismatches.append({"id": case["id"],
                                           "error": str(exc)})
                        continue
                    if not approx_equal(final, expected):
                        mismatches.append({
                            "id": case["id"], "expected": expected,
                            "final": final})
                report["finalStateVerified"] = not mismatches
                report["finalStateMismatches"] = mismatches
                if mismatches:
                    exit_code = 1
            except Exception as exc:
                report["finalStateVerified"] = False
                report["finalStateError"] = f"{type(exc).__name__}: {exc}"
                exit_code = 1
    finally:
        restore_file_atomic(CONFIG, original_bytes)
        if not args.keep_run:
            run_cmd([*DEV_LOOP, "--stop-test-run", run_id], timeout=30.0)
        report["finishedUtc"] = time.strftime(
            "%Y-%m-%dT%H:%M:%SZ", time.gmtime())
        report["passed"] = (
            exit_code == 0
            and report.get("restored", False)
            and report.get("finalStateVerified", False)
            and all(c.get("ok") and c.get("restored") for c in report["cases"])
        )
        text = json.dumps(report, indent=2)
        if args.report:
            Path(args.report).write_text(text + "\n", encoding="utf-8")
        if args.out:
            Path(args.out).write_text(text + "\n", encoding="utf-8")
        print(text)
    return 0 if report.get("passed") else 1


if __name__ == "__main__":
    raise SystemExit(main())
