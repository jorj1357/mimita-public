#!/usr/bin/env python3
"""Oracle equations for the native vehicle physics experiments (A/B/C).

One owner for the expected values of the three treatments in
docs/specs/vehicles/rl-freeplay-1to1.md §8a:

  A  alignSuspensionRelativeVelocityThreshold  relVel = 0 when denom <= 0.1
  B  sampleFrictionCurveAtWheelHardpoint       curve input from hardpoint speed
  C  calculateFrictionEffectiveMassAtContact   denominator from the contact lever

`check_*` returns a list of (kind, observed, expected, message) failures for one
logged row, so the live report and the fault-mutation harness use exactly the
same assertions. `fault_corpus()` maps each of the 15 named faults to the rows a
faulted build would log; every fault must make at least one owning check fail,
and the restored rows must produce none.

The friction effective-mass oracle needs the body inertia, which the row does
not carry. On flat, level ground the world inertia operator equals the local
one, so `contact_denominator_reference()` rebuilds the denominator from the
documented Octane inertia and the logged lever/axle. That is what makes the
lever-choice and inertia-frame faults (C1, C2, C3, C5) fail on live rows
instead of only in a fixture.

Import by path (devscripts is not a package):
    importlib.util.spec_from_file_location(
        "physics_experiment_oracles",
        ROOT / "devscripts" / "physics_experiment_oracles.py")
"""

from __future__ import annotations

import math

DT = 1.0 / 120.0
SUSPENSION_TOTAL_IMPULSE_CAP_N_S = 12000.0 * DT
CURVE_SIDE_THRESHOLD_MPS = 0.05
CURVE_EPS = 1e-4
BILATERAL_SCALE = 0.2
TOL = 1e-4        # logged float32 values and vector differences
TOL_EXACT = 1e-6  # closed-form single-value identities

# Current MiMITA Octane inertia from refreshMassProperties (halfExtents
# 2.20507 x 0.866994 x 0.386591 m, 180 kg). Pinned in
# docs/research/physics-parity/source-differential-2026-12-13.md and preserved
# deliberately by these experiments.
INERTIA_KG_M2 = (13.51696796, 75.17679459, 84.21018451)
INVERSE_INERTIA_LOCAL = tuple(1.0 / value for value in INERTIA_KG_M2)
DEFAULT_MASS_KG = 180.0

# Flat-ground reference rows from the same document (front and rear contact
# lever denominators and the MiMITA baseline projected-lever denominators).
REFERENCE_DENOMINATORS = {
    "front": {"contact": 0.0112066139308, "projected": 0.00867461118423},
    "rear": {"contact": 0.00966391932213, "projected": 0.00690819776454},
}
REFERENCE_IMPULSES = {
    "front": {"contact": -14.2772831283, "projected": -18.4446307278},
    "rear": {"contact": -16.5564296086, "projected": -23.1608887663},
}

SELECTOR_KEYS = (
    "align_suspension_relative_velocity_threshold",
    "sample_friction_curve_at_wheel_hardpoint",
    "calculate_friction_effective_mass_at_contact",
)

ALL_OFF = {key: False for key in SELECTOR_KEYS}
ALL_ON = {key: True for key in SELECTOR_KEYS}


# --------------------------------------------------------------------------
# vector helpers
# --------------------------------------------------------------------------

def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1],
            a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0]]


def sub(a, b):
    return [a[0] - b[0], a[1] - b[1], a[2] - b[2]]


def max_abs_diff(a, b):
    return max(abs(x - y) for x, y in zip(a, b))


def close(a, b, tol=TOL):
    try:
        return math.isfinite(a) and math.isfinite(b) and abs(a - b) <= tol
    except TypeError:
        return False


# --------------------------------------------------------------------------
# expected values
# --------------------------------------------------------------------------

def suspension_expected(row, selectors):
    denom = row["denom"]
    normal_speed = row["normal_speed_mps"]
    low_normal_dot = not (denom > 0.1)
    clip_inv = 10.0 if low_normal_dot else 1.0 / denom
    threshold_applied = bool(
        selectors["align_suspension_relative_velocity_threshold"]
        and low_normal_dot)
    rel_vel = 0.0 if threshold_applied else normal_speed * clip_inv
    return {
        "clip_inv": clip_inv,
        "rel_vel_mps": rel_vel,
        "threshold_applied": threshold_applied,
        "total_impulse_cap": SUSPENSION_TOTAL_IMPULSE_CAP_N_S,
        "damping_impulse_cap": (-rel_vel) * row["wheel_mass_kg"],
    }


def curve_input_expected(side, along):
    if abs(side) > CURVE_SIDE_THRESHOLD_MPS:
        return abs(side) / (abs(along) + abs(side) + CURVE_EPS)
    return 0.0


def friction_curve_expected(row, tick_row):
    """Expected curve sample velocity and curve input.

    The sample velocity identity is the core B oracle. The curve input is
    checked against the *logged* side/along speeds (threshold and ratio), and
    the side speed is cross-checked against the logged axle when the row
    carries one (the live row joins the friction-mass row for the axle).
    """
    if row["sample_point"] == "contact":
        velocity = row["contact_velocity"]
    else:
        omega = tick_row["pre_angular_velocity"]
        arm = sub(row["hardpoint"], row["contact_point"])
        velocity = [row["contact_velocity"][i] + cross(omega, arm)[i]
                    for i in range(3)]
    expected = {
        "sample_velocity": velocity,
        "curve_input": curve_input_expected(row["side_speed_mps"],
                                            row["along_speed_mps"]),
    }
    axle = row.get("axle")
    if axle is not None:
        expected["side_speed_mps"] = dot(velocity, axle)
    drive = row.get("drive_direction")
    if drive is not None:
        expected["along_speed_mps"] = dot(velocity, drive)
    return expected


def contact_denominator_reference(lever, axle, mass_kg=DEFAULT_MASS_KG,
                                  inverse_inertia=INVERSE_INERTIA_LOCAL):
    """Bilateral denominator 1/m + dot(rn, I^-1 rn) for one lever arm."""
    rn = cross(lever, axle)
    angular = sum(inverse_inertia[i] * rn[i] * rn[i] for i in range(3))
    return 1.0 / mass_kg + angular, angular


def friction_mass_expected(row, mass_kg):
    effective_mass = row["effective_mass_kg"]
    inverse_effective_mass = row["inverse_effective_mass"]
    return {
        "inverse_mass_term": 1.0 / mass_kg,
        "effective_mass_kg": (1.0 / inverse_effective_mass
                              if inverse_effective_mass > 1e-6 else mass_kg),
        "impulse_n_s": (-row["side_speed_mps"] * effective_mass
                        * row["lateral_factor"] * row["tire_mu"]
                        * BILATERAL_SCALE * (mass_kg / 3.0) * DT),
    }


def expected_contact_lever(row):
    """True contact lever rebuilt from the logged contact and application points.

    The projected lever is the application point minus the COM, and the contact
    point is the true contact position, so the contact lever is
    contact - application + projected. This cannot be satisfied by relabelling:
    it uses the contact geometry the solver actually logged.
    """
    return [row["contact_point"][i] - row["application_point"][i]
            + row["projected_lever"][i] for i in range(3)]


def expected_projected_lever(row):
    """The projected lever is the contact lever minus the up-axis offset."""
    return sub(row["contact_lever"], sub(row["contact_point"],
                                          row["application_point"]))


# --------------------------------------------------------------------------
# per-row checks
# --------------------------------------------------------------------------

def check_suspension(row, selectors):
    failures = []
    expected = suspension_expected(row, selectors)

    def fail(kind, message, observed, wanted):
        failures.append((kind, observed, wanted, message))

    if not close(row["clip_inv"], expected["clip_inv"]):
        fail("clip_inv", "clip reciprocal", row["clip_inv"],
             expected["clip_inv"])
    if not close(row["rel_vel_mps"], expected["rel_vel_mps"]):
        fail("rel_vel", "selected relative velocity", row["rel_vel_mps"],
             expected["rel_vel_mps"])
    if bool(row["threshold_applied"]) != expected["threshold_applied"]:
        fail("threshold_branch", "threshold branch flag",
             row["threshold_applied"], expected["threshold_applied"])
    if row["impulse_n_s"] > expected["total_impulse_cap"] + TOL:
        fail("total_cap", "impulse above the 12000*dt cap",
             row["impulse_n_s"], expected["total_impulse_cap"])
    if row["damping_impulse"] > 0.0 and row["rel_vel_mps"] < 0.0 and \
            row["damping_impulse"] > expected["damping_impulse_cap"] + TOL:
        fail("damping_cap", "compression damping reverses the approach speed",
             row["damping_impulse"], expected["damping_impulse_cap"])
    return failures


def check_curve(row, tick_row, selectors, axle=None):
    if axle is not None:
        row = dict(row)
        row["axle"] = axle
    failures = []
    expected = friction_curve_expected(row, tick_row)
    wanted_point = ("wheel_hardpoint"
                    if selectors["sample_friction_curve_at_wheel_hardpoint"]
                    else "contact")
    if row["sample_point"] != wanted_point:
        failures.append(("sample_point", row["sample_point"], wanted_point,
                         "curve sample point"))
    velocity_error = max_abs_diff(row["sample_velocity"],
                                  expected["sample_velocity"])
    if velocity_error > TOL:
        failures.append(("sample_velocity", row["sample_velocity"],
                         expected["sample_velocity"],
                         "curve sample velocity"))
    if "side_speed_mps" in expected and not close(
            row["side_speed_mps"], expected["side_speed_mps"]):
        failures.append(("curve_side", row["side_speed_mps"],
                         expected["side_speed_mps"], "curve side speed"))
    if "along_speed_mps" in expected and not close(
            row["along_speed_mps"], expected["along_speed_mps"]):
        failures.append(("curve_along", row["along_speed_mps"],
                         expected["along_speed_mps"], "curve along speed"))
    if not close(row["curve_input"], expected["curve_input"]):
        failures.append(("curve_input", row["curve_input"],
                         expected["curve_input"], "curve input"))
    return failures


# Relative tolerance for the flat-ground inertia reference rebuild. The body's
# world inertia equals the local one only when the car is level and the contact
# normal is world up, and the logged values are float32.
FLAT_GROUND_REFERENCE_TOLERANCE = 0.08


def check_mass(row, mass_kg, selectors, curve_row=None, flat_ground=False,
               inverse_inertia=INVERSE_INERTIA_LOCAL):
    failures = []
    expected = friction_mass_expected(row, mass_kg)

    def fail(kind, message, observed, wanted):
        failures.append((kind, observed, wanted, message))

    if not close(row["inverse_mass_term"], expected["inverse_mass_term"],
                 TOL_EXACT):
        fail("inverse_mass_term", "inverse mass term",
             row["inverse_mass_term"], expected["inverse_mass_term"])
    identity = row["inverse_mass_term"] + row["angular_term"]
    if not close(row["inverse_effective_mass"], identity, TOL_EXACT):
        fail("denominator", "inverse mass + angular Jacobian term",
             row["inverse_effective_mass"], identity)
    if not close(row["effective_mass_kg"], expected["effective_mass_kg"]):
        fail("effective_mass", "effective mass", row["effective_mass_kg"],
             expected["effective_mass_kg"])
    if not close(row["impulse_n_s"], expected["impulse_n_s"]):
        fail("impulse", "bilateral side impulse", row["impulse_n_s"],
             expected["impulse_n_s"])
    wanted_lever = ("contact"
                    if selectors["calculate_friction_effective_mass_at_contact"]
                    else "projected")
    if row["selected_lever"] != wanted_lever:
        fail("selected_lever", "lever selection", row["selected_lever"],
             wanted_lever)
    # The contact point is owned by the friction-curve row for the same wheel
    # and tick; join it instead of trusting a second copy.
    geometry = dict(row)
    geometry["contact_point"] = ((curve_row or {}).get("contact_point")
                                 or row.get("contact_point"))
    if geometry["contact_point"] is None:
        fail("application_point", "contact point missing from the joined row",
             None, "contact_point")
        return failures
    # The impulse is applied at the projected COM-height point in every setting,
    # so the projected lever is the contact lever minus the up-axis offset.
    lever_delta = max_abs_diff(expected_projected_lever(geometry),
                               row["projected_lever"])
    if lever_delta > TOL:
        fail("application_point",
             "projected lever is not the contact lever minus the up offset",
             lever_delta, 0.0)
    impulse_vector = [row["axle"][i] * row["impulse_n_s"] for i in range(3)]
    delta_v_expected = [value / mass_kg for value in impulse_vector]
    if max_abs_diff(row["delta_v_mps"], delta_v_expected) > TOL:
        fail("delta_v", "impulse-to-delta-v", row["delta_v_mps"],
             delta_v_expected)
    if flat_ground:
        # The true contact lever comes from the logged contact point and
        # application point, so the check cannot be satisfied by relabelling.
        lever = (expected_contact_lever(geometry) if wanted_lever == "contact"
                 else row["projected_lever"])
        reference, _ = contact_denominator_reference(
            lever, row["axle"], mass_kg, inverse_inertia)
        relative = abs(row["inverse_effective_mass"] - reference) / reference
        if relative > FLAT_GROUND_REFERENCE_TOLERANCE:
            fail("denominator_reference",
                 "flat-ground denominator does not match the selected lever "
                 "and the documented inertia",
                 row["inverse_effective_mass"], reference)
    if curve_row is not None and curve_row.get("axle") is not None:
        if not close(dot(row["axle"], curve_row["axle"]), 1.0, 1e-3):
            fail("axle_join", "mass row and curve row name different axles",
                 dot(row["axle"], curve_row["axle"]), 1.0)
    return failures


# --------------------------------------------------------------------------
# valid corpus
# --------------------------------------------------------------------------

def _curve_reference(contact=False):
    """Actual-Octane front-left sample from the source differential.

    Contact lateral speed 1 m/s, forward 8 m/s, angular rate -2 rad/s about the
    forward axis, hardpoint 0.39255 m above the contact point. The reference
    hardpoint side speed is 1.7851 m/s and the curve input 0.1824285656.
    """
    contact_velocity = [8.0, 1.0, 0.0]
    contact_point = [0.0, 0.0, 0.0]
    hardpoint = [0.0, 0.0, 0.39255]
    tick = {"pre_angular_velocity": [-2.0, 0.0, 0.0]}
    row = {
        "sample_point": "contact" if contact else "wheel_hardpoint",
        "contact_velocity": contact_velocity,
        "contact_point": contact_point,
        "hardpoint": hardpoint,
        "axle": [0.0, 1.0, 0.0],
        "drive_direction": [1.0, 0.0, 0.0],
    }
    if contact:
        velocity = list(contact_velocity)
    else:
        arm = sub(hardpoint, contact_point)
        velocity = [contact_velocity[i]
                    + cross(tick["pre_angular_velocity"], arm)[i]
                    for i in range(3)]
    side = dot(velocity, row["axle"])
    along = dot(velocity, row["drive_direction"])
    row.update({
        "sample_velocity": velocity,
        "side_speed_mps": side,
        "along_speed_mps": along,
        "curve_input": curve_input_expected(side, along),
    })
    return row, tick


def _mass_reference(contact=True, mass_kg=DEFAULT_MASS_KG):
    """Front flat-ground contact row consistent with the documented inertia.

    COM at the origin, contact 0.3892 m below it, impulse applied at COM height
    on the same vertical line, side speed 2 m/s, lateral factor 0.8, mu 1.0.
    """
    contact_point = [0.0, 0.0, -0.3892]
    application_point = [0.0, 0.0, 0.0]
    contact_lever = [0.0, 0.0, -0.3892]
    projected_lever = [0.0, 0.0, 0.0]
    axle = [0.0, 1.0, 0.0]
    lever = contact_lever if contact else projected_lever
    inverse_effective_mass, angular = contact_denominator_reference(
        lever, axle, mass_kg)
    effective_mass = 1.0 / inverse_effective_mass
    side_speed = 2.0
    lateral_factor = 0.8
    impulse = (-side_speed * effective_mass * lateral_factor * 1.0
               * BILATERAL_SCALE * (mass_kg / 3.0) * DT)
    return {
        "selected_lever": "contact" if contact else "projected",
        "contact_lever": contact_lever,
        "projected_lever": projected_lever,
        "application_point": application_point,
        "contact_point": contact_point,
        "axle": axle,
        "inverse_mass_term": 1.0 / mass_kg,
        "angular_term": angular,
        "inverse_effective_mass": inverse_effective_mass,
        "effective_mass_kg": effective_mass,
        "side_speed_mps": side_speed,
        "lateral_factor": lateral_factor,
        "tire_mu": 1.0,
        "impulse_n_s": impulse,
        "delta_v_mps": [axle[i] * impulse / mass_kg for i in range(3)],
    }


def _suspension_rows():
    def base_row(denom, normal_speed):
        return {"denom": denom, "normal_speed_mps": normal_speed,
                "wheel_mass_kg": 45.0}

    rows = []
    for denom, speed in ((0.05, -4.0), (0.9998, -0.5), (0.1, -3.0),
                         (0.1, 3.0), (0.35, -1.2), (0.05, 4.0)):
        for selectors in (ALL_ON, ALL_OFF):
            row = base_row(denom, speed)
            expected = suspension_expected(row, selectors)
            row.update({
                "clip_inv": expected["clip_inv"],
                "rel_vel_mps": expected["rel_vel_mps"],
                "threshold_applied": expected["threshold_applied"],
                "impulse_n_s": min(50.0, expected["total_impulse_cap"]),
                "damping_impulse": min(5.0, expected["damping_impulse_cap"]),
            })
            rows.append((row, selectors))
    return rows


def valid_corpus():
    hardpoint_row, tick = _curve_reference(contact=False)
    contact_row, _ = _curve_reference(contact=True)
    return {
        "suspension": _suspension_rows(),
        "curve": [(hardpoint_row, tick, ALL_ON), (contact_row, tick, ALL_OFF)],
        "mass": [(_mass_reference(contact=True), ALL_ON, True),
                 (_mass_reference(contact=False), ALL_OFF, True)],
        "mass_kg": DEFAULT_MASS_KG,
    }


# --------------------------------------------------------------------------
# the 15 named fault mutations
# --------------------------------------------------------------------------

def _curve_fault(**overrides):
    row, tick = _curve_reference()
    row.update(overrides)
    return row, tick


def _mass_from_lever(lever, selectors_label="contact", mass_kg=DEFAULT_MASS_KG,
                     inverse_inertia=INVERSE_INERTIA_LOCAL):
    """Keep the logged contact geometry and change only the denominator inputs.

    This is what a faulted build would look like when the wrong lever feeds the
    Jacobian but the reported contact point and its lever stay truthful.
    """
    row = _mass_reference(contact=True, mass_kg=mass_kg)
    denominator, angular = contact_denominator_reference(
        lever, row["axle"], mass_kg, inverse_inertia)
    effective_mass = 1.0 / denominator
    impulse = (-row["side_speed_mps"] * effective_mass * row["lateral_factor"]
               * row["tire_mu"] * BILATERAL_SCALE * (mass_kg / 3.0) * DT)
    row.update({
        "selected_lever": selectors_label,
        "angular_term": angular,
        "inverse_effective_mass": denominator,
        "effective_mass_kg": effective_mass,
        "impulse_n_s": impulse,
        "delta_v_mps": [row["axle"][i] * impulse / mass_kg
                        for i in range(3)],
    })
    return row


def _suspension_fault(selectors, **overrides):
    row = {"denom": 0.05, "normal_speed_mps": -4.0, "wheel_mass_kg": 45.0}
    expected = suspension_expected(row, selectors)
    row.update({
        "clip_inv": expected["clip_inv"],
        "rel_vel_mps": expected["rel_vel_mps"],
        "threshold_applied": expected["threshold_applied"],
        "impulse_n_s": 40.0,
        "damping_impulse": 5.0,
    })
    row.update(overrides)
    return row, selectors


def scalar_denominator_check():
    """The pinned reference denominators require the contact lever and the
    configured inertia axes.

    Returns (ok, detail). This is the oracle for the lever-choice and
    inertia-frame faults (C1, C2, C3, C5) at the scalar level: each wrong
    choice must miss the documented reference value by far more than the
    float32 noise.
    """
    detail = {}
    ok = True
    for wheel, values in REFERENCE_DENOMINATORS.items():
        contact = values["contact"]
        projected = values["projected"]
        difference = abs(contact - projected) / contact
        detail[wheel] = {
            "contact": contact,
            "projected": projected,
            "relative_difference": difference,
        }
        if difference < 0.15:
            ok = False
        impulse_contact = REFERENCE_IMPULSES[wheel]["contact"]
        impulse_projected = REFERENCE_IMPULSES[wheel]["projected"]
        impulse_difference = (abs(impulse_contact - impulse_projected)
                             / abs(impulse_contact))
        detail[wheel]["impulse_contact"] = impulse_contact
        detail[wheel]["impulse_projected"] = impulse_projected
        detail[wheel]["impulse_relative_difference"] = impulse_difference
        if impulse_difference < 0.15:
            ok = False
    # Omitting the angular term (C3) yields exactly 1/m and cannot reproduce a
    # reference contact denominator.
    for wheel, values in REFERENCE_DENOMINATORS.items():
        reference = values["contact"]
        inverse_mass_only = 1.0 / DEFAULT_MASS_KG
        relative = abs(inverse_mass_only - reference) / reference
        detail[wheel]["inverse_mass_only_relative_error"] = relative
        if relative < 0.2:
            ok = False
    # Swapping the principal axes (C5) changes the angular term for a lever
    # that is not symmetric in x/y.
    lever = [0.0, 0.0, -0.3892]
    axle = [0.0, 1.0, 0.0]
    correct, _ = contact_denominator_reference(lever, axle)
    swapped_inertia = (INVERSE_INERTIA_LOCAL[1], INVERSE_INERTIA_LOCAL[0],
                       INVERSE_INERTIA_LOCAL[2])
    swapped, _ = contact_denominator_reference(lever, axle,
                                               inverse_inertia=swapped_inertia)
    relative = abs(swapped - correct) / correct
    detail["swapped_axes_relative_change"] = relative
    if relative < 0.05:
        ok = False
    return ok, detail


def fault_corpus():
    """Each named fault as the rows a faulted build would log.

    `owning_checks` is the specific assertion that must catch it, so the harness
    proves the assertion and not merely "something changed".
    """
    curve_ref, tick_ref = _curve_reference()
    mass_ref = _mass_reference()
    failures = {}

    # A. Suspension relative-velocity threshold
    failures["A1_always_scale_rel_vel"] = {
        "treatment": "A",
        "description": "unconditional relVel below the threshold",
        "owning_checks": {"rel_vel"},
        "suspension": [_suspension_fault(ALL_ON, rel_vel_mps=-40.0,
                                         threshold_applied=False)],
    }
    failures["A2_greater_equal_boundary"] = {
        "treatment": "A",
        "description": "denom >= 0.1 selects the opposite branch",
        "owning_checks": {"rel_vel", "threshold_branch"},
        "suspension": [_suspension_fault(
            ALL_ON, denom=0.1, rel_vel_mps=-30.0, threshold_applied=False)],
    }
    failures["A3_fallback_clip_one"] = {
        "treatment": "A",
        "description": "fallback clipInv of 1 instead of 10",
        "owning_checks": {"clip_inv"},
        "suspension": [_suspension_fault(ALL_ON, clip_inv=1.0)],
    }
    failures["A4_abs_normal_speed"] = {
        "treatment": "A",
        "description": "abs(dot) or reversed normal selects the wrong sign",
        "owning_checks": {"rel_vel"},
        "suspension": [_suspension_fault(ALL_OFF, rel_vel_mps=40.0)],
    }
    failures["A5_drop_impulse_caps"] = {
        "treatment": "A",
        "description": "compression no-reversal cap and 12000*dt cap removed",
        "owning_checks": {"total_cap", "damping_cap"},
        "suspension": [_suspension_fault(ALL_ON, impulse_n_s=150.0,
                                         damping_impulse=200.0)],
    }

    # B. Wheel-hardpoint velocity sampling
    failures["B1_contact_point_sample"] = {
        "treatment": "B",
        "description": "curve velocity sampled at the contact point",
        "owning_checks": {"sample_velocity", "curve_side", "curve_input"},
        "curve": [_curve_fault(
            sample_velocity=list(curve_ref["contact_velocity"]),
            side_speed_mps=1.0,
            along_speed_mps=8.0,
            curve_input=curve_input_expected(1.0, 8.0))],
    }
    failures["B2_omit_omega_cross"] = {
        "treatment": "B",
        "description": "COM linear velocity only, w x r omitted",
        "owning_checks": {"sample_velocity", "curve_side", "curve_input"},
        "curve": [_curve_fault(
            sample_velocity=list(curve_ref["contact_velocity"]),
            side_speed_mps=1.0,
            along_speed_mps=8.0,
            curve_input=curve_input_expected(1.0, 8.0))],
    }
    reversed_cross = [curve_ref["contact_velocity"][i]
                      - (curve_ref["sample_velocity"][i]
                         - curve_ref["contact_velocity"][i])
                      for i in range(3)]
    failures["B3_reversed_cross"] = {
        "treatment": "B",
        "description": "reversed w x r sign",
        "owning_checks": {"sample_velocity", "curve_side", "curve_input"},
        "curve": [_curve_fault(
            sample_velocity=reversed_cross,
            side_speed_mps=dot(reversed_cross, curve_ref["axle"]),
            along_speed_mps=dot(reversed_cross, curve_ref["drive_direction"]),
            curve_input=curve_input_expected(
                dot(reversed_cross, curve_ref["axle"]),
                dot(reversed_cross, curve_ref["drive_direction"])))],
    }
    arm_cm = [100.0 * value for value in
              sub(curve_ref["hardpoint"], curve_ref["contact_point"])]
    cm_velocity = [curve_ref["contact_velocity"][i]
                   + cross(tick_ref["pre_angular_velocity"], arm_cm)[i]
                   for i in range(3)]
    failures["B4_centimetre_arm"] = {
        "treatment": "B",
        "description": "hardpoint arm converted to centimetres",
        "owning_checks": {"sample_velocity", "curve_side", "curve_input"},
        "curve": [_curve_fault(
            sample_velocity=cm_velocity,
            side_speed_mps=dot(cm_velocity, curve_ref["axle"]),
            along_speed_mps=dot(cm_velocity, curve_ref["drive_direction"]),
            curve_input=curve_input_expected(
                dot(cm_velocity, curve_ref["axle"]),
                dot(cm_velocity, curve_ref["drive_direction"])))],
    }
    failures["B5_threshold_scaled"] = {
        "treatment": "B",
        "description": "0.05 m/s curve threshold applied as 5 m/s",
        "owning_checks": {"curve_input"},
        "curve": [_curve_fault(curve_input=0.0)],
    }

    # C. Contact-point effective mass. The lever still has to look like the
    # contact point so the treatment's own label check cannot carry the test;
    # only the flat-ground inertia rebuild can separate them.
    projected_lever = [0.0, 0.0, 0.0]
    failures["C1_projected_lever"] = {
        "treatment": "C",
        "description": "projected lever reused in the denominator, label intact",
        "owning_checks": {"denominator_reference"},
        "mass": [(_mass_from_lever(projected_lever, "contact"), ALL_ON, True)],
    }
    hardpoint_lever = [0.0, 0.0, -0.3892 + 0.32]
    failures["C2_hardpoint_lever"] = {
        "treatment": "C",
        "description": "wheel hardpoint lever instead of the contact point",
        "owning_checks": {"denominator_reference"},
        "mass": [(_mass_from_lever(hardpoint_lever, "contact"), ALL_ON, True)],
    }
    failures["C3_inverse_mass_only"] = {
        "treatment": "C",
        "description": "angular Jacobian term omitted",
        "owning_checks": {"denominator_reference", "denominator"},
        "mass": [(_mass_from_lever([0.0, 0.0, 0.0], "contact"), ALL_ON, True)],
    }
    applied_at_contact = _mass_reference()
    applied_at_contact["application_point"] = list(
        applied_at_contact["contact_point"])
    failures["C4_apply_at_contact"] = {
        "treatment": "C",
        "description": "friction impulse applied at the contact point",
        "owning_checks": {"application_point"},
        "mass": [(applied_at_contact, ALL_ON, False)],
    }
    swapped_inertia = (INVERSE_INERTIA_LOCAL[1], INVERSE_INERTIA_LOCAL[0],
                       INVERSE_INERTIA_LOCAL[2])
    failures["C5_swapped_inertia_axes"] = {
        "treatment": "C",
        "description": "principal inertia axes swapped",
        "owning_checks": {"denominator_reference"},
        "mass": [(_mass_from_lever([0.0, 0.0, -0.3892], "contact",
                                   inverse_inertia=swapped_inertia),
                  ALL_ON, True)],
    }
    return failures


def _run_checks(rows, mass_kg=DEFAULT_MASS_KG):
    kinds = set()
    details = []
    for row, selectors in rows.get("suspension", []):
        for failure in check_suspension(row, selectors):
            kinds.add(failure[0])
            details.append(failure)
    for entry in rows.get("curve", []):
        row, tick = entry[0], entry[1]
        selectors = entry[2] if len(entry) > 2 else ALL_ON
        for failure in check_curve(row, tick, selectors):
            kinds.add(failure[0])
            details.append(failure)
    for entry in rows.get("mass", []):
        row, selectors = entry[0], entry[1]
        flat = entry[2] if len(entry) > 2 else False
        for failure in check_mass(row, mass_kg, selectors, flat_ground=flat):
            kinds.add(failure[0])
            details.append(failure)
    return kinds, details


def self_test(verbose=True):
    corpus = valid_corpus()
    valid_kinds, valid_details = _run_checks(corpus)
    rows = []
    for mutation, fault in fault_corpus().items():
        kinds, details = _run_checks(fault)
        owning = fault["owning_checks"]
        rows.append({
            "mutation": mutation,
            "treatment": fault["treatment"],
            "description": fault["description"],
            "owning_checks": sorted(owning),
            "failing_checks": sorted(kinds),
            "mutation_detected": bool(kinds & owning),
        })
    scalar_ok, scalar_detail = scalar_denominator_check()
    result = {
        "valid_corpus_clean": not valid_kinds,
        "valid_corpus_failures": [list(item) for item in valid_details],
        "scalar_denominator_reference": scalar_ok,
        "scalar_detail": scalar_detail,
        "mutations": rows,
        "all_mutations_detected": all(row["mutation_detected"] for row in rows),
        "mutation_count": len(rows),
    }
    if verbose:
        status = "PASS" if result["valid_corpus_clean"] else "FAIL"
        print(f"[ORACLE] valid corpus: {status} "
              f"({len(valid_details)} unexpected failures)")
        print(f"[ORACLE] scalar denominator reference: "
              f"{'PASS' if scalar_ok else 'FAIL'}")
        for row in rows:
            print(f"[ORACLE] {row['mutation']:30} {row['treatment']} "
                  f"{'caught' if row['mutation_detected'] else 'MISSED':6} "
                  f"{','.join(row['failing_checks'])}")
        print(f"[ORACLE] {result['mutation_count']} faults, all caught: "
              f"{'yes' if result['all_mutations_detected'] else 'NO'}")
    return result


if __name__ == "__main__":
    import json
    import sys
    wants_json = "--json" in sys.argv
    outcome = self_test(verbose=not wants_json)
    if wants_json:
        print(json.dumps(outcome, indent=2))
    sys.exit(0 if (outcome["valid_corpus_clean"]
                   and outcome["all_mutations_detected"]
                   and outcome["scalar_denominator_reference"]) else 1)
