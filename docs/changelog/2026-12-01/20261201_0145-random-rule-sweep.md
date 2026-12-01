# Randomized Graph Rule Experiments

## User request

> yes make a bunch more general rules like
> rules we can combine together at random and measure the results like dimension, cmoplex structures, does antthing stable happen propagation etc

## Changes

- Expanded `devscripts/emergence-toy.py` with 16 declarative local graph rewrite cards and a one-shot genesis rule. Added JSONC comments, rule validation, seeded random scheduling, motif/complexity/dimension/causal measurements, append-only run journals, saved manifests, replay, command-line sweep, and a GUI sweep/results window.
- Updated `docs/specs/simulation/relational-universe-emergence.md` with the supported schema, sweep behavior, acceptance, limitations, and observed run.

## Evidence

- `python -m py_compile devscripts/emergence-toy.py` succeeded.
- Fixed-seed command-line sweep: `--seed 42 --packs 8 --seeds 4 --events 100`; 64 runs completed. Open paths appeared in 32/64 runs, triangles in 16/64, and squares in 9/64. 33 runs reached the rewrite limit and 31 became quiescent. No run reached the graph caps.
- GUI sweep completed and displayed its comparison window: 64 runs, recorded pack seed `596695569`. Open paths appeared in 27/64 runs, triangles in 32/64, and squares in 13/64. Mean final graph size was 29.1 nodes / 27.6 connections; mean maximum causal depth was 6.00.
- Replayed the GUI sweep's saved manifest. All 64 graph hashes and all motif recurrence counts matched exactly.
- Dimension estimates remain exploratory-only. Many generated graphs were disconnected, making those fits invalid. Causal depth is event ancestry, not physical time or a physical signal. These results prove repeatable tooling, not emergent 3D space or physics.
- Artifacts: `.dev/emergence-toy/runs/rule-sweep-2026-12-01T01-34-50.219783Z/`, `.dev/emergence-toy/runs/rule-sweep-2026-12-01T01-37-25.192846Z/`, and replay `.dev/emergence-toy/runs/rule-sweep-2026-12-01T01-37-54.777915Z/`.

## Files changed

- `devscripts/emergence-toy.py`
- `docs/specs/simulation/relational-universe-emergence.md`
- `docs/changelog/2026-12-01/20261201_0145-random-rule-sweep.md`
