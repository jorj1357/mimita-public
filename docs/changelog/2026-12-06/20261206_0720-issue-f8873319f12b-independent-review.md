# Issue-f8873319f12b Independent Review (Second Sweep)

# Task

- Task ID: bounded independent review of issue-f8873319f12b (wake-21171937bf95)
- Session ID: work-d410bf496e4c
- Owner: issue-review-sweeper
- Focus: client AI controller acceptance, proof freshness, retained journals, and the executable next check
- Summary: Reviewed issue brief/readiness, proof status, the issue doc, current `src/actor/player-ai.cpp`, retained run manifests, and the existing client-AI scenario. Appended one evidence review (verdict `needs_new_runtime_evidence`, review id 907) to issue-f8873319f12b and one process proposal to issue-91e3384b219b. No source, build, run, close, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-06T07:19:48Z

# Pre-existing changes

- The shared checkout contains other agents' work in progress. This session edited no source and reverted nothing.
- `src/actor/player-ai.cpp` was read-only inspected; no working-tree change was made by this session.
- Files created by this session: this changelog. The append-only issue review and suggestion were written through `agent-coord.py`; scratch review text lived under the pre-approved temp directory, outside the repository.

# Requested behavior

Complete one bounded independent review of issue-f8873319f12b without editing source, building, closing, or claiming a fix; record observed facts, inference/uncertainty, contrary evidence, and the next discriminating check, plus one measured process proposal when supported. Then perform a short development-process review of the evidence.

# Findings

- Readiness is ready=true, missing=[], 5 tasks, state=in_review; owner `arcade-collision-elite-proof` has no recorded activity since 2026-11-21T14:09:59Z.
- The only proof row for an issue task, `task-proof-851e73217692` (`client-ai-exploration-rate-limited`), is now result=stale because `src/actor/player-ai.cpp` changed. The 2026-11-22 review recorded it as proven and source-matched.
- Current `src/actor/player-ai.cpp` sha256 is `99f801ae...`; the proof recorded `cead1185...`. The two post-proof commits changed only a comment line (17c7a67d) and added `#include "npc/npc.h"` (5f7e08d3), so staleness comes from non-behavioral text, not changed AI logic.
- The proof journal `logs/2026-11-21/20261121_201749/client-01/events.jsonl` is gone; `logs/` retains only 2026-12-05 and 2026-12-06. A recursive scan of all retained `events*.jsonl` finds zero `player.ai.*` events.
- `task-proof-716b28474f0c` (arcade-client-ai-movement) and `task-proof-911bf7bf470b` (arcade-client-ai-weapon-kills) are unproven with empty journals; `ai-all-weapon-kills`, `ai-elite-actions`, `ai-navigation-movement`, and `ai-target-visibility` have no proof rows.
- No retained run manifest uses the client-AI exploration profile; `tdm-ai-exploration` also has `npc_count: 0`, so it cannot exercise hostile targeting or kills.
- An executable next check already exists: `player_control ai` (src/terminal/player-commands.cpp:389-415) plus `devscripts/scenarios/melee_tdm_ai_v1.json`, which uses `tdm-melee-validation` (5 NPCs) and asserts `player.ai.state`, `npc.focus-changed`, and `server.damage.applied`. No retained run uses it.

# Specification alignment

- Followed the routed agent-coordination, proof-and-verification, and self-improvement expectations: readiness and proof inspected, source presence separated from runtime proof, prior issue text preserved (append-only), no duplicate issue created, and no owner proof self-approved.

# Exact implementation changes

- None. Append-only issue review and suggestion only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop, or second loop invoked.
- Runtime evidence: read the issue observe output, `proof status`, the issue doc, `src/actor/player-ai.cpp`, `src/terminal/player-commands.cpp`, `devscripts/dev-profiles/*.json`, `devscripts/scenarios/melee_tdm_ai_v1.json`, retained `run.json` manifests, and the retained logs tree.
- Review artifact: issue-f8873319f12b review id 907, verdict `needs_new_runtime_evidence`.
- Process proposal: appended to issue-91e3384b219b (execute an existing matching scenario once from a review instead of restating the check; target: every such review cites a run_id or an explicit denial).

# Measured evidence

- `src/actor/player-ai.cpp` current sha256 `99f801ae39edf3f17478c3addaa6127040177016e502a845c37fcc8ace0bd80a` vs proof `cead118584f1703f7603dd0fcd44f887dfd7429db825cae8ca738df2810fb46f`.
- Retained `events*.jsonl`: 138 files, zero `player.ai.` matches.
- Retained log date roots: 2026-12-05, 2026-12-06 only.
- Proof board: 17 proven, 80 stale; the issue's exploration row is stale.

# Regression review

- Regression entry appended: no.
- Why: no behavior change was made; this was a read-only review with append-only issue updates.

# Human acceptance

- Visual review: not performed by this session.
- Gameplay review: not performed; the client-AI combat run is the next open step.
- Still unverified: hostile targeting, teammate avoidance, wall occlusion, movement actions, per-weapon kills, and the human feel of the controller.

# Agent handoff context

- Owners: `arcade-collision-elite-proof` (ai-all-weapon-kills, ai-elite-actions), `melee-proof-3weapons` (exploration task), `unassigned` (ai-navigation-movement, ai-target-visibility).
- Next exact step: run `melee_tdm_ai_v1` once through the root dev-loop on a pinned EXE sha + generation, then require `player.ai.state` with target_id != 0, a LOS true/false split, movement flags, and a server-confirmed AI-attributed damage/kill; copy the journal path into the proof record first.
- Do not redo: readiness/proof inspection, source-hash comparison, retained-journal scan, or the profile/scenario inventory.

# How to reverse

- No source or build to reverse. Remove this changelog only through normal review if created in error; preserve the append-only issue review and suggestion.
