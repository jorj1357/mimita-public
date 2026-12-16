# Stage 3 independent audit findings — creative platform investigation, ledger, spec and implementation issues

**Reviewer identity:** `opencode-creative-platform-stage3-review` (separate activation from Stage 1–2 author `opencode-creative-platform-audit`)
**Review date:** 2026-12-15 (UTC)
**Reviewed commit:** `53c5b2fbfb4019b790f942aeec583992dc4e3b4e` (branch `codex/creative-studio`, pre-existing dirty/untracked tree preserved)
**Prompt executed:** `docs/investigations/2026-12-15-creative-platform-stage3-review-prompt.md`
**Master issue:** `issue-7fa82d2dcce5`
**Reviewed artifacts:** `docs/investigations/2026-12-15-creative-platform-investigation.md`, `docs/investigations/2026-12-15-creative-platform-capability-matrix.json`, `docs/specs/creator-tools/creative-platform-architecture.md`, parent issue and 15 child issues under `docs/issues/capability/20261215-*`.
**Result:** **APPROVE_WITH_CORRECTIONS** — 18 findings recorded (2 blocker/high-severity corrections applied, plus high/medium/low corrections); all corrections were applied to the documents, ledger, DRAFT spec and tracker issues/dependencies, then re-validated in this activation. No product features were implemented; no build, product test/run, Gate 1, Gate 2 or human acceptance was performed or claimed.

> Review scope note: this was an independent specification/document/evidence audit using
> repository source/spec/test searches, file reads, ledger/issue validation scripts and
> pre-existing repository evidence. It did not execute product behavior. The reviewer
> identity is a separate coordination agent/activation, not a different model family.

---

## 1. Findings

Every finding lists claim/omission challenged, independent evidence, correction applied, and status. Evidence paths are repository-relative; commands are summarized in §3.

### S3-001 — HIGH / incorrect verification-capability claim (scenario runner)

- **Challenged claim:** Stage 1 ledger capability `CAP-VERIFY-SCENARIO-RUNNER` and investigation §4/§15/§17 described missing stable caller assertion IDs, tolerance persistence, matched refs/scoped experiment support; older capability report was treated as current gap.
- **Independent evidence:** `devscripts/dev-loop.py:7908-7930` (`_evaluate_assertions` result dict) already persists `assertion_id` (caller id or explicit generated fallback with `assertion_id_generated`), `assertion_index/type/scope/passed/expected/actual/tolerance/experiment_boundary/matched_event_refs`; validation at `7164-7187` supports caller IDs and `proof_grade` requiring ID/tolerance; `8535-8585` writes those fields into `scenario.assert` and terminal `scenario.finished` with verdict/`assertions_evaluated`/first failed assertion. Current assertion types at `7077-7091` already include `event_sequence`, `event_fields_equal`, `event_causal_link`, `event_field_approx_equals`, numeric any/all/last/between and where/scope.
- **Correction:** Rewrote ledger capability `CAP-VERIFY-SCENARIO-RUNNER` (status stays IMPLEMENTED, existing fields/assertions listed, missing list narrowed to creative scenarios/proof-grade & mutation fixtures/coverage), master doc §4/§14.3/§15/§17 and C14 issue note. Remaining gaps are not "add assertion_id/tolerance" (already present) but creative scenarios/fixtures/suite/badconn integration and proof-grade/operator mutation coverage.
- **Status:** APPLIED.

### S3-002 — HIGH / incorrect "missing suite runner" claim

- **Challenged claim:** `CAP-VERIFY-SUITE-MISSING` (MISSING) and docs said only specialized RL regression scripts exist and no generic multi-scenario manifest/runner exists.
- **Independent evidence:** `devscripts/rl-regression.py` (`60-115,150-330`) loads arbitrary `--suite` JSON manifests, validates scenario files, runs each scenario through root `dev-loop.py` (`run_suite`), writes `logs/<date>/<run>_suite/scenario-suite.status.json`, records/compares baselines with verdicts `PASS/FAIL/INCONCLUSIVE/UNSTABLE/REGRESSION/MISSING/NO-BASELINE`; four suite manifests already exist: `devscripts/scenarios/suites/{rl_gold_baseline_v1,rl_rocketgpu_regressions_v1,network_join_integrity_v1,animation_gold_baseline_v1}.json` (including non-RL network/animation suites); unit tests `devscripts/quality/test_rl_regression_suite.py`, `test_rocketgpu_regressions.py`.
- **Correction:** Renamed ledger capability to `CAP-VERIFY-SUITE-RUNNER` (status PARTIAL; reuse/generalize existing script/schema; gaps creative suite manifests/baselines, RL-only docstring/naming, per-scenario cleanup/resource manifests, optional parallel runs). Updated master doc §4/§15/§17/§24, C14 issue acceptance/correction note and architecture spec. Explicit instruction added: do not create a second suite runner.
- **Status:** APPLIED.

### S3-003 — HIGH / incorrect "missing fault-injection harness" claim

- **Challenged claim:** `CAP-VERIFY-FAULT-MISSING` (MISSING) and docs said no network fault-injection harness exists.
- **Independent evidence:** `src/network/badconn/*` (badconn-latency/loss/reorder/blackout/config/registry) implements per-client network impairment presets (latency+jitter, packet loss/burst, reordering with bounded hold, blackout) loaded from `config/networkingconfig.json`; `src/terminal/badconn-commands.cpp` exposes `badconn list/<N>/0/reload`; `devscripts/network_trace.py` + `devscripts/quality/test_network_trace.py` validate reconnect/health traces; `tools/test-networking.py:172-206` and `tools/test-ice-multiplayer.py:574-576` parse loss/latency/jitter flags, and `test-networking.py:205` explicitly warns the flags are parsed but not wired yet.
- **Correction:** Renamed capability to `CAP-VERIFY-FAULT-PARTIAL` (status PARTIAL) documenting existing badconn/trace evidence and narrowing missing to duplicate/bandwidth-cap/host-crash/partition/host-migration/dev-loop orchestration, creative-scenario integration/assertions, and unwired smoke flags. Added reuse note to fault table §19 and C14 issue note; no parallel simulator.
- **Status:** APPLIED.

### S3-004 — BLOCKER / security gap omitted: no packet authentication/encryption above transport

- **Challenged omission:** Ledger/requirements mentioned encryption under R-PERM-01 but had no capability/status/test for network transport packet authentication/encryption; docs could be read as if existing network transport/ICE provided an authenticated encrypted session.
- **Independent evidence:** `docs/specs/networking/networking.md:4011` ("Add packet authentication and encryption"), `:4261` ("Authenticate and encrypt gameplay packets"), `:4263-4268` ("Add authenticated encryption above the transport… AEAD-encrypted gameplay datagrams"), `:5730` (keeps encryption primitive cold); source search for AES/DTLS/TLS/nacl/sodium/HMAC/per-packet crypto in `src/network`/`src/auth` finds no implementation; `src/network/multiplayer-packets.cpp:1103-1104` comment says "encrypted (or direct) P2P path" but ICE/libjuice code is connectivity only; auth/login tokens exist at session/website layer, not per-packet principal authentication. `networking.md:3160` ("only forwards authenticated encrypted packets") is not proof for gameplay/creative datagrams and conflicts with the TODOs unless read in a narrower context.
- **Correction:** Added missing capability `CAP-NET-TRANSPORT-ENCRYPTION` (MISSING) in ledger under C10 (`R-PERM-01`,`R-NET-01`) with source evidence, prohibited events, and new assertions `A-PERM-05`/`A-NET-06`, tests `T-PERM-03`/`T-NET-03`, mutations `M-PERM-03`/`M-NET-02`, visible checks. Updated master doc §2/§3.2/§4/§5/§8/§9/§14/§15/§16/§19/§21/§22/§24, spec R-CREATIVE-PERM-01/decision log, and C10/C12 issue notes. Requires owner threat-model decision + implementation or explicit scope limitation; no false encryption claim allowed.
- **Status:** APPLIED.

### S3-005 — MEDIUM / wrong source citations

- **Challenged claims:** Ledger `CAP-RENDER-CAMERA` cited non-existent `src/camera/camera.cpp:47,324` and `src/camera/camera-config.h:5`; `CAP-HOST-MIGRATION-MISSING` cited `src/network/connection-health.h:1-60` but file has 45 lines; `CAP-RENDER-SKELETAL-MISSING` cited placeholder `assets/.../mimita-char-no-animations-v4.glb`.
- **Independent evidence:** Actual files are `src/camera.cpp` (`Camera::updateMouse` line 47, `applyBodycamPose` line 324), `src/camera.h:15`, `src/config/camera-config.h/.cpp`, `src/camera/camera-commands.cpp`; `src/network/connection-health.h` is 45 lines; GLB actual path `assets/entity/player/default/mimita-char-no-animations-v4.glb`; `src/video/video-*` files are display-settings owner.
- **Correction:** Fixed ledger source_locations and added verification script check; no remaining non-existent explicit source_locations in ledger. Updated master doc where needed.
- **Status:** APPLIED.

### S3-006 — MEDIUM / inaccurate Lua proof-event claims

- **Challenged claims:** Docs said `luau.api.call`, `luau.memory.cap_exceeded`, `luau.script.hung`, `luau.script.unapproved`, `luau.client.state_write` were all "declared in config but not emitted".
- **Independent evidence:** `config/luau/capabilities.json` declares `proof_event: luau.api.call` on 11 entries with no emitter found in `src`/dev-loop; `luau.sound.broadcast / luau.sound.received` is one combined proof_event string and BOTH are emitted (`src/luau/luau-script-host.cpp:3471`, `src/network/multiplayer-tick.cpp:3439`, runtime evidence `docs/evidence/20261213-wasp-swarm.md:25-26`); `luau.memory.cap_exceeded`, `luau.script.hung`, `luau.script.unapproved`, `luau.client.state_write` are specified bad events in `docs/specs/mods/luau-scripting.md:177-180`/hotreload/architecture specs, not declared in capability config, with no emitter found. `src/luau/luau-runtime.cpp:106-107` opens `luaL_openlibs` (Luau `VM/src/linit.cpp:9-23` includes `os`, `debug`) and applies `luaL_sandbox` without `stripUnsafeLibraries`; world-script `requireCapability` (`luau-script-host.cpp:621-630`) still treats empty capability list as allow-all.
- **Correction:** Corrected master doc §4/§14.3, ledger `CAP-REG-CONFIG-STATIC`, `CAP-LUA-SANDBOX-GAP`, `CAP-LUA-HOST-RUNTIME` text, C02/C03 issue notes; distinguish emitted sound events, config-declared missing `luau.api.call`, and spec-only unimplemented bad events.
- **Status:** APPLIED.

### S3-007 — MEDIUM / omitted existing capabilities + missing ledger fields

- **Challenged omission:** Ledger lacked some existing capabilities discovered during independent testing/reuse review and did not include per-entry `repository_commit` (prompt §4) or `existing_assertions` (prompt §4 "Existing assertions").
- **Independent evidence:** `src/replay/replay-factory.h:30-137` + `replay-factory-*.cpp` (highlight clips/event timeline/browser/worker); `src/gui/gui-main.cpp:185,1441` + `config/gui/my-creations-menu.json` + `src/mapeditor/map-editor-projects.cpp` (My Creations/world-project browser); `src/video/video-mode.h`, `video-settings.*`, `frame-pacer.cpp`, `video-commands.cpp:19-142`, `renderer.cpp:111,425` (display settings/forced-off VSync/fps cap); capability counts 69 confirmed; Luau 0.748 verified via `external/luau` submodule commit `3d91c9d5c280c95bfc4be63aac46012cf861d394` message `Sync to upstream/release/748`; Dear ImGui only under RecastDemo contrib (not integrated).
- **Correction:** Added `CAP-REPLAY-FACTORY-BROWSER`, `CAP-CREATOR-PROJECT-BROWSER`, `CAP-VIDEO-DISPLAY-SETTINGS`, `CAP-NET-TRANSPORT-ENCRYPTION`, `CAP-ORDER-CONCERNS-LOCKS-MISSING`, `CAP-CANON-BRANCH-COMPARE-MERGE-OPTIONAL`; added `repository_commit` and `existing_assertions` to every ledger entry; cleaned wildcard/placeholder source locations where possible; counts updated to 102. Updated master doc §4/§24/§25/Appendix A/B, spec, issues readiness notes.
- **Status:** APPLIED.

### S3-008 — HIGH / Gate 1 visible workflow missed recording gameplay and dashboard navigation

- **Challenged omission:** Prompt §43 Gate 1 list includes "starting a local server", "recording gameplay", "navigating to the creative dashboard"; V-SINGLE-01 only opened app/console/functions and V-SINGLE-03 assumed an already-recorded replay.
- **Independent evidence:** Prompt `porm.txt` §43 list; master visible scenario table V-SINGLE-01/V-SINGLE-03 and A-GATE-01 text.
- **Correction:** V-SINGLE-01 now visibly starts local/offline server, records gameplay via `record_start/record_stop` (or recent clip) with `replay.record.started/stopped` evidence, navigates Creative dashboard/My Creations/Create, then discovery; V-SINGLE-03 imports that recording. A-GATE-01 updated with recording/dashboard/functions steps and assertions; ledger replay/net/gate visibility family unchanged but expected events include replay.record.*.
- **Status:** APPLIED.

### S3-009 — HIGH / missing verification contracts for download confirmation, transfer controls, GC/retention

- **Challenged omission:** R-DL-01 confirmation display fields/preferences/context criteria had no assertion/test/event; R-DASH-01 pause/resume/cancel/prioritize/deprioritize/inspect/retry and local-vs-server authority had no control event/assertion; GC/retention mentioned in requirement/design had no observable event/assertion/test.
- **Independent evidence:** Prompt §§17–18 field lists; master §15/§16/§18–§21 had A-ASSET-05 only for partial/placeholder, A-ASSET-04 only for quota/priority, A-NET-04 only for dashboard fields; no `creative.asset.transfer_controlled`/`gc_completed` contract existed.
- **Correction:** Added event contracts `creative.asset.transfer_controlled` and `creative.asset.gc_completed` (fields/scope/permission/retention); assertions `A-ASSET-06` (policy/confirmation fields/preferences/context, 10 MB default not sole criterion) and `A-ASSET-07` (GC referenced/retained safety/bytes/quota), `A-NET-05` (controls local/server/request); tests `T-ASSET-03/04`, `T-NET-03`; mutations `M-ASSET-03`, `M-NET-02`; updated prohibited events/family templates, master doc sections, architecture spec asset/dashboard rules, C10 issue note.
- **Status:** APPLIED.

### S3-010 — MEDIUM / missing requirement: concerns/disputes and optional temporary locks

- **Challenged omission:** Prompt §12 requires concerns/disputes associated with specific operations/objects and optional temporary locks; master prose mentioned them only in requirement summary/unresolved decisions, with no capability, events, assertions, tests or child work mapping.
- **Independent evidence:** Prompt §12; master §2 R-ORDER-01 row/prose and ledger had no corresponding capability ID; search of current capability families showed no concern/lock event/assertion.
- **Correction:** Added capability `CAP-ORDER-CONCERNS-LOCKS-MISSING` (MISSING, C11) with events `creative.concern.created/resolved`, `creative.lock.acquired/released/expired/rejected`; assertions `A-ORDER-05/06`; test `T-ORDER-03`; mutation `M-ORDER-03`; prohibited events for discarded concern/indefinite lock block; updated contract table, visible V-MULTI-05/06, spec R-CREATIVE-ORDER-01, C11/C12 note.
- **Status:** APPLIED.

### S3-011 — MEDIUM / missing explicit longer-term branch compare/merge tracking

- **Challenged omission:** Prompt §10 asks to identify initial vs longer-term branch comparison/merge/conflict capabilities; docs mentioned merge only in prose/unresolved decisions without a ledger capability/verification or explicit staged deferral record.
- **Independent evidence:** Prompt §10; existing `creative-everything.md:1094-1162`, `world-projects.md:26-60`; no compare/merge implementation/scenario found.
- **Correction:** Added `CAP-CANON-BRANCH-COMPARE-MERGE-OPTIONAL` (MISSING, `staging: longer_term_optional_after_fork_sync_and_owner_decision`, C11) with assertion `A-CANON-06`, test `T-CANON-05`, mutation `M-CANON-04`; explicitly separates initial fork/sync gate from optional later merge and requires either implementation proof or owner-approved deferral record.
- **Status:** APPLIED.

### S3-012 — MEDIUM / effect roster and custom Lua interpolation verification gaps

- **Challenged omission:** Prompt §29 effect list was not mapped to an assertion proving each required effect exists/renders or has explicit unsupported decision; motion blur/DOF/fisheye inputs/cost were not explicit in C09; prompt §26 custom Lua-defined interpolation lacked an explicit assertion/test/mutation.
- **Independent evidence:** Prompt §§26,29; master §15 A-FX-01 generic stack/adjustment and A-KF-01..06 but no roster/custom callback ID.
- **Correction:** Added `A-FX-05` + `T-REND-03` + `M-REND-03` effect roster matrix and motion-blur/DOF input requirements; added `A-KF-07` + `T-KF-03` + `M-KF-03` for custom Lua interpolation validation/sandbox/determinism/serialization; updated ledger families, master §15/§17/§18/§23/§24/§25 and spec R-CREATIVE-FX-01; C09/C04 notes.
- **Status:** APPLIED.

### S3-013 — MEDIUM / request schema versioning and timestamp/aging fields absent

- **Challenged omission:** Prompt §15 requires request schema versioning/timestamp representation/current age; event contract `creative.request.created` lacked `schema_version`/`expires_at_utc`, and A-REQ-01 did not require age computability/UTC timestamp representation.
- **Independent evidence:** Prompt §15; master §14 proposed request.created/resolved contracts and §15 A-REQ-01 row.
- **Correction:** Added `schema_version`, `expires_at_utc`, UTC ISO-8601 timestamp requirement/current-age derived query and ordered `response_history` to request events; updated A-REQ-01; added C12 issue note.
- **Status:** APPLIED.

### S3-014 — MEDIUM / global event time bounds and existing notification/report accuracy

- **Challenged omission:** Event contract section lacked a concise global time-bounds/order rule covering all proposed events (progress aggregation, terminal multiplicity, UTC timestamps, per-journal vs cross-process ordering); `notification.shown` was labelled "proposed unless existing owner event exists" without identifying existing notification events; existing `scenario.assert` contract table didn't mention implemented fields.
- **Independent evidence:** `src/notifications/notifications.cpp:329-684` emits only `dev_timer_tips.*` config/tick/toggle events, no generic shown event; `docs/specs/debug-logging/canonical-jsonl.md`; current `dev-loop.py` scenario assert fields.
- **Correction:** Added global time-bounds/ordering/reuse paragraph §14.1, explicit notification existing-event note and proposed `notification.shown`, scenario.assert implemented-fields note; updated Appendix B/verification log.
- **Status:** APPLIED.

### S3-015 — HIGH / unnecessary hard dependency on C14 blocked parallel work; ordering/leverage revised

- **Challenged ordering:** Original graph made C14 verification foundation a hard dependency of C01/C02/C05/C09, serializing all foundational work behind a large verification-harness issue; this contradicted "smallest generalized architecture that unlocks greatest capabilities" and ignored existing scenario runner/suite/badconn capabilities verified in S3-001..003.
- **Independent evidence:** Existing scenario evaluator already supports current/C01/C02/C05/C09 proof needs and each ready issue can add focused scenarios; C14 extends fixtures/harness concurrently; dependencies in tracker originally `[parent, issue-f672e2f8db63]` for C01/C02/C05/C09.
- **Correction:** Removed C14 hard dependency from C01/C02/C05/C09 in tracker (`issue context --dependencies`), ledger `workstreams` and master §11/§13/§24 (C14 remains parent-only and concurrent). C03/C04 wait C01+C02; C06 waits C04+C05; C09 waits C01+C04+C15; C08 waits C01+C03+C04+C15; C10 waits C01+C02; C11 waits C10; C12 waits C11+C03; C13 waits C10+C11; C07 waits all its listed prerequisites. Readiness/simultaneous groups documented in §2 below.
- **Status:** APPLIED.

### S3-016 — MEDIUM / missing effort/risk/reuse metadata per proposed implementation item

- **Challenged omission:** Prompt §34 requires prerequisites, user-visible benefit/unlocks, other editors, native build/test requirements, effort range, architectural risk and reuse opportunities for each proposed item; ledger workstreams/issue summaries had dependencies/risk partially but no structured effort estimate/reuse metadata.
- **Independent evidence:** Prompt §34; ledger `workstreams` lacked `effort_estimate`, `architectural_risk`, `reuse_opportunities`, `initial_ready`; master §11 had graph/order but no effort table.
- **Correction:** Added workstream metadata fields (`effort_estimate`, `architectural_risk`, `reuse_opportunities`, `initial_ready`) to ledger for all 15 child workstreams and effort/risk/reuse summary in master §11; framing explicitly approximate planning ranges, not schedule commitments.
- **Status:** APPLIED.

### S3-017 — LOW / stale counts, qualifiers, completion report and source cleanup

- **Challenged claims:** Completion report counted 96 capabilities / old status counts, "120+" scenarios and "~42" quality scripts, "independent Stage 3 not performed", "independent review not claimed", wildcard/placeholder source paths and some overbroad "no X" claims; "Dear ImGui not vendored" wording imprecise due RecastDemo contrib copy; "Luau 0.748" lacked local submodule citation.
- **Independent evidence:** Exact counts from ledger generator (102 capabilities after corrections); filesystem counts (`Get-ChildItem devscripts/scenarios -Filter *.json` = 120; suites = 4; `test_*.py` = 42); local submodule commit release/748; RecastDemo contrib imgui copy; current dates/docs.
- **Correction:** Updated master §4/§24/§25/Appendix A/B and ledger `stage3_review`/summary; exact counts/qualifiers corrected; Stage 3 findings/readiness doc created; DRAFT spec/status/decision log updated; reviewer identity/verdict recorded. All explicit ledger source_locations now exist or are clearly upstream/selector strings (Stage 3 validation 0 nonexistent explicit local paths).
- **Status:** APPLIED.

### S3-018 — LOW / tracker issue cold-agent sufficiency and correction propagation

- **Challenged omission:** Stage 1 issue docs occasionally lacked corrected proof-event/runner/fault/encryption statements and readiness/dependency clarity for a cold agent; new capability/assertion IDs weren't in child issue discussions.
- **Independent evidence:** Inspected generated parent/child issue docs; evidence JSON linked durable docs/capabilities but details changed by Stage 3 (S3-001..017).
- **Correction:** Appended Stage 3 correction/readiness notes to affected child issues (C14, C02, C03, C04, C07, C08, C09, C10, C11, C12, C05, C06, C13, C15) and parent; updated dependencies via `agent-coord issue context`; each note lists capability IDs/events/assertions/tests/mutations/visible scenarios/reuse and readiness/dependency status. Cold-agent sufficiency verified for ready issues; blocked issues are sufficient for planning but must wait dependencies/decisions.
- **Status:** APPLIED.

---

## 2. Implementation readiness (Stage 3 result)

### Ready for implementation now (no unfinished prerequisite; after Stage 3 corrections)

| Issue | Key | Corrected dependencies | Notes / simultaneous execution |
|---|---|---|---|
| `issue-f672e2f8db63` | C14 verification foundation | parent | **Ready now, parallel.** Extend existing `dev-loop.py` scenario runner, reuse `rl-regression.py` suites + `new creative suite manifests` and `badconn` presets; add fixtures/mutation/convergence/creative perf/Gate scenario pack. Corrections S3-001/002/003 applied. Do not build parallel runner/simulator. |
| `issue-9e9f2c635018` | C15 external reuse/licensing | parent | **Ready now, parallel decision task.** Produce approved candidate decisions/notices; owner input may be needed for LGPL dynamic FFmpeg/MLT/FFmpeg.exe redistribution. Blocks external library integration in C08/C09 only; does not block C01/C02/C05/C14. |
| `issue-7c09f9f8bea1` | C01 creative kernel | parent | **Ready now, parallel.** Highest-leverage generalization wrapping VideoProjectStore/WorldProjectStore/WorldEditSession/StructuredLogger; coordinate shared headers/registries with C02/C04/C05; no C14 hard gate. |
| `issue-0e45626f7eda` | C02 capability registry | parent | **Ready now, parallel.** Extend capabilities.json/ConsoleCommand/luau-api-docs + functions list/describe; fix `luau.api.call` declaration/emitter drift and spec-only bad events; coordinate shared registry schema with C03. |
| `issue-09ac398deea2` | C05 replay recording | parent | **Ready now, parallel.** Existing replay owner; add stable ID/capture gaps/incremental IO/summary events/scenarios; coordinate schema with C06/C07/C09 and C14 captures; no C14 hard gate. |

### Simultaneous groups (waves)

- **Wave 0 (now, parallel):** C14, C15, C01, C02, C05 — 5 issues. File ownership mostly disjoint (C14 devscripts/tests; C15 docs/license; C01 kernel/new+wrappers; C02 registry/console/Lua metadata APIs; C05 src/replay capture/engine capture). Coordinate shared interface contracts (operation envelope, registry schema, capability IDs/events) before merges; any native build must go through root dev-loop build notes/approval/trains.
- **Wave 1 (after C01+C02 complete):** C03 Lua app layer, C04 shared creative, C10 server/assets — can run simultaneously; coordinate shared headers/registry/packet schemas with C01/C02. C09/C08 may begin once C04 and C15 are done (C09 needs C01 via C04 + C15; C08 needs C03+C04+C15).
- **Wave 2 (as prerequisites complete):** C06 replay-world (after C04+C05); C09 FX/export (after C04+C15); C08 audio (after C03+C04+C15); C11 collaboration core (after C10); plus any remaining Wave 0/1 work.
- **Wave 3:** C07 video editor (after C01,C03,C04,C05,C06,C08,C09), C12 governance (after C01,C03,C11), C13 durability (after C10,C11) — execute simultaneously once their prerequisites are complete; C07 remains the main user-visible vertical slice issue.

### Blocked by dependencies (not ready until listed prerequisites complete)

| Issue | Key | Blocked by |
|---|---|---|
| `issue-85403918c14e` | C03 Lua app layer | C01, C02 |
| `issue-bb26b5394484` | C04 shared creative | C01, C02 |
| `issue-55a96d192b8b` | C06 replay-world editing/cameras | C01, C04, C05 |
| `issue-54de55cb8e5e` | C09 compositor/effects/export | C01, C04, C15 |
| `issue-5bff685c4248` | C08 shared audio/DAW | C01, C03, C04, C15 |
| `issue-56cb9a62608a` | C07 video editor reference workflow | C01, C03, C04, C05, C06, C08, C09 |
| `issue-e60d14559ef0` | C10 server/assets | C01, C02 |
| `issue-85aa7124fd13` | C11 collaboration core | C01, C10 |
| `issue-caa9d07795b2` | C12 governance/security | C01, C03, C11 |
| `issue-af4e159c96e5` | C13 durability/host migration | C10, C11 |

**C07 vertical-slice nuance:** the issue as written bundles the full reference workflow
(including replay-world cameras C06 and shared audio C08). Its full acceptance is
therefore dependency-blocked until Wave 2 completes. The 10-second replay-to-music
slice itself needs only a subset of C01/C03/C04/C05 + minimal C08/C09 export/audio
interfaces; Stage 4 coordinators may phase work inside C07 once those interface
contracts are usable, but should not claim C07 complete before all prerequisites/
acceptance/visible Gate 1 evidence. No separate duplicate slice issue was created
to keep one source of truth.

### Readiness conditions for every child issue (cold-agent sufficiency)

- Each child issue has complete tracker fields (title/quote/summary/reproduction/
  expected_behavior/acceptance/paths/dependencies/risk/proof_expectation/evidence),
  links durable investigation/ledger/spec docs, lists capability IDs in evidence,
  and now has a Stage 3 correction/readiness note pointing to events, assertions
  (A-*), regression tests (T-*), mutations (M-*), fault modes (F-*), visible
  scenarios (V-*) and performance requirements (P-*). A cold agent can start
  ready issues directly.
- Blocked issues are sufficiently specified for planning, but implementation must
  wait for dependencies; owner decisions in investigation §22 (format, identity,
  encryption threat model, LGPL choices, undo/lock/merge semantics, UX/perf
  thresholds, effect roster exceptions) must be resolved in issue/spec records
  before coding where they change behavior.
- Stage 4/5/6 (implementation, Gate 1, Gate 2) remain unexecuted; no build/
  runtime/Gate claim is made here.

---

## 3. Verification log (commands/results, no build/run)

- Read review prompt and all durable artifacts; ran `agent-coord.py begin --agent opencode-creative-platform-stage3-review ... --issue issue-7fa82d2dcce5` and `activity set`.
- Independent searches/reads and outcomes:
  - `rg`/direct reads `devscripts/dev-loop.py:7077-7091,7136-7212,7631-7930,7908-7930,8535-8585` → confirmed assertion ID/tolerance/matched refs/scoped boundaries/ordered/causal operators already implemented.
  - Read `devscripts/rl-regression.py` + `devscripts/scenarios/suites/*.json` → confirmed existing manifest suite runner/4 suites/verdict/baseline/compare; corrected S3-002.
  - Read `src/network/badconn/*`, `src/terminal/badconn-commands.cpp`, `tools/test-networking.py:172-206`, `tools/test-ice-multiplayer.py:574-576` → confirmed existing latency/loss/reorder/blackout simulator and unwired smoke flags; corrected S3-003.
  - Searched `docs/specs/networking/networking.md` encryption TODOs (4011/4261-4268/5730) and source packet crypto symbols → no per-packet auth/encryption found; added S3-004.
  - Checked actual paths `src/camera.cpp:47,324`, `src/camera.h:15`, `src/config/camera-config.h`, `src/network/connection-health.h` 45 lines, `assets/entity/player/default/mimita-char-no-animations-v4.glb`; fixed S3-005. Script over ledger source_locations now finds 0 non-existent explicit local paths (wildcards/upstream matrices excluded from local existence claim).
  - Searched proof events: `luau.api.call` 11 entries in `config/luau/capabilities.json` no emitter; `luau.sound.broadcast/received` emitted at `luau-script-host.cpp:3471`/`multiplayer-tick.cpp:3439`; `luau.memory.cap_exceeded`/`hung`/`unapproved`/`client.state_write` only in specs; `luau-runtime.cpp:106-107` + `external/luau/VM/src/linit.cpp:9-23` confirm os/debug openlibs; `requireCapability` `621-630` empty-list allow; `reloadRuntime` `4411-4413` treats all non-client (incl. editor) as server role. Fixed S3-006.
  - `external/luau` submodule commit `3d91c9d5c280c95bfc4be63aac46012cf861d394` ("Sync to upstream/release/748"); `config/luau/capabilities.json` 69 entries; README/LICENSE MIT; `docs/third-party-licenses.md` missing; `rg imgui` only RecastDemo contrib/local header comments; fixed notes S3-007/017.
  - `Get-ChildItem devscripts/quality/test_*.py` = 42; `devscripts/scenarios/*.json` = 120; `suites` = 4; `src/replay/replay-factory.h` sections verified; `src/gui/gui-main.cpp:185,1441` + `my-creations-menu.json` + `map-editor-projects.cpp`; `src/video/video-mode.h`/`video-settings.*`/`frame-pacer.cpp`/`video-commands.cpp`; added S3-007 capabilities.
  - `rg` GetOpenFileName/GetSaveFileName/IFileDialog/OPENFILENAME/SHBrowseForFolder in `src` = no hits (file dialogs absent claim holds); waveform/BPM/beat/tempo/skeletal search = no creative editor implementation (holds); in-game dashboard search = only docs/specs/dev-loop mention (hold); `src/live-code` absent (holds); no `video_editor.*` in searched current logs; `Test-Path docs/changelog/2026-12-04/20261204_2245-video-project-first-slice.md` = True, raw `logs/2026-12-04/...` = False (VERIFIED caveat holds).
  - Checked `src/notifications/notifications.cpp` only `dev_timer_tips.*` events; `docs/specs/live-collaboration` references absent implementation files; `src/mapeditor/world-edit-commands.cpp`/`map-edit-applier.cpp:173` Set-only applier; `src/luau/luau-code-editor.cpp:212-234` scratchpad Run; `src/replay/video-project-store.cpp:644` empty camera_keyframes — hold with corrected citations.
  - Re-generated ledger via updated generator assertions: 102 capabilities (MISSING 39, PARTIAL 33, IMPLEMENTED 26, DUPLICATED 1, NATIVE_ONLY 1, VERIFIED 2, UNKNOWN 0), 36 requirements, 0 orphaned/unknown requirement refs, 0 missing workstreams; every entry has `repository_commit` and `existing_assertions`; every assertion/test/mutation/visible ID used by ledger is defined in investigation doc (script count missing = 0); every child issue doc exists and tracker dependency IDs match corrected graph; explicit local ledger `source_locations` existence check 0 missing.
  - `python devscripts/spec-lint.py --changed --json`: 0 errors / 0 warnings after spec updates.
  - `python devscripts/changelog.py --validate <Stage 1-2 changelog>`: passed; Stage 3 changelog created and validated separately.
  - Tracker: updated dependencies C01/C02/C05/C09 via `agent-coord issue context --dependencies`; appended Stage 3 correction/readiness notes to affected child issues and parent; no comments invented; issue docs append-only preserved.
- **No build/compiler/dev-loop build/EXE/game run/scenario execution performed by Stage 3.**

## 4. Residual limitations / not verified

- Runtime implementation/Gate 1/Gate 2/human acceptance remain unverified future stages.
- Upstream external facts remain as recorded (some license wording/module/FFI details unknown), and no external library was integrated.
- Exact owner decisions listed in investigation §22 remain open (including encryption threat model, LGPL dynamic library policy, branch merge scope, lock/concern semantics, download/effect roster decisions).
- Some source line numbers may move if concurrent agents edit the dirty tree; citations reflect audited working tree at review time.
- Ledger family-level verification references mean implementers must select the concrete witness scenario/assertion for their capability; the findings/readiness notes and investigation define them.

## 5. Verdict

**APPROVE_WITH_CORRECTIONS — all recorded blockers/high/medium/low corrections applied in this activation; implementation may proceed only on ready issues C14/C15/C01/C02/C05 in parallel under repository ownership/build rules. All other child issues remain dependency-blocked as listed above. No product implementation, build, runtime Gate or acceptance claim is made.**
