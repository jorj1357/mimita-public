#!/usr/bin/env python3
"""Validate and persist native vehicle physics experiment evidence.

The three treatments (A/B/C) live in the vehicle profile `physicsExperiment`
block and are sampled by the owner diagnostics in `vehicle-system.cpp`. This
tool extracts the samples from a run journal, proves each row against the
treatment oracle in `devscripts/physics_experiment_oracles.py`, and writes a
durable report (journals are pruned).

Treatments (docs/specs/vehicles/rl-freeplay-1to1.md §8a):
  A  alignSuspensionRelativeVelocityThreshold   relVel = 0 when denom <= 0.1
  B  sampleFrictionCurveAtWheelHardpoint        curve input from hardpoint speed
  C  calculateFrictionEffectiveMassAtContact    denominator from the contact lever

Evidence events:
  vehicle.physics.experiment.config   selectors + profile revision
  vehicle.physics.suspension          per-wheel suspension solve
  vehicle.physics.friction.curve      per-wheel curve sample
  vehicle.physics.friction.mass       per-wheel bilateral effective mass
  vehicle.physics.experiment.tick     per-tick pre/post body state guard

Usage:
  python devscripts/physics-experiment-report.py --run 20261213_230000 --config A
  python devscripts/physics-experiment-report.py --journal <events.jsonl> --config baseline
  python devscripts/physics-experiment-report.py --self-test
  python devscripts/physics-experiment-report.py --matrix docs/research/physics-parity/results
"""

from __future__ import annotations

import argparse
import importlib.util
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LOGS = ROOT / "logs"
RESULTS = ROOT / "docs" / "research" / "physics-parity" / "results"

_spec = importlib.util.spec_from_file_location(
    "physics_experiment_oracles",
    ROOT / "devscripts" / "physics_experiment_oracles.py")
oracles = importlib.util.module_from_spec(_spec)
sys.modules[_spec.name] = oracles
_spec.loader.exec_module(oracles)

CONFIG_EVENT = "vehicle.physics.experiment.config"
TICK_EVENT = "vehicle.physics.experiment.tick"
SUSPENSION_EVENT = "vehicle.physics.suspension"
CURVE_EVENT = "vehicle.physics.friction.curve"
MASS_EVENT = "vehicle.physics.friction.mass"
ORACLE_EVENTS = (SUSPENSION_EVENT, CURVE_EVENT, MASS_EVENT)


# --------------------------------------------------------------------------
# journal extraction
# --------------------------------------------------------------------------

def iter_events(paths):
    for path in paths:
        p = Path(path)
        if not p.is_file():
            continue
        with p.open("r", encoding="utf-8", errors="replace") as handle:
            for line in handle:
                line = line.strip()
                if not line:
                    continue
                try:
                    record = json.loads(line)
                except json.JSONDecodeError:
                    continue
                if isinstance(record.get("fields"), dict):
                    yield record


def collect(paths):
    configs = []
    ticks = {}
    masses = {}
    wheels = {name: {} for name in ORACLE_EVENTS}
    for record in iter_events(paths):
        name = record.get("event", "")
        fields = record.get("fields", {})
        if name == CONFIG_EVENT:
            configs.append(record)
            continue
        if name == "vehicle.profile.resolved":
            value = fields.get("mass_kg")
            if isinstance(value, (int, float)):
                masses[fields.get("vehicle_id")] = float(value)
            continue
        if name not in ORACLE_EVENTS and name != TICK_EVENT:
            continue
        key = (record.get("process"), fields.get("vehicle_id"),
               record.get("tick"))
        if name == TICK_EVENT:
            ticks[key] = fields
            continue
        wheels[name][(key, fields.get("wheel"))] = fields
    return configs, ticks, wheels, masses


def selectors_from(configs):
    if not configs:
        return dict(oracles.ALL_OFF)
    fields = configs[-1]["fields"]
    return {
        "align_suspension_relative_velocity_threshold":
            bool(fields.get("align_suspension_relative_velocity_threshold")),
        "sample_friction_curve_at_wheel_hardpoint":
            bool(fields.get("sample_friction_curve_at_wheel_hardpoint")),
        "calculate_friction_effective_mass_at_contact":
            bool(fields.get("calculate_friction_effective_mass_at_contact")),
    }


# --------------------------------------------------------------------------
# validation
# --------------------------------------------------------------------------

def validate(configs, ticks, wheels, masses=None):
    failures = []
    gaps = []
    selectors = selectors_from(configs)
    stats = {
        "suspension_rows": 0,
        "low_dot_rows": 0,
        "low_dot_zero_rel_vel": 0,
        "curve_rows": 0,
        "curve_hardpoint_rows": 0,
        "mass_rows": 0,
        "mass_flat_ground_rows": 0,
        "mass_level_rows_excluded": 0,
        "mass_contact_lever_rows": 0,
        "evidence_gaps": 0,
        "max_clip_error": 0.0,
        "max_rel_vel_error": 0.0,
        "max_curve_velocity_error": 0.0,
        "max_curve_input_error": 0.0,
        "max_impulse_error": 0.0,
        "max_effective_mass_error": 0.0,
        "selectors": selectors,
        "profile_revisions": sorted({
            c["fields"].get("profile_revision") for c in configs
            if isinstance(c["fields"].get("profile_revision"), int)}),
    }

    def add(event, key, found):
        for kind, observed, expected, message in found:
            failures.append({
                "event": event,
                "kind": kind,
                "key": [str(part) for part in
                        (key if isinstance(key, tuple) else (key,))],
                "observed": observed,
                "expected": expected,
                "message": message,
            })

    for key, row in wheels[SUSPENSION_EVENT].items():
        stats["suspension_rows"] += 1
        add(SUSPENSION_EVENT, key, oracles.check_suspension(row, selectors))
        expected = oracles.suspension_expected(row, selectors)
        stats["max_clip_error"] = max(
            stats["max_clip_error"], abs(row["clip_inv"] - expected["clip_inv"]))
        stats["max_rel_vel_error"] = max(
            stats["max_rel_vel_error"],
            abs(row["rel_vel_mps"] - expected["rel_vel_mps"]))
        if not row["denom"] > 0.1:
            stats["low_dot_rows"] += 1
            if abs(row["rel_vel_mps"]) <= oracles.TOL_EXACT:
                stats["low_dot_zero_rel_vel"] += 1

    for key, row in wheels[CURVE_EVENT].items():
        stats["curve_rows"] += 1
        if row["sample_point"] == "wheel_hardpoint":
            stats["curve_hardpoint_rows"] += 1
        tick_row = ticks.get(key[0])
        if tick_row is None:
            # The per-tick guard row can be dropped by the bounded journal
            # queue at trace volume; an incomplete join is an evidence gap, not
            # an equation mismatch. It is counted and reported separately.
            stats["evidence_gaps"] += 1
            gaps.append({
                "event": CURVE_EVENT, "kind": "missing_tick",
                "key": [str(part) for part in key],
                "message": "no per-tick guard row for this tick"})
            continue
        mass_row = wheels[MASS_EVENT].get(key)
        axle = mass_row.get("axle") if mass_row else None
        add(CURVE_EVENT, key,
            oracles.check_curve(row, tick_row, selectors, axle=axle))
        expected = oracles.friction_curve_expected(row, tick_row)
        stats["max_curve_velocity_error"] = max(
            stats["max_curve_velocity_error"],
            oracles.max_abs_diff(row["sample_velocity"],
                                 expected["sample_velocity"]))
        stats["max_curve_input_error"] = max(
            stats["max_curve_input_error"],
            abs(row["curve_input"] - expected["curve_input"]))

    mass_kg = None
    if masses:
        mass_kg = max(masses.values())
        stats["mass_source"] = "vehicle.profile.resolved"
    else:
        mass_kg = oracles.DEFAULT_MASS_KG
        stats["mass_source"] = "profile_default"
    for key, row in wheels[MASS_EVENT].items():
        stats["mass_rows"] += 1
        if row["selected_lever"] == "contact":
            stats["mass_contact_lever_rows"] += 1
        suspension_row = wheels[SUSPENSION_EVENT].get(key)
        # The documented inertia is diagonal in the body frame and the world
        # operator is R I^-1 R^T. denom = dot(contactNormal, carUp) equals one
        # only when the two are the same unit vector; on the flat arena floor
        # that pins car up to world up, and a world-Y axle then pins yaw to
        # zero, so the body frame coincides with the world frame and the
        # diagonal rebuild is exact. Rows outside this set are still checked for
        # the other invariants and counted as excluded here.
        axle = row.get("axle") or [0.0, 1.0, 0.0]
        flat = bool(
            suspension_row
            and float(suspension_row.get("denom") or 0.0) >= 0.9999
            and abs(axle[1]) > 0.999
            and abs(axle[0]) < 0.01
            and abs(axle[2]) < 0.01)
        if flat:
            stats["mass_flat_ground_rows"] += 1
        elif suspension_row and float(suspension_row.get("denom") or 0.0) > 0.99:
            stats["mass_level_rows_excluded"] += 1
        curve_row = wheels[CURVE_EVENT].get(key)
        add(MASS_EVENT, key,
            oracles.check_mass(row, mass_kg, selectors,
                               curve_row=curve_row, flat_ground=flat))
        expected = oracles.friction_mass_expected(row, mass_kg)
        stats["max_impulse_error"] = max(
            stats["max_impulse_error"],
            abs(row["impulse_n_s"] - expected["impulse_n_s"]))
        stats["max_effective_mass_error"] = max(
            stats["max_effective_mass_error"],
            abs(row["effective_mass_kg"] - expected["effective_mass_kg"]))
    return failures, stats, gaps


# --------------------------------------------------------------------------
# scenario evidence (existing owner events)
# --------------------------------------------------------------------------

def scenario_evidence(paths):
    evidence = {
        "landings": [],
        "landing_edges": 0,
        "bounce_detected": 0,
        "penetration": 0,
        "out_of_world": 0,
        "stick_rows": 0,
        "stick_zero_contact_rows": 0,
        "wall_state_samples": 0,
        "wall_grounded_samples": 0,
        "powerslide_samples": [],
        "wheel_contact_samples": 0,
    }
    for record in iter_events(paths):
        name = record.get("event", "")
        fields = record.get("fields", {})
        if name == "vehicle.landing":
            evidence["landings"].append({
                "tick": record.get("tick"),
                "first_contact": fields.get("first_contact"),
                "wheel_mask": fields.get("wheel_mask"),
                "tilt_deg": fields.get("tilt_deg"),
                "up_dot_world_up": fields.get("up_dot_world_up"),
                "max_penetration_m": fields.get("max_penetration_m"),
                "rebound_mps": fields.get("rebound_mps"),
                "time_to_stable_support_s":
                    fields.get("time_to_stable_support_s"),
            })
        elif name == "vehicle.landing.edge":
            evidence["landing_edges"] += 1
        elif name == "vehicle.physics.bounce_detected":
            evidence["bounce_detected"] += 1
        elif name == "vehicle.penetration":
            evidence["penetration"] += 1
        elif name == "vehicle.out_of_world":
            evidence["out_of_world"] += 1
        elif name == "vehicle.stick":
            evidence["stick_rows"] += 1
            if int(fields.get("wheel_contacts") or 0) < 1:
                evidence["stick_zero_contact_rows"] += 1
        elif name == "vehicle.state":
            if fields.get("surface_kind") == "wall":
                evidence["wall_state_samples"] += 1
                if fields.get("wall_grounded"):
                    evidence["wall_grounded_samples"] += 1
        elif name == "vehicle.powerslide":
            evidence["powerslide_samples"].append({
                "tick": record.get("tick"),
                "lateral_speed_mps": fields.get("lateral_speed_mps"),
                "yaw_rate_rad_s": fields.get("yaw_rate_rad_s"),
                "speed_mps": fields.get("speed_mps"),
                "handbrake": fields.get("handbrake"),
                "wheels_contact": fields.get("wheels_contact"),
            })
        elif name == "vehicle.wheel.contact":
            evidence["wheel_contact_samples"] += 1
    return evidence


def powerslide_summary(samples):
    if not samples:
        return {"samples": 0}
    yaws = [s["yaw_rate_rad_s"] for s in samples
            if isinstance(s.get("yaw_rate_rad_s"), (int, float))]
    laterals = [abs(s["lateral_speed_mps"]) for s in samples
                if isinstance(s.get("lateral_speed_mps"), (int, float))]
    speeds = [s["speed_mps"] for s in samples
              if isinstance(s.get("speed_mps"), (int, float))]
    entry_speed = speeds[0] if speeds else None
    return {
        "samples": len(samples),
        "entry_speed_mps": entry_speed,
        "max_abs_yaw_rate_rad_s": max((abs(y) for y in yaws), default=None),
        "mean_yaw_rate_rad_s": (sum(yaws) / len(yaws)) if yaws else None,
        "max_abs_lateral_speed_mps": max(laterals, default=None),
        "mean_speed_mps": (sum(speeds) / len(speeds)) if speeds else None,
        "max_handbrake": max((s.get("handbrake") or 0.0) for s in samples),
    }


# --------------------------------------------------------------------------
# reports
# --------------------------------------------------------------------------

def counterfactuals(wheels, ticks, mass_kg):
    """Measure each treatment's magnitude on the logged states.

    These are within-row counterfactuals: the other branch is recomputed from
    the same logged geometry and velocities, so they quantify the treatment on
    real gameplay states without needing a paired run at a bit-identical state.
    """
    result = {
        "a_low_dot_rows": 0,
        "a_max_abs_rel_vel_delta_mps": 0.0,
        "a_mean_abs_damping_impulse_delta_ns": 0.0,
        "a_max_abs_damping_impulse_delta_ns": 0.0,
        "b_comparable_rows": 0,
        "b_mean_abs_side_delta_mps": 0.0,
        "b_max_abs_side_delta_mps": 0.0,
        "b_mean_abs_curve_input_delta": 0.0,
        "b_max_abs_curve_input_delta": 0.0,
        "c_flat_rows": 0,
        "c_mean_effective_mass_ratio_contact_over_projected": None,
        "c_max_effective_mass_ratio": None,
    }
    damping_total = 0.0
    for key, row in wheels[SUSPENSION_EVENT].items():
        if row["denom"] > 0.1:
            continue
        result["a_low_dot_rows"] += 1
        base_rel = row["normal_speed_mps"] * 10.0
        result["a_max_abs_rel_vel_delta_mps"] = max(
            result["a_max_abs_rel_vel_delta_mps"], abs(base_rel))
        if base_rel < 0.0:
            # Baseline: compression damping 25 x the front/rear force scale,
            # capped at the wheel's approach momentum (the no-reversal cap).
            damping = 25.0 * row["damping_force_scale"]
            impulse = min(damping * (-base_rel) * oracles.DT,
                          (-base_rel) * row["wheel_mass_kg"])
        else:
            impulse = 0.0
        damping_total += abs(impulse)
        result["a_max_abs_damping_impulse_delta_ns"] = max(
            result["a_max_abs_damping_impulse_delta_ns"], abs(impulse))
    if result["a_low_dot_rows"]:
        result["a_mean_abs_damping_impulse_delta_ns"] = (
            damping_total / result["a_low_dot_rows"])

    side_total = 0.0
    input_total = 0.0
    for key, row in wheels[CURVE_EVENT].items():
        tick_row = ticks.get(key[0])
        mass_row = wheels[MASS_EVENT].get(key)
        if tick_row is None or mass_row is None:
            continue
        arm = oracles.sub(row["hardpoint"], row["contact_point"])
        if max(abs(value) for value in arm) < 1e-4:
            continue
        omega = tick_row.get("pre_angular_velocity") or [0.0, 0.0, 0.0]
        contact_velocity = row["contact_velocity"]
        hardpoint_velocity = [
            contact_velocity[i] + oracles.cross(omega, arm)[i]
            for i in range(3)]
        axle = mass_row["axle"]
        contact_side = oracles.dot(contact_velocity, axle)
        hardpoint_side = oracles.dot(hardpoint_velocity, axle)
        delta_side = abs(hardpoint_side - contact_side)
        delta_input = abs(
            oracles.curve_input_expected(hardpoint_side, row["along_speed_mps"])
            - oracles.curve_input_expected(contact_side,
                                           row["along_speed_mps"]))
        result["b_comparable_rows"] += 1
        side_total += delta_side
        input_total += delta_input
        result["b_max_abs_side_delta_mps"] = max(
            result["b_max_abs_side_delta_mps"], delta_side)
        result["b_max_abs_curve_input_delta"] = max(
            result["b_max_abs_curve_input_delta"], delta_input)
    if result["b_comparable_rows"]:
        result["b_mean_abs_side_delta_mps"] = (
            side_total / result["b_comparable_rows"])
        result["b_mean_abs_curve_input_delta"] = (
            input_total / result["b_comparable_rows"])

    ratios = []
    for key, row in wheels[MASS_EVENT].items():
        suspension_row = wheels[SUSPENSION_EVENT].get(key)
        if not suspension_row or float(suspension_row.get("denom") or 0.0) <= 0.99:
            continue
        axle = row.get("axle") or [0.0, 1.0, 0.0]
        if not (abs(axle[1]) > 0.99 and abs(axle[0]) < 0.02
                and abs(axle[2]) < 0.02):
            continue
        contact, _ = oracles.contact_denominator_reference(
            row["contact_lever"], axle, mass_kg)
        projected, _ = oracles.contact_denominator_reference(
            row["projected_lever"], axle, mass_kg)
        if projected <= 1e-9:
            continue
        ratios.append(contact / projected)
    if ratios:
        result["c_flat_rows"] = len(ratios)
        result["c_mean_effective_mass_ratio_contact_over_projected"] = (
            sum(ratios) / len(ratios))
        result["c_max_effective_mass_ratio"] = max(ratios)
    return result


def write_report(label, journals, failures, stats, evidence, out_dir, gaps=None,
                 counterfactual=None):
    gaps = gaps or []
    out_dir.mkdir(parents=True, exist_ok=True)
    payload = {
        "schema_version": 1,
        "config": label,
        "journals": [str(Path(p)) for p in journals],
        "oracle": {
            "rows_checked": (stats["suspension_rows"] + stats["curve_rows"]
                             + stats["mass_rows"]),
            "failure_count": len(failures),
            "failures": failures,
            "evidence_gap_count": len(gaps),
            "evidence_gaps": gaps[:20],
            "max_errors": {
                "clip_inv": stats["max_clip_error"],
                "rel_vel_mps": stats["max_rel_vel_error"],
                "curve_velocity_mps": stats["max_curve_velocity_error"],
                "curve_input": stats["max_curve_input_error"],
                "impulse_n_s": stats["max_impulse_error"],
                "effective_mass_kg": stats["max_effective_mass_error"],
            },
        },
        "stats": stats,
        "counterfactual": counterfactual or {},
        "scenario": {
            **{k: v for k, v in evidence.items()
               if k not in ("landings", "powerslide_samples")},
            "landings": evidence["landings"],
            "powerslide": powerslide_summary(evidence["powerslide_samples"]),
        },
    }
    json_path = out_dir / f"{label}.json"
    json_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")

    verdict = "PASS" if not failures else "FAIL"
    lines = [
        f"# Physics experiment report: {label}",
        "",
        f"- Oracle verdict: **{verdict}** "
        f"({len(failures)} failures / {payload['oracle']['rows_checked']} rows, "
        f"{len(gaps)} evidence gaps)",
        f"- Selectors: `{json.dumps(stats['selectors'])}`",
        f"- Low-dot suspension rows: {stats['low_dot_rows']} "
        f"({stats['low_dot_zero_rel_vel']} with relVel zero)",
        f"- Hardpoint curve rows: {stats['curve_hardpoint_rows']} / "
        f"{stats['curve_rows']}",
        f"- Contact-lever mass rows: {stats['mass_contact_lever_rows']} / "
        f"{stats['mass_rows']} (flat ground: {stats['mass_flat_ground_rows']})",
        f"- Max errors: `{json.dumps(payload['oracle']['max_errors'])}`",
        f"- Landings: {len(evidence['landings'])}, edge: "
        f"{evidence['landing_edges']}, bounce: {evidence['bounce_detected']}, "
        f"penetration: {evidence['penetration']}, out_of_world: "
        f"{evidence['out_of_world']}",
        f"- Stick rows: {evidence['stick_rows']} (zero contact: "
        f"{evidence['stick_zero_contact_rows']})",
        f"- Wall samples: {evidence['wall_state_samples']} (grounded: "
        f"{evidence['wall_grounded_samples']})",
        f"- Powerslide: `{json.dumps(payload['scenario']['powerslide'])}`",
        f"- Counterfactuals: `{json.dumps(payload['counterfactual'])}`",
        "",
    ]
    if failures:
        lines.append("## First failures")
        for failure in failures[:12]:
            lines.append(
                f"- {failure['event']} `{failure['kind']}`: observed "
                f"`{failure['observed']}` expected `{failure['expected']}` "
                f"({failure['message']})")
        lines.append("")
    md_path = out_dir / f"{label}.md"
    md_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return json_path, md_path, verdict


def matrix(results_dir):
    rows = []
    for path in sorted(Path(results_dir).glob("*.json")):
        if path.name.startswith("_"):
            continue
        try:
            payload = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        if payload.get("schema_version") != 1:
            continue
        stats = payload.get("stats", {})
        scenario = payload.get("scenario", {})
        landings = scenario.get("landings", [])
        rows.append({
            "config": payload.get("config"),
            "verdict": "PASS" if not payload["oracle"]["failure_count"]
                       else "FAIL",
            "rows": payload["oracle"]["rows_checked"],
            "low_dot_zero": stats.get("low_dot_zero_rel_vel"),
            "hardpoint": stats.get("curve_hardpoint_rows"),
            "contact_lever": stats.get("mass_contact_lever_rows"),
            "landings": len(landings),
            "tilt": landings[-1].get("tilt_deg") if landings else None,
            "first_contact": landings[-1].get("first_contact") if landings else None,
            "edge": scenario.get("landing_edges"),
            "bounce": scenario.get("bounce_detected"),
            "wall_grounded": scenario.get("wall_grounded_samples"),
            "stick_zero": scenario.get("stick_zero_contact_rows"),
            "yaw_max": scenario.get("powerslide", {}).get("max_abs_yaw_rate_rad_s"),
            "lateral_max": scenario.get("powerslide", {}).get(
                "max_abs_lateral_speed_mps"),
            "speed_mean": scenario.get("powerslide", {}).get("mean_speed_mps"),
        })
    header = ("| config | oracle | rows | A zero | B hardpoint | C contact | "
              "landings | tilt | first contact | edge | bounce | wall grounded "
              "| stick w/o contact | yaw max | lateral max | speed mean |")
    lines = ["# Native physics experiment matrix", "", header,
             "|" + "---|" * 16]
    for row in rows:
        lines.append(
            f"| {row['config']} | {row['verdict']} | {row['rows']} "
            f"| {row['low_dot_zero']} | {row['hardpoint']} "
            f"| {row['contact_lever']} | {row['landings']} | {row['tilt']} "
            f"| {row['first_contact']} | {row['edge']} | {row['bounce']} "
            f"| {row['wall_grounded']} | {row['stick_zero']} "
            f"| {row['yaw_max']} | {row['lateral_max']} "
            f"| {row['speed_mean']} |")
    lines.append("")
    path = Path(results_dir) / "_matrix.md"
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))
    print(f"[PHYS-EXP] matrix written: {path}")
    return 0


def resolve_journals(run_id, explicit):
    if explicit:
        return [Path(p) for p in explicit]
    if not run_id:
        raise SystemExit("need --run <run_id> or --journal <path>")
    for candidate in LOGS.rglob(run_id):
        if candidate.is_dir():
            journals = sorted(candidate.glob("*/events.jsonl"))
            if journals:
                return journals
    raise SystemExit(f"run directory not found for {run_id}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", default="", help="run id under logs/")
    parser.add_argument("--journal", action="append", default=[],
                        help="explicit events.jsonl path (repeatable)")
    parser.add_argument("--config", default="baseline",
                        help="trial label: baseline, A, B, C, AB, AC, BC, ABC")
    parser.add_argument("--out", default=str(RESULTS))
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--all-mutations", action="store_true")
    parser.add_argument("--matrix", default="")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)

    if args.matrix:
        return matrix(args.matrix)
    if args.self_test or args.all_mutations:
        result = oracles.self_test(verbose=not args.json)
        if args.json:
            print(json.dumps(result, indent=2))
        ok = (result["valid_corpus_clean"]
              and result["all_mutations_detected"]
              and result["scalar_denominator_reference"])
        return 0 if ok else 1

    journals = resolve_journals(args.run, args.journal)
    configs, ticks, wheels, masses = collect(journals)
    failures, stats, gaps = validate(configs, ticks, wheels, masses)
    evidence = scenario_evidence(journals)
    mass_kg = oracles.DEFAULT_MASS_KG
    if masses:
        mass_kg = max(masses.values())
    json_path, md_path, verdict = write_report(
        args.config, journals, failures, stats, evidence, Path(args.out),
        gaps, counterfactuals(wheels, ticks, mass_kg))
    print(f"[PHYS-EXP] {args.config}: oracle {verdict} "
          f"rows={stats['suspension_rows'] + stats['curve_rows'] + stats['mass_rows']} "
          f"flat={stats['mass_flat_ground_rows']} failures={len(failures)}")
    print(f"[PHYS-EXP] report {json_path}")
    if not configs:
        print("[PHYS-EXP] WARNING no experiment config row: was "
              "categories.vehicle_physics.level=trace set?")
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())
