"""Standalone Whiskers V5 reference -> ONNX parity experiment.

Development-only. Requires the pinned upstream checkout and torch/onnx/onnxruntime.
It does not import MiMITA or ship a Python runtime dependency.

Upstream: https://github.com/adventure-gpt/whiskers-v5-bot
Commit:   c301ec471a6b94c0f61d4256e334f5baef6ecd0d (MIT)
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
import torch

OBS_DIM = 462  # 297 global (including ball prediction) + 5 other-car slots * 33 = at most 3v3
ACTION_COUNT = 90
DECISION_TICKS = 8  # RLBot game ticks; 15 decisions/s


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def load_reference(src: Path):
    import sys
    sys.path.insert(0, str(src))
    from whiskers.model import build_model

    checkpoint = torch.load(src / "model.pt", map_location="cpu", weights_only=False)
    cfg = checkpoint["config"]["model"]
    if cfg.get("attention", 0) or cfg.get("memory", 0):
        raise SystemExit("This pinned policy is expected to have no attention/memory; contract changed.")
    model = build_model(cfg)
    # The published inference checkpoint contains actor weights only.
    actor_state = {k[len("actor."):]: v for k, v in checkpoint["model"].items() if k.startswith("actor.")}
    model.actor.load_state_dict(actor_state, strict=True)
    model.eval()
    return model, checkpoint["steps"]


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", type=Path, required=True, help="pinned upstream src directory")
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    import onnx
    import onnxruntime as ort

    model, steps = load_reference(args.src)
    weight_hash = sha256(args.src / "model.pt")
    expected_weight_hash = "49b757e058f86317d4b37b163e0c36bc2742854a3c80da501c1decc0306f3ef7"
    if weight_hash != expected_weight_hash:
        raise SystemExit(f"weight hash mismatch: {weight_hash}")
    class Actor(torch.nn.Module):
        def __init__(self, policy):
            super().__init__()
            self.policy = policy
        def forward(self, obs):
            return self.policy.actor(obs).float()

    actor = Actor(model).eval()
    dummy = torch.zeros((1, OBS_DIM), dtype=torch.float32)
    onnx_path = args.out / "whiskers-v5-c301ec4.onnx"
    torch.onnx.export(actor, (dummy,), onnx_path, input_names=["observation"], output_names=["logits"],
                      dynamic_axes={"observation": {0: "batch"}, "logits": {0: "batch"}},
                      opset_version=17, do_constant_folding=True)
    onnx.checker.check_model(onnx.load(onnx_path))
    session = ort.InferenceSession(str(onnx_path), providers=["CPUExecutionProvider"])

    rng = np.random.default_rng(20261215)
    # Deterministic inputs exercise all rows and both signs. These test conversion parity, not encoder correctness.
    cases = {
        "zeros": np.zeros((1, OBS_DIM), np.float32),
        "seeded_batch": rng.normal(0.0, 1.0, size=(3, OBS_DIM)).astype(np.float32),
        "clamped_edges": rng.uniform(-1.0, 1.0, size=(2, OBS_DIM)).astype(np.float32),
    }
    records = []
    max_abs = 0.0
    max_rel = 0.0
    for name, obs in cases.items():
        with torch.inference_mode():
            ref = actor(torch.from_numpy(obs)).numpy()
            ref_model = model.logits(torch.from_numpy(obs)).numpy()
        got = session.run(["logits"], {"observation": obs})[0]
        ref_top = ref.argmax(axis=1).tolist()
        got_top = got.argmax(axis=1).tolist()
        diff = np.abs(ref - got)
        denom = np.maximum(np.abs(ref), 1e-6)
        max_abs = max(max_abs, float(diff.max()))
        max_rel = max(max_rel, float((diff / denom).max()))
        if ref_top != got_top or not np.allclose(ref, got, rtol=1e-4, atol=1e-5):
            raise SystemExit(f"PARITY FAIL {name}: top {ref_top} vs {got_top}, max_abs={diff.max()}")
        if not np.allclose(ref, ref_model, rtol=0, atol=1e-7):
            raise SystemExit(f"reference actor/logits disagreement for {name}")
        records.append({
            "name": name,
            "observation_sha256": hashlib.sha256(obs.tobytes()).hexdigest(),
            "shape": list(obs.shape),
            "reference_logits": ref.tolist(),
            "onnx_logits": got.tolist(),
            "reference_actions": ref_top,
            "onnx_actions": got_top,
            "max_abs": float(diff.max()),
        })
    manifest = {
        "policy": "Whiskers V5",
        "repo": "https://github.com/adventure-gpt/whiskers-v5-bot",
        "commit": "c301ec471a6b94c0f61d4256e334f5baef6ecd0d",
        "license": "MIT",
        "training_steps": steps,
        "producer": {"python": __import__("sys").version.split()[0], "torch": torch.__version__,
                     "numpy": np.__version__, "onnx": onnx.__version__,
                     "onnxruntime": ort.__version__},
        "model_pt_sha256": weight_hash,
        "onnx_sha256": sha256(onnx_path),
        "observation_dim": OBS_DIM,
        "action_count": ACTION_COUNT,
        "decision_interval_rlbot_ticks": DECISION_TICKS,
        "decision_hz_at_120hz": 120 / DECISION_TICKS,
        "max_team_size_demonstrated_by_architecture": 3,
        "max_cars_in_observation": 6,
        "fixture_semantics": "deterministic tensors; verifies conversion only, not observation encoder parity",
        "tolerance": {"rtol": 1e-4, "atol": 1e-5},
        "max_abs_error": max_abs,
        "max_rel_error": max_rel,
        "cases": records,
    }
    (args.out / "parity-fixtures.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    np.save(args.out / "seeded_batch.npy", cases["seeded_batch"])
    print(json.dumps({k: manifest[k] for k in
                      ["model_pt_sha256", "onnx_sha256", "max_abs_error", "max_rel_error"]}, indent=2))
    print("PASS", len(records), "cases; actions identical")


if __name__ == "__main__":
    main()
