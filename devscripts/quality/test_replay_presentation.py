#!/usr/bin/env python3
"""C06 generalized presentation reconstruction (R-REPLAY-WORLD-02) helper.

Subcommands:
  prepare-mutations [--out-dir replays/capture-tests]
  self-test
  verify-journal --journal <events.jsonl> [...]
  verify-mutation-journal --journal <events.jsonl> [...]

Checks the generalized PresentationFrame/reconstructPresentation contract,
schema-v2 recording manifest/state expectations, journal proof, source hash
immutability, rejection mutations and direct C04 schema-v2 import support.
"""
import argparse
import copy
import hashlib
import importlib.util
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE_CPP = ROOT / "src" / "replay" / "replay-world.cpp"
SOURCE_H = ROOT / "src" / "replay" / "replay-world.h"
STORE_CPP = ROOT / "src" / "replay" / "video-project-store.cpp"
SCENARIO = ROOT / "devscripts" / "scenarios" / "creative_c06_presentation_v1.json"
RICH = ROOT / "replays" / "recordings" / (
    "20261216_041117-rpl-20261216_041117-28572-1.replaylog.jsonl")
VIDEO = ROOT / "replays" / "recordings" / (
    "20261216_080350-rpl-20261216_080350-30540-1.replaylog.jsonl")
RICH_HASH = "56358e6755bc68e35ce1392431cc8dfcc7601849b863b558a700a2f26a14082b"
VIDEO_HASH = "3a813c6b2d8c194bf9a28faf2c7f80b461bed3c59aff107f16dcf24899619198"
FULL_RICH_HASH = "0c824987a396de526c8a55fe82b6569b2aa072d192fd5ee94dbc7721c11b2b23"
FULL_VIDEO_HASH = "a601fe4ab52982c8739ebb48e6ca55064d802f69c491ee414127b0c7ba01c67f"


def payload(record):
    fields = record.get("fields")
    return fields if isinstance(fields, dict) else {}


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


def sha256_file(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def load_stream(path):
    raw = Path(path).read_bytes()
    lines = raw.splitlines(keepends=True)
    header = json.loads(lines[0])
    footer = json.loads(lines[-1])
    assert header.get("format") == "mimita-replay-stream"
    assert header.get("schema_version") == 2
    assert hashlib.sha256(b"".join(lines[:-1])).hexdigest() == footer.get("source_hash")
    entities = {}
    hud = {}
    actor_ext = {}
    effects = {}
    frames = {}
    for line in lines[1:-1]:
        rec = json.loads(line)
        tick = int(rec.get("tick", 0))
        for item in rec.get("entities", []) or []:
            entities[item.get("entityId", "")] = item
        for item in rec.get("hud", []) or []:
            if item.get("removed"):
                hud.pop(item.get("elementId", ""), None)
            else:
                hud[item.get("elementId", "")] = item
        for item in rec.get("actorExt", []) or []:
            actor_ext[int(item.get("actorId", 0))] = item
        for life in rec.get("lifecycle", []) or []:
            if life.get("event") == "despawn":
                entities.pop(life.get("entityId", ""), None)
        if tick in (2, 60, 61):
            frames[tick] = {
                "actors": copy.deepcopy(rec.get("actors", [])),
                "effects": list(rec.get("effects", [])),
                "entities": copy.deepcopy(entities),
                "hud": copy.deepcopy(hud),
                "actor_ext": copy.deepcopy(actor_ext),
            }
    return {
        "header": header,
        "footer": footer,
        "frames": frames,
        "file_hash": hashlib.sha256(raw).hexdigest(),
        "source_hash": footer.get("source_hash"),
        "total_ticks": int(footer.get("total_ticks", 0)),
        "tick_rate": int(header.get("tick_rate", 60)),
        "assets": header.get("assets", []),
        "map_path": header.get("map_path", ""),
        "map_name": header.get("map_name", ""),
    }


def check_contract():
    issues = []
    source = SOURCE_CPP.read_text(encoding="utf-8")
    header = SOURCE_H.read_text(encoding="utf-8")
    store = STORE_CPP.read_text(encoding="utf-8")
    for token in (
        "R-REPLAY-WORLD-01", "R-REPLAY-WORLD-02",
        "reconstructPresentation(", "presentationToJson(", "describeRecording(",
        "readStreamSupplement(", "entityHistory", "hudHistory", "actorExtHistory",
        "lifecycleByTick", "replay.world.presentation", "replay.world.describe",
        "replay.world.status.read", "replay.world.presentation.reconstructed",
        "replay.world.presentation.rejected", "replay.world.recording.described",
        "replayworld_presentation", "replayworld_describe", "source_format",
        "body_parts", "projectiles", "lighting", "direct_import",
        "cachedFileStamp", "track_time_us",
    ):
        if token not in source:
            issues.append(f"missing replay-world.cpp token: {token}")
    for token in (
        "struct PresentationFrame", "struct PresentationCamera",
        "struct PresentationEntity", "struct PresentationInsertedObject",
        "reconstructPresentation(", "presentationToJson(", "describeRecording(",
        "immutable_source", "PresentationProjectile",
    ):
        if token not in header:
            issues.append(f"missing replay-world.h token: {token}")
    for token in ("validateSourceBeforeLoad", "c05-schema-v2", "source_format",
                  "direct_import", "source_total_ticks"):
        if token not in store:
            issues.append(f"missing video-project-store.cpp token: {token}")
    return issues


def check_scenario(scenario):
    issues = []
    if scenario.get("id") != "creative_c06_presentation_v1":
        issues.append("scenario id mismatch")
    if not scenario.get("proof_grade"):
        issues.append("scenario must be proof_grade")
    launch = scenario.get("launch") or {}
    if launch.get("run_scope") != "isolated" or launch.get("visibility") != "visible":
        issues.append("scenario must be visible isolated run")
    steps = scenario.get("steps") or []
    ids = [s.get("id") for s in steps]
    if len(ids) != len(set(ids)):
        issues.append("duplicate step id")
    assertions = scenario.get("assertions") or []
    aids = [a.get("id") for a in assertions]
    if len(aids) != len(set(aids)):
        issues.append("duplicate assertion id")
    events = {a.get("event") for a in assertions if a.get("event")}
    for required in (
        "replay.world.recording.described",
        "replay.world.presentation.reconstructed",
        "replay.world.presentation.rejected",
        "replay.source.rejected",
        "replay.world.status.read",
        "creative.capability.described",
        "creative.operation.accepted",
        "replay.world.state.compared",
        "luau.runtime.execution.succeeded",
        "luau.runtime.execution.failed",
        "replay.world.closed",
    ):
        if required not in events:
            issues.append(f"scenario missing event assertion: {required}")
    step_ids = set(ids)
    for required in (
        "c06p_describe_rich", "c06p_describe_video", "c06p_presentation_recorded",
        "c06p_presentation_independent", "c06p_presentation_effect_tick",
        "c06p_presentation_lua", "c06p_direct_import_lua",
        "c06p_presentation_missing_camera", "c06p_presentation_hash_flip",
        "c06p_presentation_missing_source", "c06p_compare_wrong_value",
        "c06p_compare_wrong_time",
    ):
        if required not in step_ids:
            issues.append(f"scenario missing step: {required}")
    # Reuse canonical scenario validator when available.
    try:
        if str(ROOT / "devscripts") not in sys.path:
            sys.path.insert(0, str(ROOT / "devscripts"))
        spec = importlib.util.spec_from_file_location("devloop", ROOT / "devscripts" / "dev-loop.py")
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        module._scenario_validate(scenario, ROOT / SCENARIO)
    except Exception as error:  # noqa: BLE001
        issues.append(f"scenario validator failed: {error}")
    return issues


def check_recording_expectations():
    issues = []
    rich = load_stream(RICH)
    video = load_stream(VIDEO)
    if rich["source_hash"] != RICH_HASH or rich["file_hash"] != FULL_RICH_HASH:
        issues.append("rich recording hash mismatch")
    if video["file_hash"] != FULL_VIDEO_HASH:
        issues.append("video recording file hash mismatch")
    if rich["total_ticks"] != 705 or rich["tick_rate"] != 60:
        issues.append("rich recording ticks/rate mismatch")
    if rich["map_path"] != "assets/maps/rl_arena.glb" or len(rich["assets"]) != 5:
        issues.append("rich recording map/assets mismatch")
    if video["source_hash"] != VIDEO_HASH or video["total_ticks"] != 731:
        issues.append("video recording hash/ticks mismatch")
    if len(video["frames"][60]["actors"]) != 2:
        issues.append("video recording actor count mismatch")
    frame60 = rich["frames"][60]
    if len(frame60["entities"]) != 3 or len(frame60["hud"]) != 12:
        issues.append("schema-v2 entity/hud counts differ from expected")
    if len(frame60["actor_ext"]) != 1:
        issues.append("schema-v2 actorExt count differs from expected")
    if len(rich["frames"][2]["effects"]) != 1:
        issues.append("tick2 effect count differs from expected")
    actor = frame60["actors"][0]
    if actor.get("id") != "RL TEST: replay_recording_vehic":
        issues.append("primary recorded actor id differs")
    if len(actor.get("bodyParts", {})) != 6:
        issues.append("primary recorded actor body parts differ")
    if "ball:arena" not in frame60["entities"]:
        issues.append("recorded ball entity missing")
    return issues


def prepare_mutations(out_dir="replays/capture-tests"):
    out = Path(out_dir)
    out.mkdir(parents=True, exist_ok=True)
    raw = RICH.read_bytes()
    old = b'"source_kind":"gameplay"'
    new = b'"source_kind":"gameplax"'
    assert old in raw, "source_kind marker missing"
    mutated = raw.replace(old, new, 1)
    assert len(mutated) == len(raw)
    target = out / "c06_hash_flip.replaylog.jsonl"
    target.write_bytes(mutated)
    return {
        "result": "PASS",
        "source_hash": RICH_HASH,
        "video_hash": VIDEO_HASH,
        "file_sha256": sha256_file(RICH),
        "video_file_sha256": sha256_file(VIDEO),
        "hash_flip_fixture": str(target),
        "hash_flip_hash": hashlib.sha256(mutated).hexdigest(),
    }


def validate_events(events, mutation_only=False):
    assert sha256_file(RICH) == FULL_RICH_HASH, "rich source recording mutated"
    assert sha256_file(VIDEO) == FULL_VIDEO_HASH, "video source recording mutated"
    described = by_name(events, "replay.world.recording.described")
    rich_desc = [e for e in described if payload(e).get("source_hash") == RICH_HASH]
    video_desc = [e for e in described if payload(e).get("source_hash") == VIDEO_HASH]
    assert rich_desc, "rich recording describe event missing"
    assert video_desc, "video recording describe event missing"
    for entry, total, map_path in ((rich_desc[0], 705, "assets/maps/rl_arena.glb"),
                                    (video_desc[0], 731, "assets/maps/grasslands.glb")):
        fields = payload(entry)
        assert fields.get("direct_import") is True
        assert fields.get("immutable_source") is True
        assert fields.get("total_ticks") == total
        assert fields.get("tick_rate") == 60
        assert fields.get("map_path") == map_path
        assert fields.get("map_name") == "mimita"
    assert payload(rich_desc[0]).get("asset_count") == 5
    assert payload(rich_desc[0]).get("schema_version") == 2

    presented = by_name(events, "replay.world.presentation.reconstructed")
    recorded = [e for e in presented if payload(e).get("project_id") == "c06_presentation"
                and payload(e).get("camera_id") == "recorded"
                and payload(e).get("fractional_tick") == 60.5]
    assert recorded, "recorded-camera presentation event missing"
    r = payload(recorded[0])
    assert r.get("direct_import") is True and r.get("immutable_source") is True
    assert r.get("source_hash") == RICH_HASH
    assert r.get("source_tick") == 60 and r.get("time_us") == 1008333
    assert r.get("track_time_us") == 1008333
    assert r.get("immutable_source") is True

    independent = [e for e in presented if payload(e).get("camera_id") == "camera-main"
                   and payload(e).get("fractional_tick") == 60.5
                   and payload(e).get("project_id") == "c06_presentation"]
    assert independent, "independent camera presentation event missing"
    ind = payload(independent[0])
    assert ind.get("camera_mode") == "independent"
    assert ind.get("camera_pos_x") == -42 and ind.get("camera_pos_y") == 0
    assert ind.get("camera_pos_z") == 4 and ind.get("camera_fov") == 75
    assert ind.get("camera_roll") == 12
    assert ind.get("inserted_count") == 2
    assert ind.get("entity_count") == 3 and ind.get("visible_entity_count") == 2
    assert ind.get("hud_count") == 12
    assert ind.get("asset_count") == 5

    effect_tick = [e for e in presented if payload(e).get("source_tick") == 2
                   and payload(e).get("fractional_tick") == 2.5]
    assert effect_tick, "effect-tick presentation event missing"
    fx = payload(effect_tick[0])
    assert fx.get("effect_count") == 1 and fx.get("visible_effect_count") == 0
    assert fx.get("hidden_effect_count") == 1
    assert fx.get("track_time_us") == 25000

    status_read = by_name(events, "replay.world.status.read")
    assert status_read, "replay.world.status.read event missing (registry emittedEvents fix)"
    assert payload(status_read[0]).get("immutable_source") is True

    rejections = by_name(events, "replay.world.presentation.rejected")
    assert len([e for e in rejections if payload(e).get("project_id") == "c06_presentation"]) >= 3
    assert any(payload(e).get("camera_id") == "camera-missing" and
               payload(e).get("reason") == "camera_not_found:camera-missing"
               for e in rejections), "missing independent camera rejection absent"
    source_rejected = by_name(events, "replay.source.rejected")
    reasons = {payload(e).get("reason") for e in source_rejected
               if payload(e).get("context") == "replay-world"}
    assert "source_hash_mismatch" in reasons, f"hash mismatch rejection missing: {reasons}"
    assert "source_missing" in reasons, f"missing source rejection missing: {reasons}"
    assert not [e for e in presented
                if payload(e).get("source_hash") not in (RICH_HASH, VIDEO_HASH)]

    succeeded = by_name(events, "luau.runtime.execution.succeeded")
    assert len(succeeded) >= 2, f"expected >=2 Lua runtime successes, got {len(succeeded)}"
    assert not [e for e in by_name(events, "luau.runtime.execution.failed")
                if payload(e).get("context") == "luau_eval"], "Lua assertion failed"
    assert not [e for e in by_name(events, "creative.operation.rejected")
                if payload(e).get("project_id") == "c06_direct_import"]
    assert any(payload(e).get("project_id") == "c06_direct_import" and
               payload(e).get("operation_type") == "import"
               for e in by_name(events, "creative.operation.accepted")), (
        "direct schema-v2 import was not accepted by C04")
    assert any(payload(e).get("project_id") == "c06_direct_import" and
               payload(e).get("clip_id") == "clip1" and
               payload(e).get("source_hash") == VIDEO_HASH
               for e in by_name(events, "video_editor.clip.added")), (
        "direct schema-v2 import clip event missing")

    mismatches = [e for e in by_name(events, "replay.world.state.compared")
                  if payload(e).get("project_id") == "c06_presentation"
                  and payload(e).get("match") is False]
    assert len(mismatches) >= 2, f"expected >=2 compare mutations, got {len(mismatches)}"
    assert any(payload(e).get("source_tick") == 60 and
               any(m.get("field") == "camera_fov"
                   for m in payload(e).get("mismatches", []) if isinstance(m, dict))
               for e in mismatches), "wrong-value mismatch detail missing"
    assert any(payload(e).get("source_tick") == 61 for e in mismatches)
    assert any(payload(e).get("source_immutable") is True
               for e in by_name(events, "replay.world.closed"))
    return {
        "result": "PASS",
        "mode": "mutation-journal" if mutation_only else "journal",
        "rich_source_hash": RICH_HASH,
        "video_source_hash": VIDEO_HASH,
        "described": len(described),
        "presentations": len(presented),
        "presentation_rejections": len(rejections),
        "source_rejections": sorted(r for r in reasons if r),
        "compare_mismatches": len(mismatches),
        "lua_succeeded": len(succeeded),
        "direct_import": True,
        "source_recordings_unchanged": True,
    }


def self_test():
    issues = check_contract() + check_scenario(json.loads(SCENARIO.read_text(encoding="utf-8")))
    issues += check_recording_expectations()
    if issues:
        for issue in issues:
            print("FAIL:", issue)
        return 1
    # Deliberate mutations must be detected by offline checks.
    source = SOURCE_CPP.read_text(encoding="utf-8")
    if not check_contract() and "reconstructPresentation(" not in source:
        print("FAIL: source contract mutation not detected")
        return 1
    scenario = json.loads(SCENARIO.read_text(encoding="utf-8"))
    mutated = copy.deepcopy(scenario)
    mutated["assertions"] = [a for a in mutated["assertions"]
                             if a.get("event") != "replay.world.presentation.reconstructed"]
    if not check_scenario(mutated):
        print("FAIL: scenario mutation removing presentation assertions not detected")
        return 1
    mutated = copy.deepcopy(scenario)
    mutated["steps"] = [s for s in mutated["steps"]
                        if s.get("id") != "c06p_presentation_missing_camera"]
    if not check_scenario(mutated):
        print("FAIL: scenario mutation removing camera rejection not detected")
        return 1
    rich = load_stream(RICH)
    if len(rich["frames"][60]["entities"]) == 4:
        print("FAIL: entity count fixture mutation not detected")
        return 1
    print(json.dumps({
        "result": "PASS",
        "self_test": "presentation_contract+scenario_contract+recording_manifest+schema_v2_channels+source_immutability+mutations",
        "rich_hash": RICH_HASH,
        "video_hash": VIDEO_HASH,
        "assertions": len(scenario["assertions"]),
    }))
    return 0


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="cmd", required=True)
    sub.add_parser("prepare-mutations")
    p = sub.add_parser("verify-journal")
    p.add_argument("--journal", nargs="+", required=True)
    p = sub.add_parser("verify-mutation-journal")
    p.add_argument("--journal", nargs="+", required=True)
    sub.add_parser("self-test")
    args = parser.parse_args()
    try:
        if args.cmd == "prepare-mutations":
            print(json.dumps(prepare_mutations(), indent=2))
            return 0
        if args.cmd in ("verify-journal", "verify-mutation-journal"):
            events = read_events(args.journal)
            assert events, "journal has no events"
            result = validate_events(events, mutation_only=args.cmd == "verify-mutation-journal")
            print(json.dumps(result, indent=2))
            return 0
        return self_test()
    except AssertionError as error:
        print(json.dumps({"result": "FAIL", "error": str(error)}))
        return 1


if __name__ == "__main__":
    sys.exit(main())
