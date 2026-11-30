# issue-0da0bdd0ac65: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (valid)

### 2026-11-29T23:24:12.054Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW by build-wait-reviewer (wake-2a1147b6e67f) — verdict: VALID (real elapsed over budget), no duplicate issue created; recurrence linked.

OBSERVED (facts, from dev-loop and build-timings artifacts)
- Reviewed wait: wait_id game-dll-build:2026-11-29T23:12:52.617Z, stage game_build, elapsed 60.019s vs 60s budget.
- Build attempt game-dll-20261129T231252632739Z-ba256d -> generation 912, revision b6ea26fe..., request build-request-555a073cd79e, source_generation 6.
- total_seconds 240.863; compile 165.514 (single TU src/engine/engine-tick-ui-overlays.cpp = 160.563s); link 21.944; publish 34.701 (publish.rename_and_hash 34.681s).
- Resource during this build: mean host CPU 97.03%, peak 100%, minimum available memory 335 MB (.dev/build-timings/game-dll-20261129T231252632739Z-ba256d.json postmortem + resource.json).
- Predecessor build game-dll-20261129T231136699262Z-f8fbec -> generation 911, revision 9b5b49..., request 2026-11-29T23:11:36.415Z-f27441ab:mode3:game compiled the SAME TU src/engine/engine-tick-ui-overlays.cpp in 39.274s with min free memory 861 MB, publish 0.522s, total 75.683s.
- That predecessor also breached the 60s budget -> separate issue-97a8e7f3491a (wait game-dll-build:2026-11-29T23:11:36.684Z, elapsed 60.076s). Two adjacent builds, both >60s, both recompiling engine-tick-ui-overlays.cpp.
- Issue record completeness: wait_id, stage, reason, elapsed, build_id/generation, request_ids present; reproduction/expected_behavior/acceptance/paths/proof_expectation present; readiness ready=true. No run_id is attached because a DLL build has no runtime run (N/A). 
- Reviewer wake: exactly one wake per wait occurrence — wake-2a1147b6e67f for this issue (created 2026-11-29T23:13:53.570Z, status launched) and wake-e13de514a623 for issue-97a8e7f3491a; no duplicate wake for this wait_id was found.

CONTRARY EVIDENCE
- Each build's own postmortem budget class was "under": gen 911 expected 120s (note by rocket-rl-parity), gen 912 expected 300s (note by payload-next-steps), both overrun_seconds negative. The 60s wait budget is stricter than either author estimate, so any multi-TU debug build will trip it even when the author's estimate was met.

INFERENCE (not proven)
- The dominant cost of the reviewed wait is the same TU compiling ~4x slower 76s later (39.3s -> 160.6s) while free memory fell 861 MB -> 335 MB and publish.rename_and_hash rose 0.5s -> 34.7s. This pattern points to host memory/IO pressure throttling the compiler and the rename+hash publish step, not to source complexity of a cart-VFX change.
- Two separate build requests were issued ~76s apart by two agents (rocket-rl-parity gen 911, payload-next-steps gen 912); the second recompiled a TU the first had just built. If the mode-3 batch had coalesced them, the TU would have compiled once.

UNKNOWNS
- The gen 912 resource sampler could not match server/client journals (runtime_alignment status "unavailable"), so the exact competing processes at 23:13-23:16 are unknown; the 335 MB floor implies heavy competing memory use but the owner is unproven.
- Whether the gen 911 39.3s figure is a true quiet baseline or already inflated by the live pair is unmeasured.

NEXT DISCRIMINATING CHECK
- On a quiet host with no live game pair, make one trivial edit to src/engine/engine-tick-ui-overlays.cpp and request a single build; record compile seconds, minimum free memory, and publish.rename_and_hash. Expect <=~40s compile and <1s publish if the pressure hypothesis holds; if it is still ~160s when quiet, the TU is genuinely over-complex and should be split.

CROSS-LINK / DUPLICATE POLICY
- This is a recurrence of issue-97a8e7f3491a (same stage, same dominant TU, adjacent builds); not creating a new issue. Note that build_friction._wait_issue keys uniqueness on wait_id, so each adjacent wait yields its own issue by design even for one root cause (risk already recorded on this issue).

No source edited. Code fix is out of scope for this review and is proposed separately on the build-latency improvement issue.
