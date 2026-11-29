# issue-357a00126b5c: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-wait)

### 2026-11-29T20:37:20.819Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-1bc4ba46662f) at 2026-11-29T20:3xZ. Read-only: no source edit, no compiler, no build/test started by this agent, no fix or closure claimed.

ACCEPTANCE / PROOF-EXPECTATION CHECK (observability/friction record, not a behavior claim)
- Issue carries wait_id game-dll-build:2026-11-29T20:18:52.579Z, stage game_build, elapsed 60.141s, budget 60.0s, build_id 2026-11-29T20:18:47.249742Z, build_attempt_id game-dll-20261129T201852590583Z-67b711, source_generation 13, generation 899 target, request_ids [2026-11-29T20:18:16.396Z-5b891e54:mode3:game]. All required fields present.
- Reviewer wake queued exactly once: .dev/agent-wake/requests/wake-1bc4ba46662f.json is the only request for issue-357a00126b5c (created_utc 2026-11-29T20:19:53.690Z, status launched 20:28:21.101Z, agent build-wait-reviewer). No duplicate wake for this occurrence.

JOURNAL / EVIDENCE GAP (state as observation, mechanism not proven)
- The active root dev-loop daemon (pid 30292, started 20:13:17.674Z) has .dev/state.json events_path=null. I could not find any dev-loop.wait.over_budget line for this wait_id in any events.jsonl under logs/2026-11-29 (rg also found none in .dev/dev-loop-watch.log). So the "dev-loop wait event" half of the proof expectation exists only as the coordinator issue record; no persisted journal line for this occurrence. Same evidence-gap class as issue-0498cbef4ef3. Unknown: whether build_friction emits the over_budget event without a run journal.

ROOT CAUSE - THIS IS A REAL COMPILE, NOT A NO-OP (attempt game-dll-20261129T201852590583Z-67b711, revision 29bfe14d, source_generation 13)
- build.started 20:18:52.603. Manifest snapshot ~17.4s (20:18:52.9 -> 20:19:10). Object cache scan then translation units started: vehicle-profile.cpp at 20:19:10.696 (elapsed 18.09s), vehicle-system.cpp at 20:19:10.707.
- The 60s wait fired at ~20:19:52.75 while BOTH changed TUs were still mid-compile.
- vehicle-system.cpp: status failed at 20:21:36.208, compile 129.959s. Error: src/vehicles/vehicle-system.cpp:4849:57 talks about cannot convert VehicleProfileRegistry::ProfilePtr (std::shared_ptr<const VehicleProfile>) to const VehicleProfile*; line: const VehicleProfile* parityProfile = profileFor(state);
- vehicle-profile.cpp: status cancelled at 20:21:30.061 after 137.529s (sibling cancellation from the failing TU). build.failed total 164.777s, failed_phase compile, error "compile failed: 1 file(s) in 146.336s".
- First divergence for the WAIT: the budget is 60s, but two real changed TUs each took ~130-146s on this host. The over-budget wait is a legitimate symptom of build duration, not a policy false positive or a no-op.
- Host pressure (attempt postmortem): peak host CPU 100.0%, mean 94.71%, minimum available memory 122.9 MB, jobs=7, policy=host-saturated-aggressive-jobs. Contributes to per-TU compile slowness.

OBSERVABILITY DEFECT (minor, owner build_friction/dev-loop wait policy)
- The issue reason is a truncated progress fragment: 40.484,"build_attempt_id":... It was copied from the in-flight game_build.detail/message progress string (state.json shows the same mid-value fragment pattern), not the clean [GAME BUILD] revision=... line. It still carries build_attempt_id/source_generation/generation/revision, so the record is usable, but the leading fragment is noise and can confuse triage of this recurring class.

RECURRENCE / OWNERSHIP
- Same signature as the recurring over-budget game-dll-build class (dozens of prior build-friction issues; see also issue-d220df93f7cb, owner build-coordinator). Canonical coverage of stage accounting is umbrella issue-136d4553ff92. Treated as an occurrence of the existing class; no duplicate issue created.
- The actual build failure (vehicle-system.cpp:4849 type mismatch) is owned by rocket-rl-parity's RocketSim change; perf-240-60 already messaged rocket-rl-parity "Minimal compile unblock in vehicle-system.cpp:4849" at 20:22:06. Not claimed here.

RECOMMENDATIONS (no fix claimed)
1. Raise or reclassify the game-DLL build wait budget so a normal multi-TU compile (~90-165s here) does not auto-page a reviewer; keep a separate shorter stall/liveness threshold for genuine hangs.
2. Normalize the wait reason to the [GAME BUILD] revision=... line or a structured {build_attempt_id,revision,generation,source_generation} object; never copy a truncated progress fragment.
3. Persist dev-loop.wait.over_budget to a journal even when the root daemon has no active run (events_path null), so the wait-event half of the proof is durable.
4. Fix vehicle-system.cpp:4849 (ProfilePtr vs const VehicleProfile*) under its owner; that is the true build failure behind this attempt.

CONFIDENCE
- High: attempt identity, stage timings, wait and wake exactly-once, and the vehicle-system.cpp:4849 compile failure identity.
- Medium: the journal-gap cause and the reason-truncation source.
- No runtime/behavior proof applies to this friction record. No source edited; no build/test started by this agent.
