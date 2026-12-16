#!/usr/bin/env python3
"""C06 replay-world editing/independent-camera evidence and mutation helper.

Subcommands:
  prepare-mutations --source <recording> --out-dir replays/capture-tests
  verify-journal --journal <events.jsonl> [...]
  verify-mutation-journal --journal <events.jsonl> [...]
  self-test

The helper independently validates the C05 stream source hash, reconstructs
expected source camera/actor/effect values from the immutable recording, checks
the live C06 journal contract and prepares corrupted source fixtures that the
runtime `replayworld open` path must reject (R-REPLAY-WORLD-01,
issue-55a96d192b8b). It does not replace the C++/runtime evidence.
"""
import argparse
import copy
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE_CPP = ROOT / "src" / "replay" / "replay-world.cpp"
SOURCE_H = ROOT / "src" / "replay" / "replay-world.h"
SCENARIO = ROOT / "devscripts" / "scenarios" / "creative_c06_replay_world_v1.json"
RECORDING = ROOT / "replays" / "recordings" / (
    "20261216_041117-rpl-20261216_041117-28572-1.replaylog.jsonl")
EXPECTED_HASH = "56358e6755bc68e35ce1392431cc8dfcc7601849b863b558a700a2f26a14082b"
EXPECTED_UNSUPPORTED = {"captions", "voice_chat"}


def payload(record):
    fields = record.get("fields")
    return fields if isinstance(fields, dict) else {}


def field_path(record, dotted):
    parts = dotted.split(".")
    fields = payload(record)
    if parts[0] in fields:
        value = fields
    elif parts[0] in record:
        value = record
    else:
        value = fields
    for part in parts:
        if isinstance(value, dict) and part in value:
            value = value[part]
        else:
            return None
    return value


def read_events(journals):
    events = []
    for journal in journals:
        path = Path(journal)
        if not path.is_file():
            continue
        with path.open(encoding="utf-8", errors="replace") as handle:
            for line in handle:
                try:
                    rec = json.loads(line)
                except Exception:
                    continue
                if isinstance(rec, dict) and "event" in rec:
                    events.append(rec)
    return events


def by_name(events, name):
    return [e for e in events if e.get("event") == name]


def load_stream(path):
    raw = Path(path).read_bytes()
    lines = raw.splitlines(keepends=True)
    if len(lines) < 3:
        raise AssertionError("stream too short")
    header = json.loads(lines[0])
    footer = json.loads(lines[-1])
    if header.get("r") != "header" or footer.get("r") != "footer":
        raise AssertionError("missing header/footer markers")
    if header.get("format") != "mimita-replay-stream" or header.get("schema_version") != 2:
        raise AssertionError("unexpected stream format/schema")
    prefix = b"".join(lines[:-1])
    actual_hash = hashlib.sha256(prefix).hexdigest()
    if actual_hash != footer.get("source_hash"):
        raise AssertionError("source_hash mismatch")
    if footer.get("bytes_before_footer") != len(prefix):
        raise AssertionError("bytes_before_footer mismatch")
    carry = {}
    frames = {}
    for raw_line in lines[1:-1]:
        rec = json.loads(raw_line)
        if rec.get("r") not in ("tick", "frame"):
            raise AssertionError("unexpected record in prefix")
        for actor in rec.get("actors", []):
            actor_id = actor.get("id", "")
            if actor.get("delta"):
                merged = carry.setdefault(actor_id, {})
                merged.update({k: v for k, v in actor.items() if k != "delta"})
            else:
                carry[actor_id] = dict(actor)
        for lifecycle in rec.get("lifecycle", []):
            if lifecycle.get("event") == "despawn":
                carry.pop(lifecycle.get("entityId", ""), None)
        tick = int(rec.get("tick", 0))
        frames[tick] = {
            "tick": tick,
            "camera": dict(rec.get("camera", {})),
            "actors": {k: copy.deepcopy(v) for k, v in carry.items()},
            "effects": list(rec.get("effects", [])),
        }
    return {
        "header": header,
        "footer": footer,
        "frames": frames,
        "source_hash": actual_hash,
        "bytes": len(raw),
        "unsupported": set(footer.get("categories_unsupported", [])),
        "total_ticks": int(footer.get("total_ticks", len(frames))),
    }


def lerp(a, b, t):
    return a + (b - a) * t


def expected_comparison(actual_state, expected):
    mismatches = []
    for key, want in expected.items():
        got = actual_state.get(key)
        if isinstance(want, (int, float)) and isinstance(got, (int, float)) \
                and not isinstance(want, bool) and not isinstance(got, bool):
            tol = max(1e-4, abs(float(want)) * 1e-5)
            if abs(float(want) - float(got)) > tol:
                mismatches.append({"field": key, "expected": want, "actual": got})
        elif want != got:
            mismatches.append({"field": key, "expected": want, "actual": got})
    return mismatches


def parse_expected_arg(step):
    for arg in step.get("args", []):
        if isinstance(arg, str) and arg.startswith("expected="):
            return json.loads(arg[len("expected="):])
    return None


def check_contract(source, header):
    issues = []
    for token in (
        "R-REPLAY-WORLD-01",
        "PropertyTrack::fromJson",
        "evaluatePropertyTrack",
        "setTrackKeyframe",
        "property.define",
        "property.keyframe",
        "emitSourceRejected",
        "validateSourceBeforeLoad",
        "loadStreamClip",
        "replay.world.opened",
        "replay.world.seeked",
        "replay.world.state.reconstructed",
        "replay.world.state.compared",
        "replay.world.camera.created",
        "replay.world.camera.keyframed",
        "replay.world.camera.evaluated",
        "replay.world.camera.tracked",
        "replay.world.override.set",
        "replay.world.effects.updated",
        "replay.world.object.inserted",
        "replay.world.fly.updated",
        "reconstruct_source",
        "reconstructSource",
        "lookAtSafe",
        "quatFromYawPitchRoll",
        "unsupported_categories",
        "unsupported_details",
        "installLuauBindings",
        "registerCapabilities",
        "registerCommands",
        "applyPresentation",
        "applyActiveCamera",
        "flyControls",
        "isEffectVisible",
        "renderPresentationMarkers",
        "replayworld_open",
        "replayworld_camera_keyframe",
        "applyValidatedCustomInterpolator",
    ):
        if token not in source:
            issues.append(f"missing replay-world source token: {token}")
    if "void installLuauBindings(lua_State* state)" not in source:
        issues.append("Lua binding installer signature missing")
    if "Terminal::instance().registerCommand" not in source:
        issues.append("console replayworld registration missing")
    if "CapabilityRegistry::registerNativeCapability" not in source:
        issues.append("C02 native capability registration missing")
    for token in (
        "void registerCommands();",
        "void registerCapabilities();",
        "void installLuauBindings(lua_State* state);",
        "bool reconstructSource(",
        "bool compareAt(",
        "bool applyPresentation(",
    ):
        if token not in header:
            issues.append(f"missing replay-world header declaration: {token}")
    return issues


def check_scenario(scenario, source=None):
    issues = []
    if scenario.get("id") != "creative_c06_replay_world_v1":
        issues.append("scenario id mismatch")
    if not scenario.get("proof_grade"):
        issues.append("scenario must be proof_grade")
    launch = scenario.get("launch") or {}
    if launch.get("run_scope") != "isolated" or launch.get("visibility") != "visible":
        issues.append("scenario must be a visible isolated run")
    assertions = scenario.get("assertions") or []
    if len(assertions) < 70:
        issues.append(f"expected >=70 assertions, got {len(assertions)}")
    ids = [a.get("id") for a in assertions]
    if len(ids) != len(set(ids)):
        issues.append("duplicate assertion ids")
    events = {a.get("event") for a in assertions if a.get("event")}
    for event in (
        "replay.world.opened", "replay.world.seeked",
        "replay.world.state.reconstructed", "replay.world.state.compared",
        "replay.world.camera.created", "replay.world.camera.keyframed",
        "replay.world.camera.activated", "replay.world.camera.tracked",
        "replay.world.camera.evaluated", "replay.world.override.set",
        "replay.world.override.rejected", "replay.world.effects.updated",
        "replay.world.object.inserted", "replay.world.fly.updated",
        "replay.source.rejected", "replay.world.open.rejected",
        "creative.capability.described", "creative.capability.called",
        "creative.keyframe.created", "creative.operation.undone",
        "creative.operation.redone", "luau.runtime.execution.failed",
    ):
        if event not in events:
            issues.append(f"scenario missing assertion event: {event}")
    steps = scenario.get("steps") or []
    commands = {s.get("command") for s in steps}
    for cmd in ("replayworld", "luau_eval", "creative", "functions"):
        if cmd not in commands:
            issues.append(f"scenario missing command family: {cmd}")
    step_ids = {s.get("id") for s in steps}
    for required_step in (
        "c06_open", "c06_seek_fractional", "c06_scrub_back",
        "c06_scrub_forward", "c06_reconstruct_source",
        "c06_override_actor_hide", "c06_hide_effect_type",
        "c06_insert_light", "c06_insert_object",
        "c06_camera_main_create", "c06_camera_orbit_create",
        "c06_camera_tracker_create", "c06_camera_pole_create",
        "c06_camera_main_rot0", "c06_camera_tracker_eval",
        "c06_camera_pole_eval", "c06_fly_set", "c06_undo", "c06_redo",
        "c06_lua_parity", "c06_reopen", "c06_compare_mutation_wrong_value",
        "c06_compare_mutation_wrong_time", "c06_override_mutation_unknown_target",
        "c06_open_mutation_hash_flip", "c06_open_mutation_missing",
    ):
        if required_step not in step_ids:
            issues.append(f"scenario missing required step: {required_step}")
    # Verify exact source-time expected values against the immutable recording.
    if RECORDING.is_file():
        info = load_stream(RECORDING)
        if info["source_hash"] != EXPECTED_HASH:
            issues.append("source recording hash differs from expected pinned hash")
        if not EXPECTED_UNSUPPORTED <= info["unsupported"]:
            issues.append("recording does not disclose captions/voice_chat unsupported")
        steps_by_id = {s.get("id"): s for s in steps}
        frame0 = info["frames"][0]
        actor_id = next(iter(frame0["actors"]))
        frame60 = info["frames"][60]
        actor60 = frame60["actors"][actor_id]
        compare60 = parse_expected_arg(steps_by_id.get("c06_compare_60", {})) or {}
        actual60 = {
            "source_tick": 60,
            "camera_mode": "recorded",
            "camera_source": "recorded",
            "camera_fov": frame60["camera"]["fov"],
            "primary_actor_x": actor60["position"][0],
        }
        if expected_comparison(actual60, compare60):
            issues.append("editable recording tick60 does not match scenario expectation")
        frame1, frame2 = info["frames"][1], info["frames"][2]
        mid_x = lerp(frame1["camera"]["position"][0], frame2["camera"]["position"][0], 0.5)
        compare_frac = parse_expected_arg(steps_by_id.get("c06_compare_fractional", {})) or {}
        actual_frac = {
            "source_tick": 1, "fractional_tick": 1.5, "time_us": 25000,
            "camera_pos_x": mid_x, "camera_fov": frame1["camera"]["fov"],
        }
        if expected_comparison(actual_frac, compare_frac):
            issues.append("fractional tick 1.5 interpolation differs from scenario expectation")
        if len(info["frames"][2]["effects"]) != 1:
            issues.append("tick2 effect count changed")
        actor30 = info["frames"][30]["actors"][actor_id]
        target30 = [actor30["position"][0], actor30["position"][1],
                    actor30["position"][2] + 2.0]
        cam30 = [-42.0, 0.0, 4.0]
        dist = sum((a - b) ** 2 for a, b in zip(target30, cam30)) ** 0.5
        if abs(dist - 2.3964497269989855) > 1e-6:
            issues.append("tracking distance expected value drifted from recording")
        actor0 = frame0["actors"][actor_id]
        pole_dist = (actor0["position"][2] + 2.0) - 1.0
        if abs(pole_dist - 1.6900988221168518) > 1e-6:
            issues.append("pole fallback distance expected value drifted from recording")
    else:
        issues.append(f"reference recording missing: {RECORDING}")
    return issues


def check_mutation_detection(source, header, scenario):
    """Offline regression: deliberately corrupt contracts/state must be detected."""
    failures = []
    mutated_source = source.replace("evaluatePropertyTrack(", "evaluateTrackNotUsed(", 1)
    if not check_contract(mutated_source, header):
        failures.append("source mutation removing C04 evaluator was not detected")
    missing_event = copy.deepcopy(scenario)
    missing_event["assertions"] = [
        a for a in missing_event["assertions"]
        if a.get("event") != "replay.world.state.compared"
    ]
    if not check_scenario(missing_event, source):
        failures.append("scenario mutation removing compare assertion was not detected")
    # Wrong expected value and wrong time must fail compare-against-recording.
    if RECORDING.is_file():
        info = load_stream(RECORDING)
        frame60 = info["frames"][60]
        frame61 = info["frames"][61]
        wrong_value = expected_comparison(
            {"camera_fov": frame60["camera"]["fov"]}, {"camera_fov": 999})
        if len(wrong_value) != 1:
            failures.append("wrong expected value mutation was not detected")
        wrong_time = expected_comparison(
            {"camera_pos_x": frame61["camera"]["position"][0]},
            {"camera_pos_x": frame60["camera"]["position"][0]})
        if len(wrong_time) != 1:
            failures.append("wrong source-time mutation was not detected")
        expected_comparison_ok = expected_comparison(
            {"camera_fov": frame60["camera"]["fov"]}, {"camera_fov": 110})
        if expected_comparison_ok:
            failures.append("positive-control compare unexpectedly mismatched")
    return failures


def prepare_mutations(source, out_dir):
    source = Path(source)
    out_dir = Path(out_dir)
    info = load_stream(source)
    raw = source.read_bytes()
    old = b'"source_kind":"gameplay"'
    new = b'"source_kind":"gameplax"'
    if old not in raw:
        raise AssertionError("source_kind marker not found for hash-flip fixture")
    mutated = raw.replace(old, new, 1)
    if len(mutated) != len(raw):
        raise AssertionError("hash-flip fixture length changed")
    out_dir.mkdir(parents=True, exist_ok=True)
    target = out_dir / "c06_hash_flip.replaylog.jsonl"
    target.write_bytes(mutated)
    return {
        "source": str(source),
        "source_hash": info["source_hash"],
        "hash_flip_fixture": str(target),
        "hash_flip_hash": hashlib.sha256(mutated).hexdigest(),
    }


def verify_journal(journals, mutation_only=False):
    events = []
    for journal in journals:
        events.extend(read_events([journal]))
    assert events, "journal has no events"
    opened = by_name(events, "replay.world.opened")
    good_opened = [e for e in opened
                   if payload(e).get("project_id") == "c06_replay_world"]
    assert len(good_opened) >= 2, f"expected open + reopen, got {len(good_opened)}"
    assert not [e for e in opened if payload(e).get("project_id") in (
        "c06_replay_bad", "c06_replay_missing")], "mutated/missing source open accepted"
    for entry in good_opened:
        fields = payload(entry)
        assert fields.get("source_hash") == EXPECTED_HASH, "open source hash mismatch"
        assert fields.get("immutable_source") is True
        assert fields.get("record_id") == "rpl-20261216_041117-28572-1"
        assert fields.get("schema_version") == "2"
        assert fields.get("total_ticks") == 705
        assert fields.get("stable_actor_ids") == 1
        assert EXPECTED_UNSUPPORTED <= set(fields.get("unsupported_categories", []))
    assert Path(RECORDING).is_file(), "source recording missing after run"
    info = load_stream(RECORDING)
    assert info["source_hash"] == EXPECTED_HASH, "source recording bytes mutated by edits"
    assert hashlib.sha256(Path(RECORDING).read_bytes()).hexdigest() != "", "unreadable source"
    source_rejections = by_name(events, "replay.source.rejected")
    reasons = {payload(e).get("reason") for e in source_rejections
               if payload(e).get("context") == "replay-world"}
    assert "source_hash_mismatch" in reasons, f"hash-flip rejection missing: {reasons}"
    assert "source_missing" in reasons, f"missing-source rejection missing: {reasons}"
    assert len(by_name(events, "replay.world.open.rejected")) >= 2
    assert not by_name(events, "replay.world.camera.evaluation_failed")
    for entry in by_name(events, "luau.runtime.execution.failed"):
        assert payload(entry).get("context") != "luau_eval", "Lua script failed"
    for entry in by_name(events, "creative.operation.rejected"):
        assert payload(entry).get("project_id") != "c06_replay_world", (
            f"creative operation rejected: {payload(entry)}")

    compared = by_name(events, "replay.world.state.compared")
    matches = [e for e in compared if payload(e).get("match") is True]
    mismatches = [e for e in compared if payload(e).get("match") is False
                  and payload(e).get("project_id") == "c06_replay_world"]
    assert matches, "no positive expected/actual comparisons"
    assert len(mismatches) >= 2, f"expected >=2 deliberate compare mutations, got {len(mismatches)}"
    if mutation_only:
        assert any(payload(e).get("source_tick") == 60 for e in mismatches)
        assert any(payload(e).get("source_tick") == 61 for e in mismatches)
        rejected_override = by_name(events, "replay.world.override.rejected")
        assert any(payload(e).get("target") == "actor:does_not_exist"
                   for e in rejected_override), "unknown-target override mutation accepted"
        assert any(
            payload(e).get("source_tick") == 60 and
            any(isinstance(m, dict) and m.get("field") == "camera_fov"
                for m in (payload(e).get("mismatches") or []))
            for e in mismatches), "wrong-value mismatch detail missing"
        print(json.dumps({
            "result": "PASS",
            "mode": "mutation-journal",
            "source_hash": info["source_hash"],
            "compare_mismatches": len(mismatches),
            "source_rejections": len(source_rejections),
            "rejected_targets": [payload(e).get("target") for e in rejected_override],
        }, indent=2))
        return 0

    seeked = by_name(events, "replay.world.seeked")
    assert any(payload(e).get("action") == "seek" and
               payload(e).get("to_tick") == 60 and
               payload(e).get("time_us") == 1000000 and
               payload(e).get("camera_fov") == 110 for e in seeked), "seek tick60 missing"
    assert any(payload(e).get("fractional_tick") == 1.5 and
               payload(e).get("time_us") == 25000 for e in seeked), "fractional seek missing"
    assert any(payload(e).get("action") == "scrub" and
               payload(e).get("direction") == "backward" for e in seeked), "backward scrub missing"
    assert any(payload(e).get("action") == "scrub" and
               payload(e).get("direction") == "forward" for e in seeked), "forward scrub missing"
    reconstructed = by_name(events, "replay.world.state.reconstructed")
    assert any(payload(e).get("offline") is True and
               payload(e).get("source_tick") == 60 and
               payload(e).get("live_session_mutated") is False and
               payload(e).get("primary_actor_scale") == 1.0 and
               payload(e).get("inserted_count") == 0 and
               payload(e).get("camera_mode") == "recorded" for e in reconstructed), (
        "offline reconstruct-source did not return immutable source state")
    assert any(payload(e).get("source_tick") == 60 and
               payload(e).get("camera_mode") == "recorded" and
               payload(e).get("camera_source") == "recorded" for e in reconstructed), (
        "recorded player camera playback state missing")
    assert any(payload(e).get("fractional_tick") == 1.5 and
               payload(e).get("source_tick") == 1 for e in reconstructed), (
        "fractional reconstructed state missing")

    # Positive compare checks: match true and no mismatch details.
    for event in matches:
        fields = payload(event)
        assert fields.get("mismatch_count") == 0, "match event carries mismatches"
        assert not fields.get("mismatches"), "match event has mismatch list"
    assert any(payload(e).get("source_tick") == 60 and
               payload(e).get("camera_mode") == "recorded" and
               payload(e).get("camera_fov") == 110 for e in matches)
    assert any(abs(float(payload(e).get("camera_pos_x", 0.0)) -
                   (-41.63867378234863)) <= 1e-4 and
               payload(e).get("source_tick") == 1 and
               payload(e).get("fractional_tick") == 1.5 for e in matches)
    assert any(payload(e).get("primary_actor_visible") is False and
               payload(e).get("hidden_actor_count") == 1 for e in matches)
    assert any(payload(e).get("primary_actor_visible") is True and
               payload(e).get("hidden_actor_count") == 0 and
               payload(e).get("primary_actor_x") == -39 for e in matches)
    assert any(payload(e).get("hidden_effect_count") == 1 and
               payload(e).get("visible_effect_count") == 0 and
               payload(e).get("source_tick") == 2 for e in matches)
    assert any(payload(e).get("inserted_count") == 2 and
               payload(e).get("source_tick") == 60 for e in matches)
    assert any(payload(e).get("camera_mode") == "independent" and
               payload(e).get("active_camera_id") == "camera-main" and
               payload(e).get("camera_fov") == 100 for e in matches)
    assert any(payload(e).get("active_camera_id") == "camera-orbit" and
               payload(e).get("camera_fov") == 45 and
               payload(e).get("camera_roll") == 30 for e in matches)
    assert any(payload(e).get("camera_mode") == "fly" and
               payload(e).get("camera_pos_x") == -10 and
               payload(e).get("camera_fov") == 80 for e in matches)
    assert any(payload(e).get("actual", {}).get("primary_actor_opacity") == 1
               for e in matches), "undo did not restore opacity 1"
    assert any(payload(e).get("actual", {}).get("primary_actor_opacity") == 0.5
               for e in matches), "redo did not restore opacity 0.5"
    assert any(payload(e).get("actual", {}).get("inserted_count") == 2 and
               payload(e).get("actual", {}).get("camera_mode") == "recorded"
               for e in matches), "close/reopen did not preserve edits"
    assert any(payload(e).get("actual", {}).get("primary_actor_opacity") == 0.75
               for e in matches), "Lua override/reopen opacity missing"

    for event in mismatches:
        fields = payload(event)
        assert fields.get("mismatch_count", 0) >= 1
        assert isinstance(fields.get("mismatches"), list) and fields["mismatches"]
        assert fields.get("expected") != fields.get("actual")
    assert any(payload(e).get("source_tick") == 60 and
               payload(e).get("camera_fov") == 110 for e in mismatches)
    assert any(payload(e).get("source_tick") == 61 for e in mismatches)

    override_sets = by_name(events, "replay.world.override.set")
    assert len(override_sets) >= 6, f"expected override events, got {len(override_sets)}"
    for entry in override_sets:
        assert payload(entry).get("source_immutable") is True
        assert payload(entry).get("project_id") == "c06_replay_world"
    assert any(payload(e).get("property") == "scale" and
               payload(e).get("value") == 1.5 for e in override_sets)
    assert any(payload(e).get("property") == "visible" and
               payload(e).get("value") is False for e in override_sets)
    assert any(payload(e).get("property") == "opacity" and
               payload(e).get("value") == 0.75 and
               payload(e).get("target_id") == "RL TEST: replay_recording_vehic"
               for e in override_sets), "Lua raw-ID override event missing"
    rejected_override = by_name(events, "replay.world.override.rejected")
    assert any(payload(e).get("target") == "actor:does_not_exist"
               for e in rejected_override), "unknown-target override not rejected"
    effects = by_name(events, "replay.world.effects.updated")
    assert any(payload(e).get("target") == "effect_type:presentation_flip_indicator" and
               payload(e).get("visible") is False for e in effects)
    inserted = by_name(events, "replay.world.object.inserted")
    assert any(payload(e).get("object_id") == "key_light" and
               payload(e).get("kind") == "light" and
               payload(e).get("source_immutable") is True for e in inserted)
    assert any(payload(e).get("object_id") == "marker_cube" and
               payload(e).get("kind") == "object" for e in inserted)

    created = by_name(events, "replay.world.camera.created")
    created_ids = {payload(e).get("camera_id") for e in created}
    assert {"camera-main", "camera-orbit", "camera-tracker", "camera-pole"} <= created_ids
    keyframe_created = by_name(events, "creative.keyframe.created")
    assert any(payload(e).get("target_id") == "camera-main" and
               payload(e).get("property") == "transform.position" for e in keyframe_created)
    assert any(payload(e).get("target_id") == "camera-main" and
               payload(e).get("property") == "transform.rotation" and
               payload(e).get("interpolation") == "quaternion_slerp"
               for e in keyframe_created)
    evaluated = by_name(events, "replay.world.camera.evaluated")
    eval_main = [e for e in evaluated if payload(e).get("camera_id") == "camera-main"
                 and payload(e).get("time_us") == 500000]
    assert eval_main, "camera-main midpoint evaluation missing"
    main_fields = payload(eval_main[0])
    for key, expected in (("pos_x", -42), ("pos_y", 0), ("pos_z", 4),
                          ("quat_y", 0.3826834323650898),
                          ("quat_w", 0.9238795325112867),
                          ("fov", 80)):
        tol = max(1e-4, abs(expected) * 1e-5) if key not in ("quat_y", "quat_w") else 1e-6
        assert abs(float(main_fields.get(key, 1e9)) - expected) <= tol, (
            f"camera-main {key} mismatch: {main_fields.get(key)} vs {expected}")
    assert abs(float(main_fields.get("pos_y", 1e9))) <= 1e-4
    eval_orbit = [e for e in evaluated if payload(e).get("camera_id") == "camera-orbit"
                  and payload(e).get("time_us") == 500000]
    assert eval_orbit, "camera-orbit roll/fov evaluation missing"
    orbit_fields = payload(eval_orbit[0])
    assert abs(float(orbit_fields.get("roll", 1e9)) - 15.0) <= 1e-4
    assert abs(float(orbit_fields.get("fov", 1e9)) - 45.0) <= 1e-4
    eval_tracker = [e for e in evaluated if payload(e).get("camera_id") == "camera-tracker"
                    and payload(e).get("time_us") == 500000]
    assert eval_tracker, "camera-tracker evaluation missing"
    tracker = payload(eval_tracker[0])
    assert tracker.get("tracked_target_id") == "actor:RL_20TEST_3A_20replay_recording_vehic"
    assert tracker.get("keyframed") is True
    assert abs(float(tracker.get("pos_x", 1e9)) - (-42.0)) <= 1e-4
    assert abs(float(tracker.get("tracked_target_distance", 1e9)) - 2.3964497269989855) <= 1e-4
    eval_pole = [e for e in evaluated if payload(e).get("camera_id") == "camera-pole"
                 and payload(e).get("time_us") == 0]
    assert eval_pole, "camera-pole evaluation missing"
    pole = payload(eval_pole[0])
    assert pole.get("tracked_target_id") == "actor:RL_20TEST_3A_20replay_recording_vehic"
    assert abs(float(pole.get("tracked_target_distance", 1e9)) - 1.6900988221168518) <= 1e-4
    for key in ("quat_x", "quat_y", "quat_z", "quat_w"):
        assert pole.get(key) is not None, f"pole quaternion {key} missing/NaN"
    activated = by_name(events, "replay.world.camera.activated")
    assert any(payload(e).get("mode") == "independent" and
               payload(e).get("active_camera_id") == "camera-main" for e in activated)
    assert any(payload(e).get("active_camera_id") == "camera-orbit" for e in activated)
    assert any(payload(e).get("mode") == "fly" for e in activated)
    tracked = by_name(events, "replay.world.camera.tracked")
    assert any(payload(e).get("camera_id") == "camera-tracker" and
               payload(e).get("target_id") == "actor:RL_20TEST_3A_20replay_recording_vehic" and
               payload(e).get("source_immutable") is True for e in tracked)
    fly = by_name(events, "replay.world.fly.updated")
    assert any(payload(e).get("action") == "set" and
               payload(e).get("camera_mode") == "fly" and
               payload(e).get("yaw") == 90 and payload(e).get("fov") == 80 for e in fly)
    assert any(payload(e).get("action") == "input" and
               payload(e).get("camera_mode") == "fly" for e in fly)
    assert by_name(events, "creative.operation.undone"), "undo event missing"
    assert by_name(events, "creative.operation.redone"), "redo event missing"
    described = by_name(events, "creative.capability.described")
    assert any(payload(e).get("query") == "describe" and
               payload(e).get("name") == "replay.world.seek" and
               payload(e).get("kind") == "native" and
               payload(e).get("namespace") == "replay.world" for e in described), (
        "C02 replay.world.seek describe missing")
    assert any(payload(e).get("query") == "list" and
               payload(e).get("filter") == "replay.world" for e in described), (
        "C02 replay.world list missing")
    called = by_name(events, "creative.capability.called")
    assert any(payload(e).get("capability") == "replay.world.status" and
               payload(e).get("principal_id") == "local-console" for e in called), (
        "C02 replay.world.status call event missing")
    assert len(by_name(events, "replay.world.closed")) >= 2
    print(json.dumps({
        "result": "PASS",
        "source_hash": info["source_hash"],
        "recording_unchanged": True,
        "opens": len(good_opened),
        "seeked": len(seeked),
        "reconstructed": len(reconstructed),
        "compared_match": len(matches),
        "compared_mismatch": len(mismatches),
        "overrides": len(override_sets),
        "inserted": len(inserted),
        "camera_created": len(created),
        "camera_evaluated": len(evaluated),
        "source_rejections": sorted(r for r in reasons if r),
    }, indent=2))
    return 0


def self_test():
    source = SOURCE_CPP.read_text(encoding="utf-8")
    header = SOURCE_H.read_text(encoding="utf-8")
    scenario = json.loads(SCENARIO.read_text(encoding="utf-8"))
    issues = check_contract(source, header) + check_scenario(scenario, source)
    if issues:
        for issue in issues:
            print("FAIL:", issue)
        return 1
    failures = check_mutation_detection(source, header, scenario)
    if failures:
        for failure in failures:
            print("FAIL:", failure)
        return 1
    info = load_stream(RECORDING)
    assert info["source_hash"] == EXPECTED_HASH
    assert EXPECTED_UNSUPPORTED <= info["unsupported"]
    print(json.dumps({
        "result": "PASS",
        "self_test": "source_contract+scenario_contract+offline_reconstruction+source_mutation_detection+wrong_value_time_mutations",
        "source_hash": info["source_hash"],
        "total_ticks": info["total_ticks"],
        "bytes": info["bytes"],
        "assertions": len(scenario["assertions"]),
    }))
    return 0


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("prepare-mutations")
    p.add_argument("--source", required=True)
    p.add_argument("--out-dir", default="replays/capture-tests")
    p = sub.add_parser("verify-journal")
    p.add_argument("--journal", nargs="+", required=True)
    p = sub.add_parser("verify-mutation-journal")
    p.add_argument("--journal", nargs="+", required=True)
    sub.add_parser("self-test")
    args = parser.parse_args()
    try:
        if args.cmd == "prepare-mutations":
            result = prepare_mutations(args.source, args.out_dir)
            print(json.dumps({"result": "PASS", **result}, indent=2))
            return 0
        if args.cmd == "verify-journal":
            return verify_journal(args.journal)
        if args.cmd == "verify-mutation-journal":
            return verify_journal(args.journal, mutation_only=True)
        return self_test()
    except AssertionError as exc:
        print(json.dumps({"result": "FAIL", "error": str(exc)}))
        return 1


if __name__ == "__main__":
    sys.exit(main())
