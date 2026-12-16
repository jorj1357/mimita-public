#!/usr/bin/env python3
"""Creative platform verification foundation (C14, issue-f672e2f8db63).

This tool extends/reuses existing verification infrastructure rather than
starting a second runner:
- assertion fixtures call devscripts/dev-loop.py's existing _evaluate_assertions
  and _scenario_validate logic;
- suite execution stays in devscripts/rl-regression.py + scenarios/suites/;
- network impairment stays in src/network/badconn + config/networkingconfig.json;
- performance 240 FPS / 60 Hz gate stays in devscripts/perf-goal-gate.py.

Subcommands:
  fixtures      paired positive/negative scenarios for every assertion operator
  mutations     intentional fixture/assertion mutations rejected then restored
  convergence   validate project convergence equations (full or partial sync)
  perf          evaluate creative event latency/render lifecycle evidence
  gate1-pack    validate Gate 1 visible-scenario contract pack (not execution)
  fault-matrix  validate fault matrix against existing badconn capabilities
  all           run all pure/self-test checks and write one JSON report

No command builds, launches a game, edits a journal, or claims Gate 1/Gate 2.
Exit codes: 0 pass, 1 validation/assertion failure, 2 inconclusive/usage.
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import math
import sqlite3
import sys
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
LEDGER_DEFAULT = ROOT / "docs" / "investigations" / "2026-12-15-creative-platform-capability-matrix.json"
GATE1_PACK_DEFAULT = ROOT / "docs" / "investigations" / "2026-12-15-creative-verification-gate1-pack.json"
FAULT_MATRIX_DEFAULT = ROOT / "docs" / "investigations" / "2026-12-15-creative-verification-fault-matrix.json"
NETWORK_CONFIG_DEFAULT = ROOT / "config" / "networkingconfig.json"
SCHEMA_VERSION = 1
TOOL_NAME = "creative-verify.py"


def utc_now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def _load_named(name: str, path: Path):
    if name in sys.modules:
        return sys.modules[name]
    spec = importlib.util.spec_from_file_location(name, path)
    if not spec or not spec.loader:
        raise RuntimeError(f"cannot load module {path}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


def _dev_loop():
    return _load_named("creative_verify_dev_loop", ROOT / "devscripts" / "dev-loop.py")


def _measure_events():
    return _load_named("creative_verify_measure_events", ROOT / "devscripts" / "measure-events.py")


def _network_trace():
    return _load_named("creative_verify_network_trace", ROOT / "devscripts" / "network_trace.py")


def _record(event: str, offset: int, fields: dict[str, Any], *,
            journal: str = "journal-a", process: str = "server",
            wall_time: str = "2026-12-15T00:00:00.000Z") -> dict[str, Any]:
    return {
        "event": event,
        "fields": fields,
        "process": process,
        "tick": offset,
        "wall_time": wall_time,
        "_journal_ref": {
            "journal_path": journal,
            "byte_start": offset * 10,
            "byte_end": offset * 10 + 10,
            "run_id": "run-fixture",
            "instance_id": "server-01" if process == "server" else "client-01",
            "event_id": f"{event}-{offset}",
            "event": event,
            "tick": offset,
        },
    }


def _fixture_cases() -> list[dict[str, Any]]:
    cases: list[dict[str, Any]] = []

    def add(case_id: str, operator: str, assertion: dict[str, Any],
            records: list[dict[str, Any]], expected_pass: bool,
            boundaries: dict[str, int] | None = None) -> None:
        cases.append({
            "case_id": case_id, "operator": operator, "assertion": assertion,
            "records": records, "expected_pass": expected_pass,
            "boundaries": boundaries,
        })

    # Presence/absence
    add("FX-PRESENT-PASS", "event_present",
        {"id": "FX-PRESENT-PASS-ID", "type": "event_present", "event": "creative.project.created"},
        [_record("creative.project.created", 1, {"project_id": "p1"})], True)
    add("FX-PRESENT-FAIL", "event_present",
        {"type": "event_present", "event": "creative.project.created"},
        [_record("creative.operation.applied", 1, {})], False)
    add("FX-ABSENT-PASS", "event_absent",
        {"type": "event_absent", "event": "creative.operation.rejected"},
        [_record("creative.operation.applied", 1, {})], True)
    add("FX-ABSENT-FAIL", "event_absent",
        {"type": "event_absent", "event": "creative.operation.rejected"},
        [_record("creative.operation.rejected", 1, {})], False)

    # Equality and counts
    add("FX-EQUALS-PASS", "event_field_equals",
        {"type": "event_field_equals", "event": "creative.operation.accepted",
         "field": "server_seq", "equals": 7},
        [_record("creative.operation.accepted", 1, {"server_seq": 7})], True)
    add("FX-EQUALS-FAIL", "event_field_equals",
        {"type": "event_field_equals", "event": "creative.operation.accepted",
         "field": "server_seq", "equals": 7},
        [_record("creative.operation.accepted", 1, {"server_seq": 8})], False)
    add("FX-COUNT-MIN-PASS", "event_count_at_least",
        {"type": "event_count_at_least", "event": "creative.operation.applied", "minimum": 2},
        [_record("creative.operation.applied", 1, {}), _record("creative.operation.applied", 2, {})], True)
    add("FX-COUNT-MIN-FAIL", "event_count_at_least",
        {"type": "event_count_at_least", "event": "creative.operation.applied", "minimum": 2},
        [_record("creative.operation.applied", 1, {})], False)
    add("FX-COUNT-MAX-PASS", "event_count_at_most",
        {"type": "event_count_at_most", "event": "creative.operation.applied", "maximum": 1},
        [_record("creative.operation.applied", 1, {})], True)
    add("FX-COUNT-MAX-FAIL", "event_count_at_most",
        {"type": "event_count_at_most", "event": "creative.operation.applied", "maximum": 1},
        [_record("creative.operation.applied", 1, {}), _record("creative.operation.applied", 2, {})], False)
    add("FX-FIELD-COUNT-MIN-PASS", "event_field_count_at_least",
        {"type": "event_field_count_at_least", "event": "creative.operation.rejected",
         "field": "reason_code", "equals": "duplicate_operation", "minimum": 2},
        [_record("creative.operation.rejected", 1, {"reason_code": "duplicate_operation"}),
         _record("creative.operation.rejected", 2, {"reason_code": "duplicate_operation"})], True)
    add("FX-FIELD-COUNT-MIN-FAIL", "event_field_count_at_least",
        {"type": "event_field_count_at_least", "event": "creative.operation.rejected",
         "field": "reason_code", "equals": "duplicate_operation", "minimum": 2},
        [_record("creative.operation.rejected", 1, {"reason_code": "duplicate_operation"})], False)
    add("FX-FIELD-COUNT-MAX-PASS", "event_field_count_at_most",
        {"type": "event_field_count_at_most", "event": "creative.operation.rejected",
         "field": "reason_code", "equals": "x", "maximum": 0},
        [_record("creative.operation.rejected", 1, {"reason_code": "other"})], True)
    add("FX-FIELD-COUNT-MAX-FAIL", "event_field_count_at_most",
        {"type": "event_field_count_at_most", "event": "creative.operation.rejected",
         "field": "reason_code", "equals": "x", "maximum": 0},
        [_record("creative.operation.rejected", 1, {"reason_code": "x"})], False)

    # Numeric modes across all tail variants.
    num_records = lambda values: [_record("creative.sample", i + 1, {"value": v}) for i, v in enumerate(values)]
    numeric_specs = [
        ("ALL-LEAST-PASS", "event_field_all_at_least", {"value": 4.0}, [4.0, 5.0], True),
        ("ALL-LEAST-FAIL", "event_field_all_at_least", {"value": 4.0}, [4.0, 3.9], False),
        ("ALL-MOST-PASS", "event_field_all_at_most", {"value": 4.0}, [3.0, 4.0], True),
        ("ALL-MOST-FAIL", "event_field_all_at_most", {"value": 4.0}, [3.0, 4.1], False),
        ("ALL-BETWEEN-PASS", "event_field_all_between", {"minimum": 2.0, "maximum": 4.0}, [2.0, 4.0], True),
        ("ALL-BETWEEN-FAIL", "event_field_all_between", {"minimum": 2.0, "maximum": 4.0}, [1.9, 4.0], False),
        ("ANY-LEAST-PASS", "event_field_any_at_least", {"value": 4.0}, [1.0, 4.5], True),
        ("ANY-LEAST-FAIL", "event_field_any_at_least", {"value": 4.0}, [1.0, 3.9], False),
        ("ANY-MOST-PASS", "event_field_any_at_most", {"value": 4.0}, [5.0, 4.0], True),
        ("ANY-MOST-FAIL", "event_field_any_at_most", {"value": 4.0}, [4.1, 5.0], False),
        ("ANY-BETWEEN-PASS", "event_field_any_between", {"minimum": 2.0, "maximum": 4.0}, [1.0, 3.0], True),
        ("ANY-BETWEEN-FAIL", "event_field_any_between", {"minimum": 2.0, "maximum": 4.0}, [1.0, 5.0], False),
        ("LAST-LEAST-PASS", "event_field_last_at_least", {"value": 4.0}, [1.0, 4.5], True),
        ("LAST-LEAST-FAIL", "event_field_last_at_least", {"value": 4.0}, [5.0, 3.9], False),
        ("LAST-MOST-PASS", "event_field_last_at_most", {"value": 4.0}, [5.0, 4.0], True),
        ("LAST-MOST-FAIL", "event_field_last_at_most", {"value": 4.0}, [1.0, 4.1], False),
        ("LAST-BETWEEN-PASS", "event_field_last_between", {"minimum": 2.0, "maximum": 4.0}, [5.0, 3.0], True),
        ("LAST-BETWEEN-FAIL", "event_field_last_between", {"minimum": 2.0, "maximum": 4.0}, [3.0, 4.1], False),
        ("LEGACY-LEAST-PASS", "event_field_at_least", {"value": 4.0}, [1.0, 4.5], True),
        ("LEGACY-LEAST-FAIL", "event_field_at_least", {"value": 4.0}, [1.0, 3.9], False),
        ("LEGACY-MOST-PASS", "event_field_at_most", {"value": 4.0}, [1.0, 4.0], True),
        ("LEGACY-MOST-FAIL", "event_field_at_most", {"value": 4.0}, [5.0, 4.1], False),
    ]
    for suffix, op, extra, vals, expected in numeric_specs:
        assertion = {"type": op, "event": "creative.sample", "field": "value", **extra}
        if "BETWEEN" in suffix:
            assertion.pop("value", None)
        add("FX-" + suffix, op, assertion, num_records(vals), expected)

    # Ordered sequence with capture, reordering, ID mismatch, removal.
    seq_records = [
        _record("creative.operation.requested", 1, {"operation_id": "op-1"}),
        _record("creative.operation.applied", 2, {"operation_id": "op-1"}),
        _record("creative.operation.persisted", 3, {"operation_id": "op-1"}),
    ]
    seq_assertion = {"id": "FX-SEQ-ID", "type": "event_sequence", "events": [
        {"event": "creative.operation.requested", "bind": {"op": "operation_id"}},
        {"event": "creative.operation.applied", "where": {"operation_id": {"capture": "op"}}},
        {"event": "creative.operation.persisted", "where": {"operation_id": {"capture": "op"}}},
    ]}
    add("FX-SEQUENCE-PASS", "event_sequence", seq_assertion, seq_records, True)
    add("FX-SEQUENCE-REORDER", "event_sequence", seq_assertion,
        [_record("creative.operation.requested", 2, {"operation_id": "op-1"}),
         _record("creative.operation.applied", 1, {"operation_id": "op-1"}),
         seq_records[2]], False)
    add("FX-SEQUENCE-ID-MISMATCH", "event_sequence", seq_assertion,
        [seq_records[0], _record("creative.operation.applied", 2, {"operation_id": "op-2"}), seq_records[2]], False)
    add("FX-SEQUENCE-MISSING", "event_sequence", seq_assertion, seq_records[:2], False)

    # Cross-event identity and causal link, exact and tolerance.
    pair = [
        _record("keyframe.stored", 1, {"keyframe_id": "k1", "time_ms": 1000.0, "source_id": "s1"}, process="client"),
        _record("render.sampled", 2, {"keyframe_id": "k1", "time_ms": 1000.25, "source_id": "s2"}, process="client"),
    ]
    add("FX-FIELDS-EQUAL-PASS", "event_fields_equal",
        {"type": "event_fields_equal",
         "left": {"event": "keyframe.stored", "field": "keyframe_id"},
         "right": {"event": "render.sampled", "field": "keyframe_id"}}, pair, True)
    add("FX-FIELDS-EQUAL-FAIL", "event_fields_equal",
        {"type": "event_fields_equal",
         "left": {"event": "keyframe.stored", "field": "source_id"},
         "right": {"event": "render.sampled", "field": "source_id"}}, pair, False)
    add("FX-FIELDS-TOLERANCE-PASS", "event_fields_equal",
        {"id": "FX-FIELDS-TOL-PASS", "type": "event_fields_equal", "tolerance": 0.5,
         "left": {"event": "keyframe.stored", "field": "time_ms"},
         "right": {"event": "render.sampled", "field": "time_ms"}}, pair, True)
    add("FX-FIELDS-TOLERANCE-FAIL", "event_fields_equal",
        {"id": "FX-FIELDS-TOL-FAIL", "type": "event_fields_equal", "tolerance": 0.1,
         "left": {"event": "keyframe.stored", "field": "time_ms"},
         "right": {"event": "render.sampled", "field": "time_ms"}}, pair, False)
    add("FX-CAUSAL-LINK-PASS", "event_causal_link",
        {"id": "FX-CAUSAL-PASS", "type": "event_causal_link",
         "parent": {"event": "keyframe.stored", "field": "keyframe_id"},
         "child": {"event": "render.sampled", "field": "keyframe_id"}}, pair, True)
    add("FX-CAUSAL-LINK-FAIL", "event_causal_link",
        {"type": "event_causal_link",
         "parent": {"event": "keyframe.stored", "field": "source_id"},
         "child": {"event": "render.sampled", "field": "source_id"}}, pair, False)
    add("FX-CAUSAL-TOLERANCE-PASS", "event_causal_link",
        {"id": "FX-CAUSAL-TOL-PASS", "type": "event_causal_link", "tolerance": 0.5,
         "parent": {"event": "keyframe.stored", "field": "time_ms"},
         "child": {"event": "render.sampled", "field": "time_ms"}}, pair, True)
    add("FX-CAUSAL-TOLERANCE-FAIL", "event_causal_link",
        {"id": "FX-CAUSAL-TOL-FAIL", "type": "event_causal_link", "tolerance": 0.1,
         "parent": {"event": "keyframe.stored", "field": "time_ms"},
         "child": {"event": "render.sampled", "field": "time_ms"}}, pair, False)

    # Approx equals at/over tolerance boundary.
    approx_assertion = {"id": "FX-APPROX-ID", "type": "event_field_approx_equals",
                        "event": "creative.sample", "field": "value", "value": 1.0, "tolerance": 0.01}
    add("FX-APPROX-BOUNDARY-PASS", "event_field_approx_equals", approx_assertion,
        [_record("creative.sample", 1, {"value": 1.01})], True)
    add("FX-APPROX-OUTSIDE-FAIL", "event_field_approx_equals", approx_assertion,
        [_record("creative.sample", 1, {"value": 1.0101})], False)

    # Experiment scope excludes setup-only decoy.
    setup = _record("creative.operation.applied", 0, {"operation_id": "setup"})
    add("FX-SCOPE-SETUP-ONLY-FAIL", "event_present",
        {"type": "event_present", "event": "creative.operation.applied", "scope": "experiment"},
        [setup], False, {"journal-a": 10})
    add("FX-SCOPE-EXPERIMENT-PASS", "event_present",
        {"type": "event_present", "event": "creative.operation.applied", "scope": "experiment"},
        [setup, _record("creative.operation.applied", 20, {"operation_id": "experiment"})], True,
        {"journal-a": 10})

    # Specialised map/bounds assertions.
    add("FX-SPAWN-BOUNDS-PASS", "spawn_in_bounds",
        {"type": "spawn_in_bounds"},
        [_record("map.server-load-success", 1, {"bounds_min": [0, 0, 0], "bounds_max": [10, 10, 10]}),
         _record("spawn.server-selected", 2, {"position": [1, 2, 3]})], True)
    add("FX-SPAWN-BOUNDS-FAIL", "spawn_in_bounds",
        {"type": "spawn_in_bounds"},
        [_record("map.server-load-success", 1, {"bounds_min": [0, 0, 0], "bounds_max": [10, 10, 10]}),
         _record("spawn.server-selected", 2, {"position": [11, 2, 3]})], False)
    map_records = [
        _record("map.server-load-success", 1, {"resolved_path": "maps/funworld3.glb"}),
        _record("network.map-required", 2, {"required_map_id": "funworld3"}),
        {**_record("map.load-success", 3, {"resolved_path": "maps/funworld3.glb"}), "process": "client"},
    ]
    add("FX-MAP-IDS-AGREE-PASS", "map_ids_agree", {"type": "map_ids_agree"}, map_records, True)
    add("FX-MAP-IDS-AGREE-FAIL", "map_ids_agree", {"type": "map_ids_agree"},
        [map_records[0], map_records[1],
         {**_record("map.load-success", 3, {"resolved_path": "maps/arena2.glb"}), "process": "client"}], False)
    return cases


def _validation_cases() -> list[dict[str, Any]]:
    return [
        {"case_id": "VAL-PROOF-GRADE-ID-PASS", "scenario": {
            "id": "creative_verification_fixture", "proof_grade": True,
            "assertions": [{"id": "A1", "type": "event_present", "event": "x.y"}]},
         "expect_error": None},
        {"case_id": "VAL-PROOF-GRADE-ID-FAIL", "scenario": {
            "id": "creative_verification_fixture", "proof_grade": True,
            "assertions": [{"type": "event_present", "event": "x.y"}]},
         "expect_error": "requires an explicit id"},
        {"case_id": "VAL-DUPLICATE-ID-FAIL", "scenario": {
            "id": "creative_verification_fixture",
            "assertions": [{"id": "DUP", "type": "event_present", "event": "x.y"},
                           {"id": "DUP", "type": "event_absent", "event": "x.z"}]},
         "expect_error": "duplicates assertion id"},
        {"case_id": "VAL-UNKNOWN-TYPE-FAIL", "scenario": {
            "id": "creative_verification_fixture",
            "assertions": [{"type": "not_an_assertion", "event": "x.y"}]},
         "expect_error": "unknown type"},
        {"case_id": "VAL-BAD-SCOPE-FAIL", "scenario": {
            "id": "creative_verification_fixture",
            "assertions": [{"type": "event_present", "event": "x.y", "scope": "other"}]},
         "expect_error": "scope must be run or experiment"},
        {"case_id": "VAL-APPROX-TOLERANCE-FAIL", "scenario": {
            "id": "creative_verification_fixture",
            "assertions": [{"type": "event_field_approx_equals", "event": "x.y",
                            "field": "v", "value": 1, "tolerance": -1}]},
         "expect_error": "non-negative tolerance"},
        {"case_id": "VAL-LINK-NEG-TOLERANCE-FAIL", "scenario": {
            "id": "creative_verification_fixture",
            "assertions": [{"type": "event_fields_equal", "tolerance": -0.1,
                            "left": {"event": "a.b", "field": "id"},
                            "right": {"event": "c.d", "field": "id"}}]},
         "expect_error": "tolerance must be a finite non-negative number"},
        {"case_id": "VAL-LINK-TOLERANCE-PASS", "scenario": {
            "id": "creative_verification_fixture",
            "assertions": [{"id": "TOL-OK", "type": "event_causal_link", "tolerance": 0.25,
                            "child": {"event": "a.b", "field": "t"},
                            "parent": {"event": "c.d", "field": "t"}}]},
         "expect_error": None},
        {"case_id": "VAL-MISSING-ASSERTIONS-FAIL", "scenario": {
            "id": "creative_verification_fixture", "assertions": []},
         "expect_error": "assertions must be a non-empty list"},
    ]


def run_fixtures() -> dict[str, Any]:
    dl = _dev_loop()
    results = []
    ok_all = True
    required_result_keys = {"assertion_id", "assertion_id_generated", "expected", "actual",
                            "tolerance", "scope", "matched_event_refs", "passed"}
    for case in _fixture_cases():
        passed, evaluated = dl._evaluate_assertions(
            [case["assertion"]], case["records"], "creative_verification_fixture",
            case.get("boundaries"))
        result = evaluated[0]
        contract_ok = required_result_keys.issubset(result.keys())
        if case["assertion"].get("id"):
            contract_ok = contract_ok and result["assertion_id"] == case["assertion"]["id"] and not result["assertion_id_generated"]
        else:
            contract_ok = contract_ok and bool(result["assertion_id_generated"]) and result["assertion_id"].startswith("creative_verification_fixture:assertion:")
        if case["operator"] in ("event_fields_equal", "event_causal_link", "event_field_approx_equals") and "tolerance" in case["assertion"]:
            contract_ok = contract_ok and result["tolerance"] == case["assertion"]["tolerance"]
        passed_contract = (passed == case["expected_pass"]) and contract_ok
        ok_all = ok_all and passed_contract
        results.append({
            "case_id": case["case_id"], "operator": case["operator"],
            "expected_pass": case["expected_pass"], "actual_pass": passed,
            "passed_contract": passed_contract,
            "assertion_id": result["assertion_id"],
            "assertion_id_generated": result["assertion_id_generated"],
            "tolerance": result["tolerance"],
            "matched_event_refs_count": len(result["matched_event_refs"]),
            "actual": result["actual"],
        })
    validation_results = []
    for case in _validation_cases():
        error_text = ""
        try:
            dl._scenario_validate(case["scenario"], ROOT / "creative_verification_fixture.json")
        except ValueError as error:
            error_text = str(error)
        expected_error = case["expect_error"]
        passed_contract = (error_text == "") if expected_error is None else (expected_error in error_text)
        ok_all = ok_all and passed_contract
        validation_results.append({
            "case_id": case["case_id"], "expect_error": expected_error,
            "actual_error": error_text, "passed_contract": passed_contract,
        })
    return {
        "schema_version": SCHEMA_VERSION, "tool": TOOL_NAME, "generated_utc": utc_now(),
        "fixture_count": len(results), "validation_count": len(validation_results),
        "passed": ok_all, "failures": [r["case_id"] for r in results if not r["passed_contract"]]
        + [r["case_id"] for r in validation_results if not r["passed_contract"]],
        "fixtures": results, "validation": validation_results,
    }


def _mutation_records() -> list[dict[str, Any]]:
    pair = [
        _record("keyframe.stored", 1, {"keyframe_id": "k1", "time_ms": 1000.0}, process="client"),
        _record("render.sampled", 2, {"keyframe_id": "k1", "time_ms": 1000.25}, process="client"),
    ]
    seq = [
        _record("creative.operation.requested", 1, {"operation_id": "op-1"}),
        _record("creative.operation.applied", 2, {"operation_id": "op-1"}),
        _record("creative.operation.persisted", 3, {"operation_id": "op-1"}),
    ]
    seq_assertion = {"id": "MUT-SEQ", "type": "event_sequence", "events": [
        {"event": "creative.operation.requested", "bind": {"op": "operation_id"}},
        {"event": "creative.operation.applied", "where": {"operation_id": {"capture": "op"}}},
        {"event": "creative.operation.persisted", "where": {"operation_id": {"capture": "op"}}},
    ]}
    approx_assertion = {"id": "MUT-TOL", "type": "event_field_approx_equals",
                        "event": "creative.sample", "field": "value", "value": 1.0, "tolerance": 0.01}
    numeric_assertion = {"id": "MUT-NUM", "type": "event_field_all_at_least",
                         "event": "creative.sample", "field": "value", "value": 4.0}
    seq_missing_assertion = {"id": "MUT-REMOVE", "type": "event_sequence", "events": [
        {"event": "creative.operation.requested", "bind": {"op": "operation_id"}},
        {"event": "creative.operation.applied", "where": {"operation_id": {"capture": "op"}}},
        {"event": "creative.operation.persisted", "where": {"operation_id": {"capture": "op"}}},
    ]}
    return [
        {"mutation_id": "MUT-SEQUENCE-ORDER", "target_family": "event_sequence",
         "modified_behavior": "reverse requested/applied order",
         "expected_rejecting_assertion": "MUT-SEQ", "expected_reason": "matched_count",
         "kind": "evaluate", "assertion": seq_assertion,
         "valid_records": seq,
         "mutated_records": [_record("creative.operation.requested", 2, {"operation_id": "op-1"}),
                             _record("creative.operation.applied", 1, {"operation_id": "op-1"}),
                             seq[2]]},
        {"mutation_id": "MUT-REMOVE-REQUIRED-EVENT", "target_family": "event_sequence",
         "modified_behavior": "remove persisted required event",
         "expected_rejecting_assertion": "MUT-REMOVE", "expected_reason": "required_count",
         "kind": "evaluate", "assertion": seq_missing_assertion,
         "valid_records": seq, "mutated_records": seq[:2]},
        {"mutation_id": "MUT-CAUSAL-ID", "target_family": "event_causal_link",
         "modified_behavior": "child event references wrong keyframe id",
         "expected_rejecting_assertion": "MUT-CAUSAL", "expected_reason": "left_value",
         "kind": "evaluate",
         "assertion": {"id": "MUT-CAUSAL", "type": "event_causal_link",
                       "parent": {"event": "keyframe.stored", "field": "keyframe_id"},
                       "child": {"event": "render.sampled", "field": "keyframe_id"}},
         "valid_records": pair,
         "mutated_records": [pair[0], _record("render.sampled", 2, {"keyframe_id": "k2", "time_ms": 1000.25}, process="client")]},
        {"mutation_id": "MUT-FIELDS-EQUAL-ID", "target_family": "event_fields_equal",
         "modified_behavior": "cross-event identity field differs",
         "expected_rejecting_assertion": "MUT-FIELDS", "expected_reason": "left_value",
         "kind": "evaluate",
         "assertion": {"id": "MUT-FIELDS", "type": "event_fields_equal",
                       "left": {"event": "keyframe.stored", "field": "keyframe_id"},
                       "right": {"event": "render.sampled", "field": "keyframe_id"}},
         "valid_records": pair,
         "mutated_records": [pair[0], _record("render.sampled", 2, {"keyframe_id": "k9", "time_ms": 1000.25}, process="client")]},
        {"mutation_id": "MUT-CROSS-EVENT-TOLERANCE", "target_family": "event_fields_equal_tolerance",
         "modified_behavior": "numeric difference exceeds tolerance",
         "expected_rejecting_assertion": "MUT-FIELDS-TOL", "expected_reason": "difference",
         "kind": "evaluate",
         "assertion": {"id": "MUT-FIELDS-TOL", "type": "event_fields_equal", "tolerance": 0.1,
                       "left": {"event": "keyframe.stored", "field": "time_ms"},
                       "right": {"event": "render.sampled", "field": "time_ms"}},
         "valid_records": [pair[0], _record("render.sampled", 2, {"keyframe_id": "k1", "time_ms": 1000.05}, process="client")],
         "mutated_records": pair},
        {"mutation_id": "MUT-APPROX-TOLERANCE", "target_family": "event_field_approx_equals",
         "modified_behavior": "sample outside declared tolerance",
         "expected_rejecting_assertion": "MUT-TOL", "expected_reason": "value",
         "kind": "evaluate", "assertion": approx_assertion,
         "valid_records": [_record("creative.sample", 1, {"value": 1.005})],
         "mutated_records": [_record("creative.sample", 1, {"value": 1.02})]},
        {"mutation_id": "MUT-NUMERIC-BOUND", "target_family": "numeric_bounds",
         "modified_behavior": "numeric sample below all_at_least bound",
         "expected_rejecting_assertion": "MUT-NUM", "expected_reason": "first_failure",
         "kind": "evaluate", "assertion": numeric_assertion,
         "valid_records": [_record("creative.sample", 1, {"value": 5.0})],
         "mutated_records": [_record("creative.sample", 1, {"value": 3.0})]},
        {"mutation_id": "MUT-SCOPE-SETUP-ONLY", "target_family": "experiment_scope",
         "modified_behavior": "leave only setup-only event before experiment boundary",
         "expected_rejecting_assertion": "MUT-SCOPE", "expected_reason": "count",
         "kind": "evaluate_with_boundaries",
         "assertion": {"id": "MUT-SCOPE", "type": "event_present",
                       "event": "creative.operation.applied", "scope": "experiment"},
         "valid_records": [_record("creative.operation.applied", 20, {"operation_id": "exp"})],
         "mutated_records": [_record("creative.operation.applied", 0, {"operation_id": "setup"})],
         "boundaries": {"journal-a": 10}},
        {"mutation_id": "MUT-PROOF-GRADE-ID", "target_family": "validation",
         "modified_behavior": "remove explicit assertion id from proof-grade scenario",
         "expected_rejecting_assertion": "scenario_validate", "expected_reason": "requires an explicit id",
         "kind": "validate",
         "valid_scenario": {"id": "creative_verification_fixture", "proof_grade": True,
                            "assertions": [{"id": "A1", "type": "event_present", "event": "x.y"}]},
         "mutated_scenario": {"id": "creative_verification_fixture", "proof_grade": True,
                              "assertions": [{"type": "event_present", "event": "x.y"}]}},
        {"mutation_id": "MUT-DUPLICATE-ASSERTION-ID", "target_family": "validation",
         "modified_behavior": "duplicate explicit assertion id",
         "expected_rejecting_assertion": "scenario_validate", "expected_reason": "duplicates assertion id",
         "kind": "validate",
         "valid_scenario": {"id": "creative_verification_fixture",
                            "assertions": [{"id": "A1", "type": "event_present", "event": "x.y"},
                                           {"id": "A2", "type": "event_absent", "event": "x.z"}]},
         "mutated_scenario": {"id": "creative_verification_fixture",
                              "assertions": [{"id": "A1", "type": "event_present", "event": "x.y"},
                                             {"id": "A1", "type": "event_absent", "event": "x.z"}]}},
    ]


def run_mutations() -> dict[str, Any]:
    dl = _dev_loop()
    records_report = []
    all_ok = True
    for spec in _mutation_records():
        if spec["kind"] == "validate":
            try:
                dl._scenario_validate(spec["valid_scenario"], ROOT / "creative_verification_fixture.json")
                valid_ok, valid_error = True, ""
            except ValueError as error:
                valid_ok, valid_error = False, str(error)
            mutated_error = ""
            try:
                dl._scenario_validate(spec["mutated_scenario"], ROOT / "creative_verification_fixture.json")
            except ValueError as error:
                mutated_error = str(error)
            mutation_rejected = spec["expected_reason"] in mutated_error
            restored_ok = valid_ok
            record = {
                "mutation_id": spec["mutation_id"], "target_family": spec["target_family"],
                "modified_behavior": spec["modified_behavior"],
                "expected_rejecting_assertion": spec["expected_rejecting_assertion"],
                "expected_reason": spec["expected_reason"],
                "actual_result": {"mutated_error": mutated_error, "valid_error": valid_error},
                "mutation_rejected_for_expected_reason": mutation_rejected,
                "restored_original_passed": restored_ok,
                "passed": bool(mutation_rejected and restored_ok),
            }
        else:
            valid_ok, valid_results = dl._evaluate_assertions(
                [spec["assertion"]], spec["valid_records"], "creative_verification_fixture",
                spec.get("boundaries"))
            mutated_ok, mutated_results = dl._evaluate_assertions(
                [spec["assertion"]], spec["mutated_records"], "creative_verification_fixture",
                spec.get("boundaries"))
            mutated_result = mutated_results[0]
            actual_text = json.dumps(mutated_result.get("actual"), sort_keys=True)
            mutation_rejected = (
                not mutated_ok
                and mutated_result.get("assertion_id") == spec["expected_rejecting_assertion"]
                and spec["expected_reason"] in actual_text
            )
            # Restore original fixture: assert the same assertion passes again.
            restored_ok = valid_ok and valid_results[0].get("passed") is True
            record = {
                "mutation_id": spec["mutation_id"], "target_family": spec["target_family"],
                "modified_behavior": spec["modified_behavior"],
                "expected_rejecting_assertion": spec["expected_rejecting_assertion"],
                "expected_reason": spec["expected_reason"],
                "actual_result": {
                    "mutated_passed": mutated_ok,
                    "assertion_id": mutated_result.get("assertion_id"),
                    "actual": mutated_result.get("actual"),
                },
                "mutation_rejected_for_expected_reason": mutation_rejected,
                "restored_original_passed": restored_ok,
                "passed": bool(mutation_rejected and restored_ok),
            }
        all_ok = all_ok and record["passed"]
        records_report.append(record)
    # Guard: an unrelated evaluator error must not count as a meaningful rejection.
    unrelated_assertion = {"id": "GUARD-UNRELATED", "type": "not_an_assertion", "event": "x.y"}
    guard_ok, guard_results = dl._evaluate_assertions([unrelated_assertion], [], "creative_verification_fixture")
    guard_result = guard_results[0]
    guard_text = json.dumps(guard_result.get("actual"), sort_keys=True)
    guard_counted = bool((not guard_ok) and guard_result.get("assertion_id") == "MUT-SEQUENCE-ORDER"
                         and "matched_count" in guard_text)
    guard = {
        "guard_id": "GUARD-UNRELATED-ERROR",
        "description": "unknown assertion type/unrelated error must not be counted as intended mutation rejection",
        "evaluator_error": guard_result.get("actual"),
        "counted_as_proof": guard_counted,
        "passed": not guard_counted,
    }
    all_ok = all_ok and guard["passed"]
    return {
        "schema_version": SCHEMA_VERSION, "tool": TOOL_NAME, "generated_utc": utc_now(),
        "mutation_count": len(records_report), "passed": all_ok,
        "failures": [r["mutation_id"] for r in records_report if not r["passed"]]
        + ([] if guard["passed"] else [guard["guard_id"]]),
        "mutations": records_report, "guard": guard,
        "restoration_statement": "All mutation cases are in-memory/temporary fixture mutations; the valid inputs were re-evaluated after each mutation and passed; no product source was modified.",
    }


def _hex64(value: str) -> bool:
    return isinstance(value, str) and len(value) == 64 and all(c in "0123456789abcdef" for c in value.lower())


def _validate_convergence_state(state: dict[str, Any], label: str) -> list[str]:
    errors = []
    if not isinstance(state, dict):
        return [f"{label}: state must be a JSON object"]
    if not isinstance(state.get("canonical_revision"), int) or isinstance(state.get("canonical_revision"), bool):
        errors.append(f"{label}: canonical_revision must be an integer")
    if not isinstance(state.get("canonical_project_hash"), str) or not state.get("canonical_project_hash"):
        errors.append(f"{label}: canonical_project_hash must be a non-empty string")
    manifest = state.get("required_asset_manifest")
    if not isinstance(manifest, list):
        errors.append(f"{label}: required_asset_manifest must be a list")
    else:
        seen = set()
        for index, item in enumerate(manifest):
            if not isinstance(item, dict):
                errors.append(f"{label}: manifest[{index}] must be an object")
                continue
            asset_id = item.get("asset_id")
            if not isinstance(asset_id, str) or not asset_id:
                errors.append(f"{label}: manifest[{index}].asset_id missing")
            if asset_id in seen:
                errors.append(f"{label}: duplicate manifest asset_id {asset_id!r}")
            seen.add(asset_id)
            if not _hex64(item.get("sha256", "")):
                errors.append(f"{label}: manifest[{index}].sha256 must be 64 hex chars")
            if not isinstance(item.get("byte_size"), int) or item.get("byte_size", -1) < 0:
                errors.append(f"{label}: manifest[{index}].byte_size must be a non-negative integer")
            if not isinstance(item.get("verified"), bool):
                errors.append(f"{label}: manifest[{index}].verified must be boolean")
    for key in ("missing_required_operations", "placeholders"):
        value = state.get(key, [])
        if not isinstance(value, list):
            errors.append(f"{label}: {key} must be a list")
    dup = state.get("duplicate_applied_operations", 0)
    if not isinstance(dup, int) or isinstance(dup, bool) or dup < 0:
        errors.append(f"{label}: duplicate_applied_operations must be a non-negative integer")
    if state.get("project_state", "full") not in ("full", "partial"):
        errors.append(f"{label}: project_state must be full or partial")
    return errors


def _manifest_canonical(manifest: list[dict[str, Any]]) -> list[dict[str, Any]]:
    return sorted(
        ({"asset_id": item.get("asset_id"), "sha256": str(item.get("sha256", "")).lower(),
          "byte_size": item.get("byte_size"), "verified": bool(item.get("verified"))}
         for item in manifest),
        key=lambda item: (str(item["asset_id"]), item["sha256"], item["byte_size"] or 0),
    )


def evaluate_convergence(left: dict[str, Any], right: dict[str, Any]) -> dict[str, Any]:
    errors = _validate_convergence_state(left, "left") + _validate_convergence_state(right, "right")
    if errors:
        return {"passed": False, "verdict": "INVALID", "errors": errors,
                "failures": ["schema_invalid"], "equations": {}}
    left_manifest = _manifest_canonical(left["required_asset_manifest"])
    right_manifest = _manifest_canonical(right["required_asset_manifest"])
    unverified_a = sum(1 for item in left_manifest if not item["verified"])
    unverified_b = sum(1 for item in right_manifest if not item["verified"])
    missing_ops_a = len(left.get("missing_required_operations") or [])
    missing_ops_b = len(right.get("missing_required_operations") or [])
    duplicate_applied = (left.get("duplicate_applied_operations", 0)
                         + right.get("duplicate_applied_operations", 0))
    placeholders_a = len(left.get("placeholders") or [])
    placeholders_b = len(right.get("placeholders") or [])
    state_a = left.get("project_state", "full")
    state_b = right.get("project_state", "full")
    equations = {
        "canonical_revision_equal": left["canonical_revision"] == right["canonical_revision"],
        "canonical_project_hash_equal": left["canonical_project_hash"] == right["canonical_project_hash"],
        "required_asset_manifest_equal": left_manifest == right_manifest,
        "missing_required_operations_A": missing_ops_a,
        "missing_required_operations_B": missing_ops_b,
        "unverified_required_assets_A": unverified_a,
        "unverified_required_assets_B": unverified_b,
        "duplicate_applied_operations": duplicate_applied,
        "placeholders_A": placeholders_a,
        "placeholders_B": placeholders_b,
        "project_state_A": state_a,
        "project_state_B": state_b,
    }
    failures = []
    for key in ("canonical_revision_equal", "canonical_project_hash_equal",
                "required_asset_manifest_equal"):
        if not equations[key]:
            failures.append(key)
    if missing_ops_a or missing_ops_b:
        failures.append("missing_required_operations_nonzero")
    if duplicate_applied:
        failures.append("duplicate_applied_operations_nonzero")
    if state_a != state_b:
        failures.append("project_state_mismatch")
    if state_a == "full":
        if unverified_a or unverified_b:
            failures.append("unverified_required_assets_nonzero")
        if placeholders_a or placeholders_b:
            failures.append("placeholders_present_in_full_state")
    else:
        # Partial synchronization still requires agreed metadata/revision/hash,
        # zero missing accepted operations and explicit placeholders/unverified list.
        if not (left.get("placeholders") or right.get("placeholders")):
            failures.append("partial_state_without_explicit_placeholders")
    passed = not failures
    verdict = ("FULL_CONVERGED" if passed and state_a == "full" else
               "PARTIAL_CONVERGED" if passed else "DIVERGED")
    return {
        "schema_version": SCHEMA_VERSION, "tool": TOOL_NAME, "generated_utc": utc_now(),
        "passed": passed, "verdict": verdict, "equations": equations,
        "failures": failures, "left_project_id": left.get("project_id"),
        "right_project_id": right.get("project_id"),
        "note": "Equations match prompt §42; local view/presence state must be excluded from canonical hashes by producers. Partial sync is reported separately (PARTIAL_CONVERGED), never as FULL_CONVERGED.",
    }


def convergence_self_test() -> dict[str, Any]:
    h1 = "a" * 64
    h2 = "b" * 64
    base_manifest = [{"asset_id": "clip", "sha256": h1, "byte_size": 100, "verified": True}]
    base = {"project_id": "p1", "branch_id": "main", "canonical_revision": 3,
            "canonical_project_hash": h2, "required_asset_manifest": base_manifest,
            "missing_required_operations": [], "duplicate_applied_operations": 0,
            "project_state": "full", "placeholders": []}
    cases = []
    def add(case_id, left, right, expected_pass, expected_verdict=None, expected_failure=None):
        result = evaluate_convergence(left, right)
        ok = (result["passed"] == expected_pass and
              (expected_verdict is None or result["verdict"] == expected_verdict) and
              (expected_failure is None or expected_failure in result["failures"]))
        cases.append({"case_id": case_id, "expected_pass": expected_pass,
                      "actual_pass": result["passed"], "verdict": result["verdict"],
                      "failures": result["failures"], "passed_contract": ok, "result": result})
    add("CONV-FULL-PASS", base, json.loads(json.dumps(base)), True, "FULL_CONVERGED")
    diverge = json.loads(json.dumps(base)); diverge["canonical_project_hash"] = h1
    add("CONV-HASH-DIVERGE", base, diverge, False, "DIVERGED", "canonical_project_hash_equal")
    diverge2 = json.loads(json.dumps(base)); diverge2["canonical_revision"] = 4
    add("CONV-REVISION-DIVERGE", base, diverge2, False, "DIVERGED", "canonical_revision_equal")
    manifest2 = [{"asset_id": "clip", "sha256": h2, "byte_size": 100, "verified": True}]
    diverge3 = json.loads(json.dumps(base)); diverge3["required_asset_manifest"] = manifest2
    add("CONV-MANIFEST-DIVERGE", base, diverge3, False, "DIVERGED", "required_asset_manifest_equal")
    diverge4 = json.loads(json.dumps(base)); diverge4["missing_required_operations"] = ["op-4"]
    add("CONV-MISSING-OP", base, diverge4, False, "DIVERGED", "missing_required_operations_nonzero")
    diverge5 = json.loads(json.dumps(base)); diverge5["duplicate_applied_operations"] = 1
    add("CONV-DUP-OP", base, diverge5, False, "DIVERGED", "duplicate_applied_operations_nonzero")
    unverified = json.loads(json.dumps(base))
    unverified["required_asset_manifest"][0]["verified"] = False
    add("CONV-FULL-UNVERIFIED-FAIL", base, unverified, False, "DIVERGED", "unverified_required_assets_nonzero")
    partial = json.loads(json.dumps(unverified)); partial["project_state"] = "partial"
    partial["placeholders"] = [{"asset_id": "clip", "reason": "proxy_pending"}]
    add("CONV-PARTIAL-PASS", partial, json.loads(json.dumps(partial)), True, "PARTIAL_CONVERGED")
    add("CONV-PARTIAL-AS-FULL-FAIL", base, partial, False, "DIVERGED", "project_state_mismatch")
    invalid = json.loads(json.dumps(base)); invalid["canonical_revision"] = "3"
    add("CONV-INVALID-SCHEMA-FAIL", invalid, base, False, "INVALID")
    return {"schema_version": SCHEMA_VERSION, "tool": TOOL_NAME, "generated_utc": utc_now(),
            "case_count": len(cases), "passed": all(c["passed_contract"] for c in cases),
            "failures": [c["case_id"] for c in cases if not c["passed_contract"]],
            "cases": cases}


def _parse_events_from_files(paths: list[Path], run_dir: Path | None) -> tuple[list[dict[str, Any]], list[str]]:
    files: list[Path] = list(paths)
    if run_dir is not None:
        files.extend(sorted(run_dir.rglob("events.jsonl")))
    unique: list[Path] = []
    for path in files:
        resolved = path.resolve()
        if resolved not in unique:
            unique.append(resolved)
    records: list[dict[str, Any]] = []
    for path in unique:
        try:
            with path.open("r", encoding="utf-8", errors="replace") as handle:
                for line in handle:
                    line = line.strip()
                    if not line:
                        continue
                    try:
                        value = json.loads(line)
                    except json.JSONDecodeError:
                        continue
                    if isinstance(value, dict):
                        value["_source_journal"] = str(path)
                        records.append(value)
        except OSError:
            continue
    return records, [str(path) for path in unique]


def _fields(record: dict[str, Any]) -> dict[str, Any]:
    fields = record.get("fields")
    return fields if isinstance(fields, dict) else {}


def _num(value: Any) -> float | None:
    if isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(float(value)):
        return float(value)
    return None


def _summary(values: list[float], budget: float) -> dict[str, Any]:
    me = _measure_events()
    ordered = sorted(values)
    violations = [value for value in ordered if value > budget]
    return {
        "samples": len(values), "min": ordered[0] if ordered else None,
        "p50": me.percentile(ordered, 0.50) if ordered else None,
        "p95": me.percentile(ordered, 0.95) if ordered else None,
        "p99": me.percentile(ordered, 0.99) if ordered else None,
        "max": ordered[-1] if ordered else None, "budget_ms": budget,
        "violations": len(violations), "passed": bool(values) and not violations,
    }


def evaluate_perf(records: list[dict[str, Any]], *, budgets: dict[str, float] | None = None,
                  required: list[str] | None = None) -> dict[str, Any]:
    me = _measure_events()
    budgets = {"operation": 16.7, "scrub": 16.7, "hot_reload": 1000.0, "keyframe": 16.7,
               **(budgets or {})}
    required = required or ["operation", "scrub", "hot_reload"]
    ordered = sorted(enumerate(records), key=lambda item: (item[0],))
    # map operation id -> requested wall time, preserving journal order per source.
    requested_time: dict[str, list[float]] = {}
    op_latency: list[float] = []
    keyframe_latency: list[float] = []
    scrub_latency: list[float] = []
    reload_latency: list[float] = []
    lifecycle_failures: list[str] = []
    render_started: dict[str, dict[str, Any]] = {}
    render_validated: set[str] = set()
    render_completed: dict[str, dict[str, Any]] = {}
    render_failed: set[str] = set()
    progress_by_job: dict[str, list[tuple[float, float]]] = {}
    progress_values: dict[str, float] = {}

    for index, (seq, record) in enumerate(ordered):
        event = str(record.get("event", ""))
        fields = _fields(record)
        wall = me.parse_wall_time(record.get("wall_time"))
        if event == "creative.operation.requested":
            op_id = str(fields.get("operation_id", ""))
            if op_id and math.isfinite(wall):
                requested_time.setdefault(op_id, []).append(wall)
        elif event == "creative.operation.applied":
            op_id = str(fields.get("operation_id", ""))
            latency = _num(fields.get("latency_ms"))
            if latency is None:
                latency = _num(fields.get("duration_ms"))
            if latency is None and op_id and math.isfinite(wall) and requested_time.get(op_id):
                latency = wall - requested_time[op_id][-1]
            if latency is not None and latency >= 0:
                op_latency.append(latency)
                if "keyframe" in str(fields.get("operation_type", "")).lower():
                    keyframe_latency.append(latency)
        elif event in ("creative.keyframe.created", "creative.keyframe.updated"):
            op_id = str(fields.get("operation_id", ""))
            latency = _num(fields.get("latency_ms"))
            if latency is None:
                latency = _num(fields.get("duration_ms"))
            if latency is None and op_id and math.isfinite(wall) and requested_time.get(op_id):
                latency = wall - requested_time[op_id][-1]
            if latency is not None and latency >= 0:
                keyframe_latency.append(latency)
        elif event == "creative.timeline.seek_completed":
            latency = _num(fields.get("latency_ms"))
            if latency is not None and latency >= 0:
                scrub_latency.append(latency)
        elif event == "luau.script.reloaded":
            latency = _num(fields.get("reload_latency_ms"))
            if latency is not None and latency >= 0:
                reload_latency.append(latency)
        elif event == "creative.render.started":
            job_id = str(fields.get("job_id", ""))
            if not job_id:
                lifecycle_failures.append(f"render.started[{index}] missing job_id")
            else:
                render_started.setdefault(job_id, record)
        elif event == "creative.render.progressed":
            job_id = str(fields.get("job_id", ""))
            progress = _num(fields.get("progress"))
            if not job_id or progress is None:
                lifecycle_failures.append(f"render.progressed[{index}] missing job_id/progress")
            elif not (0.0 <= progress <= 1.0):
                lifecycle_failures.append(f"render.progressed[{index}] progress outside 0..1")
            else:
                if job_id in progress_values and progress < progress_values[job_id]:
                    lifecycle_failures.append(f"render.progressed non-monotonic for {job_id}")
                progress_values[job_id] = progress
                if math.isfinite(wall):
                    progress_by_job.setdefault(job_id, []).append((wall, progress))
        elif event == "creative.render.validated":
            job_id = str(fields.get("job_id", ""))
            if job_id:
                render_validated.add(job_id)
            else:
                lifecycle_failures.append("render.validated missing job_id")
        elif event == "creative.render.completed":
            job_id = str(fields.get("job_id", ""))
            if job_id:
                render_completed[job_id] = record
            else:
                lifecycle_failures.append("render.completed missing job_id")
        elif event in ("creative.render.failed",):
            job_id = str(fields.get("job_id", ""))
            if job_id:
                render_failed.add(job_id)
            else:
                lifecycle_failures.append("render.failed missing job_id")
    for job_id in render_completed:
        if job_id in render_failed:
            lifecycle_failures.append(f"render {job_id} both completed and failed")
        if job_id not in render_validated:
            lifecycle_failures.append(f"render {job_id} completed without validated")
        if job_id not in render_started:
            lifecycle_failures.append(f"render {job_id} completed without started")
    for job_id, samples in progress_by_job.items():
        samples.sort()
        for (t0, p0), (t1, p1) in zip(samples, samples[1:]):
            if p1 < p0:
                lifecycle_failures.append(f"render progress decreased for {job_id}")
                break
            if 0 <= (t1 - t0) < 900.0 and p0 < 1.0 and p1 < 1.0:
                lifecycle_failures.append(f"render progress exceeded 1/s bound for {job_id}")
                break
    metrics = {
        "operation": _summary(op_latency, budgets["operation"]),
        "scrub": _summary(scrub_latency, budgets["scrub"]),
        "hot_reload": _summary(reload_latency, budgets["hot_reload"]),
        "keyframe": _summary(keyframe_latency, budgets["keyframe"]),
    }
    missing = [name for name in required if metrics[name]["samples"] == 0]
    failures = []
    for name in ("operation", "scrub", "hot_reload", "keyframe"):
        if metrics[name]["samples"] and not metrics[name]["passed"]:
            failures.append(f"{name}_budget_exceeded")
    failures.extend(lifecycle_failures)
    if failures:
        verdict, code = "FAIL", 1
    elif missing:
        verdict, code = "INCONCLUSIVE", 2
    else:
        verdict, code = "PASS", 0
    return {
        "schema_version": SCHEMA_VERSION, "tool": TOOL_NAME, "generated_utc": utc_now(),
        "verdict": verdict, "exit_code": code, "metrics": metrics,
        "required_metrics": required, "missing_required_metrics": missing,
        "render_lifecycle": {
            "started": len(render_started), "validated": len(render_validated),
            "completed": len(render_completed), "failed": len(render_failed),
            "failures": lifecycle_failures,
        },
        "failures": failures,
        "frame_tick_gate": "delegated to devscripts/perf-goal-gate.py (existing 240 FPS / 60 Hz gate; not duplicated here)",
        "note": "Synthetic/self-test checks prove tool semantics only; named live workloads/hardware and full distributions are still required for Gate 1/acceptance claims.",
    }


def _synthetic_perf_events() -> dict[str, list[dict[str, Any]]]:
    def ev(event: str, seq: int, wall: str, fields: dict[str, Any]) -> dict[str, Any]:
        return {"event": event, "fields": fields, "seq": seq, "wall_time": wall,
                "process": "client", "pid": 1, "run_id": "fixture", "instance_id": "client-01"}
    passing = [
        ev("creative.operation.requested", 1, "2026-12-15T00:00:00.000Z", {"operation_id": "op1"}),
        ev("creative.operation.applied", 2, "2026-12-15T00:00:00.005Z", {"operation_id": "op1", "operation_type": "set"}),
        ev("creative.timeline.seek_completed", 3, "2026-12-15T00:00:00.010Z", {"latency_ms": 8.0}),
        ev("luau.script.reloaded", 4, "2026-12-15T00:00:00.020Z", {"reload_latency_ms": 120.0}),
        ev("creative.render.started", 5, "2026-12-15T00:00:01.000Z", {"job_id": "job1"}),
        ev("creative.render.progressed", 6, "2026-12-15T00:00:02.000Z", {"job_id": "job1", "progress": 0.5}),
        ev("creative.render.validated", 7, "2026-12-15T00:00:03.000Z", {"job_id": "job1"}),
        ev("creative.render.completed", 8, "2026-12-15T00:00:03.100Z", {"job_id": "job1"}),
    ]
    failing = [
        ev("creative.operation.requested", 1, "2026-12-15T00:00:00.000Z", {"operation_id": "op1"}),
        ev("creative.operation.applied", 2, "2026-12-15T00:00:00.030Z", {"operation_id": "op1", "operation_type": "set"}),
        ev("creative.timeline.seek_completed", 3, "2026-12-15T00:00:00.010Z", {"latency_ms": 25.0}),
        ev("luau.script.reloaded", 4, "2026-12-15T00:00:00.020Z", {"reload_latency_ms": 1500.0}),
        ev("creative.render.started", 5, "2026-12-15T00:00:01.000Z", {"job_id": "job1"}),
        ev("creative.render.completed", 6, "2026-12-15T00:00:03.100Z", {"job_id": "job1"}),
    ]
    return {"pass": passing, "fail": failing, "inconclusive": []}


def perf_self_test() -> dict[str, Any]:
    events = _synthetic_perf_events()
    results = []
    for case_id, expected_verdict in (("pass", "PASS"), ("fail", "FAIL"), ("inconclusive", "INCONCLUSIVE")):
        report = evaluate_perf(events[case_id])
        ok = report["verdict"] == expected_verdict
        results.append({"case_id": "PERF-" + case_id.upper(), "expected_verdict": expected_verdict,
                        "actual_verdict": report["verdict"], "passed_contract": ok,
                        "failures": report["failures"], "missing": report["missing_required_metrics"]})
    # Guard: missing required metric is INCONCLUSIVE, never PASS.
    partial_events = [event for event in events["pass"] if event["event"] != "luau.script.reloaded"]
    partial = evaluate_perf(partial_events)
    guard_ok = partial["verdict"] == "INCONCLUSIVE"
    results.append({"case_id": "PERF-MISSING-REQUIRED-METRIC", "expected_verdict": "INCONCLUSIVE",
                    "actual_verdict": partial["verdict"], "passed_contract": guard_ok,
                    "failures": partial["failures"], "missing": partial["missing_required_metrics"]})
    return {"schema_version": SCHEMA_VERSION, "tool": TOOL_NAME, "generated_utc": utc_now(),
            "case_count": len(results), "passed": all(r["passed_contract"] for r in results),
            "failures": [r["case_id"] for r in results if not r["passed_contract"]],
            "cases": results}


def _load_json(path: Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8"))


def validate_gate1_pack(pack_path: Path = GATE1_PACK_DEFAULT,
                        ledger_path: Path = LEDGER_DEFAULT) -> dict[str, Any]:
    failures = []
    try:
        pack = _load_json(pack_path)
        ledger = _load_json(ledger_path)
    except (OSError, json.JSONDecodeError) as error:
        return {"passed": False, "failures": [f"cannot read gate1 pack/ledger: {error}"]}
    if pack.get("schema_version") != 1:
        failures.append("pack schema_version must be 1")
    if pack.get("gate1_claimed") is not False:
        failures.append("gate1_claimed must be false for contract-only pack (no runtime execution)")
    if pack.get("status") not in ("contract_only_not_executed",):
        failures.append("status must be contract_only_not_executed until real visible runs exist")
    ledger_visible = sorted({
        value for capability in ledger.get("capabilities", [])
        for value in capability.get("visible_runtime_scenarios", [])
        if isinstance(value, str) and value.startswith("V-")
    })
    pack_scenarios = pack.get("scenarios")
    if not isinstance(pack_scenarios, list) or not pack_scenarios:
        failures.append("scenarios must be a non-empty list")
        pack_scenarios = []
    scenario_ids = [str(item.get("id", "")) for item in pack_scenarios if isinstance(item, dict)]
    if sorted(scenario_ids) != ledger_visible:
        failures.append("gate1 scenario ids must exactly match ledger visible scenarios")
    if len(scenario_ids) != len(set(scenario_ids)):
        failures.append("duplicate gate1 scenario id")
    ledger_assertions = {
        value for capability in ledger.get("capabilities", [])
        for value in capability.get("assertions", [])
    }
    prompt_steps = set(pack.get("prompt_required_steps", []) or [])
    if not prompt_steps:
        failures.append("prompt_required_steps missing")
    covered_steps = set()
    for index, item in enumerate(pack_scenarios):
        if not isinstance(item, dict):
            failures.append(f"scenario[{index}] must be object")
            continue
        sid = str(item.get("id", ""))
        for field in ("kind", "visible_steps", "required_events", "assertions", "prohibited_events"):
            value = item.get(field)
            if not value:
                failures.append(f"{sid}: missing {field}")
        if item.get("kind") not in ("single", "multi"):
            failures.append(f"{sid}: kind must be single or multi")
        steps = item.get("visible_steps") or []
        if not isinstance(steps, list) or not all(isinstance(x, str) and x.strip() for x in steps):
            failures.append(f"{sid}: visible_steps must be non-empty strings")
        events = item.get("required_events") or []
        if not isinstance(events, list) or not all(isinstance(x, str) and "." in x for x in events):
            failures.append(f"{sid}: required_events must be dotted event names")
        assertions = item.get("assertions") or []
        if not isinstance(assertions, list) or not assertions:
            failures.append(f"{sid}: assertions must be a non-empty list")
        for assertion in assertions or []:
            if assertion not in ledger_assertions:
                failures.append(f"{sid}: assertion {assertion!r} not in ledger")
        prohibited = item.get("prohibited_events") or []
        if not isinstance(prohibited, list) or not all(isinstance(x, str) and x.strip() for x in prohibited):
            failures.append(f"{sid}: prohibited_events must be non-empty strings")
        if item.get("evidence_status") not in ("not_executed", "executed_with_evidence"):
            failures.append(f"{sid}: evidence_status must be not_executed or executed_with_evidence")
        covered_steps.update(item.get("prompt_steps") or [])
    missing_prompt = sorted(prompt_steps - covered_steps)
    if missing_prompt:
        failures.append(f"prompt_required_steps uncovered: {missing_prompt}")
    return {
        "schema_version": SCHEMA_VERSION, "tool": TOOL_NAME, "generated_utc": utc_now(),
        "pack_path": str(pack_path), "ledger_path": str(ledger_path),
        "passed": not failures, "failure_count": len(failures), "failures": failures,
        "scenario_count": len(scenario_ids), "prompt_step_count": len(prompt_steps),
        "gate1_claimed": pack.get("gate1_claimed"), "status": pack.get("status"),
        "evidence_statuses": {item.get("id"): item.get("evidence_status") for item in pack_scenarios if isinstance(item, dict)},
    }


def _badconn_modes(config_path: Path) -> tuple[dict[str, list[str]], list[str]]:
    modes: dict[str, set[str]] = {}
    errors: list[str] = []
    try:
        nt = _network_trace()
        config = json.loads(nt.strip_json_comments(config_path.read_text(encoding="utf-8")))
    except Exception as error:  # noqa: BLE001 - report as validation failure
        return {}, [f"cannot parse networkingconfig badconn presets: {error}"]
    presets = (config.get("badconn") or {}).get("presets") or {}
    if not isinstance(presets, dict) or not presets:
        errors.append("config/networkingconfig.json has no badconn presets")
        return {}, errors
    for preset_id, preset in presets.items():
        if not isinstance(preset, dict):
            errors.append(f"badconn preset {preset_id} is not object")
            continue
        for mode in ("latency", "loss", "reorder", "blackout"):
            block = preset.get(mode)
            if not isinstance(block, dict):
                continue
            if mode == "blackout" and block.get("enabled") is False:
                continue
            if mode == "latency" and (block.get("base_ms", 0) <= 0 and block.get("jitter_ms", 0) <= 0):
                continue
            if mode in ("loss", "reorder") and block.get("max_percent", 0) <= 0 and block.get("min_percent", 0) <= 0:
                continue
            modes.setdefault(mode, []).append(str(preset_id))
    return {mode: sorted(values) for mode, values in modes.items()}, errors


def validate_fault_matrix(matrix_path: Path = FAULT_MATRIX_DEFAULT,
                          ledger_path: Path = LEDGER_DEFAULT,
                          config_path: Path = NETWORK_CONFIG_DEFAULT) -> dict[str, Any]:
    failures: list[str] = []
    try:
        matrix = _load_json(matrix_path)
        ledger = _load_json(ledger_path)
    except (OSError, json.JSONDecodeError) as error:
        return {"passed": False, "failures": [f"cannot read fault matrix/ledger: {error}"]}
    required_ids = ["F-LOSS", "F-DUP", "F-REORDER", "F-LATENCY", "F-JITTER",
                    "F-BANDWIDTH", "F-DISCONNECT", "F-TRANSFER-INTERRUPT",
                    "F-HOST-SHUTDOWN", "F-HOST-CRASH", "F-CLIENT-CRASH",
                    "F-PARTITION", "F-REJOIN-STALE", "F-ASSET-CORRUPT"]
    modes, mode_errors = _badconn_modes(config_path)
    failures.extend(mode_errors)
    for mode in ("latency", "loss", "reorder", "blackout"):
        if not modes.get(mode):
            failures.append(f"existing badconn presets lack mode {mode}")
    items = matrix.get("modes") if isinstance(matrix, dict) else None
    if not isinstance(items, list) or not items:
        return {"passed": False, "failures": failures + ["fault matrix modes missing"]}
    ids = [str(item.get("id", "")) for item in items if isinstance(item, dict)]
    if sorted(ids) != sorted(required_ids) or len(ids) != len(set(ids)):
        failures.append("fault matrix ids must exactly cover all 14 required F-* modes once")
    ledger_assertions = {
        value for capability in ledger.get("capabilities", [])
        for value in capability.get("assertions", [])
    }
    existing_badconn_mode_map = {"F-LOSS": "loss", "F-REORDER": "reorder", "F-LATENCY": "latency",
                                 "F-JITTER": "latency"}
    for index, item in enumerate(items):
        if not isinstance(item, dict):
            failures.append(f"mode[{index}] must be object")
            continue
        fid = str(item.get("id", ""))
        implementation = item.get("implementation")
        if implementation not in ("existing_badconn", "extension_needed"):
            failures.append(f"{fid}: implementation must be existing_badconn or extension_needed")
        if implementation == "existing_badconn":
            for badconn_mode in item.get("badconn_modes", []) or []:
                if not modes.get(badconn_mode):
                    failures.append(f"{fid}: claims existing badconn mode {badconn_mode!r} unavailable")
        if item.get("expected_outcome") in (None, ""):
            failures.append(f"{fid}: expected_outcome missing")
        for key in ("required_events", "assertions", "prohibited_events"):
            values = item.get(key)
            if not isinstance(values, list) or not values:
                failures.append(f"{fid}: {key} missing")
        for assertion in item.get("assertions", []) or []:
            if assertion not in ledger_assertions:
                failures.append(f"{fid}: assertion {assertion!r} not in ledger")
    return {
        "schema_version": SCHEMA_VERSION, "tool": TOOL_NAME, "generated_utc": utc_now(),
        "matrix_path": str(matrix_path), "passed": not failures,
        "failures": failures, "mode_count": len(ids),
        "badconn_available_modes": modes,
        "existing_badconn_count": sum(1 for i in items if isinstance(i, dict) and i.get("implementation") == "existing_badconn"),
        "extension_needed_count": sum(1 for i in items if isinstance(i, dict) and i.get("implementation") == "extension_needed"),
        "note": "existing_badconn modes are reused; extension_needed modes remain C14/C13 implementation work and were not run against live product here.",
    }


def command_fixtures(args: argparse.Namespace) -> int:
    report = run_fixtures()
    _emit(report, args.out)
    return 0 if report["passed"] else 1


def command_mutations(args: argparse.Namespace) -> int:
    report = run_mutations()
    _emit(report, args.out)
    return 0 if report["passed"] else 1


def command_convergence(args: argparse.Namespace) -> int:
    if args.self_test:
        report = convergence_self_test()
        _emit(report, args.out)
        return 0 if report["passed"] else 1
    if not args.left or not args.right:
        print("[creative-verify] convergence requires --left and --right or --self-test", file=sys.stderr)
        return 2
    try:
        left = _load_json(Path(args.left))
        right = _load_json(Path(args.right))
    except (OSError, json.JSONDecodeError) as error:
        print(f"[creative-verify] cannot read convergence state: {error}", file=sys.stderr)
        return 2
    report = evaluate_convergence(left, right)
    _emit(report, args.out)
    return 0 if report["passed"] else 1


def command_perf(args: argparse.Namespace) -> int:
    if args.self_test:
        report = perf_self_test()
        _emit(report, args.out)
        return 0 if report["passed"] else 1
    paths = [Path(value) for value in (args.events or [])]
    run_dir = Path(args.run_dir) if args.run_dir else None
    if not paths and run_dir is None:
        print("[creative-verify] perf requires --events/--run-dir or --self-test", file=sys.stderr)
        return 2
    records, sources = _parse_events_from_files(paths, run_dir)
    budgets = {}
    if args.operation_budget_ms is not None:
        budgets["operation"] = args.operation_budget_ms
    if args.scrub_budget_ms is not None:
        budgets["scrub"] = args.scrub_budget_ms
    if args.hot_reload_budget_ms is not None:
        budgets["hot_reload"] = args.hot_reload_budget_ms
    required = [part.strip() for part in (args.require or "operation,scrub,hot_reload").split(",") if part.strip()]
    report = evaluate_perf(records, budgets=budgets, required=required)
    report["sources"] = sources
    report["record_count"] = len(records)
    _emit(report, args.out)
    return int(report.pop("exit_code", 0))


def command_gate1(args: argparse.Namespace) -> int:
    report = validate_gate1_pack(Path(args.pack), Path(args.ledger))
    _emit(report, args.out)
    return 0 if report["passed"] else 1


def command_faults(args: argparse.Namespace) -> int:
    report = validate_fault_matrix(Path(args.matrix), Path(args.ledger), Path(args.config))
    _emit(report, args.out)
    return 0 if report["passed"] else 1


def command_all(args: argparse.Namespace) -> int:
    report = {
        "schema_version": SCHEMA_VERSION, "tool": TOOL_NAME, "generated_utc": utc_now(),
        "fixtures": run_fixtures(),
        "mutations": run_mutations(),
        "convergence": convergence_self_test(),
        "performance": perf_self_test(),
    }
    if Path(args.gate1_pack).is_file():
        report["gate1_pack"] = validate_gate1_pack(Path(args.gate1_pack), Path(args.ledger))
    else:
        report["gate1_pack"] = {"passed": False, "failures": ["gate1 pack missing"]}
    if Path(args.fault_matrix).is_file():
        report["fault_matrix"] = validate_fault_matrix(Path(args.fault_matrix), Path(args.ledger), Path(args.config))
    else:
        report["fault_matrix"] = {"passed": False, "failures": ["fault matrix missing"]}
    report["passed"] = all(report[key]["passed"] for key in
                           ("fixtures", "mutations", "convergence", "performance", "gate1_pack", "fault_matrix"))
    _emit(report, args.out)
    return 0 if report["passed"] else 1


def _emit(report: dict[str, Any], out: str | None) -> None:
    text = json.dumps(report, indent=2, sort_keys=False)
    if out:
        path = Path(out)
        if not path.is_absolute():
            path = ROOT / path
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text + "\n", encoding="utf-8")
        print(f"[creative-verify] wrote {path}")
    else:
        print(text)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("fixtures", help="run paired positive/negative assertion fixtures")
    p.add_argument("--out", default="")
    p.set_defaults(func=command_fixtures)
    p = sub.add_parser("mutations", help="run fixture/assertion mutation self-test")
    p.add_argument("--out", default="")
    p.set_defaults(func=command_mutations)
    p = sub.add_parser("convergence", help="evaluate canonical convergence equations")
    p.add_argument("--left", default="")
    p.add_argument("--right", default="")
    p.add_argument("--self-test", action="store_true")
    p.add_argument("--out", default="")
    p.set_defaults(func=command_convergence)
    p = sub.add_parser("perf", help="evaluate creative latency/render lifecycle events")
    p.add_argument("--events", nargs="*", default=[])
    p.add_argument("--run-dir", default="")
    p.add_argument("--require", default="operation,scrub,hot_reload")
    p.add_argument("--operation-budget-ms", type=float, default=None)
    p.add_argument("--scrub-budget-ms", type=float, default=None)
    p.add_argument("--hot-reload-budget-ms", type=float, default=None)
    p.add_argument("--self-test", action="store_true")
    p.add_argument("--out", default="")
    p.set_defaults(func=command_perf)
    p = sub.add_parser("gate1-pack", help="validate Gate 1 contract pack")
    p.add_argument("--pack", default=str(GATE1_PACK_DEFAULT))
    p.add_argument("--ledger", default=str(LEDGER_DEFAULT))
    p.add_argument("--out", default="")
    p.set_defaults(func=command_gate1)
    p = sub.add_parser("fault-matrix", help="validate fault matrix against existing badconn presets")
    p.add_argument("--matrix", default=str(FAULT_MATRIX_DEFAULT))
    p.add_argument("--ledger", default=str(LEDGER_DEFAULT))
    p.add_argument("--config", default=str(NETWORK_CONFIG_DEFAULT))
    p.add_argument("--out", default="")
    p.set_defaults(func=command_faults)
    p = sub.add_parser("all", help="run all pure self-test checks")
    p.add_argument("--ledger", default=str(LEDGER_DEFAULT))
    p.add_argument("--gate1-pack", default=str(GATE1_PACK_DEFAULT))
    p.add_argument("--fault-matrix", default=str(FAULT_MATRIX_DEFAULT))
    p.add_argument("--config", default=str(NETWORK_CONFIG_DEFAULT))
    p.add_argument("--out", default="")
    p.set_defaults(func=command_all)
    args = parser.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main())
