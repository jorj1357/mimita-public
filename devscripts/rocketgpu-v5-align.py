"""Cross-check v5 API alignment files against v3 full-state recordings.

Verifies shared frame indices/order and compares RLBot v5 car/ball positions
(UU) with v3 full-state truth positions (Bullet * 50) at the same frames.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

import numpy as np


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--v3",
                        default=".dev/references/rocketgpu/fullstate-suite-v3/data")
    parser.add_argument("--v5",
                        default=".dev/references/rocketgpu/fullstate-suite-v5/data")
    parser.add_argument("--json",
                        default=".dev/rl-physics-gate1/rocketgpu-v5-alignment.json")
    args = parser.parse_args()
    v3_dir = Path(args.v3)
    v5_dir = Path(args.v5)
    report = {"records": [], "summary": {}}
    total_frames = 0
    matched_frames = 0
    missing = []
    for path in sorted(v5_dir.glob("*.api.npz")):
        name = path.name[:-len(".api.npz")]
        v3_path = v3_dir / f"{name}.npz"
        entry = {"recording": name}
        if not v3_path.exists():
            entry["status"] = "missing_in_v3"
            missing.append(name)
            report["records"].append(entry)
            continue
        z5 = np.load(path, allow_pickle=True)
        with np.load(v3_path, allow_pickle=True) as z3:
            meta = json.loads(z3["meta"].tobytes())
            frames3 = np.asarray(z3["frame"], dtype=np.int64)
            frames5 = np.asarray(z5["frame"], dtype=np.int64)
            ncars = int(meta["ncars"])
            same_frames = bool(np.array_equal(frames3, frames5))
            entry.update({
                "status": "aligned" if same_frames else "frame_mismatch",
                "v3_frames": int(len(frames3)),
                "v5_frames": int(len(frames5)),
                "frames_equal": same_frames,
                "ncars": ncars,
                "v5_rlbot_car_shape": list(z5["rlbot_cars"].shape),
                "v5_rlbot_ball_shape": list(z5["rlbot_ball"].shape),
                "v5_game_ok_fraction": float(z5["game_ok"].mean()),
                "v5_rlbot_ok_fraction": float(z5["rlbot_ok"].mean()),
            })
            total_frames += int(len(frames5))
            if same_frames:
                matched_frames += int(len(frames5))
                if z5["rlbot_cars"].shape[0] == len(frames5) and ncars <= z5["rlbot_cars"].shape[1]:
                    truth = z3["truth"]
                    # v3 truth order has ncars cars followed by ball.
                    car_actual = z5["rlbot_cars"][:, :ncars, 0:3].astype(np.float64)
                    car_truth = truth[:, :ncars, 0:3].astype(np.float64) * 50.0
                    diff_car = np.abs(car_actual - car_truth)
                    ball_actual = z5["rlbot_ball"][:, 0:3].astype(np.float64)
                    ball_truth = truth[:, ncars, 0:3].astype(np.float64) * 50.0
                    diff_ball = np.abs(ball_actual - ball_truth)
                    valid_car = np.isfinite(diff_car)
                    valid_ball = np.isfinite(diff_ball)
                    entry.update({
                        "car_position_alignment_uu": {
                            "finite_fraction": float(valid_car.mean()),
                            "finite_samples": int(valid_car.sum()),
                            "mean": float(diff_car[valid_car].mean()
                                          if valid_car.any() else float("nan")),
                            "p95": float(np.percentile(diff_car[valid_car], 95)
                                         if valid_car.any() else float("nan")),
                            "max": float(diff_car[valid_car].max()
                                         if valid_car.any() else float("nan")),
                            "within_0_01_uu_fraction_of_finite": float(
                                (diff_car[valid_car] <= 0.01).mean()
                                if valid_car.any() else 0.0),
                            "within_0_01_uu_fraction_of_all": float(
                                ((diff_car <= 0.01) & valid_car).mean()),
                        },
                        "ball_position_alignment_uu": {
                            "finite_fraction": float(valid_ball.mean()),
                            "finite_samples": int(valid_ball.sum()),
                            "mean": float(diff_ball[valid_ball].mean()
                                          if valid_ball.any() else float("nan")),
                            "p95": float(np.percentile(diff_ball[valid_ball], 95)
                                         if valid_ball.any() else float("nan")),
                            "max": float(diff_ball[valid_ball].max()
                                         if valid_ball.any() else float("nan")),
                            "within_0_01_uu_fraction_of_finite": float(
                                (diff_ball[valid_ball] <= 0.01).mean()
                                if valid_ball.any() else 0.0),
                            "within_0_01_uu_fraction_of_all": float(
                                ((diff_ball <= 0.01) & valid_ball).mean()),
                        },
                    })
        report["records"].append(entry)
    report["summary"] = {
        "v5_files": len(report["records"]),
        "aligned_files": sum(1 for r in report["records"]
                             if r.get("status") == "aligned"),
        "missing_in_v3": missing,
        "total_v5_frames": total_frames,
        "frames_matching_v3": matched_frames,
    }
    out = Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report["summary"], indent=2))
    for record in report["records"]:
        if record.get("status") != "aligned":
            print(record["recording"], record.get("status"))
            continue
        car = record["car_position_alignment_uu"]
        ball = record["ball_position_alignment_uu"]
        print(f"{record['recording']}: frames={record['v5_frames']} "
              f"car max={car['max']:.6g} uu "
              f"within0.01_finite={car['within_0_01_uu_fraction_of_finite']:.4f} "
              f"ball max={ball['max']:.6g} uu "
              f"within0.01_finite={ball['within_0_01_uu_fraction_of_finite']:.4f}")


if __name__ == "__main__":
    main()
