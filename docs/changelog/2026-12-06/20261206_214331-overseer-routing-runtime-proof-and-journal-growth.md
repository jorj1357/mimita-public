// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Overseer routing, runtime proof and journal growth

# Task

- Task ID: session-a824f785b690
- Session ID: session-a824f785b690
- Owner: agent-mimita-overseer
- Focus: issues 8bfc1ca56222, 3f776ce60511, 91e3384b219b, 136d4553ff92, 676d43d88c5a
- Summary: Mapped a short user authorization to the four client-perf actions, verified the gen1087 gate failure, recorded live journal growth and repeated resource-sampling gaps, and routed the unverified NPC link blocker to its owner.
- Status: evidence recorded; owner follow-up pending; no source changes
- Date, time, timezone: 2026-12-06T21:43:30+00:00
- Branch: codex/creative-studio
- Base commit: 614d969bb546143483261406a1624e6a133dbe8f
- Final commit: 614d969bb546143483261406a1624e6a133dbe8f

# Pre-existing changes

- Exact status output: captured by the generator in the automatic evidence section below; this is a shared checkout with concurrent work.
- Files not created or modified by this session: all source, config, build inputs, and unrelated issue/docs paths from the generated status. This session appended only the five issue discussions listed below and this changelog; no source/config edits.

# Requested behavior

Continue the persistent MiMITA overseer work: inspect current shared context/build/run state; preserve user wording; route useful evidence to existing issue threads; distinguish build success from runtime acceptance; do not stop/adopt other-owned processes or start builds.

The exact user context "yes do those next slices all 4" (ctx-50ec6a88067c, source_ref ses_db67df601ffeMFtfgrKi0FIpJl:msg_24d3f3457001e2esYTj19IGLrt) was matched by chronology to the client-perf issue suggestion at 21:22:32Z listing four actions. There is no explicit parent-message field; the temporal match is strong, not certain. The context was moved to issue-8bfc1ca56222 as primary.

# Decision record (required for every source or config change)

No source or config change was made. The decision record is not applicable to this issue-only evidence and routing update.

# Specification alignment

- Current specification paths: docs/specs/dev-loop/agent-coordination.md; docs/specs/dev-loop/agent-proof-and-verification.md; docs/specs/dev-loop/dashboard.md; docs/workflows/measurement-hypothesis-driven-improvement.md.
- Exact requirements: inspect brain check/board/dev-loop/evidence-watch; preserve exact user context; treat missing metadata as unknown; distinguish build from runtime proof; add new resource gaps once to the best issue; route relevant owner messages; keep active logs and other-owned runs protected.
- Why the update follows the specification: evidence was appended to the existing issues, context links preserve its exact source, and owner notifications include exact IDs and next steps.
- Conflicts or decisions: no scope or shared build authority changed. The single run-to-issue link uses chronology because its parent reference is absent.

# Exact implementation changes

## Issue discussions

- issue-8bfc1ca56222: added exact run20261206_212848 identity, gen1087 DLL and EXE identities, journals, gate FAIL values, and the user-context match to the four prior client actions; sent result to client-perf.
- issue-3f776ce60511: added a matched live log-family interval, active-segment size, measured growth rate, and the remaining event-type attribution unknown; sent it to codex-log-space-efficiency.
- issue-136d4553ff92: added gap build-resource-sampling:game-dll-20261206T212721215373Z-d12b67 with the sidecar measurements and three unavailable fields; sent it to build-coordinator.
- issue-91e3384b219b: added a new misattributed agent-wake context sample and a correction after moving ctx-50ec to the client-perf issue.
- issue-676d43d88c5a: recorded the bounded question to npc-arrival about the reported DLL link blocker, current fallback source, and missing failing-attempt identity.
- No source/config files were changed.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md | 4th gate result lacked exact run/build/journal identity | Added run 212848, gen1087 DLL/EXE identity, gate FAIL, journal paths, and context routing | Keep approval, measured behavior, and runtime evidence connected | Issue history is append-only; append a correction if any detail changes |
| docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md | Latest size sample was 4.61GB at 20:01Z | Added 5.65GB total at 21:27Z and a matched 21:27-21:40 interval growing 14,137,696 bytes | Quantify current live growth without pruning active evidence | Append a correction; do not delete live evidence |
| docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md | Prior source=user vs agent-wake samples ended at 20:49Z | Added ctx-2b87 sample and a correction that ctx-50ec was later matched to issue8bfc | Measure recurring speaker/parent attribution gaps | Append a correction; preserve the exact quotes |
| docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md | Earlier resource gap evidence ended at gen1086 | Added gen1087 attempt d12b67 gap_key and 35-sample sidecar metrics | Track repeated missing build resource fields | Append later samples; do not alter source |
| docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md | No overseer link-blocker question | Added one issue-linked cross-agent question with current source/build evidence | Verify reported failure before treating tree as blocked | Append the owner's answer/correction |
| docs/changelog/2026-12-06/20261206_214331-overseer-routing-runtime-proof-and-journal-growth.md | New generated template | This scoped oversight record | Required durable session record | Remove this new file only if the session record is rejected |

# Contract / ABI changes

- Contract: none.
- Version bump: none.
- Compatibility: unchanged.
- Reverse: not applicable.

# State / schema changes

- Domain: coordinator user-context links and issue discussions.
- Old schema: unchanged.
- New schema: no schema change; ctx-50ec now has issue8bfc as its primary issue and retains the prior related link as history.
- Migration: none.
- Reverse: append a correction and use context move if new parent evidence changes routing.

# Deleted paths

- None.

# Diagnostics

- Owner/category: performance evidence, storage growth, build resource sampling, context attribution.
- Input: coordinator sync/board; dev-loop status; evidence-watch; run and attempt manifests; runtime journals.
- Decision: preserve active run data; distinguish measured facts from unknown event attribution and user-message parent inference.
- Output: five existing issue threads and owner messages.
- Failure or rejection reason: the reported NPC DLL link failure has no identified current failed attempt/error; current source has game-DLL fallback definitions and published generations succeeded. Asked npc-arrival for the request/attempt and exact error.
- Rate limiting: one update per distinct run, resource gap, context correction, and blocker check.

# Validation

- Focused skill paths and results: not applicable.
- Tests and exact commands: no tests were started by the overseer.
- Build status: no build started by this session. Separately, client-perf request build-request-4ff8870ce1e5 published generation1087; attempt game-dll-20261206T212721215373Z-d12b67 succeeded in 34.483s with failed_phase empty and worker_errors empty; attempt/postmortem .dev/build-timings/game-dll-20261206T212721215373Z-d12b67.json.
- Runtime evidence: run20261206_212848 used the generation1087 DLL but pinned_exe=false; exact result is a FAIL, not 240-FPS acceptance.
- Output files: issue discussions listed above; run identity logs/2026-12-06/20261206_212848/run.json; perf gate logs/2026-12-06/20261206_212848/perf-goal-gate.json; attribution logs/2026-12-06/20261206_212848/perf-attribution.json.

# Measured evidence

- Run 212848: Payload, mimita-pipes, 23 NPCs + client; game DLL generation1087 SHA fa07447bda9bffd4b50ac8bb13c72f458fbfe0db53067c44fafc88a61547e579; EXE old build identity/SHA 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f; pinned_exe=false.
- Gate result: 8,457 frames, p50 6.3626ms, p95 10.3012ms, 8,414 over 4.167ms; server 29.9402-60.7710Hz, 142 dropped; host 29%-100%. Replay scope absent; BuildInput 0.755ms; effect batching at 0.08ms disproven; quiet-host ceiling remains unverified.
- Build resource sidecar: 35 one-second samples, mean host CPU55.826%, peak83.333%, min available memory3,409,887,232 bytes; prebuild baseline, host commit charge/limit, and runtime-aligned mode/workload/frame/tick fields unavailable.
- Journal family for run190303: at 21:27:47.302784Z, 5,649,760,673 bytes in 57 files; at 21:40:16.976-21:40:16.979Z, 5,663,898,369 bytes, +14,137,696 over 12.4946 minutes (~1.079 MiB/min). Active events.jsonl grew from 34,733,798 to 48,871,494 bytes; at 21:40:42.655Z it was 49,364,720 bytes, last event game.hotness.summary. Event-type attribution is unknown.
- Timestamps: 2026-12-06 UTC.
- Exact paths: .dev/build-timings/game-dll-20261206T212721215373Z-d12b67.json; logs/2026-12-06/20261206_212848/{run.json,perf-goal-gate.json,perf-attribution.json}; logs/2026-12-06/20261206_190303/server-01/events.jsonl.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: client performance gate did fail, but the overseer recorded evidence and did not claim a new source regression; effect batching was rejected as a target based on its measured 0.08ms cost.
- Related regression paths: issue-8bfc1ca56222 and issue-676d43d88c5a.

# Human acceptance

- Visual review: not performed by the overseer.
- Gameplay review: run212848 was an automated visible acceptance run; it failed the numeric gate.
- Multiplayer review: client/server pair ran, but human visual acceptance is not claimed.
- Still unverified: quiet-host ceiling, actual dashboard visual behavior, current DLL link-blocker status pending owner evidence.

# Agent handoff context

- Owner: client-perf for remaining client slices; codex-log-space-efficiency for log size/retention; build-coordinator for resource gap; npc-arrival for the reported link blocker.
- Focus: update the issue plan from the gen1087 runtime result, reconcile the user-authorized four items with the newer measured next steps, and keep runtime/server findings separately owned.
- Files to check: five issue paths above; attempt and run artifact paths above.
- What another agent should not redo: re-ingest ctx-50ec; duplicate the size interval or resource gap; infer a quiet-host run from this loaded run; trust the link blocker without its exact failed attempt.
- Next exact step: await coordinator wake/response; refresh owner status and run evidence before further action.

# Automatic evidence

- Branch/base/final: captured below.
- Git status: captured below and includes concurrent shared-tree changes.
- Diff stat: captured below.
- Build identity: generation1087 game DLL; running root EXE still old/stale.
- Generation: 1087.
- Artifact: build/game/generation-1087/game-g1087.dll.
- Journal path: logs/2026-12-06/20261206_212848/client-01/events.jsonl and server-01/events.jsonl; active root journal is logs/2026-12-06/20261206_190303/server-01/events.jsonl.
- Session ID: session-a824f785b690.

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
 M docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md
 M docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md
 M docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md
 M docs/issues/bug/20261206-agent-command-queue-is-not-consumed-on-exe-2026--issue-414c48081a1c.md
 M docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
 M docs/issues/bug/20261206-payload-cart-contact-and-render-poses-disagree-p-issue-2debbc25f833.md
 M docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
 M docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
 M docs/issues/build-friction/20261120-waiting-is-the-enemy-remove-avoidable-build-and--issue-e044a931c54b.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-00e2e9243beb.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-6b55a3773999.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-6d795125c36f.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-a6a32cacba8c.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-ec91f5dc7366.md
 M docs/issues/build-friction/20261204-dll-build-sample-reached-95-host-cpu-with-1-44-g-issue-97eab3566b98.md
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
 M src/engine/engine-tick-replay.cpp
 M src/main.cpp
 M src/network/server-gamemode.cpp
 M src/network/server-npcs.cpp
 M src/npc/npc-navigator.cpp
 M src/perf/perf-frame.cpp
 M src/physics/movement/physics-collision-glb-main.cpp
 M src/physics/physical-entity.cpp
 M src/vehicles/vehicle-system.cpp
?? .tmp.builds.json
?? .tmp.drivedownload/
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
?? docs/changelog/2026-12-06/20261206_212203-dashboard-purpose-and-user-configurable-workspace-proposal.md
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
?? docs/measurements/20261206_213459-npc-arrival-slice2-revised-clamp.json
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
 devscripts/dev-loop.py                             |   80 +-
 devscripts/events-query.py                         |   29 +
 devscripts/perf-goal-gate.py                       |  179 +-
 devscripts/quality/test_check_dashboard_launch.py  |   34 +-
 devscripts/scenarios/payload_npc_perf_gate_v1.json |    4 +-
 .../rocket_rigidbody_settle_perturbed_v1.json      |    6 +-
 .../scenarios/rocket_rigidbody_settle_v1.json      |    6 +-
 devscripts/verify-launch.py                        |  410 ---
 ...0261206_170933-runtime-verification-contract.md |   61 +
 ...jectile-fast-path-and-bounded-navigation-fan.md |   93 +-
 .../20261206_1833-payload-pose-phases-2-4.md       |   27 +-
 .../20261206_1859-build-window-snapshot-publish.md |   26 +-
 ...board-launch-rpc-recurrence-and-verify-check.md |   67 +-
 ..._1908-rl-command-delivery-and-first-ball-hit.md |   88 +-
 docs/handoffs/2026-12-06-agent-1-240fps-99-plan.md |   48 +-
 .../handoffs/2026-12-06-agent-2-npc-server-perf.md |   37 +
 docs/handoffs/2026-12-06-lane-c-server-tick.md     |    8 +
 ...026-12-06-rl-physics-evidence-driven-handoff.md |   67 +
 docs/issues/README.md                              |   83 +-
 ...me-misses-60-hz-and-240-f-issue-8bfc1ca56222.md |  422 +++
 ...ocal-ai-player-controller-issue-f8873319f12b.md |  317 +++
 ...e-but-its-control-endpoin-issue-80dfb9ab9c5c.md |    6 +
 ...d-server-rate-below-60-hz-issue-067bf728d818.md |  117 +
 ...time-journal-events-wait--issue-6e2d7b91e7d9.md |   22 +
 ...on-its-side-after-a-rando-issue-a4958b2df5e5.md |   42 +
 ...d-queue-dispatches-not-be-issue-f8446e81cf00.md |   83 +
 ...not-consumed-on-exe-2026--issue-414c48081a1c.md |    8 +
 ...-while-dev-loop-control-r-issue-601b415c9ecc.md |    6 +
 ...d-render-poses-disagree-p-issue-2debbc25f833.md |  195 ++
 ...art-position-as-home-figh-issue-676d43d88c5a.md |  419 +++
 ...wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |    6 +
 ...move-avoidable-build-and--issue-e044a931c54b.md |   36 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |   30 +
 ...e-dll-build-at-game-build-issue-00e2e9243beb.md |    6 +
 ...e-dll-build-at-game-build-issue-6b55a3773999.md |   57 +
 ...e-dll-build-at-game-build-issue-6d795125c36f.md |   30 +
 ...e-dll-build-at-game-build-issue-a6a32cacba8c.md |   39 +
 ...e-dll-build-at-game-build-issue-ec91f5dc7366.md |   49 +
 ...d-95-host-cpu-with-1-44-g-issue-97eab3566b98.md |   21 +
 ...ild-permanently-consumes--issue-531c4ea6bf3b.md |   12 +
 ...ils-the-dll-build-with-no-issue-73157c0343c2.md |    6 +
 ...2-2-s-on-a-stale-generate-issue-209f91471708.md |   46 +
 ...et-exe-build-at-compiling-issue-6ebd9213279f.md |   38 +
 ...et-exe-build-at-compiling-issue-7958a43fdd48.md |   52 +
 ...e-dll-build-at-game-build-issue-2f16241ad972.md |   45 +
 ...physics-and-car-based-mod-issue-e5a086b0a441.md |   35 +
 ...-resource-use-and-reasons-issue-b9edd402e658.md |   44 +
 ...mory-pressure-functionall-issue-ca5eb16d9e21.md |   84 +
 ...1-physics-contract-rocket-issue-9a83c12db29a.md |  591 ++++
 ...-acceptance-gate-for-the--issue-e69d9b2c3837.md |   38 +
 ...process-overseer-find-and-issue-41a02f3bbd51.md |   12 +
 ...d-continuous-issue-progre-issue-91e3384b219b.md |   88 +
 ...ait-issues-and-proof-firs-issue-9a4503f6ed68.md |   22 +
 ...-a-specific-tick-for-proo-issue-89efbbc86535.md |   59 +
 ...anel-show-agents-messages-issue-48e061680b80.md |   20 +
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |   94 +
 ...-and-build-to-proof-links-issue-b396205aaecf.md |   22 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md |  241 ++
 ...roof-for-every-gameplay-c-issue-dad84e4e7c50.md |   52 +
 ...rough-resource-pressure-a-issue-9e89c73e5209.md |   84 +
 ...-telemetry-event-size-bud-issue-879697346dab.md |  401 +++
 ...-stores-raw-truncated-wor-issue-6e08d89b55e3.md |    6 +
 ...er-is-resident-exe-not-ho-issue-dbe71fdad85c.md |    6 +
 docs/regressions/dev-loop/README.md                |    2 +-
 .../dashboard-control-rpc-REG-2026-12-06.md        |   42 +-
 docs/specs/dev-loop/dashboard.md                   |   18 +
 docs/specs/dev-loop/dev-loop.md                    |  115 +-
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
 src/engine/engine-tick-net.cpp                     |   18 +-
 src/engine/engine-tick-replay.cpp                  |   14 +
 src/main.cpp                                       |  107 +-
 src/network/server-gamemode.cpp                    |   54 +-
 src/network/server-npcs.cpp                        |  639 ++++-
 src/npc/npc-navigator.cpp                          |   82 +-
 src/perf/perf-frame.cpp                            |    2 +-
 .../movement/physics-collision-glb-main.cpp        |    8 +-
 src/physics/physical-entity.cpp                    |   83 +-
 src/vehicles/vehicle-system.cpp                    |   11 +
 96 files changed, 7951 insertions(+), 2259 deletions(-)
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
M	docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md
M	docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md
M	docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md
M	docs/issues/bug/20261206-agent-command-queue-is-not-consumed-on-exe-2026--issue-414c48081a1c.md
M	docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
M	docs/issues/bug/20261206-payload-cart-contact-and-render-poses-disagree-p-issue-2debbc25f833.md
M	docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
M	docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
M	docs/issues/build-friction/20261120-waiting-is-the-enemy-remove-avoidable-build-and--issue-e044a931c54b.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-00e2e9243beb.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-6b55a3773999.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-6d795125c36f.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-a6a32cacba8c.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-ec91f5dc7366.md
M	docs/issues/build-friction/20261204-dll-build-sample-reached-95-host-cpu-with-1-44-g-issue-97eab3566b98.md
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
M	src/engine/engine-tick-replay.cpp
M	src/main.cpp
M	src/network/server-gamemode.cpp
M	src/network/server-npcs.cpp
M	src/npc/npc-navigator.cpp
M	src/perf/perf-frame.cpp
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
    "code_hash": "fa07447bda9bffd4b50ac8bb13c72f458fbfe0db53067c44fafc88a61547e579",
    "dll": "build\\game\\generation-1087\\game-g1087.dll",
    "generation": 1087,
    "revision": "673be2f068f6cb6051e06a73925b4eed0952d08aa9964ed15845606640069b97",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1087\\game-g1087.dll",
    "generation": 1087,
    "published_utc": "2026-12-06T21:27:55.688Z",
    "revision": "673be2f068f6cb6051e06a73925b4eed0952d08aa9964ed15845606640069b97",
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

## Follow-on issue routing (2026-12-06T21:53Z)

- Added exact user context ctx-293b0d6be6c8 (source_ref codex-desktop-chat:2026-12-06-agent-issue-progress-and-spec-consistency-01) once; primary link issue-f34aecfb16ba, related links issue-b40f1851af88 and issue-4023ec6d0092. Proposal: use authoritative issue tasks/proofs/timeline for stage/owner/blocker/next/evidence/exit status, project it in one dashboard view, and pilot on the 240-FPS issue.
- Appended a spec-lint proposal to issue-b40f1851af88: shared concept/rule IDs, canonical names, explicit supersedes links, generated effective-rule map, and cross-spec threshold/event conflict detection. Lint should block unresolved conflicts but preserve old text and require an authorized decision rather than silently choosing normative behavior.
- Appended context-routing note for ctx-cca0e7d4ef08 to issue-91e3384b219b. The exact text “u run it visible unattended” has no issue or process reference; its intended target remains unknown and no run was started.
- New build sampler gap from sync: attempt game-dll-20261206T214346239726Z-0f9269, 31.986s, with unavailable matched prebuild baseline, commit charge/limit, and journal-aligned workload fields. Appended gap key once to issue-136d4553ff92 and sent issue-linked message to build-coordinator. Cause of missing fields and any causal effect on duration remain unknown.
- No source/config changes; no build or runtime process was started, stopped, adopted, or relaunched.
