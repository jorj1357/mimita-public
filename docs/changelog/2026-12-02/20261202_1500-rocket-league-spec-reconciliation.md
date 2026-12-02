# Rocket League spec reconciliation

**Date:** 2026-12-02
**Issue:** `issue-e5a086b0a441`
**User context:** `ctx-db6aa4a7aa3e`

## Work completed

- Recorded the creator's ten answers in `docs/specs/vehicles/rocket-league-recovery-plan.md`: reconcile contradictions first, reorganize the full parity spec, move superseded rules to history, use RocketSim as reference with creator driving judgment authoritative, creator drives before agent route replay, fixed routes only after repeated acceptance, review numeric limits with the creator, consider RocketSim integration only if evidence supports it, avoid vehicle-specific rules, and include 240 FPS/60 Hz gates on each pass.
- Reorganized `docs/specs/vehicles/rocketsim-parity.md` so current behavior, implementation inventory, unapproved candidate parameters, historical proposals, evidence, and decisions are distinct. Removed old loop thresholds from active acceptance and marked ball/contact numbers as candidates pending creator review.
- Marked conflicting older Rocket League proposals in `docs/specs/gamemodes/vehicle-arena.md` as historical and routed the cross-spec notes in `docs/specs/vehicles/vehicles.md` to the parity contract.
- Preserved the separate per-tick trace block authored by the parallel trace work. This pass did adjust nearby non-trace §2b acceptance wording.
- Continued by `codex-graph-fps-how` (ctx acknowledged): closed the residual active contradictions left outside the sections above. In `vehicle-arena.md`, §11's wall/ceiling adhesion exception now defers to parity §1a (no permanent glue force); §16.1's scripted-yaw rule is marked historical for `rocketsimModel` because parity §5.2 derives yaw from lateral friction; §17.5's fuzz auto-right result is marked historical/not RL acceptance; §20's P7/P8 rows are marked diagnostic, with `side_rests == 0` called out as a proposed limit. `rocketsim-parity.md` was not edited because `rl-event-trace-impl` held it.

## Evidence and limits

- Documentation-only work. No source code, build, automated test, or gameplay run was performed.
- The recovery plan remains DRAFT. It records creator choices and an investigation sequence; the first handling slice and numeric physics limits still require review. No current runtime behavior is claimed as proven.
- Open after this pass: whether a stationary side rest is valid (parity §8 item 3) and the P8 `side_rests == 0` limit need a creator decision before becoming gates. The first behavior slice needs the creator to drive first; no live vehicle run was present at the 2026-12-02 evidence-watch check.
- Focused whitespace and link-path checks were run; results were clean.
