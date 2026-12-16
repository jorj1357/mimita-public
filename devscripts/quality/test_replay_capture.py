#!/usr/bin/env python3
"""Replay capture schema-v2 evidence and mutation helper (issue-09ac398deea2).

Subcommands:
  prepare-mutations --source <recording> --out-dir replays/capture-tests
  verify-journal --journal <events.jsonl> [--min-ticks N] [--expect-categories ...]
  verify-mutation-journal --journal <events.jsonl>
  self-test

This script does not replace the C++ verifier: it independently checks the
journal evidence contract, source hash, tick continuity, category summary and
prepares deterministic mutated source files that replay.verify must reject.
"""
import argparse
import hashlib
import json
import os
import sys
from pathlib import Path


def load_stream(path):
    raw = Path(path).read_bytes()
    lines = raw.splitlines(keepends=True)
    if len(lines) < 2:
        raise ValueError("stream too short")
    header = json.loads(lines[0])
    footer_line = lines[-1]
    footer = json.loads(footer_line)
    tick_lines = lines[1:-1]
    prefix = b"".join(lines[:-1])
    return raw, lines, header, footer, tick_lines, prefix


def verify_stream_offline(path):
    raw, lines, header, footer, tick_lines, prefix = load_stream(path)
    if header.get("r") != "header" or footer.get("r") != "footer":
        raise AssertionError("missing header/footer record markers")
    if header.get("format") != "mimita-replay-stream":
        raise AssertionError("unexpected format")
    if header.get("schema_version") != 2:
        raise AssertionError("unexpected schema version")
    actual_hash = hashlib.sha256(prefix).hexdigest()
    if actual_hash != footer.get("source_hash"):
        raise AssertionError("source hash mismatch")
    if footer.get("bytes_before_footer") != len(prefix):
        raise AssertionError("footer offset/bytes mismatch")
    ticks = []
    for line in tick_lines:
        rec = json.loads(line)
        if rec.get("r") not in ("tick", "frame"):
            raise AssertionError("unexpected record in prefix")
        ticks.append(rec.get("tick"))
    expected = header.get("start_tick", 0)
    for t in ticks:
        if t != expected:
            raise AssertionError(f"tick continuity gap at {t}, expected {expected}")
        expected += 1
    if footer.get("total_ticks") != len(ticks):
        raise AssertionError("total ticks mismatch")
    coverage = footer.get("coverage", {})
    if not coverage:
        raise AssertionError("missing coverage summary")
    present = set(footer.get("categories_present", []))
    unsupported = set(footer.get("categories_unsupported", []))
    for category, entry in coverage.items():
        status = entry.get("status")
        if status == "present":
            if category not in present or entry.get("count", 0) <= 0:
                raise AssertionError(f"present category invalid: {category}")
        elif status == "unsupported":
            if category not in unsupported or not entry.get("reason"):
                raise AssertionError(f"unsupported category lacks reason: {category}")
        elif status != "absent_supported":
            raise AssertionError(f"unknown category status {category}={status}")
    for required in ("captions", "voice_chat"):
        if required not in unsupported:
            raise AssertionError(f"{required} must be explicitly unsupported")
    details = footer.get("categories_unsupported_details", [])
    for entry in details:
        if not entry.get("reason") or not entry.get("reconstruction_plan"):
            raise AssertionError(f"unsupported detail lacks reason/plan: {entry}")
    perf = footer.get("perf", {})
    if perf.get("rss_peak_bytes", 0) <= 0:
        raise AssertionError("missing RSS measurement")
    if perf.get("flush_count", 0) <= 0:
        raise AssertionError("incremental stream did not flush")
    if perf.get("bounded_ext_ring", 0) > perf.get("ring_capacity_ticks", 3600):
        raise AssertionError("extension ring exceeded bounded ring capacity")
    return {
        "record_id": header.get("record_id"),
        "total_ticks": len(ticks),
        "bytes": len(raw),
        "source_hash": actual_hash,
        "coverage": coverage,
        "present": sorted(present),
        "unsupported": sorted(unsupported),
        "perf": perf,
    }


def prepare_mutations(source, out_dir):
    source = Path(source)
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    raw, lines, header, footer, tick_lines, prefix = load_stream(source)
    info = verify_stream_offline(source)
    # Checkpoint sidecar written by replay capture next to the recording is the
    # authoritative checkpoint source when a copied/mutated fixture is verified
    # in a later run whose journal has no checkpoint events for this record_id.
    sidecar = Path(str(source) + ".checkpoints.jsonl")
    if not sidecar.is_file():
        raise AssertionError(f"missing checkpoint sidecar next to source: {sidecar}")
    sidecar_bytes = sidecar.read_bytes()

    # 1. Raw byte flip without rehashing -> source_hash_mismatch.
    # Flip a tick outside recorded checkpoint ticks (0/60/600/...), otherwise
    # checkpoint validation correctly fails first with checkpoint_mismatch and
    # masks the source-hash mutation this fixture is meant to exercise.
    mutated_lines = list(lines)
    idx = 1 if len(mutated_lines) > 2 else 0
    for candidate in range(1, len(mutated_lines) - 1):
        try:
            record = json.loads(mutated_lines[candidate].decode("utf-8"))
        except (UnicodeDecodeError, ValueError):
            continue
        if record.get("r") != "tick":
            continue
        tick = int(record.get("tick", 0))
        if tick != 0 and tick % 60 != 0 and tick % 600 != 0:
            idx = candidate
            break
    line = bytearray(mutated_lines[idx])
    pos = line.find(b'"fov":')
    if pos >= 0:
        p = line.find(b".", pos)
        if p >= 0 and p + 1 < len(line) and chr(line[p + 1]).isdigit():
            line[p + 1] = ord("9") if line[p + 1] != ord("9") else ord("8")
        else:
            line[pos + 5] = ord("6") if line[pos + 5] != ord("6") else ord("7")
    else:
        line[-2] = ord(" ") if line[-2] != ord(" ") else ord("\t")
    mutated_lines[idx] = bytes(line)
    (out_dir / "hash_flip.replaylog.jsonl").write_bytes(b"".join(mutated_lines))

    # 2. Remove one category from footer coverage without touching prefix hash.
    footer_omit = json.loads(lines[-1])
    coverage = footer_omit.get("coverage", {})
    removed = None
    for candidate in ("damage_numbers", "particles", "actors"):
        if candidate in coverage:
            removed = candidate
            break
    if removed is None:
        raise AssertionError("no removable coverage category")
    del coverage[removed]
    if removed in footer_omit.get("categories_present", []):
        footer_omit["categories_present"].remove(removed)
    omit_bytes = b"".join(lines[:-1]) + (json.dumps(footer_omit, separators=(",", ":")) + "\n").encode()
    (out_dir / "omit_category.replaylog.jsonl").write_bytes(omit_bytes)

    # 3. Change recorded actor ID and rehash prefix -> checkpoint ID rejection.
    new_tick_lines = []
    changed = False
    for raw_line in lines[1:-1]:
        text = raw_line.decode("utf-8")
        if not changed and '"actors":[' in text:
            marker = '"id":"'
            start = text.find(marker)
            if start >= 0:
                id_start = start + len(marker)
                id_end = text.find('"', id_start)
                if id_end > id_start:
                    original_id = text[id_start:id_end]
                    text = text[:id_start] + original_id + "_mutated" + text[id_end:]
                    changed = True
        new_tick_lines.append(text.encode("utf-8"))
    if not changed:
        raise AssertionError("no actor id found to mutate")
    new_prefix = b"".join([lines[0]] + new_tick_lines)
    footer_id = json.loads(lines[-1])
    footer_id["source_hash"] = hashlib.sha256(new_prefix).hexdigest()
    footer_id["bytes_before_footer"] = len(new_prefix)
    id_bytes = new_prefix + (json.dumps(footer_id, separators=(",", ":")) + "\n").encode()
    (out_dir / "actor_id_change.replaylog.jsonl").write_bytes(id_bytes)

    # Checkpoint verification for prepared/mutated replay files must not depend
    # on the verifier's current run journal. Copy the bounded checkpoint
    # sidecar written beside the source recording to each fixture path.
    sidecar_source = Path(str(source) + ".checkpoints.jsonl")
    if sidecar_source.is_file():
        sidecar_bytes = sidecar_source.read_bytes()
        for fixture_name in ("hash_flip.replaylog.jsonl",
                             "omit_category.replaylog.jsonl",
                             "actor_id_change.replaylog.jsonl"):
            (out_dir / (fixture_name + ".checkpoints.jsonl")).write_bytes(
                sidecar_bytes)

    return info, removed


def read_events(journals):
    events = []
    for journal in journals:
        p = Path(journal)
        if not p.is_file():
            continue
        with p.open(encoding="utf-8", errors="replace") as handle:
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


def verify_journal(args):
    events = read_events(args.journal)
    started = by_name(events, "replay.record.started")
    stopped = by_name(events, "replay.record.stopped")
    checkpoints = by_name(events, "replay.record.checkpoint")
    completed = by_name(events, "replay.verify.completed")
    inspected = by_name(events, "replay.inspect.sampled")
    assert started, "replay.record.started missing"
    assert stopped, "replay.record.stopped missing"
    assert checkpoints, "replay.record.checkpoint missing"
    assert completed, "replay.verify.completed missing"
    assert inspected, "replay.inspect.sampled missing"
    assert not by_name(events, "replay.verify.failed"), "replay.verify.failed present"
    assert not by_name(events, "replay.source.rejected"), "replay.source.rejected present"
    s_fields = started[-1].get("fields", {})
    e_fields = stopped[-1].get("fields", {})
    assert s_fields.get("record_id") == e_fields.get("record_id"), "record_id mismatch"
    assert s_fields.get("schema_version") == 2
    assert s_fields.get("tick_rate") == 60
    assert e_fields.get("source_kind") in ("gameplay", "test", "creative")
    total_ticks = int(e_fields.get("total_ticks", 0))
    if args.min_ticks is not None:
        assert total_ticks >= args.min_ticks, f"total ticks {total_ticks} < {args.min_ticks}"
    path = Path(str(e_fields.get("path", "")))
    assert str(path) and path.is_file(), f"recording path missing: {path}"
    stream_info = verify_stream_offline(path)
    assert stream_info["source_hash"] == e_fields.get("source_hash"), "journal/stream hash mismatch"
    assert stream_info["total_ticks"] == total_ticks, "journal/stream tick mismatch"
    coverage = e_fields.get("coverage", {})
    assert coverage, "coverage summary missing"
    present = set(e_fields.get("categories_present", []))
    unsupported = set(e_fields.get("categories_unsupported", []))
    assert "captions" in unsupported and "voice_chat" in unsupported
    expected_categories = set(args.expect_categories) if args.expect_categories else set()
    missing = expected_categories - present - unsupported
    assert not missing, f"required categories missing from summary: {sorted(missing)}"
    for category, entry in coverage.items():
        status = entry.get("status")
        if status == "present":
            assert entry.get("count", 0) > 0, f"present category zero count: {category}"
        elif status == "unsupported":
            assert entry.get("reason") and entry.get("reconstruction_plan"), f"unsupported detail missing: {category}"
        else:
            assert status == "absent_supported" and entry.get("reason"), f"bad category status: {category}"
    detail_categories = {d.get("category") for d in e_fields.get("unsupported_details", [])}
    assert {"skeletal_full_rig", "ragdoll_joint_physics", "captions", "voice_chat"} <= detail_categories
    assert len(checkpoints) >= 2, "expected bounded checkpoints"
    verified = completed[-1].get("fields", {})
    assert verified.get("source_hash") == stream_info["source_hash"], "verified hash mismatch"
    assert verified.get("source_hash_verified") is True, "source hash not verified"
    assert verified.get("tick_continuity") is True, "tick continuity not verified"
    assert verified.get("bounded_read") is True, "verify did not use bounded stream read"
    assert int(verified.get("checkpoints_checked", 0)) >= 2, "checkpoints not compared"
    assert int(verified.get("total_ticks", 0)) == total_ticks
    duration_ms = float(verified.get("duration_ms", 0.0) or 0.0)
    assert 0.0 <= duration_ms <= 15000.0, f"verify timing out of budget: {duration_ms}ms"
    inspected_fields = inspected[-1].get("fields", {})
    assert inspected_fields.get("tick_found") is True, "inspected tick not found"
    assert inspected_fields.get("checkpoint_verified") is True, "inspected tick checkpoint not verified"
    assert inspected_fields.get("tick_verified") is True, "inspected tick not verified"
    assert inspected_fields.get("record_id") == s_fields.get("record_id"), "inspect record_id mismatch"
    perf = e_fields.get("perf", {})
    assert perf.get("rss_peak_bytes", 0) > 0, "RSS not recorded"
    assert perf.get("flush_count", 0) > 0, "no incremental flushes"
    assert perf.get("bounded_ext_ring", 0) <= perf.get("ring_capacity_ticks", 3600)
    print(json.dumps({
        "result": "PASS",
        "record_id": e_fields.get("record_id"),
        "path": str(path),
        "total_ticks": total_ticks,
        "bytes": stream_info["bytes"],
        "source_hash": stream_info["source_hash"],
        "categories_present": sorted(present),
        "categories_unsupported": sorted(unsupported),
        "checkpoints": len(checkpoints),
        "checkpoints_checked": int(verified.get("checkpoints_checked", 0)),
        "perf": perf,
    }, indent=2))
    return 0


def verify_mutation_journal(args):
    events = read_events(args.journal)
    failed = by_name(events, "replay.verify.failed")
    rejected = by_name(events, "replay.source.rejected")
    completed = by_name(events, "replay.verify.completed")
    assert len(failed) >= 4, f"expected >=4 verify failures, got {len(failed)}"
    assert len(rejected) >= 4, f"expected >=4 source rejections, got {len(rejected)}"
    assert not completed, "mutated source verified as complete"
    reasons = [str(e.get("fields", {}).get("reason", "")) for e in failed]
    joined = " | ".join(reasons)
    for expected in ("source_hash_mismatch", "category_missing", "source_missing"):
        assert expected in joined, f"expected mutation reason {expected} not found: {joined}"
    assert any(r.startswith("checkpoint_mismatch") or "actor" in r for r in reasons), (
        f"expected actor/checkpoint mutation rejection not found: {joined}")
    print(json.dumps({
        "result": "PASS",
        "verify_failures": len(failed),
        "source_rejections": len(rejected),
        "reasons": reasons,
    }, indent=2))
    return 0


def _synthetic_stream_fixture():
    header = {
        "r": "header", "format": "mimita-replay-stream", "schema_version": 2,
        "record_id": "rpl-selftest", "source_kind": "gameplay",
        "tick_rate": 60, "start_tick": 0, "map_path": "missing.glb",
        "map_identity": "missing", "config_hash": "",
    }
    tick = {
        "r": "tick", "tick": 0, "time": 0.0,
        "camera": {"position": [0, 0, 0], "rotation": [0, 0, 0], "fov": 70.0},
        "actors": [{"id": "actor_1", "position": [1, 2, 3], "weaponName": "revolver"}],
        "entities": [], "hud": [], "actorExt": [], "effects": [],
        "sounds": [], "killfeeds": [], "lifecycle": [],
    }
    coverage = {
        "actors": {"status": "present", "count": 1, "distinct_ids": 1},
        "captions": {"status": "unsupported", "count": 0, "distinct_ids": 0,
                     "reason": "No caption owner", "reconstruction_plan": "Add caption channel"},
        "voice_chat": {"status": "unsupported", "count": 0, "distinct_ids": 0,
                       "reason": "Not enabled", "reconstruction_plan": "Add voice track"},
    }
    footer = {
        "r": "footer", "record_id": "rpl-selftest", "schema_version": 2,
        "total_ticks": 1, "bytes_before_footer": 0,
        "categories_present": ["actors"], "categories_absent": [],
        "categories_unsupported": ["captions", "voice_chat"],
        "categories_unsupported_details": [
            {"category": "captions", "reason": "No caption owner", "reconstruction_plan": "Add caption channel"},
            {"category": "voice_chat", "reason": "Not enabled", "reconstruction_plan": "Add voice track"},
            {"category": "skeletal_full_rig", "reason": "6-part rig", "reconstruction_plan": "Extend rig"},
            {"category": "ragdoll_joint_physics", "reason": "corpse pose", "reconstruction_plan": "Capture joints"},
        ],
        "unsupported_details": [], "coverage": coverage,
        "perf": {"rss_peak_bytes": 1024, "flush_count": 1,
                 "bounded_ext_ring": 1, "ring_capacity_ticks": 3600},
    }
    prefix = (json.dumps(header, separators=(",", ":")) + "\n" +
              json.dumps(tick, separators=(",", ":")) + "\n").encode()
    footer["bytes_before_footer"] = len(prefix)
    footer["source_hash"] = hashlib.sha256(prefix).hexdigest()
    raw = prefix + (json.dumps(footer, separators=(",", ":")) + "\n").encode()
    return raw, footer


def _check_async_dispatch_source():
    source = (Path(__file__).resolve().parents[2] /
              "src" / "replay" / "replay-recording-commands.cpp")
    text = source.read_text(encoding="utf-8")
    assert "mimita::game::runDetached" in text, "verify/inspect not offloaded via host jobs"
    assert "gReplayCaptureIoMutex" in text, "verify/inspect I/O not serialized"
    for command in ("replay.verify_latest", "replay.verify",
                    "replay.inspect_latest", "replay.inspect"):
        marker = f'\n        "{command}",'
        start = text.find(marker)
        assert start >= 0, f"missing command registration {command}"
        end = text.find("Terminal::instance().registerCommand({", start + 1)
        block = text[start:end if end > start else len(text)]
        assert "queueReplayCaptureIo" in block, f"{command} runs synchronously on frame thread"
        direct = min([pos for pos in (
            block.find("ReplayCapture::verifyLatest("),
            block.find("ReplayCapture::verifyPath("),
            block.find("ReplayCapture::inspectPath("),
        ) if pos >= 0] or [len(block) + 1])
        queued = block.find("queueReplayCaptureIo")
        assert queued >= 0 and queued < direct, (
            f"{command} calls file-reading verify/inspect before queueing off-thread")


def self_test():
    # NIST vector check for the stdlib hash used to prepare/recompute mutations.
    assert hashlib.sha256(b"abc").hexdigest() == (
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
    _check_async_dispatch_source()
    import tempfile
    raw, footer = _synthetic_stream_fixture()
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "selftest.replaylog.jsonl"
        path.write_bytes(raw)
        info = verify_stream_offline(path)
        assert info["unsupported"] == ["captions", "voice_chat"], info["unsupported"]
        # Regression: omitting captions/voice_chat from footer coverage (the
        # coverageObject continue-before-assign bug) must fail verification.
        import copy
        broken = copy.deepcopy(footer)
        del broken["coverage"]["captions"]
        broken["categories_unsupported"].remove("captions")
        prefix = b"".join(raw.splitlines(keepends=True)[:-1])
        broken["bytes_before_footer"] = len(prefix)
        broken["source_hash"] = hashlib.sha256(prefix).hexdigest()
        bad_path = Path(tmp) / "broken.replaylog.jsonl"
        bad_path.write_bytes(prefix + (json.dumps(broken, separators=(",", ":")) + "\n").encode())
        try:
            verify_stream_offline(bad_path)
        except AssertionError as exc:
            assert "captions" in str(exc) or "unsupported" in str(exc) or "present" in str(exc)
        else:
            raise AssertionError("missing captions unsupported entry was accepted")
    print(json.dumps({"result": "PASS",
                      "self_test": "sha256+coverage_unsupported_matrix+async_dispatch_source"}))
    return 0


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("prepare-mutations")
    p.add_argument("--source", required=True)
    p.add_argument("--out-dir", default="replays/capture-tests")
    p = sub.add_parser("verify-journal")
    p.add_argument("--journal", nargs="+", required=True)
    p.add_argument("--min-ticks", type=int, default=None)
    p.add_argument("--expect-categories", nargs="*", default=[])
    p = sub.add_parser("verify-mutation-journal")
    p.add_argument("--journal", nargs="+", required=True)
    sub.add_parser("self-test")
    args = parser.parse_args()
    try:
        if args.cmd == "prepare-mutations":
            info, removed = prepare_mutations(args.source, args.out_dir)
            print(json.dumps({"result": "PASS", "source_info": info, "removed_category": removed}, indent=2))
            return 0
        if args.cmd == "verify-journal":
            return verify_journal(args)
        if args.cmd == "verify-mutation-journal":
            return verify_mutation_journal(args)
        if args.cmd == "self-test":
            return self_test()
    except AssertionError as exc:
        print(json.dumps({"result": "FAIL", "error": str(exc)}))
        return 1


if __name__ == "__main__":
    sys.exit(main())
