# MiMITA build-request failure forensics and feature-delivery acceleration plan

**Evidence date:** 2026-12-16 (dataset snapshot 2026-11-20T07:46:58Z → 2026-12-16T19:02:52Z, updated through 19:08:59Z)
**Canonical data:** `docs/handoffs/build-request-failure-forensics.jsonl` (899 rows, 899 unique request IDs) and matching CSV
**Supporting evidence:** `.dev/build-timings/` retained attempt summaries, `.dev/agent-wake/requests/*.json` + `events.jsonl`, `.dev/agent-coord/brain.db`, `.dev/state.json`, build/coordination source and specs
**Analysis mode:** read-only analysis of existing evidence; no product source, build, process, or coordination state was changed while measuring. The implementation issues listed in §14 were then created/extended through the existing coordination API.

## Executive summary

- The 899 build requests split into **383 published**, **258 true failed builds**, **116 never-started/proposed**, **89 superseded**, and **53 rejected** (administrative duplicates/superseded/self-test). Only the 258 `failed` rows are build failures; raw non-published counts overstate failures by 2.48×.
- The two largest failure classes are **`compile_failed` (94, 36.4%)** and **`codegen_check_failed` (62, 24.0%)**. Together they are 60.5% of true failures. **`changed_source_preflight` (18)** and **`build_timeout_1080s` (18)** are next.
- Recorded failed-request lifecycle time totals **94,615.7 s (26.28 h)** across 258 failed rows. This is an **upper bound** on queue/approval/retry/worker wall time, not pure compile time. Where phase telemetry exists, failed attempts spent **5,233.8 s (1.45 h)** in compilation alone; the 18 timeout attempts consumed **19,440 s (5.40 h)** at the recorded 1,080 s cap; the 94 compile-failure wait strings record **21,709.6 s (6.03 h)** of compile phase.
- **Codegen ledger drift (62 failures) is the highest-value deterministic fix.** The generator takes about **0.13–0.68 s** in preserved logs and is already the canonical deterministic owner of the ledger/header; the build currently runs a hard `--check` gate instead of auto-regenerating from the frozen snapshot. It alone accounts for **4.42 h** of failed-request lifecycle and blocks every agent sharing the tree.
- **Shared-tree contamination is the systemic multiplier.** Of 32 recent attempts that join timing summaries to requests, **23/32 (71.9%) contained changed paths outside the requester's declared paths** (72 extra changed paths total): 15 failed, 8 published. **5/5 `source_changed_during_build` failures** and **4/18 `changed_source_preflight` failures** named files the requester did not change; **17/62 codegen failures** had no packet-referencing/ledger path in the request; **9** manifest failures were peer-edit races. The integration snapshot is doing the right thing by freezing bytes, but the delivery path still charges one agent's broken edit to every other agent and discards notes on failure.
- **Incremental compilation is working but expensive where headers and giant TUs dominate.** In 16 recent successful attempts, total was **8,143.5 s**; compile-related work was **6,019.3 s (73.9%)**, of which **2,617.2 s** was changed-source preflight compile; link was 338.8 s; publish 34.6 s; pinned dependency subphases were **900.6 s (11.1%)** and ran on 12/16 builds for >10 s, including repeated full-tree hashing/git checks even when no dependency source changed. In the 27 recent failed attempts, **5,233.8 s** of compile time was spent across **328 compiled TUs** that produced no DLL; two attempts burned **1,673.8 s / 132 TUs** and **1,429.2 s / 97 TUs** after header fan-out and failed late.
- **Post-build false failure and build-note loss are real, unfixed defects.** The documented Gen1314 incident (issue `aa030847fd26`) falsely rejected a good published generation because stale dead client PID 29652 was treated as a live hot-reload target, wrote `hotswap-failed`, and requested restore; failed preflight attempts then consumed pending notes because `_consume_build_notes()` runs before validation/codegen. The 899-row dataset has no failure_class for post-build verification, so frequency inside the 258 is **0/258**; this defect lives outside `build_requests` and the one documented incident is not a population estimate.
- **Queue/approval/worker reliability is materially improved but wake continuation is not operational.** Auto-approval fix `b8e6581d7` eliminated `peer_active` asks after 2026-12-16T00:04Z (233 before, 0 after; 85 requests after). But 116 proposals never started (91 with zero approval rows, 22 `peer_active`, 3 `path_lease`), 31 superseded requests were stale/orphaned (median lifecycle 1,753 s, max 56,671 s), 49/53 rejected proposals were duplicates/already covered, and 15 duplicate-generation pairs exist. The wake store has **747 requests: 163 delivered, 300 failed, 226 cancelled, 58 queued**, **37,698 wake events**, **14,211 `wake.daemon.error` events** (mostly Windows temp-file rename collisions; later `No space left on device`), 17 different daemon PIDs in error events, and a stale `.dev/state.json` `batch_pending=true` that defers all 58 queued wakes forever with `build_in_progress:batch_build_pending`. Only **741/747 wakes are `manual`**; automated continuation is effectively absent (2 build-published, 2 build-failed, 2 timeout wakes).

**Bottom line:** the biggest delivery-time reduction is not a faster optimizer; it is eliminating deterministic repeated gates and isolating shared-tree integration so one agent's edit/ledger/note/verification state does not invalidate everyone else's work. The ranked plan is in §11 and the implementation-ready issues are in §14.

---

## 1. Dataset accounting and missing timing telemetry

| Status | Rows | Meaning | Lifecycle duration sum | Median | p95 | Max |
|---|---:|---|---:|---:|---:|---:|
| published | 383 | Successful generation (368 distinct generations; 15 duplicate-generation pairs / 30 rows) | 127,327.7 s | 114.7 s | 1,024.3 s | 26,673.3 s |
| failed | 258 | True build failure population | 94,615.7 s (26.28 h) | 86.2 s | 1,312.3 s | 5,472.9 s |
| proposed | 116 | Never-started / unexecuted | 90.1 s* | 0.0 s | 0.0 s | 55.8 s |
| superseded | 89 | Superseded, stale, orphan, already-completed | 440,968.1 s (122.49 h)* | 581.2 s | 34,339.1 s | 56,671.1 s |
| rejected | 53 | Administrative rejections | 58,820.4 s (16.34 h)* | 428.9 s | 3,269.9 s | 11,264.0 s |

\* `lifecycle_duration_s = updated_utc - created_utc`. For proposed rows this is near zero because they were never updated; for superseded/rejected it includes long idle/stale time before administrative cleanup. It is **not** machine build time and must not be summed with failed/published as CPU time.

### Timing coverage and honesty constraints

- **Only 32 of 899 rows** (`has_timing_summary=true`, `timing_coverage=recent_subset_only`, all Dec16) join retained attempt summaries via `request_ids[]`: 16 failed and 16 published. **867 rows have no timing summary.**
- The retained repository window contains **43 attempt summaries** (Dec16 05:05–19:03Z): 16 success, 27 failed; **11 summaries have no `request_ids`** and cannot be joined to requests. Recent failed summaries contain 10 compile failures, 4 changed-source-preflight failures, 1 RocketSim dependency failure, 1 link failure, and 9 `unclassified` pre-worker failures (codegen, disk).
- `build_attempt_id` is **empty on all 899 rows**. Early terminal rows lack finished events (15 published, 6 rejected, 3 failed; all Nov20–27). 116 proposed rows have no transition events.
- `why` is empty on 20 rows; `wait_reason` is blank on 496 rows (all published + 113 proposed). 11 residual rows are flagged `needs_manual_review=true`; one additional `codegen_other` row (`build-request-9662b87c573a`) contains only a packet-codegen timing tail and a truncated worker start line, so its exact failure is unknown.
- Histories before Dec16 05:05Z have no per-attempt summaries in the window; **compile failure wait strings contain only `compile failed: N file(s) in Xs` without the failing path or compiler diagnostic**. For those 94 rows we know class, requester, requested paths and recorded duration, but **not exact compiler error text**; no attempt to infer exact errors from paths is made here.
- `lifecycle_duration_s` includes approval, queue, retry and stale cleanup. Real build time is taken only from `timing_*` or explicit phase strings (`compile failed ... in Xs`, `link failed in Xs`, `changed-source preflight failed ... in Xs`, and the recorded 1,080 s timeout cap). Missing measurements remain **unknown**, never zero.

---

## 2. Failed requests: exact root causes, frequencies, and cumulative time

### 2.1 Failure class totals

| Failure class | Count | Share of 258 | Lifecycle sum | Hours | Median | p95 | Recorded phase / note |
|---|---:|---:|---:|---:|---:|---:|---|
| `compile_failed` | 94 | 36.4% | 37,973.4 s | 10.55 | 205.5 s | 1,210.3 s | 94 wait strings record **21,709.6 s** compile time; timing rows 10 / 5,149.6 s total |
| `codegen_check_failed` (`packet_registry_codegen.py`) | 62 | 24.0% | 15,910.1 s | 4.42 | 26.8 s | 1,232.9 s | All identical reason; no compiler/TU ran; recent attempts 4.3–12.6 s setup/check |
| `changed_source_preflight` | 18 | 7.0% | 2,342.9 s | 0.65 | 37.5 s | 712.9 s | 18 wait strings record **565.9 s** preflight compile; 4 were failures in an unrequested file |
| `build_timeout_1080s` | 18 | 7.0% | 23,093.0 s | 6.41 | 1,137.3 s | 2,051.1 s | Each hit the then-1,080 s cap ⇒ **19,440 s** worker time; last 2026-12-10 |
| `link_failed` | 14 | 5.4% | 6,199.2 s | 1.72 | 344.7 s | 1,138.4 s | 14 wait strings record **152.9 s** link time; preceding compile/queue dominates |
| `source_tree_changed_manifest` | 9 | 3.5% | 1,216.0 s | 0.34 | 55.4 s | 439.6 s | `RuntimeError: source tree changed repeatedly while building the manifest`; last Dec8 |
| `host_resources_low` | 9 | 3.5% | 520.3 s | 0.14 | 49.7 s | 110.3 s | All Nov28–29; RAM 341–1,249 MB below one-job gate; policy since changed |
| `dep_compile_failed` | 8 | 3.1% | 3,524.0 s | 0.98 | 110.8 s | 1,508.0 s | RocketSim/Bullet C++20 errors and RocketGPU worker API/type drift, Dec13–14 only |
| `disk_low` | 6 | 2.3% | 155.2 s | 0.04 | 16.0 s | 67.9 s | 1 old ReadOnly case (Dec6); 5 on Dec16: 2 genuinely low (472/386 MB), 3 blocked by locked generation DLLs |
| `source_changed_during_build` | 5 | 1.9% | 2,068.7 s | 0.57 | 307.2 s | 924.4 s | All 5 changed file outside request paths; fixed by `614d969bb` (live drift now recorded, not fatal) |
| `pinned_dep_dirty` | 4 | 1.6% | 70.5 s | 0.02 | 15.1 s | 27.9 s | Pinned RocketGPU/RocketSim checkout dirty; requests touched unrelated game files; Dec15–16 |
| `worker_internal_bug` | 4 | 1.6% | 218.4 s | 0.06 | 46.5 s | 90.7 s | 2 serialization/closure errors, 1 missing request path, 1 stale missing-file path |
| `snapshot_missing_headers` | 2 | 0.8% | 44.9 s | 0.01 | 22.5 s | 22.8 s | Missing `external/libjuice` & `external/luau` headers in reused snapshot; Dec16 18:02/03, before fallback commit |
| `manifest_validation_error` | 2 | 0.8% | 28.7 s | 0.01 | 14.4 s | 19.8 s | `source manifest validation failed`; exact validation errors not preserved |
| `wait_for_other_build` | 2 | 0.8% | 537.9 s | 0.15 | 269.0 s | 476.6 s | Requester waited on active builds; one timing row 465.1 s total / 392.6 s queue wait |
| `codegen_other` | 1 | 0.4% | 712.5 s | 0.20 | 712.5 s | — | Ambiguous; only packet-codegen timing tail; exact failure unknown |
| **Total failed** | **258** | **100%** | **94,615.7 s** | **26.28** | **86.2 s** | **1,312.3 s** | 16 joined timing summaries total **6,126.7 s**; 14 with worker metrics spent **5,233.8 s** compiling |

### 2.2 Root-cause detail and recurring clusters

- **Compile failures (94).** 10 recent timing rows succeeded in compiling 0–132 TUs before failing; the aggregate across 27 recent failed attempts was **328 compiled TUs** (vs 167 for 16 successful attempts). Recurring requested paths: `src/luau/luau-script-host.cpp` (20), `src/vehicles/vehicle-system.cpp` (19), `src/network/multiplayer-tick.cpp` (11), `src/network/server-packet-chat.cpp` (11), `config/luau/capabilities.json` (11), `src/vehicles/vehicle-render.cpp` (10), `src/network/server-gamemode.cpp` (10), `config/hot-reload/packet-ledger.json` (10). Top agents by compile failures: `rl-gameplay-impl` 5, `rl-presentation-config` 4, `creative-kernel-agent2` 4; top issue clusters overall: `issue-f671d8d149fd` 9, `issue-e861af9f7a13` 10 (all classes), `issue-5534074d9309` 9 etc. Exact compiler diagnostics older than Dec16 are missing from the dataset.
- **Codegen check failures (62).** All fail at the pre-worker `packet_registry_codegen.py --check` gate; no translation unit compiles. 45 requested a path that currently/typically contains packet tokens or is a ledger/generated file; **17 did not touch any packet-referencing source, ledger or generated file** (e.g. `src/gamemode/payload-runtime.cpp`, `src/vehicles/vehicle-test-driver.cpp`, `src/actor/player-ai.cpp`, `src/vehicles/vehicle-system.cpp`, `src/vehicles/vehicle-control-arbiter.cpp`, replay/creative files) — the gate is global to the shared tree, so another agent's packet-referencing edit can fail a requester who never touched packets. Same issue+paths repeated up to 4× (`issue-f671d8d149fd` / `server-gamemode.cpp`: 4). Existing generator logs show `check_ms` ~0.9–3.3 ms and total generation ~0.15–0.68 s.
- **Changed-source preflight failures (18).** These are **compile failures during the changed-TU preflight**, distinct from source mutation. 14/18 failed in the requester's own path; **4/18 failed in another agent's changed path** (`src/vehicles/rocketsim-backend.cpp`, `src/replay/replay-world.cpp` ×2, `src/creative/creative-video.cpp`) because the shared snapshot's change report includes all changed game sources since the last generation. Preflight compile time ranged 3.8–192.4 s (median 11.6 s).
- **Timeouts (18).** All are the 1,080 s whole-attempt cap, Nov28–Dec10; 17 involved multi-TU changes or header/ledger paths; last on Dec10. Current default cap is 3,600 s (`game_build.py` `MIMITA_GAME_ATTEMPT_TIMEOUT`), applied after Dec10; no 1,080 s failures appear afterward.
- **Link failures (14).** Link phase itself is short (1.1–75.8 s, total 152.9 s); the cost is the preceding compile and queue. Common requested paths: `vehicle-system.cpp` 5, `packet-ledger.json` 4, `packet-registry-v1.h` 4, `vehicle-networking.cpp` 3, `physical-entity.cpp` 3, `server-gamemode.cpp` 3. `build_preflight.py` C4 symbol index exists but is not called by the build worker.
- **Manifest / snapshot failures.** 9 manifest-retry failures (7 on `issue-e5a086b0a441`, 2 on `issue-76c1a6c2ff82`; Nov30–Dec8) and 2 missing-header snapshot failures (Dec16 18:02/03; missing external libjuice/Luau headers) are detailed in §7.
- **Environment/dependency/disk.** 9 host-resource blocks (all Nov28–29), 8 dependency compile failures (all Dec13–14; RocketSim `-std=c++20` strictness/M_PI/constexpr, worker `CarConfig`/`Car`/`RotMat`/`controls` drift), 4 pinned-checkout-dirty failures (Dec15–16; unrelated request paths), 6 disk-low (one Dec6 ReadOnly dirs; Dec16: 2 low-space at 472/386 MB and 3 with 1,693/1,085/1,988 MB free where cleanup was blocked by `WinError 5/145` on locked generation DLLs, including preserved baseline gen1334).
- **Worker internal bugs (4):** `Object of type CompletedProcess is not JSON serializable` ×2 (Dec13–14), `cannot access free variable 'stop_event'` (Dec13), `FileNotFoundError ... src/terminal/creative-asset-commands.cpp` (Dec16 00:44; request included a non-existent path). No recurrence after Dec16 00:44; current code has `stop_event` defined before closures and returns dicts from targets, but no dedicated regression test is recorded.

---

## 3. Never-started, superseded, and rejected cohorts

### 3.1 Proposed / never-started (116)

- **No execution and no terminal timestamp update:** lifecycle sum 90.1 s; `wait_reason` blank on 113/116; **zero timing summaries**.
- Approval state: **91 have zero approval rows** (never even entered ask/auto-approval), **18** have one ask, **7** have two asks. Request-level `approval_requested_reason`: `peer_active` 22, `path_lease` 3. Only 3 preserve a wait reason: two `peer-approval`/no-response notes (Nov27, Nov29) and one host CPU >90% / shared lane note (Dec6).
- Only 2 have `why_missing=true`; 114 have a purpose text. Oldest is 2026-11-20 (`src/debug/structured-log.cpp`), newest 2026-12-16T16:56Z.
- Common paths mirror failure hotspots: `vehicle-system.cpp` 32, `server-gamemode.cpp` 14, `server-npcs.cpp` 13, `npc.cpp` 12, animation/interpolation/camera files 11 each.
- Many are duplicate/retry proposals that were later superseded by another build request but never administratively closed (e.g., nine `rocket-rl-settle` `vehicle-system.cpp` fuzz-fix proposals on Nov27 16:17–16:55 with near-identical `why`; repeated `animation-smoothness-impl`, `rocket-rl-parity` proposals on Dec13–14). These represent **~32,955 s of expected build time that was never consumed**, but more importantly they are stale coordination inventory, not machine time lost.
- Failure pattern: proposals without approval rows likely came from humans/agents that did not run `--auto` or were created while another request existed; they were never reconciled. Ambiguity about whether work was pending caused duplicate re-requests (see rejected cohort).

### 3.2 Superseded (89)

- Outcome groups: **44 completed/failed-attempt superseded** (43 `completed_released` + 1 `failed_compile_superseded`), **31 stale/stuck** (`stale_no_update` 18, `stale_orphan_or_gate` 13), **14 other administrative**. No timing summaries.
- Lifecycle total **440,968.1 s (122.49 h)** is dominated by stale rows: the 31 stale/stuck rows alone total **358,096.4 s (99.47 h)**, median 1,753.4 s, p95 47,610.9 s, max **56,671.1 s (15.7 h)**. These are request records left open after sessions ended, dev-loop daemon exits/orphan attempts, or gate releases, not active builds the whole time. Examples: `build-request-8a7cf301874f` `console-all-windows` 56,671 s stale_no_update; `build-request-dd3c33ec8a9c` `hitfx-impact-disable` 53,950 s; `build-request-9e19617ff30b` owner session ended / no active build after 9.5 h; `build-request-f18f34613de2` orphan attempt after daemon exit with no terminal record.
- All 11 `needs_manual_review=true` rows are superseded residuals (stale building records, stale reservations, duplicate scope); none are failed rows. They should be adjudicated before claiming exhaustive taxonomy, though the manual-review flags do not change the 258 failed-class totals.
- Operational impact: 31 stale rows each can block a slot/trigger duplicate requests/wake noise until stale cleanup; they reflect bounded stale-reaping progress (the `stale_no_update` mechanism works) but lack automatic terminal reconciliation on session end/daemon crash. The single failed-compile superseded is a duplicate record not additional failure.

### 3.3 Rejected (53)

- **49 `duplicate_or_already_covered`**, 3 `self_test_cleanup`, 1 `ledger_not_refreshed`. No compile/link failures.
- Lifecycle total **58,820.4 s (16.34 h)** is administrative wait before rejection (median 428.9 s, max 11,264 s), not machine build time.
- Examples show the main cause: an agent proposed/built a request after a concurrent/active shared build already captured its changes or note (`Gen 852 already includes my two changed paths`, `generation 1078 already compiled`, `superseded by active shared build ... avoid duplicate build`), plus repeated `--auto` wait-evaluation side effects and dry-run preview policy side effects. One `ledger_not_refreshed` request explicitly says “re-request after packet_registry_codegen”.
- Impact: almost no compiled work wasted, but coordination churn and repeat user-visible proposal/approval steps. The auto-approval/single-build train improvements should reduce this; the 49 duplicates are strong evidence that agents cannot easily see what an in-flight shared snapshot already contains.

---

## 4. Repeated failures that existing infrastructure should have prevented

| Repeated problem | Count / share | Existing infrastructure that should prevent it | Current gap (source) |
|---|---:|---|---|
| Packet ledger codegen gate | **62 (24.0%)** + 1 ambiguous `codegen_other`; recurring across 47+ agents/issues, 4× same issue+paths | `devscripts/packet_registry_codegen.py` deterministic generator + existing validation cache; issues `73157c0343c2`, `9672ae310802`, `eb93e2a0f547`, `f8fdbb3f148f` | `game_build.py:2002-2042` runs hard `--check` and fails; generated files are treated as pre-existing inputs; generator not run from frozen snapshot; no stale path/stderr persisted |
| Compile / changed-source-preflight / link failures | **126 (48.8%)** (94 + 18 + 14); repeated files `luau-script-host.cpp` 20, `vehicle-system.cpp` 19, `multiplayer-tick.cpp` 11, `server-packet-chat.cpp` 11 | `docs/specs/dev-loop/build-preflight-and-admission.md` C0–C4 ladder; `devscripts/build_preflight.py` C0 freshness + cached C4 symbol index; `build_preflight.py --forbid`; `MIMITA_BUILD_GATES`; module verification | `build_preflight.py` is **not imported/called by the build worker/driver** (only mentioned in postmortem advice); no C3 `-fsyntax-only` gate; C4 symbol check not enforced; changed-source preflight compiles full TUs and can burn 132 TUs before failing |
| Shared-tree changes / manifest race / cross-agent contamination | **9 manifest + 4 preflight-unrequested + 5 old live-source + 17 codegen shared-tree likely**; 23/32 recent attempts carried extra changed paths | Immutable snapshot publication (`614d969bb`), preview overlays (`kind=preview`, `overlay_paths`), source ownership/manifest, build train CLI (`agent-train.py`), issue `141261659b8e`/`ac48a812c0f6` | Train sealed manifest is verified only at queue time, then normal whole-tree snapshot is built; preview overlay is implemented but almost unused (2 preview rows); changed-source preflight attributes another agent's error to requester; manifest still hashes live tree and fails after 3 retries |
| Failed build consumes notes / misattributes why | At least 1 documented Gen1314 incident + recurring notes in `531c4ea6bf3b` (Dec6, Dec8, Dec15) | Existing build-note lifecycle, attempt summaries, issue `531c4ea6bf3b`, issue `aa030847fd26` summary | `game_build.py:1442` consumes all pending notes at attempt start before snapshot/codegen/preflight; `_consume_build_notes` moves every pending note without checking changed_paths/revision/success |
| Post-build false failure / rollback of good candidate | 1 documented incident (`aa030847fd26`); 0/258 dataset rows because post-build state is outside `build_requests` | `post_build_verify.py` pure evaluator + tests; issue `aa030847fd26` | `has_live_mode60_pair`/`verify_hot_reload` trust stale state PID without liveness/fresh-journal check; any failure requests hotswap-failed/restore; no "skipped/stale-target" path |
| Pinned dependency dirty blocks unrelated build | **4** (1.6%) + dependency verification repeated cost | Pinned revision guard in `rocketsim_dependency.py`/`rocketgpu_dependency.py` (intentionally refuses unidentified library) | Identity is recomputed by full git status + full-tree hash every build before object scan; dirty error blocks whole DLL even for unrelated paths and empty detail in several rows; no identity stamp cache or owner routing |
| Disk gate / locked generation cleanup | **6** (2.3%): 1 old ReadOnly + 5 Dec16 (3 locked) | `build_cache.py` read-only-safe `remove_tree` + object-cache pruning (`issue-1198a47be544`); generation/log pruning | Locked/in-use generation DLLs (including protected baseline gen1334) stop cleanup; disk headroom only 2 GB; no lock-aware cleanup or retention policy protecting baseline explicitly |
| Snapshot missing headers | **2** (0.8%) | `fb3915f52` full_hardlink_fallback added after failures (Dec16 19:29Z) | Unit-tested 31/31 but **not exercised by a real missing-header build**; residual risk in fallback path |
| Proposed/rejected/superseded stale requests | 116 + 89 + 53 = **258 non-failed/no-op rows** | Stale reaper, duplicate prevention, single build train | 31 stale rows up to 15.7 h; 91 proposed rows with zero approval rows; 49 duplicates; duplicate generations 15 pairs |

---

## 5. Failures caused by unrelated agents' changes

### 5.1 Direct evidence

- **5/5 `source_changed_during_build` failures (2,068.7 s)** named files outside the request's paths:
  - `build-request-50605de41713` (spec-governance-npc-nav; requested `npc.cpp`, `server-gamemode.cpp`, `server-packet-chat.cpp`, ledger) failed on `src/entities/player-animation.cpp`.
  - `build-request-f4da06e1e08d` and `build-request-57eb9b779c1b` (infra-evidence) failed on `src/physics/physical-entity.cpp`.
  - `build-request-b3b169ac52d3` (client-perf) failed on `src/engine/whole-game-entry.cpp`.
  - `build-request-8a4399417b92` (npc-server-perf) failed on `src/audio/music-manager.cpp`.
  These were closed by `614d969bb` (Dec6): the worker now publishes the immutable snapshot and records `pending_after_generation` instead of failing when the live tree moves.
- **4/18 `changed_source_preflight` failures** were compilation failures in files the requester did not change: `844f63e15d5c` failed `src/vehicles/rocketsim-backend.cpp`; `3dc4875fcbb8` and `9b893d922c3c` failed `src/replay/replay-world.cpp`; `2fa6fac3d9f0` failed `src/creative/creative-video.cpp`. In all 4 the shared snapshot's change report included the other path as changed. This remains possible today.
- **9 `source_tree_changed_manifest` failures**: all happen while another peer edits the shared tree during manifest assembly; 7 are `issue-e5a086b0a441` and 2 `issue-76c1a6c2ff82`. Example `issue-ac48a812c0f6` records peer `existing-server-join` editing `pending-victim-damage.*` and `multiplayer-packets.cpp` while `rl-contact-plan` exhausted 3 retries; directory-stamp churn also fired without settled file mtimes. Remains possible today.
- **17/62 codegen failures** requested no path containing packet tokens (`PACKET_*` in `src/**.cpp`) or the generated ledger/header. Because the packet ledger is derived from the whole shared tree, a stale ledger produced by another agent's packet-referencing edit fails any requester. (Inference strongly supported by the global gate + recorded `issue-73157c0343c2` occurrence where another agent edited `server-gamemode.cpp` after regeneration; earlier historical path lists are not proof of every case.)
- **Shared snapshot contamination in recent timing summaries:** of 32 request-joined recent attempts, **23 had `changed_paths` beyond the request's declared paths** (72 extra changed paths total). 15 of those failed and 8 published. Examples: `build-request-93c...`/vehicle-match carried 8 unrelated creative paths; `build-request-6daf6ba5853c` (creative-video) carried `src/creative/creative-audio.cpp` etc.; later `vehicle-match-ui` builds carried `src/creative/creative-video.cpp` and `src/replay/replay-world.cpp` changes. The integration snapshot intentionally includes all pending shared-tree edits; users pay for other agents' broken/unfinished paths unless they use preview overlays or a sealed train.

### 5.2 Attribution limit

For historic `compile_failed` rows the dataset does not store the failing path or compiler diagnostics; therefore it cannot prove how many of those 94 failed on unrequested files. Given 23/32 recent attempts carried extra changed paths and 4/4 named preflight failures on unrequested files, this is likely a substantial additional share, but it is **not counted as proven** here.

---

## 6. Unnecessary compilation, dependency rebuilds, and build cache behavior

### 6.1 Retained timing evidence (recent subset only)

From the 43 attempt summaries in the dataset window (16 success, 27 failed; 11 unlinked):

| Stage / measure | 16 successful attempts | 27 failed attempts |
|---|---:|---:|
| Total attempt wall time | 8,143.5 s (median 412.6 s) | 6,176.3 s (median 45.9 s) |
| Worker total (14 failed have worker) | 7,823.1 s | 5,501.2 s |
| Compile seconds (`worker_metrics`) | 6,019.3 s (73.9% of success total); median 260.6 s | 5,233.8 s across 14 attempts; median 107.3 s |
| `changed_source_preflight` phase | 2,617.2 s across 16; 11 >30 s | 401.4 s |
| Link phase | 344.8 s; `link.input_verify` 320.0 s | 7.4 s |
| Publish | 41.3 s (incl. `rename_and_hash` 34.2 s) | — |
| Dependency subphases | **900.6 s (11.1%)**; 12/16 >10 s | **135.3 s**; 5/27 >10 s |
| Compiled TUs vs skipped | 167 compiled / 12,286 skipped | **328 compiled** / 7,725 skipped |
| `why_missing=true` summaries | 1/16 | 7/27 |

### 6.2 Findings

1. **Deterministic codegen overhead is tiny; the retry cost is huge.** The generator itself is ~0.15–0.68 s; the 62 failures cost 15,910 s lifecycle and force agent retries/queue cycles. Auto-generating from the frozen snapshot is the cheapest large win.
2. **Failed compiles burn full waves before surfacing errors.** Recent failed attempts compiled 328 TUs; `de6d35cdb60c` (C07 creative slice) compiled 132 TUs for 1,673.8 s then failed; `e1c3a7abb0cb` compiled 97 TUs for 1,429.2 s then failed; `27f0c5` compiled 33 TUs for 618.8 s; `072ff7` compiled 36 TUs for 752.5 s. These are largely header fan-out: `packet-header.h` (22 dependents), `ui-system.h` (20), `physical-entity.h` (5–15), plus huge headers reported in postmortems: `src/pch.h` 760, `structured-log.h` 384, `physics-types.h` 314, `map-mesh-types.h` 300, `movement-types.h` 293, `weapon-types.h` 289, `vip-appearance.h` 287, `avatar-rig.h` 283, `config.h` 280, `actor-body.h` 275, `debug-log.h` 272.
3. **Mega-TUs are serial taxes.** `src/creative/creative-video.cpp` alone took 192.906 s in the latest successful gen1352 build; state recovery records 147–193 s per compile; the build-performance spec records `map-editor-commands.cpp` 607 s and other top TUs 467–504 s. Successful attempts with one giant TU still take 235–548 s total (e.g. `creative-video.cpp` build 358.1 s total with compile 198.3 s, link 58.5 s, publish 16.6 s, changed preflight 193.3 s).
4. **Dependency verification runs on every build before the no-op/object cache check.** In `game_build_worker.py:2458-2648`, `dependency.rocketsim_static`, `dependency.rl_physics_isolated`, `dependency.rocketgpu_cpu`, `dependency.rl_rocketgpu_simulation` are resolved before `identity_and_cache`/`object_cache_scan`. `rocketgpu_dependency._source_identity` and `rocketsim_dependency._source_identity` run `git status --porcelain` and SHA-256 every source/header/license file in the pinned checkout on every attempt. Recent dependency subphases: `rl_rocketgpu_simulation` 428.7 s (425.9 s in two attempts that changed `rl_rocketgpu_simulation.cpp`), `rocketsim_static` 330.1 s (163.4 s in those same two; remaining ~166.7 s spread across 14 mostly unrelated builds), `rocketgpu_cpu` 127.8 s (~2–15 s on almost every build), `rl_physics_isolated` 14.1 s. Thus ~311 s (3.8% of success wall time) is recurring verification overhead plus 589 s of two dependency builds; 5 failed attempts spent 135.3 s on dependency checks before failing elsewhere.
5. **Build caching exists and works, but cache decisions are underexplained.** Object caches are keyed by flags identity (`game_build_worker.py:1299`), complete-marker fast path (`:1442`), PCH with exclusions (`:123-160`), ccache prepended when available (`:2689`), and content-addressed dependency archives. However `issue-1d8c82e7b1ee` documents missing normalized identity diff, pre-build cache inventory, per-reason invalidation totals, and external-dependency records; `Progress.record_cache_invalidations` persists only the last 32 rows, so summaries cannot reconstruct why 132 TUs rebuilt. Invalidations in summaries show 246 rows on failed attempts and 86 on successful attempts, dominated by `packet-header.h`, `ui-system.h`, `physical-entity.h`, and `server.h`; this is deterministic fan-out information the user/agent currently only gets after the fact.
6. **Dependency compile errors were transient integration cost, not a cache problem.** The 8 `dep_compile_failed` attempts (3,524 s lifecycle) failed on RocketSim/Bullet strict C++20 `M_PI`/constexpr errors and RocketGPU worker API drift; current sources use `-std=gnu++20` and updated namespaces, and no failures occur after Dec14. An independent dependency compile check / exact flag contract would catch these before the whole-DLL slot.

---

## 7. Snapshot consistency failures

| Class | Count | Root cause / behavior | Fixed / remaining |
|---|---:|---|---|
| `source_tree_changed_manifest` | 9 | `source_manifest.py:1040-1046` rebuilds the manifest when inventory/event-watcher paths change during hashing; after 2 retries raises `RuntimeError: source tree changed repeatedly while building the manifest`. Concurrent peer saves/directory-stamp churn trigger it; no settled file changes required. | **Remains possible today.** Last Dec8, but code path unchanged. Open issue `ac48a812c0f6`. |
| `source_changed_during_build` | 5 | Old worker failed at final coherence if live tree differed from snapshot; this prevented publishing a snapshot that intentionally excludes post-scan saves. | **Permanently corrected** by `614d969bb` (Dec6): worker publishes coherent snapshot and records `pending_after_generation` via `live_source_drift` (`game_build_worker.py:1174-1240, 3813-3830`); no recurrence after Dec6. |
| `manifest_validation_error` | 2 | `source manifest validation failed`; exact `errors[]` not in dataset. Occurrences Dec14 19:26 (`devscripts/rocketgpu_dependency.py,...` requested as one comma string) and Dec16 00:24 (replay capture paths). | Exact cause needs runtime reproduction; not proven fixed. |
| `snapshot_missing_headers` | 2 | Reused snapshot lacked `external/libjuice/include/juice/juice.h` and `external/luau/...` headers (recorded in summary `errors`). Occurred Dec16 18:02/03; `fb3915f52` (19:29Z) added full hardlink fallback when missing manifest headers are detected (`game_build.py:1940-1972`). | **Code added and unit-tested 31/31, not exercised by a real build post-commit.** Remains possible until runtime proof; fallback rebuilds own snapshot instead of failing. |
| `pinned_dep_dirty` | 4 | Pinned external checkout (`C:\mimita-reference\rocketgpu` or `rocketsim`) has modified tracked source; guard refuses build. Requests were unrelated game source paths. | **Remains possible today.** No identity cache, no owner attribution before slot; existing issue `87fbb3b881fc`/`9b0d1593fdd1` cover related symptoms. |
| `changed_source_preflight` | 18 | Not a snapshot consistency failure: these are compile errors in the changed-TU preflight. 4 failed on unrequested shared-tree paths (§5). | Compile preflight remains (and is desirable) but attribution/isolation gap remains. |

---

## 8. Incorrect post-build verification failures

- **Dataset frequency:** `0/258` failed rows are classified as post-build verification failures. The documented Gen1314 event (`issue-aa030847fd26`) happened after the build itself succeeded and lives in dev-loop `post_build_verification` state / reports, not in `build_requests.failure_class`. Treat the count as **1 documented incident, frequency unknown**, not zero risk.
- **Exact defect chain:**
  1. `dev-loop.py:3871-3878` starts verification with a snapshot of `.dev/state.json`; `post_build_verify.py:692-699` chooses hot-reload mode when `has_live_mode60_pair(state)` is true.
  2. `has_live_mode60_pair` (`post_build_verify.py:682-688`) only checks `launch_mode == "60"`, `server_alive`, and non-empty `_state_client_pids`; it does **not** check PID liveness or journal freshness. `verify_hot_reload` (`:407-414`) snapshots `initial_pids` from that stale state.
  3. On any failure, `verify_hot_reload` calls `_record_failure_swap` and sets `restore_requested=True` (`:474-478`), writes `.dev/hotswap-failed.json`, and `dev-loop.py:3927-3938` queues a `build-or-launch` restore. A dead old client PID 29652 (logged `game.client.close-request/logger.stopped` 32 minutes earlier) therefore marked good gen1314 failed and restored ready to gen1312.
  4. Existing tests (`test_dev_loop_reliability.py:568-841`) always pass `alive_fn=lambda pid: True` for the happy path and use synthetic dead-PID cases only after initial PIDs are assumed live; there is no test where the initial state already contains a dead PID before mode selection or where verification should be skipped/fallback.
- **Related note-consumption defect:** `game_build.py:1442` calls `_consume_build_notes(root, attempt_id)` at the very start of `_run_game_build`, before manifest/snapshot validation, codegen, disk checks, dependency checks, or compilation. `_consume_build_notes` (`:1264-1298`) moves **every** pending note into `consumed/<attempt_id>` regardless of whether the attempt later fails pre-worker or whether changed paths match the note. Evidence: issue `aa030847fd26` (Gen1314 preflight failures consumed all pending C03/C04/C05/Agent1/vehicle notes; notes had to be restored by hand) and issue `531c4ea6bf3b` (Dec6/Dec8/Dec15 peer co-consumption: notes compiled into wrong generation, later generation `why_missing=true` / `notes=[]`). Current code still has this behavior.

---

## 9. Queue, approval, and worker reliability

### 9.1 Build request/approval evidence

- **116 proposed never-started** and **89 superseded** (31 stale/orphan, max 15.7 h idle) and **53 rejected** (49 duplicates) — see §3.
- **Approval latency:** 719 rows have `approval_latency_s`; median 0.4 s, p90 134.6 s, p95 434.4 s, max 26,667.5 s; 100 requests waited >60 s. Total approval latency sum 79,602.8 s (22.1 h) across joined rows (includes old peer asks and stale rows).
- **Approval policy:** before `b8e6581d7` (Dec16 00:04Z), 233 requests had `approval_requested_reason=peer_active` and 251 had ask rows; after the fix, 85 requests had **0 peer_active** and only 8 path_lease asks (71 auto rows). This is a verified policy correction; the issue `0c3aff0eadfb` remains `new` on the board (stale state).
- **Duplicate generations:** 15 generation numbers published by 2 requests each (30 rows); `published_duplicate_generation=true`. Indicates concurrent requests for same snapshot/revision still occasionally created duplicate requests; build train/dedupe should prevent.
- **Build request stale records:** 24 early terminal rows lack finished events; `build_attempt_id` empty on all rows; 2 `wait_for_other_build` rows; 4 `worker_internal_bug` rows; 292 non-terminal task rows in brain.db (recovery snapshot).
- **Wait-over-budget noise:** 619 auto-generated wait-over-budget issues dominate issue counts (468 in_review, 150 new, 1 assigned); each can trigger a `build-wait-reviewer` wake, contributing to the wake queue flood in §9.2.

### 9.2 Wake queue evidence (`.dev/agent-wake`, snapshot at analysis)

- Requests: **747 total** — `failed` 300, `cancelled` 226, `delivered` 163, `queued` 58. Only **163/747 (21.8%) delivered**.
- Conditions: **741 manual**, 2 `build-published` (both failed), 2 `build-failed` (both failed), 2 `timeout` (delivered). No issue-discussion/build-event automatic continuation is operating.
- Top agents: `issue-review-sweeper` 264 (223 cancelled), `build-wait-reviewer` 247 (99 failed, 93 delivered, 55 queued), then individual agents. 223 of 226 cancelled are sweeper requests; 55 queued are `build-wait-reviewer` deferred since Dec15 with `wait_reason=build_in_progress:batch_build_pending`.
- Failure modes: 300 failed, all `adapter process exited` (168 reconciled by scheduler, 132 direct), zero `session_id`; logs contain 1,064 error-bearing files, 517 exited, 128 quota, 86 rate-limit, 34 no-space. Wake events: **37,698** total including **14,211 `wake.daemon.error`** (WinError 32/5/13 on `.dev/agent-wake/requests/<id>.json.tmp` or `No space left on device`), 13,581 `wake.deferred`, 2,242 claimed, 2,219 launched, 1,066 failed, 1,020 retry, 496 cancelled. **17 distinct daemon PIDs** appear in error events, showing duplicate/repeated daemon starts.
- Exact root causes in source:
  1. `agent-wake.py:78-84` `write_json` uses fixed `path.with_suffix(".tmp")`; daemon, CLI `add`, reconcile, and status writers race on the same temp filename. `run_once` and `_record_deferral` (`:212-226`, `:991-1093`) rewrite request JSON even for deferred/unchanged rows, amplifying collisions.
  2. `build_state()` (`:131-151`) treats `state.get("batch_pending")` as active build unconditionally. Current `.dev/state.json` has `batch_pending: true` while `game_build.status = published`, `active_batch = null`, `build_status = published_stale`; therefore admission (`:166-209`, `overridable=False` for build reasons) defers every queued wake permanently with `build_in_progress:batch_build_pending`.
  3. `ensure_daemon` (`:734-788`) relies on pid file/creation lock with stale-lock timeout but can spawn/retry multiple processes; no single-instance OS lock; daemon loop writes events/requests and hits file contention/disk-full repeatedly.
  4. No wake-side cleanup/backoff/quota for repeated errors; `wake.deferred` emits at most per reason/window but daemon still loops every 5 s over all 747 request files (`load_requests` reads all), causing continuous I/O on a full disk.
- This is a **top reliability blocker for automatic AI-to-AI continuation** even though the underlying durable wake queue and OpenCode adapter are real and usable once fixed.

---

## 10. Already permanently corrected vs remains possible today

### 10.1 Permanently corrected / verified in current source (with evidence)

| Problem | Correction | Evidence / residual caveat |
|---|---|---|
| `source_changed_during_build` (5 failures, 2,069 s) | `614d969bb` (2026-12-06 19:08Z) publishes immutable snapshot and records live drift as `pending_after_generation`; current `live_source_drift` at `game_build_worker.py:1174-1240`, publish use at `:3813-3830` | All 5 failures were Dec6 before commit; zero after. Current code still has old `verify_coherent(SOURCE_ROOT)` for snapshot but logs `live_source_drift(ROOT)` as non-fatal. |
| Approval stalls on unrelated active peers (`peer_active`) | `b8e6581d7` (2026-12-16 00:04Z) auto-approves non-conflicting snapshots | Dataset: 233 `peer_active` requests before vs 0 among 85 after; issue `0c3aff0eadfb` board state stale `new`. |
| Host resources below one compile job (9 failures) | `memory_aware_jobs` (`game_build_worker.py:508-590`) always returns ≥1 job via `memory_aware_compile_job_capacity` (`build_resource_sampler.py:207-220`), CPU/RAM advisory, critical only lowers priority | No occurrences after Nov29; old failure branch `jobs<=0` at `game_build_worker.py:2340-2354` remains unreachable via normal capacity but could trigger if function changed. |
| 1,080 s whole-attempt timeout (18 failures, 19,440 s) | `game_build.py` `attempt_timeout` default raised to 3,600 s (`MIMITA_GAME_ATTEMPT_TIMEOUT`, max 3,600) via commit after Dec10 comment referencing `issue-f671d8d149fd` | No occurrences after Dec10; per-attempt 3,600 s or codegen 300 s timeout still possible. |
| Dependency git checks spawning visible Windows Terminal windows | `ff7bbe0f3` (Dec16 15:17Z) added hidden subprocess kwargs in `rocketsim_dependency.py`/`rocketgpu_dependency.py` (current `_hidden_subprocess_kwargs` at `:45-59`, `:45-58`) | UX/focus defect, not a failed-build class in dataset; issue `87fbb3b881fc` still board `new`. |
| ReadOnly/obsolete object-cache prune | `devscripts/build_cache.py` `remove_tree` clears ReadOnly with retry; `prune_object_caches` protects published flags identities and `.bak-*` quarantines; wired in `game_build.py:1688-1700`; `issue-1198a47be544` unit-tested 29 tests | Unit-proven; Dec16 recurrence is **not** ReadOnly but locked generation DLL (`Normal`, WinError 5/145) and genuine low space; not fully eliminated. |
| Snapshot missing manifest headers (2 failures) | `fb3915f52` (Dec16 19:29Z) adds full hardlink fallback when missing headers detected (`game_build.py:1940-1972`), tests 31/31 | Added after both failures (18:02/03Z); **not yet proven by a real post-commit attempt**; residual risk remains. |
| Dependency compile errors (8 failures) | Current `rocketsim_dependency.py` uses `-std=gnu++20`; `rl_physics_target.py`/`rocketgpu_fullstate_worker.cpp` updated namespaces/fields; many successful gen1346-1352 builds link them | No `dep_compile_failed` after Dec14; not backed by a dedicated regression test; dependency dirty guard still active. |
| Worker one-off internal bugs (4) | Current worker defines `stop_event` before closures (`:2305`) and `rl_physics_target.py` returns dicts, not `CompletedProcess`; missing-file failure likely stale requested path | No recurrence after Dec16 00:44; exact fixes/tests not explicitly recorded in dataset. |

### 10.2 Problems that remain possible today

| Problem | Why it can still happen | Source evidence |
|---|---|---|
| Packet codegen gate failure | Hard `--check` still fails; last occurrence Dec16 16:20; no auto-regeneration from snapshot | `game_build.py:2002-2042`; 62 failures |
| Shared-tree contamination | Whole-tree integration snapshot includes all unsealed edits; preview overlay rarely used; train seal not enforced at snapshot; `changed_source_preflight` compiles all changed TUs | `game_build.py:1842-1974`, `:2148`; `agent-train.py`; 23/32 recent attempts with extra paths |
| Manifest tree-change failure | Live-tree manifest retries 3× then raises; peer edits can still race | `source_manifest.py:1040-1046`; last Dec8 |
| Post-build false failure / rollback | Stale PID selection still trusts state; any failure records hotswap-failed + restore | `post_build_verify.py:414,474-478,682-699`; `dev-loop.py:3927-3938` |
| Build-note consumption/misattribution | Consumes all pending notes at attempt start, before validation and without path matching | `game_build.py:1264-1298,1442` |
| Pinned dependency dirty blocks unrelated builds | Guard still fails whole DLL; detail often empty; no identity cache/owner routing | `rocketsim_dependency.py:59-80`, `rocketgpu_dependency.py:61-95`, `game_build_worker.py:2458-2648` |
| Compile/link failures and mega-TU/header fan-out | No C3 syntax gate wired; `build_preflight.py` unused; headers fan out 20–760 TUs; `creative-video.cpp` 193 s callback; 48.8% of failures compile/preflight/link | `build_preflight.py`; `game_build_worker.py:3369-3410`; timing summaries |
| Disk-low locked cleanup | Locked generation DLLs fail remove; baseline preserved 1334 also blocked; headroom only 2 GB | `game_build.py:1684-1701`, `build_cache.py`; 3 Dec16 cases |
| Snapshot fallback untested in real build | Only unit tests; no post-commit attempt exercised | `game_build.py:1940-1972`; state recovery §14 |
| Wake queue races/daemon errors/stale `batch_pending`/wake flood | Fixed temp path race, stale `batch_pending=true`, 58 stuck wakes, 14,211 errors, manual-only conditions | `agent-wake.py:78-84,131-151,212-226,734-788,991-1093` |
| Automatic AI-to-AI continuation absent | 741/747 manual wakes; no event-conditioned issue/build/reply triggers; no structured checkpoint | `agent-wake.py:408-441`; `agent_coord.py:activity_set` |
| Superseded/stale/duplicate proposals | No automatic terminal reconciliation on owner session end/daemon crash; 116 proposed + 31 stuck + 49 duplicate rejects | dataset §3; issue counts |

---

## 11. Ranked improvements by expected reduction in total feature-delivery time

Ranking weighs failure frequency, recorded time, retry/queue amplification, and implementation leverage. Lifecycle sums are upper bounds; expected savings are directional until measured.

| Rank | Improvement | Direct evidence | Expected effect on feature-delivery time | Effort / risk |
|---:|---|---|---|---|
| 1 | **Auto-regenerate deterministic codegen outputs from the frozen attempt snapshot; never fail a build on stale derived ledger/header** (extend existing `packet_registry_codegen.py`; update `game_build.py`; persist stderr/stale path) | 62/258 failures (24.0%), 15,910 s lifecycle, repeated across 47+ agents; generator ~0.15–0.68 s; 17/62 no packet paths | Removes ~1/4 of all published-build failures and the entire retry/queue chain; likely the single largest direct reduction (up to ~4.4 h recorded failed lifecycle plus agent turn cost) | Small/medium; must preserve identity/determinism and source snapshot semantics |
| 2 | **Isolate shared integration from per-agent failure: snapshot-first manifest, owner-attributed preflight, sealed train snapshot + preview overlay default** (existing train/overlay + issue `141261659b8e`/`ac48a812c0f6`; fix `source_manifest.py`; attribute unrequested failures) | 23/32 recent attempts carried other agents' changed paths; 9 manifest failures; 4/18 preflight failures on unrequested files; 17/62 codegen drift; 5 source-change failures (old) | Eliminates a large fraction of retry/rework and cross-agent blocking, prevents manifest failures, and makes integration asynchronous so editing continues during builds | Medium/high; touches snapshot/train path, requires careful identity/revision tests |
| 3 | **Fix post-build verification stale-PID false failure and build-note consumption/attribution** (existing `aa030847fd26`/`531c4ea6bf3b`) | 1 documented false rollback/failure + note loss; repeated note misattribution Dec6–15; code unchanged | Prevents good-generation rollback, eliminates manual note restoration/retries, and fixes why/notes attribution for every failed attempt | Small/medium; pure fixture tests; low gameplay risk |
| 4 | **Fix wake queue reliability and automatic AI-to-AI continuation** (wake write races/single daemon/stale `batch_pending` + structured checkpoints + coordination-event wake triggers) | 747 wake requests, 163 delivered, 300 failed, 226 cancelled, 58 stuck; 14,211 daemon errors; 741 manual wakes; 116 proposed/31 stale; owner relay still required | Removes manual relay and idle gaps, drains blocked review/continuation work, cuts stale proposals/approvals; required for continuous multi-agent throughput | Medium; reliability tests + event cursor/dedupe; no gameplay risk |
| 5 | **Cache/isolate pinned dependency identity verification and dirty attribution** | 4 pinned-dep failures; dependency subphases 900.6 s / 11.1% of 16 success builds; 12/16 >10 s; 5 failed attempts 135 s; dep compile 8 (fixed) | Removes repeated full-tree hashing/git checks (~tens of seconds/build), eliminates unrelated dirty-checkout blocking and keeps dependency failures out of whole-DLL slot | Medium; cache key/dirty semantics; must keep pin safety |
| 6 | **Wire C0–C4 preflight (C3 syntax-only) and split mega-TUs/top fan-out headers with module verification** | Compile+preflight+link = 126/258 failures (48.8%); compile = 73.9% of recent success time; 328 TUs wasted in 27 failed attempts; giant TUs 193–607 s; headers 20–760 dependents; `build_preflight.py` unused | Directly attacks the largest recurring cost class after codegen and prevents late failures; improves warm single-leaf and header changes; supports sub-second independent verification | High; staged, measured; start with C3/C4 wiring and creative-video/map-editor TU splits |
| 7 | **Complete build-cache explainability/telemetry (identity diff, inventory, per-reason invalidation totals, external dependency records, retain summaries > recent window)** | 867/899 rows lack timing; 11/43 summaries unlinked; `issue-1d8c82e7b1ee`; only last 32 invalidations persisted; cache misses like 132-TU rebuild opaque | Doesn't directly make builds faster but makes remaining wins measurable and prevents repeated mystery rebuilds/regressions | Low/medium; mostly Python summarization + retention |

---

## 12. Investigation of requested levers

### 12.1 Sub-second independent verification

- **Already present:** `devscripts/module_verify.py` compiles declared dependency-closed targets from a **frozen byte snapshot** with cache keyed by file hashes + compiler + flags; `config/module-targets.json` has 9 targets (whiskers actions/observation/policy, model runtime/service, command-queue reader, creative C04/C08); `devscripts/creative-verify.py` runs offline C14 checks; `devscripts/build_preflight.py` implements C0 object freshness + cached C4 symbol index; `docs/specs/dev-loop/build-preflight-and-admission.md` defines C0–C5, check records, and build-check binding.
- **Gaps:** `build_preflight.py` is not invoked by `game_build_worker.py`/`game_build.py` (only referenced in `build_postmortem.py` advice); there is no C3 `-fsyntax-only` command; C1 fan-out budget is not enforced; no `check_id`/check record binding to build; `module_verify.py` covers only 9 small targets and is not wired into build requests; `MIMITA_BUILD_GATES` defaults to `warn`, so admission checks do not fail.
- **Concrete path:** keep no compilation outside root dev-loop; add a `check` request/record owned by dev-loop using existing `build_preflight.py` plus a C3 `-fsyntax-only` mode with memory-aware jobs and cached flags/source identity; bind `agent-build`/`train-build` to a passed `check_id` matching snapshot revision; add module targets for new extracted subsystems (creative-video, physics target, etc.); enforce only for early-failure classes after warm cache is measured. Warm no-op already has a fast marker path; target is <1 s request-to-ready for no-op as specified in `build-performance-budget.md`, and sub-second independent checks for 1–3 file unit changes.

### 12.2 Incremental compilation

- **Already present:** content-addressed object cache keyed by compiler/flags identity (`game_build_worker.py:1299`), complete-marker fast path (`:1442`), dependency `.d` scanning and cached dependency tokens (`remember_dependency_tokens`/`cached_dependency_tokens`), PCH with per-source exclusions (`:123-160`), `ccache` prefix (`:2689`), source-only changed preflight (`:3369-3410`), object-cache invalidation/pruning (`build_cache.py`), changed-header priority and fast diagnostic cancellation. This is real infrastructure; do not replace it.
- **Limits:** compile accounted for 6,019 s of 8,143 s successful recent time; 2,617 s changed-source preflight alone; failed recent attempts compiled 328 TUs/5,233.8 s before failing; headers fan out up to 760; one mega-TU `creative-video.cpp` costs 193 s. `Priority`/fast abort helps only in wave after header fan-out is queued. Object-cache explainability is incomplete.
- **Concrete path:** (a) wire C3 syntax-only before full compile and fail fast before compiling broad header waves; (b) split mega-TUs (`creative-video.cpp`, replay-world, map-editor-commands, server-gamemode, luau-script-host, vehicle-system) into focused TUs with stable headers; (c) split top fan-out headers per `hot-modules-and-header-boundaries.md` budgets (top headers over 250–384 dependents); (d) move dependency checks after no-op fast path / cache identity; (e) keep ccache only where measured win (spec says measure and record hits/misses—current summaries do not show ccache statistics).

### 12.3 Dependency isolation

- **Already present:** pinned external checkouts (`C:\mimita-reference\rocketsim` at `c2baacb8...`, `rocketgpu` at `506bb8ab...`) are validated by revision/dirty checks and compiled into content-addressed caches (`build/dependencies/...`, `build/rl-physics/...`) with archive SHA-256 metadata; `rl_physics_target.py` builds isolated core/worker targets; `_hidden_subprocess_kwargs` hides consoles.
- **Gaps:** identity validation hashes every source/header/license and runs `git status` on every attempt before no-op/object-cache; dirty error blocks whole game build with unhelpful/empty detail and no owner; dependency build errors occurred 8 times; caches are still checked sequentially in worker before compile; no external dependency typed postmortem record.
- **Concrete path:** memoize source identity via a small durable stamp keyed on git HEAD + index/worktree stat/git status cache (invalidate safely on `.git`/mtime changes; verify archive hash); move identity check to preflight/fast path and report exact dirty paths + owner before build slot; keep pinned checkout immutable (or fail with actionable path list) and record cache hit/miss/build seconds in postmortem; never weaken pin checks.

### 12.4 Stable interfaces

- **Already present:** `docs/specs/dev-loop/hot-modules-and-header-boundaries.md` defines hot module map (`core/gameplay/present/editor/net/content`), stable C ABI, header one-concept rule, fan-out budgets, include lint, and required splits; `module_verify.py` uses immutable module targets; `dependency_graph.py` produces compiler-derived dependency/fan-out reports and hot-cold edge audit; existing module host (`map-editor` module) is the mechanism to expand, not a new loader.
- **Gaps:** header fan-out remains huge (top headers 760/384/314/300/293/289/287/283/280/275/272; decoys in postmortems), module map migration has not removed top hotspots, include lint/budgets report-only/not enforced, mega-TUs remain single serial units, `module_verify` targets only 9.
- **Concrete path:** measure exact dependent count per changed header in preflight (C1 already spec'd) and reject new over-budget edges after baseline; split top three headers with before/after fan-out; extract `content`/`editor` modules first; split `creative-video.cpp` etc into focused TUs with headers; add each extracted target to existing `config/module-targets.json` and `module_verify.py` for independent verification; keep one shared module framework.

### 12.5 Build caching

- **Already present:** object cache + marker + PCH + ccache + content-addressed dependency caches + module target cache + snapshot reuse/overlay; `build_cache.py` retention.
- **Gaps:** `issue-1d8c82e7b1ee` documents missing normalized identity inputs/diff, prebuild cache inventory, typed invalidation reason totals, external dependency record; only recent 32 invalidations persisted; `why_missing` 7/27 failed summaries; 867/899 rows lack timing; snapshot overlay code exists but preview kind only 2 rows; ccache stats absent from summaries; no per-path historical estimate for C5.
- **Concrete path:** extend existing `Progress`/postmortem schema to persist normalized current/previous identity + diff, cache inventory before compile, per-reason invalidation counts with up to 10 example paths, external dependency records, ccache hit/miss/time; write attempt summaries for every build with request IDs and retain/roll up history; feed estimates from this cache to C5; add tests in `test_game_build_snapshot.py`/new `test_build_cache_identity.py`.

### 12.6 Asynchronous integration

- **Already present:** mode 3 pending batch (`build/batch` state), `agent-train.py` CLI (open/join/ready/resolve/seal/status, conflict records, sealed manifest SHA-256), `dev-loop.py:3181-3220 queue_train_build` verifies sealed path hashes and queues build, `game_build.py` overlay/junction snapshot support, `agent-build-queue.md` R-BUILD-TRAIN-01, preview overlay request schema `kind=preview`, `overlay_paths`.
- **Gaps:** `queue_train_build` only checks hashes at queue time; the actual build still takes a normal full-tree snapshot and can include post-seal/unsealed changes or drop a joined edit's expectation; preview overlay is implemented but almost unused; `batch_pending` stale state blocks wakes; no event trigger to wake participants when train publishes/fails; no automatic train open/join for agents; `issue-141261659b8e` in_review.
- **Concrete path:** make train seal produce a frozen snapshot manifest and have `dev-loop.py`/`game_build.py` build exactly that manifest using existing overlay machinery (base snapshot + sealed paths; reject mismatch with `train.snapshot.mismatch`; include all joined edits or fail); use preview overlays for per-agent verification while integration train builds so editors continue; auto-enqueue/publish notifications to joined agents via fixed wake event continuation; clear stale batch state from authoritative request records; test two agents editing during build, one sealed train = one build, no omitted edit, one failure postmortem to all participants.

---

## 13. Automatic AI-to-AI continuation using existing DB, wake records, and machine-readable state

### 13.1 What already exists (reuse, do not duplicate)

- **Coordination DB** `.dev/agent-coord/brain.db`: issues, issue_tasks, messages, activity, leases, build_requests, approvals, events, user_context, work_sessions/phases. `agent_coord.py` has `issue brief`/`observe`/`next`/`wake-check`, `issue suggest`/`review`/`discussion`, `build request/approve/wait`, `proof`, `work` sessions, and event stream.
- **Wake adapter** `devscripts/agent-wake.py` + `.dev/agent-wake/requests/*.json` + `events.jsonl`: durable requests, OpenCode/Codex/generic adapters, desktop session visibility/follow, admission policy (`config/dev-loop/agent-wake-policy.json`), pause/resume kill switch, condition kinds `build-published`, `build-failed`, `journal-event`, `timeout`, `manual`, dedupe by `(agent, issue, condition kind)`, daemon maintenance/archive.
- **Machine-readable development state** `docs/handoffs/current-development-state.json` (schema `mimita.development_recovery.v1`) and `current-development-state.md`: projects, next_tasks with acceptance/commands/events, agents, evidence, missing information, continuation prompts; `docs/specs/dev-loop/agent-context-handoff.md`, `agent-context-contract.md`, `agent-coordination.md`, `event-driven-coordination.md` define cold handoff, proof, event-no-timer rules.
- **Demonstrated gap:** handoffs are mostly manual near context limits; activity rows are stale (827 rows: 766 inactive; latest active-looking rows stale); 741/747 wakes are manual; only 2 `build-published` and 2 `build-failed` wakes exist (both failed delivery); `condition_met` only polls global `ready.json`/`last-attempt.json`/journal offset; there is no issue-discussion/reply/mention/build-finish auto-wake; `wake_check`/`next` returns state but does not start a turn; wake prompts are long generic instructions with no structured checkpoint/current-state bundle; owner manually relays information.

### 13.2 Minimal extension design (all on existing tables/files/commands)

1. **Structured checkpoint on existing activity record (not a new tracker):**
   - Add columns to existing `activity` table via existing `_schema` migration pattern (`agent_coord.py` `_ensure_*_columns`): `checkpoint_schema`, `objective`, `stage`, `decisions_json`, `completed_json`, `evidence_json`, `remaining_json`, `blockers_json`, `next_action`, `snapshot_revision`, `current_generation`, `current_run_id`, `checkpoint_updated_utc` (reuse existing `issue_id`, `task_id`, `paths`, `build_id`, `game_generation`, `run_id`, `wait_reason`, `blocker`, `next_step`).
   - Add `agent-coord checkpoint set --agent ... --issue ... [fields]` / `checkpoint show --agent` / extend `activity_set` to accept checkpoint object; write one `coord.activity.set` event with fields; `wake_check`, `observe`, `issue brief --cold`, and `sync` include the latest checkpoint for the agent/issue; checkpoint missing/stale is flagged (`stale_after_seconds`/heartbeat liveness) rather than trusted.
   - Require/emit checkpoint refresh at activation/begin, phase transitions (`work phase`), build/run result boundaries (dev-loop emits `coord.checkpoint.required` or auto-writes build/run evidence into checkpoint from request IDs/issue ID), and end. Do not rely on 70% context heuristic alone.
2. **Event-triggered wake conditions from existing coordination events:**
   - Add wake condition kind `coord-event` with cursor (`after_event_id`/`event_seq`), filters (`issue`, `event_types`, optional `agent_mentions`), read from existing `brain.db events` table (or `.dev/agent-coord/events.jsonl`) via read-only query; store cursor in request so each event fires once; keep existing dedupe key `(agent, issue, condition kind/event)` and max attempts.
   - In existing event writers (`AgentCoord.event`, `issue_discussion`/`suggest`, `message send/ask/reply`, `build_request_finished`, `issue_assign`, lease release, `issue_close`/blocker changes), queue/enable wake subscriptions:
     - `coord.build.finished` (published/failed) → requester, issue owner, and train participants; include build request/generation/attempt/postmortem/error and wait condition cleared.
     - `issue.discussion.added` / review / mention / `ask`/`reply` from another agent → issue owner and mentioned agents (excluding author), bounded one wake per issue/agent/event kind.
     - `coord.issue.assigned` / `task` unblocked / lease released / review requested → new owner; `agent.end` handoff with `next_agent`/issue → next agent.
   - Respect existing wake admission build-first (while build active no wake), pause/halt, quotas, fallback adapters; emit `wake.queued`/`wake.deferred`/`wake.delivered`; fix stale `batch_pending` and wake write races so this path actually drains.
3. **Auto-continuation command/prompt from checkpoint + machine state:**
   - `agent-coord resume --agent <name> [--issue <id>]` (or existing `wake-check` extension) returns/queues one wake whose prompt is generated from: latest checkpoint, `issue brief <id> --cold`, build/runtime state (`build/game/current.json`/`ready.json`/last attempt), relevant task from `docs/handoffs/current-development-state.json` (or a small `--state` path), and only the short next action. Keep exact generic safety instructions but remove need for owner to paste context.
   - `agent-coord end --agent <name> --issue <id> --next-agent <name|auto> --checkpoint ...` closes activity, writes checkpoint, queues one continuation wake with dedupe, records event; default `--next-agent auto` resolves issue owner/unassigned next work from existing `next` logic.
   - OpenCode wake prompt calls `agent-coord checkpoint show --agent ...` / `issue brief --cold` and validates checkpoint freshness; stale/missing checkpoint yields a bounded investigation wake, not fabricated history.
4. **Queue/flood safety:** after wake reliability fix, cap auto `build-wait-reviewer` wakes per root cause/issue group; dedupe repeated `stale_no_update`/wait-over-budget issues; cancel/mark stale wake requests when issue closes; maintenance archives terminal requests; retention/rotation for wake events/logs to prevent disk-full recurrence. Reuse existing pause switch/halt.
5. **Pilot proof:** one active task; hide old OpenCode session state; fresh agent starts from checkpoint + issue brief + `AGENTS.md` + `ROUTER.md` + machine-readable state, executes next action and hands off without owner message relay; measure zero manual wake additions for handoff, event→wake queue <1 s when idle, wake→delivery within quota, zero duplicate wakes, zero stale-state blocks. Then enforce checkpoint at phase/build/session boundaries.

### 13.3 Acceptance / regression tests for continuation

- Temp coord DB + temp wake root + fake event/clock tests: build finished publishes event → exactly one wake queued for requester/owner with prompt containing objective/next action/evidence/generation; duplicate event/replay creates none; failure includes error/postmortem; build-active admission defers then launches when build clears; pause/halt blocks queueing.
- Issue discussion/reply/mention: owner/mentioned get one wake each, author excluded, unrelated agents excluded; reply-to resolves correctly; closing issue cancels pending owner wake.
- Handoff: `checkpoint set` + `end --next-agent` → next agent wake; `checkpoint show` returns latest fields and stale flag; `resume` from empty session passes cold-start checklist without user messages.
- Wake reliability: concurrent request writers/daemon stress test no `.tmp` WinError, one daemon under concurrent ensure, stale `batch_pending` ignored/cleared using authoritative state, 58 existing queued wakes drain after fix (or are cancelled with reason).
- Tests in `devscripts/quality/test_agent_wake.py`, `test_agent_coord.py`, new `test_agent_continuation.py`; reuse existing adapters and temp-root fixtures. No new tracker files created.

---

## 14. Implementation-ready issues created/extended

Created new issues through the existing coordination system (full machine fields + implementation plan appended to each issue doc):

1. **`issue-07fe45ff3966`** (`docs/issues/build-friction/20261217-fix-agent-wake-queue-file-races-duplicate-daemon-issue-07fe45ff3966.md`) — wake queue reliability: unique atomic temp files/retry, single daemon lock, stale `batch_pending` admission, write/event hygiene, reviewer wake flood cap.
2. **`issue-beef33759bf5`** (`docs/issues/build-friction/20261217-enable-automatic-ai-to-ai-continuation-from-stru-issue-beef33759bf5.md`) — automatic AI-to-AI continuation: structured checkpoints on existing activity, coordination-event wake conditions, resume/end handoff automation from existing DB/wake queue/machine state.
3. **`issue-b88473a89112`** (`docs/issues/build-friction/20261217-cache-pinned-dependency-identity-checks-and-attr-issue-b88473a89112.md`) — cache/isolate pinned dependency identity verification, fast owner-attributed dirty-checkout preflight, external dependency postmortem records.
4. **`issue-0eea4bf78c2b`** (`docs/issues/build-friction/20261217-snapshot-first-manifest-capture-and-owner-attrib-issue-0eea4bf78c2b.md`) — snapshot-first manifest capture under concurrent edits, sealed train snapshot enforcement with existing overlay machinery, preview-overlay isolation, owner-attributed preflight failures.
5. **`issue-be69eaf53717`** (`docs/issues/build-friction/20261217-wire-c0-c4-preflight-c3-syntax-only-into-the-bui-issue-be69eaf53717.md`) — wire existing C0–C4 preflight / C3 syntax-only into the build gate and split mega-TUs/top fan-out headers with independent cached module targets.

Extended existing issues with exact source references, measurable acceptance criteria, and regression tests (avoiding duplicate issue creation):

- `issue-73157c0343c2`, `issue-9672ae310802` (and recurrences `issue-eb93e2a0f547`, `issue-f8fdbb3f148f`) — codegen auto-regeneration from frozen snapshot; persist generator diagnostics.
- `issue-aa030847fd26` and `issue-531c4ea6bf3b` — post-build stale-PID verification selection/rollback and build-note consumption matching/deferred consumption.
- `issue-8358938e06c8` (and `issue-1bdac0adb9cf`) — wire existing C0–C4 preflight/C3 syntax-only and enforce before build slot.
- `issue-141261659b8e` — enforce sealed train manifest at build snapshot time; use existing preview overlay isolation; async integration.
- `issue-ac48a812c0f6` — snapshot-first manifest/resilient retry for concurrent edits.
- `issue-1d8c82e7b1ee` — cache identity diff/inventory/per-reason totals/external dependency records; retain timing summaries.
- `issue-196c3045b4cb` — measured header fan-out and mega-TU split order from this dataset.
- `issue-2af0dca8021c`, `issue-f6c167ef94b9`, `issue-a07a25102c92` — wake admission/continuation/event-driven coordination extensions.

All new/extended issues reference this report. The five new issues are `new`/high (ready for implementation) and link dependencies to their related existing issues; no new tracker/build system was created.

---

## Appendix A — Reproducible queries used

- Status/counts/class totals: read `docs/handoffs/build-request-failure-forensics.jsonl`; group by `status`, `failure_class`, `outcome_group`; use `lifecycle_duration_s` only as upper-bound lifecycle; sum `timing_*` only where `has_timing_summary=true`.
- Unrelated-change checks: compare `wait_reason` failing path to normalized requested `paths` (split comma-only path strings); compare recent summary `postmortem.changed_paths` to request paths; inspect `.dev/packet-reference-cache.json` `tokens` for packet-reference classification.
- Timing aggregates: `.dev/build-timings/game-dll-*.json` excluding `.resource.json`; window `completed_utc <= 2026-12-16T19:09:00Z` gives 43 attempts; sum `phase_durations_ms`, `subphase_durations_ms`, `worker_metrics`, `postmortem.cache`.
- Wake/coordination: count `.dev/agent-wake/requests/*.json` by status/condition/agent; count `.dev/agent-wake/events.jsonl` by event/pid/error; inspect `.dev/state.json` build keys and `brain.db` tables.
- Existing issue/spec references checked read-only: `docs/specs/dev-loop/{build-preflight-and-admission,build-performance-budget,hot-modules-and-header-boundaries,agent-build-queue,agent-wake,agent-coordination,event-driven-coordination,agent-context-handoff,agent-context-contract,change-to-evidence-latency,build-time-observability,build-why-and-postmortem}.md`; source files cited inline above.
