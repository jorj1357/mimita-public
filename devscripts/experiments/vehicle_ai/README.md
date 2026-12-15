# Whiskers V5 reference inference experiment

Development-only evidence for `issue-e861af9f7a13` and
`docs/specs/gamemodes/vehicle-ai.md`. This is not a game runtime dependency.

## Pinned upstream

- Repository: https://github.com/adventure-gpt/whiskers-v5-bot
- Commit: `c301ec471a6b94c0f61d4256e334f5baef6ecd0d`
- Licence: MIT (`WHISKERS-LICENSE.txt`)
- Weights: `src/model.pt`, SHA-256
  `49b757e058f86317d4b37b163e0c36bc2742854a3c80da501c1decc0306f3ef7`
- Policy input: float32 `[batch, 462]`
- Policy output: `[batch, 90]` action logits
- Decision interval: 8 RLBot ticks (15 Hz at 120 Hz)
- Maximum cars in architecture: self plus five others (3v3)

## Reproduce

Acquire the pinned checkout outside the product tree, then install development
packages (`torch`, `numpy`, `onnx`, `onnxruntime`) in an environment. No game
build is involved.

```powershell
git clone https://github.com/adventure-gpt/whiskers-v5-bot.git C:\temp\whiskers-v5
git -C C:\temp\whiskers-v5 checkout c301ec471a6b94c0f61d4256e334f5baef6ecd0d
python devscripts/experiments/vehicle_ai/whiskers_parity.py `
  --src C:\temp\whiskers-v5\src --out C:\temp\whiskers-parity
```

The script exports the actor to ONNX, runs the original PyTorch model and ONNX
Runtime on the same deterministic tensors, requires identical top actions and
checks numerical tolerance. `parity-fixtures.json` preserves the actual
reference and ONNX logits, action indices, hashes and errors. The tensors test
model conversion, not the not-yet-written MiMITA observation encoder.
