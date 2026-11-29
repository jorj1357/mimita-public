# issue-4ad4db42be02: Build cache loses translation units from the link: agents cannot converge without a clean rebuild

## Human report (verbatim, immutable)

> whats wrong ? can u continue and then yes u can do clean rebuild override all. Just make a regression doc or a friction issue explaining agents ideally can resolve this and fix this autonomously


## Agent suggestion

### 2026-11-28T20:56:12.233Z — issue-review-sweeper

Occurrence + proposal appended by issue-review-sweeper (bounded review of issue-c632de44f8d6, wake-531e1ccd2c8e, 2026-11-28T20:5xZ UTC). Read-only: no source edit, no build, no fix or close claimed. Chosen here because this issue is the canonical "link loses TUs" record; the same family is also tracked by issue-0cf7ef35cb04 and issue-70b27f66e00e, so no new issue was created.

OBSERVED (new occurrence, after the 2026-11-27 quarantine)
- Attempt game-dll-20261128T204054281833Z-f985d2, flags identity b10e3a31b3ae8637 (the SAME object cache moved to .bak-20261127-0400 in the regression record), request build-request-3bb1112b24f0, revision c8934580..., source_generation 62, real generation 830.
- worker_metrics: compiled 205, skipped 442 of 646, compile 593.406s, link 18.427s. Build failed at link after 621.195s total (a ~10.3 min fan-out compile spent before the failure).
- Link errors: undefined `shutdownAnimationFileWatch()` (definition exists at src/entities/player-avatar-animations.cpp:61) and `WeaponData::shutdownWeaponFileWatch()` (definition exists at src/combat/weapon-json-config.cpp:101), both referenced from src/engine/whole-game-entry.cpp:158-159. Definitions present in the working tree, missing from the link = the same cache/TU-loss fault, recurring AFTER the quarantine + full rebuild.
- NEW VARIANT: this link lost TUs while compiled=205, not compiled==0. The prevention/self-repair trigger in docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md ("treat link failed but compiled == 0 as a cache fault") would therefore MISS this occurrence and let it fail silently as if it were a normal link error.
- The same attempt also crossed the 60s dev-loop wait during that compile (issue-e26faaf16bef); that wait issue is a symptom, this cache fault is the correctness defect.

PROPOSAL (smallest, additive)
Before invoking the linker, reconcile the source list against the object set and emit one bounded event `link.input.coverage` with {source_count, object_count, missing_count, missing_names[], flags_identity} and, when missing_count>0, fail immediately with the full missing-TU list instead of running lld. Trigger it on every attempt regardless of compiled count. Do not change compile/cache selection in the same step.

MEASURABLE TARGET
Across the next 10 real game-DLL attempts: (a) 0 link failures whose undefined symbol has a definition in the working tree; (b) every attempt summary carries link.input.coverage; (c) any missing-TU attempt names the complete missing set and fails before spending >60s in compile. Baseline: at least 2 such occurrences in the last 30h (2026-11-27 regression series and this 2026-11-28 f985d2).

SMALLEST EXPERIMENT
Add the pre-link coverage event/check (read-only against existing object hashes), then validate with one fixture or scratch copy where a single known object under build/game/objects/b10e3a31b3ae8637 is renamed: assert the event lists that TU, the link is skipped, and the failure names it. Then confirm one normal attempt emits missing_count=0 and still links. Smallest change, no compiler or cache-policy modification.

## Agent suggestion

### 2026-11-29T02:30:11.491Z — animation-m2m3

Cross-link: issue-f9cc49c2ea26. The whole-cache quarantine forced a 651-TU cold rebuild after a header layout change. The targeted closure for src/npc/npc.h and src/npc/npc-traversal.h is 98 sources per dependency_graph --affected. Recommendation for this issue's link-repair class: before quarantine, run build_preflight.py --fail-on-stale and invalidate exactly its stale set; if the link then reports an undefined symbol whose source definition exists, recompile that TU and retry once; quarantine only after two distinct TUs fail. This keeps the link-input repair targeted and measurable.
