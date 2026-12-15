# RocketGPU accepted baseline (Gate 2)

**Status:** PINNED — human-accepted working version; protect with regression
evidence. Machine-readable record:
`config/reference/rocketgpu-accepted-baseline.json`.
**Owner:** Newton (reference verification).
**Issue:** `issue-0238d76dc3ed` (context `ctx-80b84c87298c`).

## Accepted identity

| Item | Identity |
|---|---|
| Human acceptance | "RocketGPU physics feels 1:1 with Rocket League. Preserve this working version." |
| Accepted run | `20261214_230719`, profile `vehicle-freeplay`, map `rl_arena`, backend `rocketgpu` |
| Game build | generation 1257, DLL SHA-256 `398fbe19d560b97431b037f05e1b41993b88f7a22fb13f9c781ddb26842c6ce4` |
| Local / GitHub commit | `93fe722d176e3d02625029604d01187dc6e363c5` on `codex/creative-studio` |
| RocketGPU revision | `506bb8ab02909beedaab4cf6e510e1b59254e197` (1.4.1, MIT) |
| RocketGPU library SHA-256 | `d924d66f187b577bd17afedbfb8e762fcfc9e6e8a976e60d9652465c7fbb8e47` |
| Arena reference manifest | `5741b495fee13f0cb486d64b3ef250f684c0679a4075729366c3a70e709a7f6c` |
| Runtime arena manifest file | `assets/maps/rl/rocketgpu/manifest.json` SHA-256 `7d14c4a3a8d85eb7847d87e574a5c53b36131d0209e0ad830b231cfd1ae7904c` |
| Config hashes | See `configuration` map in the JSON record |

The accepted commit is the pre-fix integration baseline. Gate 2 follow-up fixes
(ball snap, control signs, infinite boost) are downstream integration changes;
they must leave the native solver, arena, and physics configuration identities
above unchanged unless a demonstrated discrepancy receives coordinated review.

## Bit-exact evidence to preserve

The checksum manifest is the `verification_evidence` block of the JSON record.
Key reports under `.dev/rl-physics-gate1/`:

- `rocketgpu-suite-d01-v5.json` — 398 scored / 357 exact segments, 2,428,246 /
  2,459,970 exact fields, 134,236 / 136,665 exact body-ticks, tick-0 restoration
  25,920/25,920 exact.
- `rocketgpu-d01-s49-semantics.json`, `rocketgpu-d01-s7-semantics.json` —
  targeted exact segments (s49 airborne, s7 grounded; also s119 and s35).
- `rocketgpu-suite-scenarios-sample2-v2.json`,
  `rocketgpu-suite-v3-broad-sample.json` — sampled scenario and broad v3
  results.
- `rocketgpu-faults-d01-v3.json` — 5/5 fault detection.
- `rocketgpu-v5-alignment.json` — v5 alignment 8/9 files, 203,289 matching
  frames.
- `arena-reference-geometry.json`, `arena-geometry-audit.json` — derived
  collision arena geometry audit (`issues=[]`); official mesh equivalence is
  not claimed.
- `jitter-d01-s300-car2.json`, `jitter-u11-s12-car5.json` — reference-derived
  vertical micro-oscillation is reproduced bit-for-bit by native RocketGPU.

## Regression rule

Any change to `src/rl_physics/` or the solver dependency must be checked against
these pinned identities and the targeted exact segments must remain bit-exact.
A change that alters native solver output without a demonstrated reference
discrepancy is a regression, not tuning. Downstream networking, input and UI
fixes must carry their own tests without modifying solver constants.
