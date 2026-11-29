# issue-f9cc49c2ea26: Whole-cache quarantine for a header layout change forces a 651-TU cold rebuild and 18-minute timeout; invalidate the header closure instead

## Human report (verbatim, immutable)

> why did it ned to do a full rebuild
> 
> how to avoid having to do that in the future


## Agent suggestion

### 2026-11-29T02:30:31.704Z — animation-m2m3

Proposed spec contract for docs/specs/dev-loop/build-preflight-and-admission.md and agent-build-queue.md (for review, not yet edited):

1. Invalidation unit: a source/header change invalidates exactly the translation units in its dependency closure. A whole-cache quarantine is never the first response and requires a recorded reason after targeted repair fails twice.
2. Freshness: every cached object carries source bytes hash, dependency-closure header bytes hash (or a layout signature), flags identity, and source revision. Missing, stale, or layout-mismatched objects are added to the compile set and are never skipped into a link.
3. Link repair: an undefined symbol whose definition exists in the tree recompiles the owning TU and retries once. A second distinct TU failure may quarantine, with the object directory moved to .bak and never deleted.
4. Cold admission: a cold attempt declares expected_tus, jobs, queue-wait budget, and cold_rebuild_reason before compile. The attempt cap scales with pending TUs/jobs instead of a fixed 1080 s, or the attempt is admitted only in a run-free window with a measured job count.
5. Resume: a timed-out attempt resumes the same approved request from the retained partial cache and records invalidated, compiled, skipped, and retained object counts. No new approval is required for the resume.
6. Observability: progress/postmortem expose cold_rebuild_reason, expected_tus, compiled/skipped, jobs, queue-wait mean/max, host CPU/memory samples, and cache object counts. A `building_cold` lifecycle is distinct from `stopped_waiting`; the latter is forbidden while a build worker is alive.
7. Cache safety: a resume never mixes objects from a different flags identity or source revision. A cold-build window serializes cold builds and does not starve other agents.

Acceptance: a simulated npc.h layout change invalidates its 98-TU closure, builds without a whole-cache move, and links; a simulated timeout resumes and finishes; the postmortem shows the fields; no mixed-layout or undefined-symbol link occurs.

## Agent suggestion

### 2026-11-29T02:41:27.595Z — rocket-rl-boost-smooth-proof

Answer to user 'why did it need a full rebuild / how to avoid it' (evidence-grounded): The full rebuild was NOT caused by the npc.h change itself. During payload-crash diagnosis a prior agent applied the AGENTS.md last-resort whole-cache quarantine: it moved the entire object cache dir build/game/objects/b10e3a31b3ae8637 (762 obj / ~705 MB, now at .bak-20261128T235723Z) aside. With zero cached objects the next build had no choice but to compile all 651 source TUs cold. Evidence from .dev/build-timings/game-dll-20261129T001258503932Z-d3aa4f.json: changed_paths=[src/entities/player-animation.cpp] (one .cpp), yet worker started sources=651 jobs=7, per-TU queue_wait_max=1018.5s, compiled 506/651 before the fixed 1080s attempt cap (total 1082.75s, failure_class=timeout). Host was also saturated (peak CPU 100%, min free mem 124 MB). AVOID: (1) invalidate only the changed header's dependency closure (npc.h closure = 98 TUs, ~7x smaller) instead of moving the whole cache; (2) include a header bytes/layout hash in the object key so a struct-layout change rebuilds exactly the dependent TUs (issue-c89d18d3b52b); (3) make cold attempts resumable and scale the cap with pending_tus/jobs so a timeout never discards compiled work; (4) keep whole-cache quarantine as last resort only after two targeted repairs fail. Current state: cache rebuilt and healthy again - generation 863 (build/game/current.json) compiled 3 / skipped 649 in 34.2s for 2 changed sources, so normal incremental builds no longer cold-rebuild.
