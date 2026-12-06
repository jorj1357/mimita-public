// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Dashboard purpose and user-configurable workspace proposal

# Task

- Task ID: session-141fefd00c32
- Session ID: session-141fefd00c32
- Owner: agent-mimita-overseer
- Focus: issue-f34aecfb16ba
- Summary: Linked verbatim user request to the existing dashboard issue and recorded a measurable first-slice proposal from live process attribution gaps.
- Status: issue proposal recorded; no source changes
- Date, time, timezone: 2026-12-06T21:22:02+00:00
- Branch: codex/creative-studio
- Base commit: 614d969bb546143483261406a1624e6a133dbe8f
- Final commit: 614d969bb546143483261406a1624e6a133dbe8f

# Pre-existing changes

- Exact status output: captured by changelog generator in the automatic evidence section below; it reflects a shared checkout with concurrent work.
- Files not created or modified by this session: every listed path except the dashboard issue discussion; no source/config/build/runtime files were edited by this session.

# Requested behavior

User asks to see why builds, agents, issues, and processes are open; organize dashboard panels; retain the exact goal/meaning from their words; and explore AI auto-fixes. Verbatim context is stored as ctx-740ba2cd599e and linked to issue-f34aecfb16ba.

# Decision record (required for every source or config change)

No source or config change was made. The decision record is not applicable to this issue-only update.

# Specification alignment

- Current specification paths: docs/specs/dev-loop/dashboard.md; docs/specs/dev-loop/agent-coordination.md.
- Exact requirements: use authoritative run/build/coordination records; preserve verbatim user context; label missing attribution unknown; retain process and build authority boundaries.
- Why the update follows the specification: it records a proposal in the existing issue thread and leaves implementation/ownership unclaimed.
- Conflicts or decisions: no change to shared authority was made.

# Exact implementation changes

## File: docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md

- Lines/functions/headings: appended dashboard proposal and formatted acceptance follow-up under Agent suggestion.
- Old content or behavior: the issue already held the user's earlier dashboard request and prior process/run evidence.
- New content or behavior: linked ctx-740ba2cd599e; proposed a read-only 'Why is this open?' detail; named required attribution/proof/release fields; set a zero-guessed-values target; proposed persisted user layouts and an approval-bounded AI action queue.
- Reason: user asked that these needs stay connected to the exact goal and become reviewable issue work.
- Why unrelated behavior is preserved: only the issue discussion and this session changelog were changed; no code, config, build, or runtime process was touched.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md | Existing issue discussion through 21:12Z | Two appended suggestions at 21:18Z | Capture this request and a measurable first slice | Revert only these two final suggestion blocks if review rejects them |
| docs/changelog/2026-12-06/20261206_212203-dashboard-purpose-and-user-configurable-workspace-proposal.md | Generated session template | This filled session record | Required durable work record | Remove this new file if the record itself is rejected |

# Contract / ABI changes

- Contract: none.
- Version bump: none.
- Compatibility: unchanged.
- Reverse: not applicable.

# State / schema changes

- Domain: coordinator user context and issue discussion.
- Old schema: unchanged.
- New schema: none; a user quote and issue suggestions were appended using existing records.
- Migration: none.
- Reverse: issue history is append-only; correct by appending a clarifying entry rather than deleting the quote.

# Deleted paths

- None.

# Diagnostics

- Owner/category: dev-loop dashboard/process attribution.
- Input: coordinator context `ctx-740ba2cd599e`; evidence-watch process snapshot around 21:14:46Z-21:14:55Z.
- Decision: keep unknown owner/run/build/journal/release data explicitly unknown; do not infer or control these processes.
- Output: issue `issue-f34aecfb16ba`.
- Failure or rejection reason: no runtime/visual dashboard proof was performed.
- Rate limiting: one issue update for this request.

# Validation

- Focused skill paths and results: not applicable.
- Tests and exact commands: no tests requested or run.
- Build status: not started by this session. Separately, request `build-request-5d3a24f438df` published generation1086; attempt `game-dll-20261206T211816215407Z-ff112e` succeeded in 40.74s, with no compile error; postmortem is in `.dev/build-timings/game-dll-20261206T211816215407Z-ff112e.json`.
- Runtime or hot-reload evidence: no runtime proof for this dashboard proposal. Dev-loop still reported the running EXE as stale; separate live process details remain unregistered.
- Output files: dashboard issue and this changelog.

# Measured evidence

- Before values: two new Payload `npcperf/navproj_g1084b` processes lacked run id, build id, journal, owner, and release condition in evidence-watch.
- After values: exact quote linked; the dashboard proposal now requires every missing value be shown as Unknown; acceptance target is zero guessed fields.
- Timestamps: 2026-12-06T21:14:46Z, 21:14:55Z process starts; context linked 21:18:20Z; issue suggestions appended 21:18Z.
- Tick/frame/network measurements: not applicable.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: this was a workflow proposal based on missing process attribution; no behavior regression was established.
- Related regression paths: none.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Multiplayer review: not applicable.
- Still unverified: dashboard layout behavior, live data linkage, and any AI auto-fix behavior.

# Agent handoff context

- Owner: unowned; dashboard-coordination is inactive.
- Focus: review the existing dashboard issue and implement the read-only attribution slice when claimed.
- Files to check: docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md; docs/specs/dev-loop/dashboard.md.
- What another agent should not redo: re-ingest ctx-740ba2cd599e or create a duplicate dashboard issue.
- Next exact step: review issue-f34aecfb16ba; define/use evidence sources for process purpose, owner, issue, proof target, and release condition; show unknowns explicitly.

# Automatic evidence

- Branch/base/final: captured below.
- Git status: captured below; includes shared concurrent changes.
- Diff stat: captured below.
- Build identity: generation1086 is current DLL; shared runtime EXE marked stale.
- Generation: 1086.
- Artifact: build/game/generation-1086/game-g1086.dll.
- Journal path: latest journal at changelog capture time; not proof for dashboard behavior.
- Session ID: session-141fefd00c32.

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path:

## Captured git state

```text
M .tmp.status.json
 M config/accounts/default.json
 M config/analytics.json
 M config/hot-reload/packet-ledger.json
 M config/npc-lod.json
 m devscripts/blender-ai
 M devscripts/check-client-ai-actions.py
 M devscripts/check-dashboard-launch.py
 M devscripts/dev-launch-modes.json
 M devscripts/dev-loop.py
 M devscripts/events-query.py
 M devscripts/perf-goal-gate.py
 M devscripts/quality/test_check_dashboard_launch.py
 M devscripts/scenarios/payload_npc_perf_gate_v1.json
 M devscripts/scenarios/rocket_rigidbody_settle_perturbed_v1.json
 M devscripts/scenarios/rocket_rigidbody_settle_v1.json
 D devscripts/verify-launch.py
 M docs/changelog/2026-12-06/20261206_170933-runtime-verification-contract.md
 M docs/changelog/2026-12-06/20261206_181129-actor-relevance-cadence-spec-pass-through-projectile-fast-path-and-bounded-navigation-fan.md
 M docs/changelog/2026-12-06/20261206_1833-payload-pose-phases-2-4.md
 M docs/changelog/2026-12-06/20261206_1859-build-window-snapshot-publish.md
 M docs/changelog/2026-12-06/20261206_1905-dashboard-launch-rpc-recurrence-and-verify-check.md
 M docs/changelog/2026-12-06/20261206_1908-rl-command-delivery-and-first-ball-hit.md
 M docs/handoffs/2026-12-06-agent-1-240fps-99-plan.md
 M docs/handoffs/2026-12-06-agent-2-npc-server-perf.md
 M docs/handoffs/2026-12-06-lane-c-server-tick.md
 M docs/handoffs/2026-12-06-rl-physics-evidence-driven-handoff.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
 M docs/issues/bug/20261120-upgrade-the-local-ai-player-controller-issue-f8873319f12b.md
 M docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
 M docs/issues/bug/20261121-investigate-payload-server-rate-below-60-hz-issue-067bf728d818.md
 M docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md
 M docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md
 M docs/issues/bug/20261206-agent-command-queue-is-not-consumed-on-exe-2026--issue-414c48081a1c.md
 M docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
 M docs/issues/bug/20261206-payload-cart-contact-and-render-poses-disagree-p-issue-2debbc25f833.md
 M docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
 M docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
 M docs/issues/build-friction/20261120-waiting-is-the-enemy-remove-avoidable-build-and--issue-e044a931c54b.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-6b55a3773999.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-6d795125c36f.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-a6a32cacba8c.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-ec91f5dc7366.md
 M docs/issues/build-friction/20261206-a-failed-pre-compile-build-permanently-consumes--issue-531c4ea6bf3b.md
 M docs/issues/build-friction/20261206-codegen-ledger-drift-fails-the-dll-build-with-no-issue-73157c0343c2.md
 M docs/issues/build-friction/20261206-game-dll-build-dies-in-2-2-s-on-a-stale-generate-issue-209f91471708.md
 M docs/issues/build-friction/20261206-wait-over-budget-exe-build-at-compiling-issue-6ebd9213279f.md
 M docs/issues/build-friction/20261206-wait-over-budget-exe-build-at-compiling-issue-7958a43fdd48.md
 M docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-2f16241ad972.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
 M docs/issues/capability/20261124-multi-agent-dev-loop-memory-pressure-functionall-issue-ca5eb16d9e21.md
 M docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
 M docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md
 M docs/issues/capability/20261206-continuous-development-process-overseer-find-and-issue-41a02f3bbd51.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
 M docs/issues/improvement/20261120-capture-a-screenshot-at-a-specific-tick-for-proo-issue-89efbbc86535.md
 M docs/issues/improvement/20261120-dev-loop-coordination-panel-show-agents-messages-issue-48e061680b80.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261124-require-runtime-event-proof-for-every-gameplay-c-issue-dad84e4e7c50.md
 M docs/issues/improvement/20261205-queue-build-requests-through-resource-pressure-a-issue-9e89c73e5209.md
 M docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
 M docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
 M docs/issues/tech-debt/20261206-structured-journal-logger-is-resident-exe-not-ho-issue-dbe71fdad85c.md
 M docs/regressions/dev-loop/README.md
 M docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md
 M docs/specs/dev-loop/dashboard.md
 M docs/specs/dev-loop/dev-loop.md
 M docs/specs/dev-loop/launch-feedback.md
 M docs/specs/gamemodes/payload.md
 M docs/specs/networking/replicated-entity-pose.md
 M docs/specs/npc-behavior/npc-behavior.md
 M docs/specs/npc-behavior/npc-brain.md
 M docs/specs/performance/performance.md
 M src/actor/player-ai.cpp
 M src/debug/structured-log.cpp
 M src/debug/structured-log.h
 M src/effects/effect-part-render.cpp
 M src/engine/engine-tick-net.cpp
 M src/main.cpp
 M src/network/server-gamemode.cpp
 M src/network/server-npcs.cpp
 M src/npc/npc-navigator.cpp
 M src/physics/movement/physics-collision-glb-main.cpp
 M src/physics/physical-entity.cpp
 M src/vehicles/vehicle-system.cpp
?? .tmp.builds.json
?? devscripts/client-240-ratchet.py
?? devscripts/npc-observe.py
?? devscripts/quality/test_client_240_ratchet.py
?? devscripts/scenarios/client_ai_no_target_explore_v1.json
?? devscripts/scenarios/client_ai_no_target_zero_v1.json
?? devscripts/scenarios/client_ai_payload_actions_v1.json
?? devscripts/scenarios/client_ai_tdm_dust2_actions_v1.json
?? docs/changelog/2026-12-06/20261206_1910-issue-review-sweeper-6d795125c36f.md
?? docs/changelog/2026-12-06/20261206_1915-build-wait-review-exe-build-issue-7958a43fdd48.md
?? docs/changelog/2026-12-06/20261206_1935-client-240-ratchet.md
?? docs/changelog/2026-12-06/20261206_1935-lane-a-60hz-240fps-acceptance-gate.md
?? docs/changelog/2026-12-06/20261206_193618-dashboard-issue-continuity-and-runtime-purpose-evidence.md
?? docs/changelog/2026-12-06/20261206_1940-issue-review-sweeper-6b55a3773999.md
?? docs/changelog/2026-12-06/20261206_1940-lane-c1-npc-window-telemetry.md
?? docs/changelog/2026-12-06/20261206_1945-overseer-live-journal-growth-and-build-pressure.md
?? docs/changelog/2026-12-06/20261206_1947-overseer-live-journal-followup.md
?? docs/changelog/2026-12-06/20261206_2002-build-wait-reviewer-a24cf9480cbe.md
?? docs/changelog/2026-12-06/20261206_201100-overseer-dashboard-context-and-failed-build-evidence.md
?? docs/changelog/2026-12-06/20261206_201545-overseer-generation-1076-and-dashboard-proof-gap.md
?? docs/changelog/2026-12-06/20261206_2037-build-wait-review-issue-03aa8feba569.md
?? docs/changelog/2026-12-06/20261206_2038-build-wait-review-game-dll-issue-7f7b7d9d04b7.md
?? docs/changelog/2026-12-06/20261206_2038-independent-issue-review-issue-ec91f5dc7366.md
?? docs/changelog/2026-12-06/20261206_2040-client-ai-lane-d.md
?? docs/changelog/2026-12-06/20261206_2048-payload-npc-arrival-press-contact.md
?? docs/changelog/2026-12-06/20261206_205305-overseer-dashboard-and-build-evidence-handoff.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-03aa8feba569.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-57da0e4c303c.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-6f412fbe66c1.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-7f7b7d9d04b7.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-85f5c3be6956.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-a24cf9480cbe.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-bc702cf64511.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-beeddfdb4801.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-c3076c2f5822.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-d6a1e479946a.md
?? docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md
?? docs/measurements/20261206_202843-npc-arrival-slice1.json
?? docs/measurements/20261206_210537-npc-arrival-slice2-clamp.json
?? src/debug/journal-telemetry.h
```

## Captured diff stat

```text
.tmp.status.json                                   | 2818 ++++++++++----------
 config/accounts/default.json                       |    2 +-
 config/analytics.json                              |    2 +-
 config/hot-reload/packet-ledger.json               |   10 +-
 config/npc-lod.json                                |   15 +-
 devscripts/blender-ai                              |    0
 devscripts/check-client-ai-actions.py              |  157 +-
 devscripts/check-dashboard-launch.py               |  185 +-
 devscripts/dev-launch-modes.json                   |    4 +-
 devscripts/dev-loop.py                             |   52 +-
 devscripts/events-query.py                         |   29 +
 devscripts/perf-goal-gate.py                       |  148 +-
 devscripts/quality/test_check_dashboard_launch.py  |   34 +-
 devscripts/scenarios/payload_npc_perf_gate_v1.json |    4 +-
 .../rocket_rigidbody_settle_perturbed_v1.json      |    6 +-
 .../scenarios/rocket_rigidbody_settle_v1.json      |    6 +-
 devscripts/verify-launch.py                        |  410 ---
 ...0261206_170933-runtime-verification-contract.md |   54 +
 ...jectile-fast-path-and-bounded-navigation-fan.md |   92 +-
 .../20261206_1833-payload-pose-phases-2-4.md       |   27 +-
 .../20261206_1859-build-window-snapshot-publish.md |   26 +-
 ...board-launch-rpc-recurrence-and-verify-check.md |   67 +-
 ..._1908-rl-command-delivery-and-first-ball-hit.md |   88 +-
 docs/handoffs/2026-12-06-agent-1-240fps-99-plan.md |   48 +-
 .../handoffs/2026-12-06-agent-2-npc-server-perf.md |   29 +
 docs/handoffs/2026-12-06-lane-c-server-tick.md     |    8 +
 ...026-12-06-rl-physics-evidence-driven-handoff.md |   67 +
 docs/issues/README.md                              |   77 +-
 ...me-misses-60-hz-and-240-f-issue-8bfc1ca56222.md |  382 +++
 ...ocal-ai-player-controller-issue-f8873319f12b.md |  317 +++
 ...e-but-its-control-endpoin-issue-80dfb9ab9c5c.md |    6 +
 ...d-server-rate-below-60-hz-issue-067bf728d818.md |  111 +
 ...on-its-side-after-a-rando-issue-a4958b2df5e5.md |   42 +
 ...d-queue-dispatches-not-be-issue-f8446e81cf00.md |   83 +
 ...not-consumed-on-exe-2026--issue-414c48081a1c.md |    8 +
 ...-while-dev-loop-control-r-issue-601b415c9ecc.md |    6 +
 ...d-render-poses-disagree-p-issue-2debbc25f833.md |  195 ++
 ...art-position-as-home-figh-issue-676d43d88c5a.md |  338 +++
 ...wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |    6 +
 ...move-avoidable-build-and--issue-e044a931c54b.md |   36 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |   30 +
 ...e-dll-build-at-game-build-issue-6b55a3773999.md |   57 +
 ...e-dll-build-at-game-build-issue-6d795125c36f.md |   30 +
 ...e-dll-build-at-game-build-issue-a6a32cacba8c.md |   39 +
 ...e-dll-build-at-game-build-issue-ec91f5dc7366.md |   49 +
 ...ild-permanently-consumes--issue-531c4ea6bf3b.md |   12 +
 ...ils-the-dll-build-with-no-issue-73157c0343c2.md |    6 +
 ...2-2-s-on-a-stale-generate-issue-209f91471708.md |   46 +
 ...et-exe-build-at-compiling-issue-6ebd9213279f.md |   38 +
 ...et-exe-build-at-compiling-issue-7958a43fdd48.md |   52 +
 ...e-dll-build-at-game-build-issue-2f16241ad972.md |   45 +
 ...physics-and-car-based-mod-issue-e5a086b0a441.md |   35 +
 ...-resource-use-and-reasons-issue-b9edd402e658.md |   32 +
 ...mory-pressure-functionall-issue-ca5eb16d9e21.md |   84 +
 ...1-physics-contract-rocket-issue-9a83c12db29a.md |  591 ++++
 ...-acceptance-gate-for-the--issue-e69d9b2c3837.md |   38 +
 ...process-overseer-find-and-issue-41a02f3bbd51.md |   12 +
 ...d-continuous-issue-progre-issue-91e3384b219b.md |   60 +
 ...ait-issues-and-proof-firs-issue-9a4503f6ed68.md |   22 +
 ...-a-specific-tick-for-proo-issue-89efbbc86535.md |   59 +
 ...anel-show-agents-messages-issue-48e061680b80.md |   20 +
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |   72 +
 ...-and-build-to-proof-links-issue-b396205aaecf.md |   22 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md |  225 ++
 ...roof-for-every-gameplay-c-issue-dad84e4e7c50.md |   40 +
 ...rough-resource-pressure-a-issue-9e89c73e5209.md |   84 +
 ...-telemetry-event-size-bud-issue-879697346dab.md |  401 +++
 ...-stores-raw-truncated-wor-issue-6e08d89b55e3.md |    6 +
 ...er-is-resident-exe-not-ho-issue-dbe71fdad85c.md |    6 +
 docs/regressions/dev-loop/README.md                |    2 +-
 .../dashboard-control-rpc-REG-2026-12-06.md        |   42 +-
 docs/specs/dev-loop/dashboard.md                   |   18 +
 docs/specs/dev-loop/dev-loop.md                    |   80 +-
 docs/specs/dev-loop/launch-feedback.md             |    4 +-
 docs/specs/gamemodes/payload.md                    |   16 +
 docs/specs/networking/replicated-entity-pose.md    |    8 +-
 docs/specs/npc-behavior/npc-behavior.md            |   84 +-
 docs/specs/npc-behavior/npc-brain.md               |   45 +-
 docs/specs/performance/performance.md              |   27 +-
 src/actor/player-ai.cpp                            |  137 +-
 src/debug/structured-log.cpp                       |   93 +-
 src/debug/structured-log.h                         |   30 -
 src/effects/effect-part-render.cpp                 |   16 +-
 src/engine/engine-tick-net.cpp                     |   16 +-
 src/main.cpp                                       |  107 +-
 src/network/server-gamemode.cpp                    |   54 +-
 src/network/server-npcs.cpp                        |  639 ++++-
 src/npc/npc-navigator.cpp                          |   91 +-
 .../movement/physics-collision-glb-main.cpp        |    8 +-
 src/physics/physical-entity.cpp                    |   83 +-
 src/vehicles/vehicle-system.cpp                    |   11 +
 91 files changed, 7575 insertions(+), 2244 deletions(-)
```

## Captured changed paths

```text
M	.tmp.status.json
M	config/accounts/default.json
M	config/analytics.json
M	config/hot-reload/packet-ledger.json
M	config/npc-lod.json
M	devscripts/blender-ai
M	devscripts/check-client-ai-actions.py
M	devscripts/check-dashboard-launch.py
M	devscripts/dev-launch-modes.json
M	devscripts/dev-loop.py
M	devscripts/events-query.py
M	devscripts/perf-goal-gate.py
M	devscripts/quality/test_check_dashboard_launch.py
M	devscripts/scenarios/payload_npc_perf_gate_v1.json
M	devscripts/scenarios/rocket_rigidbody_settle_perturbed_v1.json
M	devscripts/scenarios/rocket_rigidbody_settle_v1.json
D	devscripts/verify-launch.py
M	docs/changelog/2026-12-06/20261206_170933-runtime-verification-contract.md
M	docs/changelog/2026-12-06/20261206_181129-actor-relevance-cadence-spec-pass-through-projectile-fast-path-and-bounded-navigation-fan.md
M	docs/changelog/2026-12-06/20261206_1833-payload-pose-phases-2-4.md
M	docs/changelog/2026-12-06/20261206_1859-build-window-snapshot-publish.md
M	docs/changelog/2026-12-06/20261206_1905-dashboard-launch-rpc-recurrence-and-verify-check.md
M	docs/changelog/2026-12-06/20261206_1908-rl-command-delivery-and-first-ball-hit.md
M	docs/handoffs/2026-12-06-agent-1-240fps-99-plan.md
M	docs/handoffs/2026-12-06-agent-2-npc-server-perf.md
M	docs/handoffs/2026-12-06-lane-c-server-tick.md
M	docs/handoffs/2026-12-06-rl-physics-evidence-driven-handoff.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
M	docs/issues/bug/20261120-upgrade-the-local-ai-player-controller-issue-f8873319f12b.md
M	docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
M	docs/issues/bug/20261121-investigate-payload-server-rate-below-60-hz-issue-067bf728d818.md
M	docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md
M	docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md
M	docs/issues/bug/20261206-agent-command-queue-is-not-consumed-on-exe-2026--issue-414c48081a1c.md
M	docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
M	docs/issues/bug/20261206-payload-cart-contact-and-render-poses-disagree-p-issue-2debbc25f833.md
M	docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
M	docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
M	docs/issues/build-friction/20261120-waiting-is-the-enemy-remove-avoidable-build-and--issue-e044a931c54b.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-6b55a3773999.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-6d795125c36f.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-a6a32cacba8c.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-ec91f5dc7366.md
M	docs/issues/build-friction/20261206-a-failed-pre-compile-build-permanently-consumes--issue-531c4ea6bf3b.md
M	docs/issues/build-friction/20261206-codegen-ledger-drift-fails-the-dll-build-with-no-issue-73157c0343c2.md
M	docs/issues/build-friction/20261206-game-dll-build-dies-in-2-2-s-on-a-stale-generate-issue-209f91471708.md
M	docs/issues/build-friction/20261206-wait-over-budget-exe-build-at-compiling-issue-6ebd9213279f.md
M	docs/issues/build-friction/20261206-wait-over-budget-exe-build-at-compiling-issue-7958a43fdd48.md
M	docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-2f16241ad972.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
M	docs/issues/capability/20261124-multi-agent-dev-loop-memory-pressure-functionall-issue-ca5eb16d9e21.md
M	docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
M	docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md
M	docs/issues/capability/20261206-continuous-development-process-overseer-find-and-issue-41a02f3bbd51.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
M	docs/issues/improvement/20261120-capture-a-screenshot-at-a-specific-tick-for-proo-issue-89efbbc86535.md
M	docs/issues/improvement/20261120-dev-loop-coordination-panel-show-agents-messages-issue-48e061680b80.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261124-require-runtime-event-proof-for-every-gameplay-c-issue-dad84e4e7c50.md
M	docs/issues/improvement/20261205-queue-build-requests-through-resource-pressure-a-issue-9e89c73e5209.md
M	docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
M	docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
M	docs/issues/tech-debt/20261206-structured-journal-logger-is-resident-exe-not-ho-issue-dbe71fdad85c.md
M	docs/regressions/dev-loop/README.md
M	docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md
M	docs/specs/dev-loop/dashboard.md
M	docs/specs/dev-loop/dev-loop.md
M	docs/specs/dev-loop/launch-feedback.md
M	docs/specs/gamemodes/payload.md
M	docs/specs/networking/replicated-entity-pose.md
M	docs/specs/npc-behavior/npc-behavior.md
M	docs/specs/npc-behavior/npc-brain.md
M	docs/specs/performance/performance.md
M	src/actor/player-ai.cpp
M	src/debug/structured-log.cpp
M	src/debug/structured-log.h
M	src/effects/effect-part-render.cpp
M	src/engine/engine-tick-net.cpp
M	src/main.cpp
M	src/network/server-gamemode.cpp
M	src/network/server-npcs.cpp
M	src/npc/npc-navigator.cpp
M	src/physics/movement/physics-collision-glb-main.cpp
M	src/physics/physical-entity.cpp
M	src/vehicles/vehicle-system.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-06T19:03:00.569282Z",
    "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f",
    "latest_successful_source_generation": 5
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "083801eaf7e032add0aa547fc184e052dbea94cb93d7d0312b3c2a38e469494c",
    "dll": "build\\game\\generation-1086\\game-g1086.dll",
    "generation": 1086,
    "revision": "dd3d7ef5042acc60482ea2b2adc3785f24ff5c7a3ebe41f8fff0a34f492081a5",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1086\\game-g1086.dll",
    "generation": 1086,
    "published_utc": "2026-12-06T21:18:57.436Z",
    "revision": "dd3d7ef5042acc60482ea2b2adc3785f24ff5c7a3ebe41f8fff0a34f492081a5",
    "status": "ready"
  },
  "progress": {
    "compiled": 20,
    "elapsed_s": 262.01,
    "phase": "build_complete",
    "result": "success",
    "skipped": 67,
    "updated_utc": "2026-12-06T19:02:57.551Z"
  }
}
```
