# issue-e69d9b2c3837: Automated 60 Hz / 240 FPS acceptance gate for the canonical payload scene

## Human report (verbatim, immutable)

> A: one-command PASS/FAIL/INCONCLUSIVE for 60 Hz + 240 FPS on the payload scene; visible-window sampler; dev-loop post-run hook; perf-attribution.json; EXE-vs-DLL rule; cites R-PERF-CLIENT-240-01 and R-NPC-SERVER-60HZ-01. perf gate (docs/handoffs/2026-12-06-lane-a-perf-gate.md) can u do this. Follow-up: 1. yes i agree, 2. non zero, ensure we know its inconclusivie not faking a pass, 3. yes i agree write in spec we amdea deicision for taht and later if we get tests to be quick enouh efficient enough then we can make them run every test but for now its opt in


## Assignment

### 2026-12-06T18:49:34.107Z — perf-gate

Owner: perf-gate

## Agent discussion and suggestions

### 2026-12-06T18:49:42.350Z — perf-gate

Message: `msg-4cf2712b549e` (message)

Subject: devscripts/dev-loop.py lease: Lane A perf-gate hook

Lane A (perf-gate, owner infra-evidence) needs one additive, opt-in post-run hook in devscripts/dev-loop.py: after the scenario finalizer writes its result, if the scenario JSON declares perf_gate, run devscripts/perf-goal-gate.py on the run dir, write <run>/perf-goal-gate.json, emit dev-loop.perf-gate.<status> with the report path, and return exit 2 for INCONCLUSIVE. Nothing else in dev-loop.py changes; existing scenario verdicts are untouched. You hold devscripts/dev-loop.py until 18:57:56Z. Reply with the exact line region you are editing, or that you are done/released and I will take the lease. I will not touch the file before your reply or the 10 minute liveness window.
