# Actor motion diagnostics specification — 2026-12-01

## Outcome

Drafted `docs/specs/debug-logging/actor-motion-diagnostics.md` for bounded server/client actor root-motion evidence. It separates authoritative roots, snapshot/interpolated/predicted/render roots, and skeletal pose; specifies 1-second aggregates, capped event episodes, candidate jitter/snap indicators, bounded history, event/CPU budgets, and a roughly 100-actor proof scenario. Added the route in `docs/ROUTER.md`.

Recorded playtest follow-ups on existing issues: `issue-8bfc1ca56222` (reported 15.0–17.9 Hz at about 100 actors), `issue-1510df0047db` (procedural arms jitter worse while aiming down), and `issue-7451c3a8f6bb` (reported hit rejection/damage mismatch and consumed rocket ammo without an authoritative shot). All are user reports without a new pinned run/build/journal and were marked accordingly. The new draft and the user's single code-editing/testing-owner workflow are tracked under `issue-b2244e2c5ff3`.

## Evidence and limits

Read-only source mapping identified existing interpolation/jitter traces in `src/network/multiplayer-interpolation.cpp`, pose trace in `src/entities/player-render.cpp`, alpha timing in `src/engine/engine-tick-replay.cpp`, and local reconciliation in `src/network/multiplayer-reconcile.cpp`. No source code was changed. No build or runtime/test was run. The spec remains DRAFT with open threshold, stage availability, and budget decisions; it does not diagnose a current code cause or authorize a gameplay fix. Review task: `actor-motion-spec-review`.

## Review

Checked referenced companion specs, issue records, and regression paths; the router target exists. `git diff --check` is clean for the routed file. The shared network-event budget table is an explicit coordinated follow-up before implementation. Documentation checker: see `docs/skills/documentation-checker-v1.md`.
