"""Track first divergences across RocketGPU v3 recordings.

Each segment is seeded once from the public start state and stepped one 120 Hz
physics tick per recorded control tick. The report persists first-divergence
tick/field plus aggregate counts so numerical work can be prioritized.
"""
from __future__ import annotations

import argparse
import importlib.util
import json
from pathlib import Path
import struct
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "rl_fullstate_verify", ROOT / "devscripts" / "rl-fullstate-verify.py")
VERIFY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(VERIFY)


def run_file_segments(worker, arrays, meta, indices, index, mesh=None,
                      planes=None):
    """Send every selected segment to one worker process, then split replies."""
    ncars = int(meta["ncars"])
    selected = []
    payload_parts = []
    for n in indices:
        seg = meta["segments"][n]
        ticks = min(int(seg["ticks"]), 120)
        rows = [index.get(int(seg["start"]) + k) for k in range(ticks)]
        if ticks == 0 or any(row is None for row in rows):
            continue
        payload_parts.append(VERIFY.pack_segment(
            arrays["public"][n], ncars, arrays["ctl"], arrays["drv"],
            int(seg["start"]), ticks, index))
        selected.append((n, seg, ticks, rows))
    if not selected:
        return []
    raw = VERIFY.run_worker(worker, b"".join(payload_parts) + struct.pack("<d", -1.0), 0,
                            mesh=mesh, planes=planes)
    offset = 0
    results = []
    for n, seg, ticks, rows in selected:
        nbytes = ticks * (ncars + 1) * 18 * 4
        chunk = raw[offset:offset + nbytes]
        offset += nbytes
        if len(chunk) != nbytes:
            results.append({"segment": n, "error": "short worker reply"})
            continue
        sim = np.frombuffer(chunk, dtype="<f4").reshape(ticks, ncars + 1, 18)
        truth = arrays["truth"][rows].astype(np.float64)
        result = VERIFY.compare_segment(sim, truth, ncars, ticks)
        results.append({
            "segment": n,
            "start_frame": int(seg["start"]),
            "ticks": ticks,
            "ncars": ncars,
            "passed_checks": result["passed_checks"],
            "within_1ulp_checks": result["within_1ulp_checks"],
            "total_checks": result["total_checks"],
            "first_divergence": result["first_divergence"],
            "max_error": result["max_error"],
            "absolute_error": result["absolute_error"],
        })
    return results


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", required=True)
    parser.add_argument("--worker", required=True)
    parser.add_argument("--glob", default="*.npz")
    parser.add_argument("--max-files", type=int)
    parser.add_argument("--max-segments", type=int, default=120)
    parser.add_argument("--min-ticks", type=int, default=20)
    parser.add_argument("--mesh")
    parser.add_argument("--planes")
    parser.add_argument("--json", required=True)
    args = parser.parse_args()
    data = Path(args.data)
    files = sorted(data.glob(args.glob))
    if args.max_files:
        files = files[:args.max_files]
    report = {
        "data": str(data),
        "worker": args.worker,
        "max_segments_per_file": args.max_segments,
        "min_ticks": args.min_ticks,
        "records": [],
        "summary": {},
    }
    total_checks = 0
    passed_checks = 0
    within_1ulp_checks = 0
    max_abs_error = {"pos": 0.0, "vel": 0.0, "angvel": 0.0, "rotation": 0.0}
    mean_abs_sum = {"pos": 0.0, "vel": 0.0, "angvel": 0.0, "rotation": 0.0}
    segments = 0
    segments_in_tolerance = 0
    first_tick_hist = {}
    first_field_hist = {}
    for path in files:
        try:
            z = np.load(path, allow_pickle=True)
            meta = json.loads(z["meta"].tobytes())
        except Exception as error:
            report["records"].append({
                "recording": path.name, "error": str(error)})
            continue
        if meta.get("controls_only"):
            report["records"].append({
                "recording": path.name, "skipped": "controls_only"})
            continue
        arrays = {
            "truth": z["truth"],
            "ctl": z["ctl"],
            "drv": z["drv"],
            "public": z["public"],
        }
        index = {int(f): i for i, f in enumerate(z["frame"])}
        file_record = {
            "recording": path.name,
            "ncars": int(meta["ncars"]),
            "segments": [],
        }
        selected = [
            n for n, seg in enumerate(meta["segments"][:args.max_segments])
            if min(int(seg["ticks"]), 120) >= args.min_ticks]
        try:
            results = run_file_segments(args.worker, arrays, meta, selected, index,
                                        mesh=args.mesh, planes=args.planes)
        except Exception as error:
            results = [{"segment": n, "error": str(error)} for n in selected]
        for result in results:
            file_record["segments"].append(result)
            segments += 1
            total_checks += result.get("total_checks", 0)
            passed_checks += result.get("passed_checks", 0)
            within_1ulp_checks += result.get("within_1ulp_checks", 0)
            absolute = result.get("absolute_error")
            if absolute:
                for key in max_abs_error:
                    max_abs_error[key] = max(max_abs_error[key],
                                             absolute[key]["max"])
                    mean_abs_sum[key] += absolute[key]["mean"]
            first = result.get("first_divergence")
            if "error" in result:
                first_field_hist["error"] = first_field_hist.get("error", 0) + 1
            elif first is None:
                segments_in_tolerance += 1
            else:
                tick = str(first["tick"])
                field = first["field"].split(".")[0]
                first_tick_hist[tick] = first_tick_hist.get(tick, 0) + 1
                first_field_hist[field] = first_field_hist.get(field, 0) + 1
        report["records"].append(file_record)
        z.close()
    report["summary"] = {
        "recordings": len(report["records"]),
        "segments": segments,
        "segments_in_tolerance": segments_in_tolerance,
        "passed_checks": passed_checks,
        "within_1ulp_checks": within_1ulp_checks,
        "total_checks": total_checks,
        "max_absolute_error": max_abs_error,
        "mean_absolute_error": {
            key: (value / segments if segments else 0.0)
            for key, value in mean_abs_sum.items()
        },
        "first_divergence_tick_histogram": dict(sorted(
            first_tick_hist.items(), key=lambda item: int(item[0]))),
        "first_divergence_field_histogram": dict(sorted(
            first_field_hist.items(), key=lambda item: -item[1])),
    }
    text = json.dumps(report, indent=2)
    out = Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(text + "\n", encoding="utf-8")
    print(json.dumps(report["summary"], indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
