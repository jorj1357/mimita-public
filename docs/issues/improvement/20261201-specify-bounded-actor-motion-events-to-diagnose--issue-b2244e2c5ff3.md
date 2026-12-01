# issue-b2244e2c5ff3: Specify bounded actor-motion events to diagnose position jitter

## Human report (verbatim, immutable)

> We need to do like agent, we need to do like events tracking, like tracking the position of each NPC and seeing in logs like is it jittering back and forth between one position and another.


## Agent suggestion

### 2026-12-01T16:01:15.627Z — codex-playtest-spec-20261201

Specification draft is now at docs/specs/debug-logging/actor-motion-diagnostics.md and routed from docs/ROUTER.md. It covers root motion as a layer beside existing anim.pose.* events; bounded 20-sample in-memory histories, 1-second aggregates, episode events, and proposed thresholds/rate/CPU budgets. It remains DRAFT: threshold scale and code-stage availability need review before any implementation. No runtime evidence/build/test was produced in this documentation pass.

## Triage

### 2026-12-01T16:01:48.390Z — codex-playtest-spec-20261201

Summary: Review the draft bounded actor root-motion diagnostic contract against existing server tick and animation pose events; keep implementation unstarted until thresholds/stages/budgets are reviewed.
Owner: codex-playtest-spec-20261201
Priority: high

## Task linked

### 2026-12-01T16:04:15.474Z — codex-playtest-spec-20261201

Task: actor-motion-spec-review (step 0)

## Agent suggestion

### 2026-12-01T16:04:16.230Z — codex-playtest-spec-20261201

Documentation review refinement: actor-motion-diagnostics.md now has per-event rate/maximum-byte proposals. The shared network-event-contract.md per-event budget rows remain a required coordinated follow-up before implementation; that file has concurrent edits and was not changed here.

## Agent suggestion

### 2026-12-01T16:06:03.230Z — codex-playtest-spec-20261201

Read-only code map completed (source inspection, not runtime proof): src/network/multiplayer-interpolation.cpp::logInterpolationState already reports a bounded optional [NETINTERP STATE] trace with snapshot tick pair, alpha, buffer size, raw/final positions and snap/underrun/hold/extrapolation flags; JitterProbe aggregates interpolation samples. src/entities/player-render.cpp has an actor pose interpolation trace; src/engine/engine-tick-replay.cpp supplies render alpha; src/network/multiplayer-reconcile.cpp owns local reconciliation; server tick/NPC costs are already in their existing owners. The spec now says to reuse/extend these before adding anything and to promote only missing fields to canonical JSONL.
