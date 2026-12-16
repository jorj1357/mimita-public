#!/usr/bin/env python3
"""Check creative-platform external reuse decisions and third-party notices (C15).

Read-only documentation/license checker. It verifies:
- README links an existing docs/third-party-licenses.md;
- every local component recorded in the decision JSON exists on disk;
- every ledger external_reuse candidate has a decision and vice versa;
- GPL/GPLv3/GPLv2-only/LGPL candidates are not unconditionally approved for
  linking/integration, and required owner gates are present;
- the notices file names required existing components and flags the bundled
  GPL-enabled tools/ffmpeg.exe external-process obligations;
- no new library integration is silently approved without notices.

It does not inspect binaries, perform legal analysis, or build anything.
Exit codes: 0 pass, 1 validation failure, 2 usage/read error.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_DECISIONS = ROOT / "docs" / "investigations" / "2026-12-15-creative-platform-license-decisions.json"
DEFAULT_LEDGER = ROOT / "docs" / "investigations" / "2026-12-15-creative-platform-capability-matrix.json"
DEFAULT_NOTICES = ROOT / "docs" / "third-party-licenses.md"
DEFAULT_README = ROOT / "README.md"

ALLOWED_DECISIONS = {
    "project_license", "existing_dependency_reuse", "existing_dependency_reuse_notice_verify",
    "external_process_only_owner_gate_redistribution", "external_reference_not_in_shared_checkout",
    "rejected_incompatible_reference_only", "rejected_incompatible_external_process_or_reference_only",
    "deferred_optional_compatible", "existing_external_process_only_lgpl_dynamic_deferred",
    "deferred_optional_lgpl_dynamic", "approved_reference_source_reuse_conditional",
    "deferred_optional_ui_dependency", "deferred_optional_plugin_host",
    "deferred_external_daemon", "deferred_optional_crdt_merge",
}
REQUIRED_GATES = {
    "C15-GATE-FFMPEG-BINARY-REDISTRIBUTION",
    "C15-GATE-LGPL-DYNAMIC",
    "C15-GATE-NEW-LIBRARY-NOTICE",
    "C15-GATE-OPENFX-TRUST",
}
REQUIRED_NOTICE_TOKENS = [
    "MiMITA", "MIT License", "flecs", "Luau", "manifold", "libjuice",
    "recastnavigation", "miniz", "rvo2", "blink", "cr", "miniaudio",
    "stb_image", "nlohmann/json", "tinygltf", "GLFW", "zlib",
    "ffmpeg.exe", "GPL", "external subprocess",
]
PROHIBITED_GPL_NAMES = {"Blender", "Kdenlive", "OpenShot", "Olive", "aubio", "Git"}


def check(decisions_path: Path = DEFAULT_DECISIONS,
          ledger_path: Path = DEFAULT_LEDGER,
          notices_path: Path = DEFAULT_NOTICES,
          readme_path: Path = DEFAULT_README,
          root: Path = ROOT) -> dict[str, Any]:
    failures: list[str] = []
    try:
        decisions = json.loads(decisions_path.read_text(encoding="utf-8"))
        ledger = json.loads(ledger_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        return {"passed": False, "failures": [f"cannot read decision/ledger JSON: {error}"]}
    try:
        notices = notices_path.read_text(encoding="utf-8")
        readme = readme_path.read_text(encoding="utf-8")
    except OSError as error:
        return {"passed": False, "failures": [f"cannot read notices/README: {error}"]}

    link = "docs/third-party-licenses.md"
    if link not in readme:
        failures.append(f"README does not link {link}")
    if not notices.strip():
        failures.append("notices file is empty")
    for token in REQUIRED_NOTICE_TOKENS:
        if token not in notices:
            failures.append(f"notices missing required token {token!r}")

    policy = decisions.get("policy") or {}
    if decisions.get("schema_version") != 1:
        failures.append("decision schema_version must be 1")
    if decisions.get("project_license") != "MIT":
        failures.append("project_license must be MIT")
    for key in ("new_dependency_default", "gpl_link_or_copy", "lgpl_dynamic_link",
                "external_process", "notice_checker", "notices_path"):
        if not policy.get(key):
            failures.append(f"policy.{key} missing")
    if policy.get("notice_checker") != "devscripts/check-third-party-licenses.py":
        failures.append("policy.notice_checker must reference devscripts/check-third-party-licenses.py")
    if policy.get("notices_path") != "docs/third-party-licenses.md":
        failures.append("policy.notices_path must be docs/third-party-licenses.md")
    if "new_dependency_default" in policy and not any(
            word in str(policy["new_dependency_default"]).lower() for word in ("not_approved", "not approved")):
        failures.append("new dependency default must require explicit approval")

    gates = decisions.get("owner_gates") or []
    gate_ids = {str(item.get("gate_id")) for item in gates if isinstance(item, dict)}
    for gate in sorted(REQUIRED_GATES - gate_ids):
        failures.append(f"missing owner gate {gate}")
    for item in gates:
        if not isinstance(item, dict) or not item.get("gate_id") or not item.get("description"):
            failures.append("owner_gate entry must have gate_id and description")

    local_components = decisions.get("local_components")
    if not isinstance(local_components, list) or not local_components:
        failures.append("local_components must be a non-empty list")
    else:
        for index, item in enumerate(local_components):
            if not isinstance(item, dict):
                failures.append(f"local_components[{index}] must be object")
                continue
            path_text = str(item.get("path", ""))
            if not path_text:
                failures.append(f"local_components[{index}] missing path")
                continue
            if not (root / path_text).exists():
                failures.append(f"local component path missing: {path_text}")
            for key in ("name", "license", "decision"):
                if not item.get(key):
                    failures.append(f"local_components[{index}] missing {key}")
            if item.get("decision") not in ALLOWED_DECISIONS:
                failures.append(f"local_components[{index}] unknown decision {item.get('decision')!r}")
            if "GPL" in str(item.get("license", "")).upper() and "external" not in str(item.get("license", "")).lower():
                failures.append(f"local_components[{index}] GPL local component must be external/rejected")

    ledger_candidates = {
        str(item.get("candidate")) for item in ledger.get("external_reuse", [])
        if isinstance(item, dict) and item.get("candidate")
    }
    candidates = decisions.get("candidates")
    if not isinstance(candidates, dict):
        failures.append("candidates must be an object")
        candidates = {}
    decision_names = set(candidates.keys())
    for missing in sorted(ledger_candidates - decision_names):
        failures.append(f"ledger external candidate missing decision: {missing}")
    for extra in sorted(decision_names - ledger_candidates):
        failures.append(f"decision candidate missing from ledger external_reuse: {extra}")
    approved_names = []
    for name, item in candidates.items():
        if not isinstance(item, dict):
            failures.append(f"candidate {name} must be object")
            continue
        license_text = str(item.get("license", ""))
        decision = str(item.get("decision", ""))
        if not license_text:
            failures.append(f"candidate {name} missing license")
        if decision not in ALLOWED_DECISIONS:
            failures.append(f"candidate {name} unknown decision {decision!r}")
        if not isinstance(item.get("approved_for_integration"), bool):
            failures.append(f"candidate {name} approved_for_integration must be bool")
        if not item.get("obligations"):
            failures.append(f"candidate {name} missing obligations")
        upper_license = license_text.upper()
        has_gpl = "GPL" in upper_license.replace("LGPL", "")
        has_lgpl = "LGPL" in upper_license
        if name in PROHIBITED_GPL_NAMES and item.get("approved_for_integration"):
            failures.append(f"candidate {name} is GPL/incompatible and must not be approved for integration")
        if has_gpl and name != "Godot":
            # Any GPL candidate (Blender/aubio/Git/Kdenlive/OpenShot/Olive/GPL FFmpeg)
            # may only be rejected, reference-only, or external-process-only.
            if item.get("approved_for_integration"):
                failures.append(f"GPL candidate {name} must not be approved for integration")
            if not any(token in decision for token in ("rejected", "external_process_only", "existing_external_process")):
                failures.append(f"GPL candidate {name} decision must be rejected/reference/external-process-only")
            if name in PROHIBITED_GPL_NAMES and "rejected" not in decision:
                failures.append(f"GPL candidate {name} must be rejected for integration")
        if "MPL" in upper_license and item.get("approved_for_integration"):
            if "external" not in decision:
                failures.append(f"MPL candidate {name} approval must remain external/separate process")
        if has_lgpl and item.get("approved_for_integration"):
            if not item.get("owner_gate"):
                failures.append(f"LGPL candidate {name} requires owner_gate before approval")
        if item.get("approved_for_integration"):
            approved_names.append(name)
            if "notice" not in notices.lower() and name != "miniaudio":
                failures.append(f"approved candidate {name} missing notice mention")
            if name != "miniaudio":
                failures.append(f"new candidate {name} approved without explicit C15 follow-up (only existing miniaudio is pre-approved)")
        if name in ("FFmpeg", "MLT", "OpenFX") and not item.get("owner_gate"):
            failures.append(f"candidate {name} requires owner_gate")
    if not any("ffmpeg.exe" in notices for _ in [0]):
        failures.append("notices must mention tools/ffmpeg.exe")

    return {
        "schema_version": 1,
        "tool": "check-third-party-licenses.py",
        "passed": not failures,
        "failure_count": len(failures),
        "failures": failures,
        "decisions_path": str(decisions_path),
        "notices_path": str(notices_path),
        "candidate_count": len(candidates),
        "ledger_candidate_count": len(ledger_candidates),
        "local_component_count": len(local_components or []),
        "approved_candidates": sorted(approved_names),
        "owner_gates": sorted(gate_ids),
        "status": decisions.get("status", ""),
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--decisions", default=str(DEFAULT_DECISIONS))
    parser.add_argument("--ledger", default=str(DEFAULT_LEDGER))
    parser.add_argument("--notices", default=str(DEFAULT_NOTICES))
    parser.add_argument("--readme", default=str(DEFAULT_README))
    parser.add_argument("--out", default="")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    report = check(Path(args.decisions), Path(args.ledger), Path(args.notices), Path(args.readme))
    text = json.dumps(report, indent=2)
    if args.out:
        out_path = Path(args.out)
        if not out_path.is_absolute():
            out_path = ROOT / out_path
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(text + "\n", encoding="utf-8")
        print(f"[third-party-licenses] wrote {out_path}")
    else:
        print(text)
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
