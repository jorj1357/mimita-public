# MiMITA development recovery dashboard — 2026-12-16

**Purpose:** reconstruct what MiMITA contains, what previous agents were working on, what is actually verified, what remains incomplete or blocked, and how a fresh agent can continue without the deleted OpenCode session database.

**Evidence cutoff:** 2026-12-17T00:52:14Z (initial snapshot 2026-12-16T23:42:14Z). **Repository:** `C:/mimita-v9`. **Branch:** `codex/creative-studio`. **HEAD:** `8ccb85b0058f1c9bb4abe219739f41c8868579e3`.

**Authority and reconstruction rule:** this dashboard was reconstructed from the working tree, Git history, coordination database, build artifacts, retained journals/scenario results, and documentation. It did **not** depend on previous OpenCode conversation history and did not run new product tests. When evidence conflicts, pinned runtime evidence wins over builds, builds win over committed source, source wins over reports, and reports win over issue/agent status fields. Facts below are recovered evidence unless explicitly labelled inferred, unknown, or missing.

**Recovery side effects:** no product code, config, running process, coordination record, backup, log, build, or existing recovery artifact was modified by the recovery investigation. Only these recovery artifacts were created/updated:

- `docs/handoffs/current-development-state.md` — this dashboard.
- `docs/handoffs/current-development-state.json` — machine-readable companion.
- `docs/handoffs/build-request-failure-forensics.jsonl` — canonical 899-row build-request dataset.
- `docs/handoffs/build-request-failure-forensics.csv` — flattened spreadsheet view of the same rows.

A concurrent creative recovery workstream also created untracked artifacts during this audit (`docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json` and `docs/investigations/2026-12-16-creative-platform-session-recovery.md`) and ran canonical C07 on generation 1352. Those files are preserved untouched and cited as **concurrent recovered evidence**, not as files created by this dashboard task.

---

## 0. Recoverable session information

| Source | Finding | How used |
|---|---|---|
| Repository coordination DB `.dev/agent-coord/brain.db` | Present, 336,261,120 bytes. 1,097 issues, 899 build requests, 7,264 messages, 1,447 approval rows, 1,431 issue-attempt rows, activity/leases/tasks. | Primary source for agent responsibilities, issue history, build requests, approvals, attempts, and liveness evidence. Read read-only. |
| Coordination event/wake logs | `.dev/agent-coord/events.jsonl` (31.6 MB), `.dev/agent-wake/` requests/logs/events, `.dev/build-notes/`, `.dev/build-scheduler/`. | Build transition chains, approval reasons, wake history, note lifecycle. |
| Handoffs, changelogs, investigations, evidence | `docs/handoffs/`, `docs/evidence/`, `docs/changelog/`, `docs/investigations/`, `docs/issues/`, `docs/specs/`. | Recovered decisions, run IDs, known limits, and authoritative specs. |
| Runtime evidence | `logs/2026-12-16/<run_id>/`, `.dev/scenario-results/`, `.dev/build-timings/`, `.dev/build-snapshots/`, `.dev/vehicle_match_*`, `.dev/rl-physics-gate1/`, `.dev/rl-lab/`. | Primary proof of gameplay, build identity, regressions, and performance. |
| Preserved baselines | `.dev/baselines/vehicle-match-generation-1334/`, `build/game/generation-*`, `.dev/current/`. | Known-good game rollback/reference and current published artifacts. |
| OpenCode files | Current `C:/Users/guita/.local/share/opencode/opencode.db` is 5.37 MB and modified in the current-session era. No old DB copy/backup/session export was found in the inspected locations. Desktop `drafts.sqlite` (40.2 MB) is unrelated draft storage and was not treated as truth. | **Not used to depend on history.** Old conversation database content remains missing. |
| Agent continuation records | Existing handoffs and wake adapter are real; periodic structured agent checkpoints are incomplete. Agent `activity` rows and statuses are often stale. | Reconstructed only where corroborated by files, commits, build/run evidence, or issue entries. |

**Original recovered vs reconstructed:** runtime events, file hashes, build metadata, issue/agent messages, and document text are original artifacts. The status classifications, evidence matrix, task definitions, ownership assignments, and continuation prompts in this dashboard are reconstructions from those artifacts. Inferences are marked; missing facts are listed in §14.

---

## 1. Current repository state

### Git

- Branch/HEAD: `codex/creative-studio` at `8ccb85b00` (2026-12-16T20:15:11Z), equal to `origin/codex/creative-studio`.
- Recent commits (newest first):
  - `8ccb85b00` — C06/C07/C08/C09 creative delivery, canonical video editor, real-3D replay provider, vehicle/match/UI adjustments (98 files).
  - `fb3915f52` — Vehicle Match UI presets/nametags/HUD/verification; build snapshot fallback (32 files).
  - `8843c8cc2`, `6e409ca35` — Vehicle Match clean-checkout/closeout evidence.
  - `a35f9d278`, `304176a9b`, `fad492a7d` — RocketGPU ball contact tick attribution, touch propagation, reset/perf instrumentation.
  - `6e48331c2` — preserve generation 1334 baseline, fix Vehicle Match `results_seconds`, adapter observation cache.
  - `ae7f3c390` — foundational C01/C02/C03/C04/C05/C14/C15 creative delivery.
- **Stashes:** none.
- **Worktrees:** 19 registered, but only `C:/mimita-v9` exists. The other 18 old lane worktrees under `.dev/agent-lanes/` / `C:/mimita-v9-agent-lanes/` are prunable records pointing to missing locations. Preserve; do not use extra worktrees for normal work.
- **Tracked changes at cutoff:** no uncommitted product source. Dirty items observed at finalization:
  1. `config/analytics.json` — launch count drift `2643 -> 2647`; runtime telemetry, writer is the game/dev-loop, not an agent feature.
  2. `devscripts/blender-ai` — dirty submodule `992233bb...` with inside change `integrations/codex/plugins/mcp-for-blender/.mcp.json`; ownership unknown.
  3. Concurrent creative-recovery documentation/issue-ledger edits: `docs/investigations/2026-12-15-creative-platform-capability-matrix.json`, `docs/issues/README.md`, and the C07/C09 issue docs. These were modified by another workstream during this audit (not by this dashboard task); preserve and re-check git status before editing them.
- **Runtime project data note:** `creative-projects/video-video/` was dirty mid-audit (rewritten at `2026-12-16T23:29:37Z`), but matched HEAD again at finalization after concurrent recovery run `20261217_004646`; no current uncommitted change remains in that path. Concurrent recovery also created untracked `docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json` and `docs/investigations/2026-12-16-creative-platform-session-recovery.md`; preserve and cite them.
- Other old state: no active edit leases; no approved/queued/building build request; `runtime_registry` empty; `build_owner` stale at `launch-latest-stable-fix` from 2026-11-20; 292 task rows not in done/completed/cancelled states.

### Process state at finalization (preserve)

| Process | PID | Evidence/state at finalization |
|---|---:|---|
| dev-loop dashboard (`dev-loop.py --dashboard --no-terminal-relaunch`) | 7784 | alive; no active lease/confirmed agent owner |
| dev-loop watchdog (`dev-loop-watch.py --dev-loop-role=watchdog`) | 17892 | alive |
| dev-loop daemon (`dev-loop.py --daemon --dev-loop-role=daemon`) | 26196 | alive; requested server stop at 2026-12-17T00:46:45.914Z |
| game server (`mimita.exe --server`) | 21944 | **was alive at initial snapshot 23:42Z; stopped by finalization.** Run `20261216_204648`, map `rl_arena`, mode `vehicle_freeplay`, started 2026-12-16T20:46:49Z, `.dev/current/mimita.exe`. `evidence-watch list --json` returned no game processes at 00:52Z; `logs/2026-12-16/20261216_204648/run.json` reports server `stopped`, client `offline`, last event `2026-12-17T00:46:45.912Z`. `.dev/termination-intents/21944.json` records `reason=stop_server`, `requested_by=dev-loop-daemon`, `requested_utc=2026-12-17T00:46:45.914Z`. Journal `logs/2026-12-16/20261216_204648/server-01/events.jsonl` (826,885,117 bytes at initial snapshot, segmented) remains. |

**The recovery investigation did not issue stop/kill/adopt/control commands.** The server stop happened through the dev-loop daemon during evidence finalization; the dev-loop dashboard/watchdog/daemon remain alive. Do not stop, restart, adopt, or overwrite those processes or the stopped run's journal/exit artifacts; preserve `.dev/log-archive/` and rollback DLLs. The initial snapshot's running server was not confirmed to have a live registered owner.

---

## 2. Latest game generation and verified baselines

### Published game at cutoff

| Field | Value |
|---|---|
| Generation | **1352** (`ready`/`ok`) |
| DLL | `build/game/generation-1352/game-g1352.dll` |
| DLL SHA-256 / code hash | `d9540af58a07489b04ee6302ba9882f54a683a9e729fc081700073efa7b1262a` |
| Source manifest revision | `b36377a7d219b2fd11359fb202517702670aee41bc2aa79dd97ddd096313baf4` |
| Build request / attempt | `build-request-ebdddc0946fd` / `game-dll-20261216T190300768350Z-46bacd` |
| Requester / issue | `creative-c02-agent3` / `issue-54de55cb8e5e` (C09) |
| Published UTC | `2026-12-16T19:08:58Z` |
| Changed source | `src/creative/creative-video.cpp` |
| Build metrics | 357.573 s total; 198.258 s compile, 58.456 s link, 16.645 s publish; 2 compiled, 777 skipped; 1 job due to host memory pressure |
| EXE | `.dev/current/mimita.exe`, artifact `2026-12-15T15:49:16.422206Z`, SHA-256 `b72fd6d5a6a0490b12cf06fe8ea82bebd9874d7e9c2f0f15465f08549c040b22`, same artifact recorded in the 1334 baseline |
| Source consistency | All 1,413 entries of the gen1352 `source-manifest.json` matched current working-tree hashes at audit time; no product source difference between generation 1352 and current build inputs was found. |
| Clean-checkout status | **Not verified at HEAD.** The recorded passing clean-checkout JSON is for commit `6e409ca` and predates `fb3915f52`/`8ccb85b00`. Run the checker before claiming clean-HEAD reproducibility. |

### Preserved known-good baseline

- **Vehicle Match working baseline generation 1334** at `.dev/baselines/vehicle-match-generation-1334/`: DLL SHA-256 `7ba6b3da0ca0b501f3a9634503383a50347e1a367c803c1a70bdf23f9c3826e2`, source commit `ff7bbe0f3`, request `build-request-1140a9e645e3`, attempt `game-dll-20261216T074807768574Z-aae7cf`. Contains generation/current/ready metadata, matching EXE artifact, ONNX Runtime 1.24.3 DLLs, model manifest and availability-gated file copy. Manifest: `docs/evidence/vehicle-ai/vehicle-match-baseline-generation-1334.json`.
- Other preserved generation directories 1335, 1342–1352 remain under `build/game/`; do not prune based on old rollback filenames. `.dev/hotswap-rollback/` holds pre-swap DLL copies.
- **Latest runtime proof by workstream:** C09 real-3D export/perf on **1352** (runs `20261216_192435` 67/67 and `20261216_192157` 11/11); C07 video editor passed on **1351** (run `20261216_190534` 320 steps/67 assertions), but a later canonical recovery rerun on **1352** (run `20261217_004646`) was **strict FAIL 65/67** because of one provider `process.crash` and 14 `preview-busy`/`frame_failed` events even though all functional steps and a valid 4 s real-3D MP4 completed; Vehicle Match UI and UI regressions on **1349**; Vehicle Match final regression/perf on **1350**; Vehicle Match closeout code fixes on **1348**; baseline preservation and full C07/C09/product evidence on **1334**.
- **Can the latest build be reproduced from committed source?** Source identity is consistent and all model/runtime/scenario assets for the Vehicle Match clean-checkout check are tracked, but no fresh clean-checkout build/runtime at HEAD was performed in this recovery. Do not state that HEAD has passed clean-checkout build reproduction. Preserve generation 1334 as rollback.

### Exact launch commands recovered

```powershell
# Vehicle Match presets (visible; omit --visible only if headless is intended for a non-human check)
python devscripts/dev-loop.py --start-test-run --test-profile vehicle-match-3v3 --test-launch-mode 85 --test-map rl_arena --test-game-generation 1352 --visible
python devscripts/dev-loop.py --start-test-run --test-profile vehicle-match-2v2 --test-launch-mode 84 --test-map rl_arena --test-game-generation 1352 --visible
python devscripts/dev-loop.py --start-test-run --test-profile vehicle-match-1v1 --test-launch-mode 83 --test-map rl_arena --test-game-generation 1352 --visible

# Vehicle Freeplay
python devscripts/dev-loop.py --start-test-run --test-profile vehicle-freeplay --test-launch-mode 60 --test-map rl_arena --test-game-generation 1352 --visible

# Scenario runs (isolated, pinned through the root dev-loop)
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/<scenario>.json
python devscripts/dev-loop.py --status
```

Presets are modes **83/84/85** (`vehicle-match-1v1`, `vehicle-match-2v2`, `vehicle-match-3v3`, profiles in `devscripts/dev-profiles/`). Freeplay is mode 60. In Freeplay terminal/chat commands: `vehicle_bots blue|orange <1-3> [model]`, `vehicle_bots blue|orange 0`, `vehicle_bots clear`, `vehicle_team blue|orange|spectator`, `vehicle_roster`. The ordinary Vehicle Match menu path also initializes via `config/onlinemodes.json`, `config/gui/gamemode-meta-gui.json`, and `config/server-presets.json`. Always check `dev-loop.py --help`/current run IDs before launching; do not start a second dev-loop.

### New current-generation creative recovery evidence observed during this audit

A concurrent creative recovery workstream produced artifacts before this dashboard finalized; they were preserved untouched and incorporated here:

- `docs/investigations/2026-12-16-creative-platform-session-recovery.md` — creative-focused recovery report at 2026-12-17T00:50Z.
- `docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json` — full scenario result for current generation **1352**.
- `logs/2026-12-17/20261217_004646/` — run journals and crash artifacts; client/server stopped and cleaned by that run.

**Result:** `video_editor_slice_v1` on gen1352 loaded the exact gen1352 DLL hash, ran all 320 steps, and produced a valid 4 s real-3D MP4, but **verdict FAIL (65/67)** on strict absence assertions: one `process.crash` (client PID 26524, access violation at 2026-12-17T00:48:53Z) associated with the replay-provider child, and 14 `video_editor.preview.frame_failed` events (`preview-busy: too many outstanding replay preview requests`). This is stronger and newer evidence than the earlier “rerun blocked at logger.started” state: the canonical current-generation editor works functionally but is not a clean proof because of the crash and preview-request backlog. The earlier gen1351 PASS remains valid for that generation; do not claim a clean current-generation C07 Gate 1 pass. The creative recovery doc also records that the external C10 first-slice WIP under `Temp/opencode/c10wip/` no longer exists and must be reimplemented from spec; no C10 source was merged.

---

## 3. Active project summaries

| Project | Highest truthful classification | What exists / strongest evidence | What remains | Next task |
|---|---|---|---|---|
| **Whiskers/Vehicle Freeplay** (`issue-e861af9f7a13`) | **GATE 1 PASSED** | Encoder parity, ONNX runtime, policy, model service, arbiter, rosters, normal-play auto-init. Freeplay scenarios pass; `vehicle_ai_normal_play_v1` 29/29, `vehicle_ai_teams_v1` 26/26, `vehicle_ai_whiskers_v1` 9/9 through gen1350; reruns `20261216_192514`/`192541`. | No dedicated human Freeplay acceptance; no 8/20-vehicle load profiles; Whiskers validated at most 3v3; generic touch/goal replacement and recorder extensions open. | `T-VEH-FREEPLAY-01` |
| **Vehicle Match, presets, HUD, nametags** (`issue-e861af9f7a13`) | **GATE 2 PARTIAL** | Gate 1 automated evidence passed on gen1334 and preserved; gen1349 UI runs PASS 21/21, 25/25, 22/22, 9/9, 14/14, 4/4; performance runs gen1350 0-bot/1v1/2v2/3v3 active P95 14.767/13.129/15.145/15.912 ms. Owner played 1v1 vs Whiskers; baseline 1334 preserved. | Remaining Gate 2 checklist unchecked (normal menu, 2v2, 3v3, team switch, bot removal, full regulation, overtime, continuous round); residual Lua polling (3.712 ms avg 3v3); 8/20-bot profiles; transient gen1348 crash; generic touch/goal ownership. | `T-VEH-MATCH-01` |
| **RocketGPU physics + RL gameplay** (`issue-e5a086b0a441`, `0238d76dc3ed`, `30da01e20757`, `a892256f441c`, `9fcd3d35c0bc`) | **GATE 2 PARTIAL** overall; RocketGPU physics baseline separately **GATE 2 PASSED** | Accepted physics baseline pinned: run `20261214_230719`, gen1257, solver rev `506bb8ab`; human said 1:1 feel. d01 s49 6534/6534 exact; s01 segment counts and limitations recorded. Input precision/curves/training/goal editor done at gen1283; camera/occlusion/D-pad at gen1285-1292; presentation batch gen1290-1299; normal launch gen1268. | Human physical-controller feel and visual/audio acceptance; unwired acceleration/boost_pickup/respawn/goal-frame/network replication; in-game perf gate unmeasured; old pre-RocketGPU reports need current repro check. | `T-RL-01` |
| **RL Physics Lab** (`issue-4db74b9fc9cf`, duplicate `eb9b01f92524`) | **RUNTIME VERIFIED** | Fixture selftest 71/71 gen1250; production selftest 18/18 gen1260; authentic d01 s49 lab run `20261215_011315` gen1267 PASS 4719/4719 exact fields, restart/takeover, virtual pad; injected fault auto-paused. | Human physical-controller Take Control not recorded; full R-RL-LAB-01..20 matrix unknown; lab independent of world sim; no formal issue_evidence. | `T-LAB-01` |
| **Creative platform C01–C15** (`issue-7fa82d2dcce5`) | **RUNTIME VERIFIED for C01–C09 subsets**; C10–C13 NOT STARTED; C14 IMPLEMENTED offline; C15 BLOCKED on owner gates | C01-C09 pinned runs gen1312-1352; C09 real 3D perf/export gen1352; C07 gen1351; C06 gen1346; C05 gen1316; C04/C03 gen1321; C02 gen1312/1316; C01 gen1316. Concurrent recovery run on gen1352 produced a valid real-3D MP4 but strict C07 verdict FAIL 65/67 (process.crash + preview-busy). No creative Gate1/Gate2 pack pass recorded. | C10 asset registry/dashboard (lost external WIP must be reimplemented from spec), C11 collaboration, C12 governance, C13 durability/host migration; C14 live pack; C15 FFmpeg/LGPL/OpenFX/notice gates; human review; stale issue states; creative-video compile cost. | `T-CREATIVE-01` |
| **Video editor/replay/timeline/camera/audio/export** (`issue-56cb9a62608a`, `55a96d192b8b`, `5bff685c4248`, `54de55cb8e5e`) | **RUNTIME VERIFIED for functional workflow; clean current-generation proof missing** | Canonical Lua video editor, schema-v2 replay import, real 3D preview/export, timeline, camera/world overrides/keyframes, WAV audio controls, save/reopen, 1080p60 MP4+AAC. C07 run `20261216_190534` gen1351 67/67; C09 gen1352 run `192435` 67/67 and perf `192157` 11/11 (4 s output, worker 53.0 s, main poll max 0.141 ms, audio sync 0). Recovery run `20261217_004646` gen1352 completed all steps and produced a valid 4 s real-3D MP4 but **FAIL 65/67** due one provider `process.crash` and 14 `preview-busy` failures. | Fix current-gen strict failures: provider process crash root cause and preview-request backlog/race; canonical C08 current-generation rerun missing (old proof used deleted duplicate script); C09 doesn't render full entities/HUD/weapons/projectiles; no video decode/GL offscreen path/temporal blur/MKV/AVI/embedded package; human visual/listening/responsiveness acceptance; FFmpeg redistribution gate. | `T-VIDEO-01` |
| **NPC behavior C++ → Lua** (`issue-b3d7a9a0efb8`) | **SPECIFIED** (implementation NOT STARTED) | Ownership spec and lexical audit: 4,306 candidates in 29 C++ files, 0 semantic rows; 387 heuristic groups, 174 source-check-needed excerpts; only four `npc.*` capabilities; no NPC policy script; no runtime proof. | Semantic review, generic observation/path/intent/memory/determinism capabilities, one arbiter, FCS first live-edit slice, remove competing C++ policy only after proof, TDM/Payload/archetypes. | `T-NPC-01` |
| **Animation/pose smoothness** (`issue-7c963343e9bf`) | **RUNTIME VERIFIED partially**; gate incomplete | Gold gen1233: camera continuity run `20261214_022046` PASS, arm rate bound `20261214_022447` PASS; camera anchor, stride exemption, arm clamp, ragdoll fix; no parent issue_evidence rows. | 4/11 gate rows not passing; NPC rows blocked by command-delivery timeout; arms up/backward-arm defects; target-direction discriminator; fixed NPC/path measurement; proof/mutations; auto-gate wiring; human review. | `T-ANIM-01` |
| **Build/dev-loop/coordination** (`issue-0c3aff0eadfb`, `136d4553ff92`, `87fbb3b881fc`, etc.) | **RUNTIME VERIFIED** pieces; several open bugs | Root dev-loop builds/runs; 1097 issues/899 build requests; policy auto-approval fixed `b8e6581d7`; hidden dependency consoles fixed `ff7bbe0f3`; snapshot fallback `fb3915f52`; postmortem/timing/resource logs for 43 recent attempts; command-queue reader harness/rewrite. | False post-build failure/stale PID + note consumption (`aa030847fd26`); command-queue production fix not yet validated on later gen; issue-136d partial; board stale; current active/queued builds none; 619 auto wait-over-budget issues add noise. | `T-INFRA-01`; then `T-INFRA-02` |
| **AI-authored live Lua disaster** (`issue-fc2dadbf5bd3`) | **SPECIFIED** | Plan, read-only handoff; inventory and file-lifecycle tasks done 2026-12-13; related rejected-edit stale-registration bug, Wasp Swarm event volume/damage report, round-phase context issue open. | Authoring task, crate-fall playable slice, integrated Gate1, human Gate2; unowned/stale-active registration; no current scenario proof. | `T-DISASTER-01` |

**Additional tracked work not fully reconstructed:** unowned RPG monster key-door integration (`issue-f671d8d149fd`, task open), remote shotgun audio variation (`issue-5497c63600c2`), old non-RocketGPU handling reports (`issue-9fcd3d35c0bc` and others), and many unowned creative follow-ups. These are recorded in the JSON issues/missing-information sections; verify issue contents and current reproduction before starting. “Attacker” was not found as a named project in the coordination DB.

---

## 4. Creative platform C01–C15 capability matrix

No `issue_milestones` rows exist for C01–C15, and no creative Gate1/Gate2 pass is recorded. “Done” for C03/C09 is scoped issue implementation/runtime evidence, not product/human acceptance. The machine JSON has the full evidence strings.

| ID / issue | Board state | Truthful classification | Strongest evidence | Remaining / stale flag |
|---|---|---|---|---|
| C01 `issue-7c09f9f8bea1` | assigned | **RUNTIME VERIFIED** | gen1316; `20261216_040701` 25/25, `040738` 24/24, `040812` 2/2, `040830` 5/5; kernel journal/persistence/undo; evidence `docs/evidence/creative-kernel/stage4-gen1316-runtime-evidence.json` | No Gate1/2/human; no issue_evidence rows; assigned stale. |
| C02 `issue-0e45626f7eda` | assigned | **RUNTIME VERIFIED** | gen1312/1316 `capability_registry_v1` 33/33; task proof runtime_proven; 162 registry entries by Dec16 | Child task still open/assigned stale; keep registry synced; no Gate1/2. |
| C03 `issue-85403918c14e` | done | **RUNTIME VERIFIED (Gate 1 evidence)** | gen1321 `20261216_044230` 49/49, `044326` 11/11; 8 offline mutations; evidence `evidence-a0b9e6c22600` | Human visual acceptance; shader-defined compositor effects/native dialogs/multi-client replication follow-ups. |
| C04 `issue-bb26b5394484` | assigned | **RUNTIME VERIFIED** | gen1321 `20261216_044404/044436/044453` = 70/70; offline 211+52 checks | No Gate1/2; issue assigned and old `c04-scenario-contract.md` “pending” text stale. |
| C05 `issue-09ac398deea2` | assigned | **RUNTIME VERIFIED** | gen1316 `20261216_040913` 40/40, `041108` 29/29, `041313` 6/6; checkpoint sidecar/verify | Unsupported skeletal_full_rig, ragdoll_joint_physics, captions, voice_chat; no Gate1/2; assigned stale. |
| C06 `issue-55a96d192b8b` | assigned | **RUNTIME VERIFIED** | gen1346 `20261216_181733` 76/76, `181848` 23/23; integration gen1349/1351; commit `8ccb85b00` | No full 3D drag gizmo; C09 not rendering full entities/HUD/weapons/projectiles; human/Gate1/2 pending. |
| C07 `issue-56cb9a62608a` | assigned | **RUNTIME VERIFIED on gen1351; current-gen1352 strict proof FAIL 65/67** | gen1351 `20261216_190534` video_editor_slice_v1 320 steps/67 assertions; real 3D 1080p60 export 240 frames + AAC; canonical hash matches. Concurrent recovery run `20261217_004646` on gen1352 completed all 320 steps and produced a valid 4 s real-3D MP4 but verdict **FAIL 65/67** | Fix one provider `process.crash` (PID 26524, access violation 2026-12-17T00:48:53Z) and 14 `preview-busy`/frame_failed events; earlier reruns `191110`/`191306` blocked at `logger.started`; human aesthetic/responsiveness; Gate1/2; old gen1334 placeholder export is not real-3D proof. |
| C08 `issue-5bff685c4248` | assigned | **RUNTIME VERIFIED backend + pre-merge UI** | gen1332 `072713` 56/56 and `072815` 13/13; gen1342 `173458` audio controls 62/62; offline 66 checks/2 mutants | UI proof used deleted duplicate `video-editor-c07.luau`, not canonical script; rerun needed. WAV-first only; no MP3/advanced effects/mic/live pitch-speed/human listening. |
| C09 `issue-54de55cb8e5e` | done | **RUNTIME VERIFIED (real-3D gen1352)** | gen1352 `20261216_192435` 67/67, verifier ok; `192157` perf 11/11, verifier ok; worker 53,001 ms vs 93,216 ms baseline; audio sync 0 | Board `done` resolution cites older gen1334 Gate1 evidence and conflicts with latest changelog no-Gate1/2 claim. Provider teardown crash root cause, full C06 channels, GL/PostFX offscreen, imported video decode, temporal blur, MKV/AVI, embedded package, FFmpeg redistribution, human acceptance, 147-193 s TU compile remain. |
| C10 `issue-e60d14559ef0` | assigned | **NOT STARTED** | Spec only; no creative-asset source/config/scenario/evidence in tree. Concurrent creative recovery doc records external first-slice WIP under `Temp/opencode/c10wip/` did not survive and only spec/design notes remain | Reimplement from spec: offline/private/public authority, hash registry, transfer/queue/dashboard/presence/GC. Assigned is misleading; do not hunt for recoverable WIP source. |
| C11 `issue-85aa7124fd13` | new | **NOT STARTED** | Issue/spec only | Canon/mirror/fork, authoritative ordering/conflicts, history/notes, presence/following, convergence; depends C10. |
| C12 `issue-caa9d07795b2` | new | **NOT STARTED** | Issue/spec only | Permissions/identity for AI/remote, destructive approval inbox/queue, author undo, sandbox security; depends C11. |
| C13 `issue-af4e159c96e5` | new | **NOT STARTED** | Issue/spec only | Per-participant durability, autosave/crash recovery, offline fork/reconnect, authority epoch/fencing, stale-host/host migration; depends C10/C11. |
| C14 `issue-f672e2f8db63` | assigned | **IMPLEMENTED (offline tooling)** | `creative-verify.py all` PASS: 56 fixtures, 9 validation, 10 mutations, 10 convergence, 4 perf, 23 contract-only scenarios/36 steps, 14 fault modes; 18 quality tests | Gate1 pack is `contract_only_not_executed`, `gate1_claimed=false`; live suites/baselines not run; missing partition/migration/bandwidth/crash hooks; 0 issue_evidence. |
| C15 `issue-9e9f2c635018` | assigned | **BLOCKED** (checker implemented; owner gates) | Offline checker PASS: 16 candidates, 26 local components, only miniaudio approved; 13 tests; 4 owner gates; 0 new libraries integrated | `C15-GATE-FFMPEG-BINARY-REDISTRIBUTION`, `C15-GATE-LGPL-DYNAMIC`, `C15-GATE-OPENFX-TRUST`, `C15-GATE-NEW-LIBRARY-NOTICE`; GPL `tools/ffmpeg.exe` compliance not claimed; MP3 codec unapproved. |

**Other creative areas:** Creative dashboard is not started (spec only). 2D/image editor is specified only. 3D/model editor has existing native map editor and C06/C09 replay/world/camera foundations but no full vertex/edge/face/gizmo editing proof. Code editor exists as Luau code/hot-reload editor expanded by C03. Audio/video editors have the C08/C07 slices above. Asset storage is local project/sidecar stores; C10 content-addressed service does not exist. Collaboration is single-process/local only.

---

## 5. Completed requirements (evidence-backed)

- **Whiskers V5 external AI pipeline:** 462-value observation encoder parity (fixtures max abs ~4.77e-7), pinned ONNX model manifest/hash validation, ONNX Runtime dynamic loading, action decode/policy, async model service, controller arbiter ownership/gates, veto of stale inference and unsupported rosters. Module verifications and live scenarios passed; clean asset check at commit `6e409ca`.
- **Vehicle Match automated Gate 1:** Lua-owned match phases INTERMISSION/KICKOFF/ACTIVE/GOAL_ANNOUNCEMENT/ROUND_COMPLETE/overtime/rounds/roster persistence; controlled 1v1/2v2/3v3 score/save causal chains + counterfactuals; dynamic adaptation pair; team behavior recording (honest limits); spectator rejection; inference-failure recovery; 100-round accelerated soak; multiplayer HUD agreement/disconnect; 12/12 mutations detected; final regressions/perf at gen1350.
- **Vehicle Match UI/presets:** modes 83/84/85/profiles/dashboard presets, generic world-label provider, blue/red nametags with own-label culling, HUD score/timer/round/phase/team indicator, team switch/multiclient color update, de-overlap, healthbar regression, 4 UI mutations, throttled render evidence, nametag perf. Evidence gen1349 runs `20261216_191632/191656/191735/191806/191836/191944/192311/192347/192424`.
- **Performance/RocketGPU correctness fixes:** integer `results_seconds` restored gamemode validation and RocketGPU selection; disabled trace JSON raised 3v3 cost reduction; adapter observation cache; live RocketGPU reset setState fix; contact propagation to ball touch fields; off-by-one contact tick fix; server tick breakdown instrumentation.
- **RocketGPU accepted physics baseline:** pinned gen1257/run `20261214_230719`; accepted-baseline config/spec; targeted d01 s49 exactness; replay equivalent `rl_lab_replay_equiv`.
- **RL input/training/camera/goal work:** input timing 70 cases zero deltas; training permissions/requests; goal region editor/live scorer; controller curves/hot reload; camera occlusion; D-pad bindings; page/gameplay fixes gen1262/1268/1285/1292; presentation schema v2 and wheels/audio recipe batch gen1299.
- **Physics Lab d01 s49:** authentic package run gen1267 PASS 4719/4719, restart digest/branch takeover/virtual pad; fault injection auto-pause gen1265.
- **Creative C01–C09** as scoped in the matrix, including real 3D video export/perf gen1352 and canonical C07 workflow gen1351.
- **Build/coordination fixes:** auto-approval of non-conflicting builds (`b8e6581d7`), hidden Windows Terminal dependency git calls (`ff7bbe0f3`), snapshot hardlink fallback (`fb3915f52`; unit-tested), postmortem/timing/resource schema for recent attempts, command queue harness and production reader rewrite (runtime validation still pending).
- **Animation gold subset:** camera continuity and arm rate bound at gen1233, plus diagnostics/ragdoll fixes recorded in handoffs/commits.

---

## 6. Unfinished requirements and known bugs

### Unfinished requirements

1. **Vehicle Match Gate 2 human checklist:** normal menu selection; 2v2 (human + 1 blue bot vs 2 orange); 3v3 (human + 2 blue bots vs 3 orange); team switching blue/orange/spectator; bot removal/clear; full 300 s regulation; overtime and sudden-death winner; continuous next round without disconnect. Only the default 1v1 human-vs-bot play report is recorded.
2. **Vehicle AI scale/scope:** 8/20-vehicle model-independent profiles; further mode-script polling optimization for loaded-host P95; generic touch/goal capability ownership replacing heuristic arena bot/goal/reset paths; recorder AI/phase/touch/state extensions; broader multi-client/team competence claims.
3. **RL presentation/human acceptance:** acceleration, boost_pickup, respawn, goal-frame visuals, network replication of newer authoritative events; distinct physical wall/floor camera cases; wheels on walls/all four wheels; engine audio listening; human controller feel; in-game RocketGPU performance gate; current reproduction audit of old RL handling issues.
4. **Physics Lab:** human physical-controller Take Control; full R-RL-LAB-01..20 pass/partial matrix; contact/force diagnostics display, Lua/TAS/video-editor reuse, branch-save completeness, independent-vs-world-sim decision; formal evidence records.
5. **Creative platform:** C10 asset registry/server modes/dashboard (lost external WIP must be reimplemented from spec), C11 collaboration, C12 governance, C13 durability/host migration; C14 live creative suites/baselines/fault hooks; C15 four owner gates; 2D editor/full 3D editor/code-editor feature gaps.
6. **Video editor:** fix current-generation canonical C07 strict failures (run `20261217_004646`: one provider process crash and 14 `preview-busy`/`frame_failed` events despite a valid MP4); rerun canonical C08 audio controls on current generation; root-fix provider teardown and preview-request backlog/race; full C06 entity/HUD/weapon/projectile rendering; imported video decode; GL/PostFX offscreen path; true temporal motion blur; MKV/AVI; MP4-embedded package; FFmpeg redistribution decision; human visual/feel/listening acceptance; split the huge `creative-video.cpp` build cost.
7. **NPC-to-Lua migration:** semantic review of 4,306 candidates (0 done), generic NPC observation/path/intent/memory/determinism/arbiter capabilities, FCS first live-edit goal proof, TDM random-weapon Lua mode, Payload/archetype slices, current FCS regression reproduction; remove C++ policy only after proof.
8. **Animation:** arm target-direction discriminator; consistent fixed-NPC/remote rows; fix arms-up/backward-arm defects; complete 11/11 gate rows; mutation proof; auto-gate publish wiring; ragdoll corpse-pile/fairness measure; human visual acceptance.
9. **AI live Lua disaster:** AI-authoring and crate-fall slice, stale-registration bug, Wasp Swarm volume/damage, round-phase context, integrated Gate1, human Gate2.
10. **Infrastructure:** post-build verifier stale PID/note-consumption bug; command-queue production fix validation on a later build; 136d remaining metadata/classification gaps; close stale fixed issues; validate snapshot fallback; exercise `build_attempt_id`/join coverage; address structured-log quota eviction; current/old packet-size issues (40184 vs done 6647) need current evidence.

### Known bugs / contradictions needing evidence, not assumption

- Transient `vehicle_ai_teams_v1` crash on gen1348 (run `20261216_184626`, crash report under `logs/2026-12-16/20261216_184626/crashes/`); no deterministic repro on gen1350. Do not mark fixed.
- Boost-pad world countdown text can overlap a distant vehicle nametag.
- **Current-generation C07 regression evidence (run `20261217_004646`, gen1352):** canonical `video_editor_slice_v1` completed all 320 steps and exported a valid 4 s real-3D MP4, but strict verdict **FAIL 65/67**. Failed assertions: `A-V07-ABSENT-PROCESS-CRASH` (one `process.crash`, client PID 26524, access violation at `2026-12-17T00:48:53Z`, replay-provider child) and `A-V07-ABSENT-VIDEO_EDITOR-PREVIEW-FRAME_FAILED` (14 events, `error="preview-busy: too many outstanding replay preview requests"`). Evidence: `docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json`, `logs/2026-12-17/20261217_004646/`, `docs/investigations/2026-12-16-creative-platform-session-recovery.md`.
- C09 replay-provider child teardown `0xC0000374`/leftover PID mitigated but root cause not fixed; the current-gen C07 crash shows provider-child lifetime is still a live risk.
- C07 preview `frame_failed`/`preview-busy` race when composition is trimmed or refreshed while previews are in flight; scenario passes functionally but strict absence assertions fail on the current build.
- C09 issue `done` resolution claims Gate 1 on gen1334/run 075537 while the newer real-3D changelog disclaims Gate1/2; both must be reconciled before gate claims. Old gen1334 export/perf evidence was placeholder-era and must not be presented as real 3D proof.
- C08 UI proof used a deleted duplicate `scripts/apps/video-editor-c07.luau`; canonical C08 proof is missing.
- C04 evidence header says runtime scenarios pending, stale vs gen1321 passes.
- NPC `luau.world.npc_goal` proves API application, not arbitration win or movement outcome; C++ overrides can supersede script intent.
- Animation arms-up/backward-arm defects; parent Gate 1 not complete; previous agent blocked on command delivery timeout.
- Build: `issue-aa030847fd26` stale dead client PID false failure/note consumption, `issue-55bd775c8026` cross-mode connect crash, `issue-fca5eb0988fd` client reconciliation failure, `issue-4192009048e0` dev-loop delivery reliability, command-queue production fix unvalidated on later generation.
- StructuredLogger 256-file quota silently dropped new journals after ~19:09Z; old run folders moved intact to `.dev/log-archive/`, no eviction fix recorded.
- Stale issue states: Vehicle AI still `new`, C02 child proof task open, C01/C04/C05/C06/C07/C08 assigned after runtime proof, C09 done with old resolution, C10 assigned without code, issues `0c3aff0eadfb`/`87fbb3b881fc` still `new` although fixes committed.

---

## 7. Active blockers

- **No active lease or live registered agent owns any project at cutoff.** 39 agent registrations are still `status=active` from Dec10 onward, but all their PIDs except the `human` registration are gone; `human` PID existence does not prove an active owner. Treat every one as stale/historical until a fresh heartbeat/lease exists.
- Dev-loop dashboard/watchdog/daemon processes remain alive without confirmed registered ownership; preserve them. The game server from run `20261216_204648` stopped via dev-loop `stop_server` at `2026-12-17T00:46:45Z` during evidence finalization; preserve its journal/exit artifacts and do not restart/adopt it without a fresh owner following dev-loop authority.
- Human acceptance required for Vehicle Match Gate 2, RL controller/camera/wheels/audio, Physics Lab Take Control, video/audio editor human review, NPC Gate 2, animation visual review. No agent may self-approve these.
- Human/legal decisions required for C15 FFmpeg binary redistribution, LGPL dynamic use, OpenFX trust, new-library notice; MP3 unapproved.
- Large shared C++ translation units (`creative-video.cpp` 147–193 s) and concurrent build/runtime pressure create build/test wait friction. Root dev-loop authority, auto-approved request, single shared build, and no direct compiler remain mandatory.
- Snapshot fallback `fb3915f52` is unit-tested only; no recorded post-commit build attempt has exercised it.
- Command-queue delivery fix needs validation against a pinned later generation; previous failures occurred in the in-game reader thread/host drain, not basic append semantics.
- `brain.db` issue/lease counts contain noise: 619 auto-generated wait-over-budget issues (468 in_review, 150 new, 1 assigned), 0 active leases, 292 non-terminal task rows; do not equate raw issue numbers with unique root causes.
- Media/browser access, CEF/client connect crash, and other broad repo areas were not tested in this recovery and remain unknown unless listed in a project.

---

## 8. Uncommitted work and ownership

| Path | Diff/state | Evidence/owner | Safe action |
|---|---|---|---|
| `config/analytics.json` | tracked modified: launch_count 2643→2647, last_launch_date 2026-12-16, last_shutdown_clean false | Runtime launch telemetry; no agent author | Preserve; not feature work. |
| `docs/investigations/2026-12-15-creative-platform-capability-matrix.json`, `docs/issues/README.md`, C07/C09 issue docs | tracked modified during audit by concurrent creative recovery workstream (+161 lines matrix, +6/+4 lines issue docs/README) | Concurrent creative recovery workstream; not this dashboard task | Preserve; do not revert/overwrite; check git status before editing. |
| `docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json`, `docs/investigations/2026-12-16-creative-platform-session-recovery.md` | untracked files created by concurrent creative recovery workstream; result records gen1352 C07 FAIL 65/67 | Concurrent creative recovery workstream | Preserve and cite; do not overwrite/delete. |
| `devscripts/blender-ai` | submodule dirty at `992233bb...-dirty`; inside `integrations/codex/plugins/mcp-for-blender/.mcp.json` modified | Third-party/tooling config; ownership unknown; pre-existing at audit start | Preserve; do not overwrite/commit without owner. |

`creative-projects/video-video/` was transiently dirty mid-audit but is clean vs HEAD at finalization. No uncommitted product source, scenario, config (other than runtime analytics), build, or pre-existing recovery artifact was changed by this dashboard task. The concurrent creative recovery files and doc edits explain why “no uncommitted source” does not mean the working directory is clean.

---

## 9. Agent responsibilities and liveness

The coordination DB contains 825 agent records. The table below covers the identifiable recent/relevant agents for the recovered projects; full structured fields (objective, files, latest completed task, blockers, pending build/verification, uncommitted work, next task, resumability) are in `current-development-state.json` → `agents`.

| Agent | Actual liveness at cutoff | Issue / objective | Last completed / evidence | Blocker or pending work | Resume? |
|---|---|---|---|---|---|
| `vehicle-match-ui` | **stale active**: PID 29168 absent, heartbeat 19:29Z | `issue-e861af9f7a13`; presets/HUD/nametags | UI verification/mutations/perf gen1346-1349; visible 3v3 session run 192636 | Gate2 review, final merged rerun on 1352; no lease | Yes after fresh claim |
| `vehicle-ai-closeout` | inactive | `e861...`; baseline/perf/regressions | Gen1348 closeout, gen1350 regression/perf, preserved 1334, clean-checkout at 6e409ca | Gate2 partial; no pending build | Outcome complete for scope |
| `vehicle-ai-impl` | stale active (PID absent, 04:00Z) | `e861...`; pipeline/teams/match | Gen1315/1320 era implementation and handoff | Superseded by later work | Historical, do not resume owner |
| `vehicle-ai-plan` | stale active (PID absent, 01:14Z) | `e861...`; spec/architecture | Spec, handoff, module_verify foundation | Planning complete | Historical |
| `vehicle-ai-fix` | inactive | normal-play auto-init | Gen1332 run 20261216_072754 PASS 29/29; auto-load fix | None | Done |
| `RL-CAMERA-GAMEPLAY` | **stale active**: PID absent, Dec15 17:01Z | RL camera occlusion/input/training/goals/events | Gen1285-1292 runs 170339/170508/170548; changelog | Human visuals; full wall-car sync; event families incomplete | Yes, fresh lease |
| `rl-presentation-config` | inactive | RL geometry/wheels/audio/contracts | Gen1299 batch; 36/37 scenarios + rerun; 5 contracted files | Missing presentation families/human visual/audio | Yes |
| `rl-gameplay-impl` | inactive | `a892...`; input/curves/training/goal editor | Issue done; 5 evidence records gen1283; 70 cases | Human controller feel separate | Scoped issue complete |
| `Atlas` | inactive | `419200...`; dev-loop/RocketGPU delivery | Gen1262 Gate2 pass 10/10; gen1268 normal launch/hot-swap | Dev-loop reliability issues open | Yes |
| `Newton` | inactive | `4db7...`; d01 package/verifier | d01 s49 exact 4719/4719; comparator; replay_equiv worker | Human/remaining lab work | Yes |
| `Chronos` | inactive | `4db7...`; lab d01 workflow | Gen1267 run 20261215_011315 PASS; fault gen1265 | Human Take Control | Yes |
| `presentation` | **stale active**: PID absent, Dec15 06:33Z | early presentation repair | Superseded by later RL presentation commits | No active lease | No, stale |
| `physics-wall-landing` | **stale active**: PID absent, Dec14 02:34Z | `9fcd...`; wall hold/prediction/Skyline default | Session start only | Likely partly superseded; current repro unknown | Unknown |
| `opencode-creative-platform-agent1` | inactive | `56cb...`; C07 real 3D editor | Gen1351 run 190534 PASS 67/67; commit 8ccb85b00. A later creative-recovery workstream ran canonical C07 on gen1352 at `20261217_004646` (strict FAIL 65/67) and wrote the preserved recovery report/evidence | Earlier rerun blocked at `logger.started`; current-gen strict crash/preview-busy failures; human; current dirty video project writer unknown | Yes, after fresh claim |
| `opencode-creative-platform-agent4` | inactive | `55a9...`; C06 generalized replay-world | Gen1346 runs 181733/181848 PASS; integration gen1349/1351 | C09 full channels/gizmo/human | Yes |
| `creative-c02-agent3` | inactive | `54de...`; C09 real-3D export/perf | Gen1352 runs 192435/192157 PASS; gen1352 build published | Teardown/scope gaps/human/C15 | Yes |
| `creative-kernel-agent2` | inactive | `5bff...`; C08 audio controls | Gen1342 run 173458 PASS 62/62 on pre-merge script | Canonical script rerun; WAV-first/human | Yes |
| `opencode-creative-platform-audit` | inactive | `7fa8...`; C01-C15 ledger/review | Capability ledger, C01-C15 issues, Gate1 pack, license decisions | Audit status snapshot stale after later work | Yes as auditor |
| `codex-npc-audit` | inactive | `b3d7...`; NPC inventory | Audit findings, branch inventory/coverage 4306 candidates | Semantic review/runtime proof | Yes as auditor |
| `codex-npc-audit-fast` | inactive | `b3d7...`; audit queue | `npc-audit-queue.py`; 387 groups/174 source checks | Same | Yes |
| `fcs-luau-capability-gap` | inactive | `b3d7...`; FCS capability plan | Capability gap/demo plan, registry audit, spec updates | Missing NPC actuation/route/memory | Yes |
| `npc-luau-cold-handoff` | inactive | `b3d7...`; cold packet | Handoff packet, `plan_ready` | Implementation not started | Handoff complete |
| `npc-decision-luau-map` | inactive | `b3d7...`; decision ownership map | Ownership map/spec clarification | Source-level only | Yes |
| `animation-smoothness-impl` | **stale active + blocked**: PID absent, Dec14 02:25Z | `7c96...`; animation smoothness | Gold gen1233 camera/arm subset; diagnostics/fixes | Command-delivery timeout on 2/4 runs; arm direction discriminator; NPC rows | Yes after fresh claim |
| `opencode-git-window-fix` | inactive | `87fb...`; hide dependency git consoles | Fix committed `ff7bbe0f3` | Board issue stale `new` | Yes for closure |
| `build-wait-reviewer` | inactive | `4989...`; wait policy review | Command-queue investigation, wait policy findings | Open follow-ups | Yes as reviewer |
| `remote-sound-cold-handoff` | **stale active**: PID absent, Dec14 15:33Z | `5497...`; remote shotgun audio | Issue/doc enrichment only | No implementation/lease | Fresh claim only |
| `survive-luau-loop` | **stale active**: PID absent, Dec13 20:59Z | `fc2d...`; live disaster | Inventory/lifecycle tasks done Dec13 | Authoring/crate-fall/Gate1/Gate2 open | Fresh claim |

**Abandoned/expired ownership:** no lease row is active; lease table is 4,297 released + 943 expired. Latest expired leases include creative/replay/world edits on Dec16, already released by session end/commit or expiry; current tree product files are committed. The two live-looking entries (`vehicle-match-ui`, `animation-smoothness-impl`, plus RL/NPC/handoff stale actives) must not be treated as operating agents. `work_sessions` contains many old “active” rows with no end; these are stale records, not proof of running sessions.

---

## 10. Next executable tasks

Full machine fields are in `current-development-state.json` → `next_tasks`. Each task below contains the objective, implementation to reuse, files, dependencies, blockers, acceptance, commands, required events, expected user result, and human-required marker.

### P0 — `T-VEH-MATCH-01` Vehicle Match Gate 2 and residual perf (human required)

- **Objective:** rerun canonical Vehicle Match evidence on gen≥1352; launch direct 1v1/2v2/3v3 presets for human review; record every Gate 2 checklist item honestly; reduce residual Lua polling only if measured dominant.
- **Reuse:** `scripts/modes/vehicle_match/init.luau`, `scripts/modes/whiskers_adapter.luau`, `vehicle-script-capabilities.*`, `rocket*`, `world-labels.*`, `server-gamemode.cpp`, `vehicle_match_*.json`, `vehicle_match_verify.py`, `vehicle_match_perf.py`, `vehicle_match_mutations.py`, handoffs/changelogs.
- **Files:** match Lua/adapter, script capabilities, server gamemode, world labels, GUI gamemode meta, dev profiles, `devscripts/scenarios/vehicle_match_ui_*`, `docs/handoffs/2026-12-16-vehicle-ai-milestones-handoff.md`. Do not edit preserved baseline or accepted physics solver.
- **Dependencies:** published gen≥1352 or approved successor; human reviewer; RocketGPU baseline + ONNX Runtime assets.
- **Blockers:** human Gate 2; do not weaken physics; preserve the alive dev-loop processes and the stopped run `20261216_204648` evidence/journals; no current lease.
- **Acceptance:** preserved scenarios pass on pinned gen; modes 83/84/85 initialize exact rosters; visible human session covers menu selection, 2v2, 3v3, team switch, bot removal, 300 s regulation, overtime, continuous round and each is checked or explicitly partial; matched 0-bot/1v1/2v2/3v3 p95 and Lua polling recorded against 16.67 ms budget; gen1348 transient crash reproduced with cause or remains recorded.
- **Verification commands:** `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_playable_v1.json`; `...vehicle_match_state_v1.json`; `...vehicle_match_score_3v3_v1.json`; `...vehicle_match_save_3v3_v1.json`; UI `vehicle_match_ui_{1v1,2v2,3v3}_v1.json`; visible command in §2; `python devscripts/vehicle_match_perf.py` (use documented options and record output).
- **Required runtime events:** `vehicle.match.initialized`, `preset_configured`, `phase_committed/rejected`, `round_reset`, `roster_changed`, `vehicle.controller.claim/deny`, `vehicle.input.applied/blocked`, `vehicle.ball.touch`, `vehicle.goal.proposed/accepted/rejected`, `vehicle.match.save`, `client_hud`, `world.label.render/cull/removed`, `performance.server-tick-breakdown`; no `process.crash`.
- **User-facing result:** all three presets are playable from normal launch, HUD/nametags/teams/bots behave correctly through regulation/overtime/rounds, and the human explicitly accepts or rejects the remaining checklist.

### P0 — `T-INFRA-01` Fix false post-build failures/note consumption; close delivered build-policy records

- **Objective:** fix post-build verification probing stale/dead client PID so good candidates are not marked failed and failed preflight/build does not consume pending notes; validate/close already-fixed policy/git-hide changes with evidence.
- **Reuse:** `devscripts/dev_loop/post_build_verify.py`, `game_build.py`, `test_dev_loop_reliability.py`, `agent_coord.py` policy/tests, snapshot tests, dependency modules.
- **Files:** `post_build_verify.py`, build-note/pending/consumed paths, reliability/policy/snapshot tests, `.dev/post-build-verification/game-dll-20261216T031631606575Z-32fbf5.json`, notes dirs.
- **Dependencies:** existing verifier/note workflow; issue-aa030847fd26 evidence; root dev-loop for live validation.
- **Blockers:** no fix commit recorded for aa0308; dev-loop dashboard/watchdog/daemon remain alive while run `20261216_204648` stopped via the daemon; all builds/validation via root dev-loop; no direct compiler.
- **Acceptance:** fixture reproduces stale dead PID false failure and now passes using current candidate/run; failed preflight does not consume future notes; policy/snapshot/dev-loop reliability tests pass; 0c3aff0eadfb and 87fbb3b881fc board records updated/closed with commit/test evidence; snapshot fallback exercised or explicitly marked unvalidated.
- **Verification commands:** `python devscripts/quality/test_dev_loop_reliability.py`; `python devscripts/quality/test_agent_coord.py`; `python devscripts/quality/test_game_build_snapshot.py`; `python devscripts/module_verify.py agent_command_queue_reader --no-cache`; `python devscripts/dev-loop.py --status`.
- **Required events:** correct candidate PID/run used by post-build result; failed preflight leaves notes pending; no duplicate/stale build approval; if a live build is required, approved root dev-loop build with note attached and published generation.
- **User result:** good candidates stop failing on stale client PIDs, notes stop disappearing on failed attempts, and the board no longer advertises fixed blockers.

### P1 — `T-VEH-FREEPLAY-01` Revalidate Freeplay and add model-independent 8/20-vehicle load evidence

- **Objective:** rerun scoring/freeplay scenarios on gen≥1352 and add 8/20-vehicle model-independent load evidence without claiming Whiskers competence above 3v3.
- **Reuse/files/deps:** as JSON task; core `src/ai/whiskers-*`, `model-service.*`, arbiter, script capabilities, generated adapter, existing scenarios, `vehicle-system.cpp`, `vehicle_freeplay.json`, vehicle-ai spec, preserved baseline.
- **Blockers:** Whiskers max team size 3; quiet-host perf reporting; no current lease; no direct pose writes/second controller owner.
- **Acceptance:** Freeplay 9/9, normal 29/29, teams 26/26 on pinned current gen; 0/1/2/6 and model-independent 8/20-vehicle tick/inference/memory evidence with explicit caveat; no pose writes/owner leakage; baseline hash unchanged.
- **Commands/events:** `dev-loop.py --scenario-file` for `vehicle_ai_whiskers_v1/normal_play/teams`; `module_verify.py` for `whiskers_observation`, `model_runtime`, `whiskers_policy`, `model_service`. Events: `vehicle.ai.model_loaded hashes_ok=true`, `controller.claim/deny`, `ai.inference ready/stale/failed`, `input.applied/blocked`, breakdown; no crash.
- **User result:** Freeplay remains working with measured larger-grid load limits and no overstated AI team capability.

### P1 — `T-RL-01` Finish RL presentation/event wiring and human acceptance without touching solver physics

- **Objective:** verify accepted RocketGPU identity/normal launch, finish missing presentation families/event replication, obtain human controller/camera/wheels/audio acceptance.
- **Reuse/files/deps:** accepted `src/rl_physics/*`, camera occlusion, vehicle audio, presentation/skyline configs, input config, launch checker, RL JSON proof script, vehicle/network files, specs/changelogs. Preserve accepted hashes/solver constants.
- **Blockers:** do not edit solver constants; missing acceleration/boost_pickup/respawn/goal-frame/replication wiring; stale RL agent records; no in-game perf gate; human physical controller/display required.
- **Acceptance:** normal launch selects rocketgpu with matching hashes/no fallback; regressions/tests pass and baseline hashes unchanged; each newly wired family emits canonical applied event + framebuffer/audio evidence; human items recorded or unclaimed; performance measured.
- **Commands/events:** `python devscripts/check-dashboard-launch.py --force --json`; `python devscripts/quality/test_rocketgpu_regressions.py`; dev-loop scenarios `rocket_rocketgpu_regressions_v1`, `rocket_rl_input_timing_v1`, `rocket_rl_input_trace_training_goal_v1`; JSON contract command/self-test. Events: `vehicle.physics.backend.selected` rocketgpu, identity/accepted baseline, `input.send/receive/solver`, `input.controller_curve.loaded`, `camera.world_occlusion.applied`, `flip.availability`, `native.config.applied`, `arena.ball.state`, `goal.detected`, `training.*`, `goal_volume.*`, new presentation applied events.
- **User result:** normal-launch Rocket League play preserves 1:1 physics feel with correct camera, controls, visuals, audio, and event feedback.

### P2 — `T-LAB-01` Physics Lab human Take Control and R-RL-LAB audit (human required)

- **Objective:** normal-launch authentic d01 s49 package, human physical-controller Take Control/drive, exact pass/partial/not-done matrix for R-RL-LAB-01..20.
- **Reuse/files/deps:** `src/rl_lab/*`, terminal lab commands, `.dev/rl-physics-gate1/chronos-d01-s49/*`, truth-compare script, lab specs, gen1267 normal-run evidence; root dev-loop normal launch, human with controller.
- **Blockers:** human not yet observed taking control; exact lab trigger not recovered—check spec/UI; lab independent instance.
- **Acceptance/events:** session opened, package verify 4719/4719, restart digest/branch, takeover, virtual pad; human drive; fault auto-pause; row-by-row lab matrix evidence. Events `rl_lab.session.opened`, `package_verify.result`, `restart.completed`, `step`, `takeover`, `input.gamepad.virtual`, `divergence.auto_paused`.
- **Commands:** in-game `rl_lab_selftest`; `rl_lab_replay_equiv <fullstate.bin> <truth.jsonl> <actual.jsonl>`; `python devscripts/rocketgpu-truth-compare.py --truth ... --actual ... --events ...`; normal launch from §2/spec (verify trigger first).
- **User result:** human opens lab, steps d01, takes control with controller, sees exact-state divergence feedback.

### P1 — `T-VIDEO-01` Fix current-generation canonical C07 strict failures and close video-editor proof

- **Objective:** fix the strict failures already observed on current generation 1352 in recovery run `20261217_004646` — canonical editor workflow completes and exports a valid 4 s real-3D MP4, but strict verdict is FAIL 65/67 due one provider `process.crash` and 14 `preview-busy`/`frame_failed` events. Root-fix provider teardown and preview-request backlog, rerun canonical C07 and the missing canonical C08 audio-control proof on gen≥1352, then update evidence/honest human status.
- **Reuse/files/deps:** canonical `scripts/apps/video-editor.luau`, concurrent recovery evidence `docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json` + `logs/2026-12-17/20261217_004646/`, `creative-video.*`, `replay-frame-provider.*`, `replay-export-subprocess.cpp`, `replay-world.*`, audio sources, C07/C08/C09 scenarios/verifiers, measurements/evidence, `docs/investigations/2026-12-16-creative-platform-session-recovery.md`. Do not revive deleted duplicate script or overwrite concurrent recovery artifacts.
- **Blockers:** current-gen1352 canonical C07 strict FAIL 65/67 (all functional/positive assertions and valid MP4, but one provider crash PID 26524/access violation at 2026-12-17T00:48:53Z and 14 preview-busy events); earlier reruns blocked at `logger.started`; provider crash root cause unknown; canonical C08 current-gen rerun missing; human visual/listening/responsiveness; C15 redistribution gate; huge creative-video TU needs shared build.
- **Acceptance:** fresh pinned gen≥1352 runs `video_editor_slice_v1` PASS 67/67 and `video_editor_audio_controls_v1` PASS 62/62 on canonical script hash with zero `luau.script.failed`, `preview.frame_failed`, export failure/invalid, or crash; provider teardown no crash/hang/orphan without early parent termination or focused proof; preview refresh/trim no longer produces `preview-busy` frame failures while genuine failures still emit; C06/C09 regressions pass; human checklist recorded; MP4 duration/frame/audio validated without placeholder claims.
- **Commands:** `python devscripts/quality/test_creative_c07.py`; `test_creative_c08_ui.py`; `test_creative_c09.py`; `test_replay_world.py self-test`; `test_replay_presentation.py self-test`; dev-loop scenarios `video_editor_slice_v1.json`, `video_editor_audio_controls_v1.json`, `creative_c09_video_export_v1.json`, `creative_c09_real3d_perf_1080p60_v1.json`; `python devscripts/quality/verify_creative_c09.py --events ... --out ...`.
- **Events:** `video_editor.app.launched`, `preview.frame_ready`, `audio.file.imported`, `waveform.rendered`, `audition`, `timeline.split`, `camera.keyframed`, `project.saved/opened`, `export.validated/completed`, `replay.world.opened`, `presentation.reconstructed`, `creative.render.replay_frame/validated/completed`, `preview.queued/ready/polled`, `operation.undone/redone`; absence of `process.crash` and `preview.frame_failed` (not merely functional pass).
- **User result:** user opens Create→Video, imports real replay, edits timeline/camera/world/audio, previews real 3D, exports validated 1080p60 MP4 with synced audio on the canonical current build without races, crashes or orphaned exporter processes.

### P2 — `T-CREATIVE-01` C10 local asset registry and Creative Dashboard first slice

- **Objective:** smallest offline-first C10 slice: content-addressed asset manifest/hash registry over existing local stores + Creative Dashboard project/asset listing, no network/new codec.
- **Reuse/files/deps:** C01 kernel/service/commands/Lua, worldproject store/sha256, C02 registry, C03 app UI, Lua host, canonical video editor app pattern, creative-verify. Specs dashboard/suite/architecture, capability registry, kernel/service/worldproject files.
- **Blockers:** no C10 source in tree; concurrent creative recovery doc records the external first-slice WIP under `Temp/opencode/c10wip/` is lost, so reimplement from spec/design notes; no active lease; preserve concurrently modified video project fixtures and the untracked creative recovery artifacts; no new library/codec/network.
- **Acceptance:** works offline; stable SHA-256 asset IDs independent of rename; manifest import/export/verify/GC durable journal with rejection of missing/corrupt/mismatch; dashboard shows project type/metadata/asset availability/history and explicitly does not fake unimplemented network/presence; unit/mutation tests and runtime scenario pass; C01-C03 regressions pass; no Gate1/2 human claim.
- **Commands/events:** `luau-api-docs.py --check`; `test_capability_registry.py`; `check-json-contracts.py --changed --base HEAD`; `creative-verify.py all`; `test_creative_verification.py`; dev-loop `creative_kernel_console_v1` and `capability_registry_v1` plus new C10 scenario. Events: `creative.asset.registered/requested/transfer_queued/started/progressed/completed` (local slice), `creative.project.*`, `operation.applied/persisted`, `capability.called/denied`, `luau.app.registered/navigated`, `notification.shown`; no rejected valid op/crash.
- **User result:** user sees local creative projects/assets in in-game dashboard, sees present/missing by hash, imports/verifies/copies assets offline, and missing files are explicit.

### P1 — `T-NPC-01` Review FCS goal decision rows and prove smallest live-editable Lua NPC goal slice

- **Objective:** move lexical audit candidates to reviewed decision rows for one FCS goal path, define only generic capabilities needed, implement/prove causal script-hash→decision→native accepted goal→movement with rollback on malformed edits.
- **Reuse/files/deps:** `npc-audit-queue.py`, branch inventory/coverage, `npc.request_goal`/`clear_goal` existing API, C++ NPC/navigator/combat owners, server NPC/runtime module, Lua host, capability registry, NPC/Lua specs, audit findings. Requires owner-approved first slice/event contract, shared movement/nav owners, Lua lifecycle contract, registry/docs.
- **Blockers:** 0/4306 semantic rows; C++ overrides after script goals; missing observation/actuation/path/memory/determinism; no NPC Lua script/scenario/open task; owner decision needed before policy change.
- **Acceptance:** reviewed ledger rows with stable IDs/enclosing/caller/dispatch/target API/native retained-removal/event/status; one NPC with script hash→live save new hash→two distinct reachable goals→native accepted goal→observed progress; malformed edit retains old hash/goal and emits compile error; wrong-goal mutation fails assertion; mode precedence tested; no two real-time writers; no overclaim.
- **Commands:** `python devscripts/npc-audit-queue.py --summary`; `--file src/npc/npc.cpp --limit 1 --rows 8`; `luau-api-docs.py --check`; `test_capability_registry.py`; new registered NPC scenario via root dev-loop.
- **Events:** `luau.script.loaded/reloaded` with hashes; new script decision event (hash, decision ID, tick, selected goal); `luau.world.npc_goal` + native accepted/applied-goal event with same IDs/tick; `npc.goal-changed`/progress event; external compile error; no crash.
- **User result:** editing an NPC Lua policy file can change a live NPC's destination and action without C++ rebuild; bad edits safely keep previous behavior.

### P2 — `T-ANIM-01` Arm target-direction discriminator and pending animation gate rows

- **Objective:** add arm world direction vs camera/target direction telemetry to separate target defects from lever/measurement defects; fix only proven steady-state culprits; close NPC/remote rows and proof-gate gaps.
- **Reuse/files/deps:** animation/gait/camera/interpolation/npc sources; camera/arm scenario files; `check-animation-regressions.py`; animation regression gate config; gold g1233 baseline; specs/handoffs. Needs fixed NPC/actor set/path, working command delivery, human visual review.
- **Blockers:** stale blocked agent/expired task claims; command-delivery timeout on 2/4 runs; cross-run NPC-set confound; arms-up/backward defect open—no blind tuning.
- **Acceptance:** discriminator emits angle/actor/part/lever/implied rotation/target only on proven steady-state violation; one culprit owner per defect; targeted fix only if it changes angular violation; fixed-NPC-set local/NPC/remote runs; prior gold pass preserved; proof/mutations + gate publish wiring; 11/11 required rows or explicit gaps; human review recorded.
- **Commands:** `python devscripts/check-animation-regressions.py --generation <N>`; dev-loop scenarios `animation_camera_continuity_v1.json`, `animation_arm_rate_bound_v1.json`, `animation_pose_smoothness_walk_v1.json`.
- **Events:** `anim.pose.step.check`, `anim.arm.snap`, `anim.arm.oscillation`, `anim.pose.previous_stale`, `camera.render.step_probe`, `ragdoll.corpse.starved`, new direction event (register first).
- **User result:** local/remote/NPC animation smooth, no random arms up/backward, camera/ragdoll within gold thresholds.

### P2 — `T-INFRA-02` First forensic pass on the 899-request build-failure dataset

- **Objective:** validate and use the JSONL/CSV dataset, adjudicate manual-review rows, rank true failures by measured count/impact, and choose the next root-cause fix or explicitly decline further work.
- **Reuse/files/deps:** dataset files, `.dev/build-timings/*`, `build_postmortem.py`, issue-136d, issue-aa03; read-only SQLite. See §11.
- **Blockers:** `build_attempt_id` empty everywhere; timing join only 32 request rows/recent subset; 11/43 summaries lack request IDs; historic timing logs absent; read-only DB.
- **Acceptance:** 899 JSONL rows/899 unique IDs and CSV 899 rows; status totals match DB; every manual-review row adjudicated or left unknown with reason; ranked failure classes reproducible from dataset; named next fix/issue or justified no-op; append-only evidence/citations, no deletion.
- **Commands:** dataset validators in JSON task; no runtime event required until a later fix has its own proof.
- **User result:** planned build-failure forensic investigation starts from trustworthy separated data, not from raw non-published counts.

### P3 — `T-DISASTER-01` Live-disaster crate-fall slice

- **Objective:** after fixing/documenting stale rejected-edit registration, implement/prove smallest scripted disaster authoring/activation slice (crate fall) with bounded event volume.
- **Reuse/files/deps:** live Lua project lifecycle/host/runtime, mode script pattern, existing Lua/world scenarios, plan/handoff docs and issue-fc2dadbf5bd3/7699/72fed/e370. Needs completed file lifecycle, hot reload/world object/effect APIs, fresh claim.
- **Blockers:** stale rejected-edit registration, unverified Wasp Swarm volume/damage, round-phase context, no recent owner, exact new scenario command not recovered—document before running.
- **Acceptance:** rejected edit emits external compile error and never changes active disaster hash; valid crate-fall saved Lua activates in running round with visible crates/damage within defined latency; bounded telemetry/no event flood; integrated Gate1 joins hash→activation→spawned parts→damage/visual outcome; malformed/mutation cases fail; human Gate2 separate.
- **Commands/events:** root dev-loop new documented scenario (inspect help/pattern before running); JSON contract and Luau API checks. Events: `luau.script.loaded/reloaded` hash, external compile error, disaster file registered/activated with hash, crate/object spawn/damage, round phase; no crash.
- **User result:** user can get a new Lua disaster authored/saved during play and see it activate correctly while an invalid save leaves the previous disaster untouched.

---

## 11. Build and development infrastructure forensic dataset

### Files and coverage

- `docs/handoffs/build-request-failure-forensics.jsonl` — **899 records**, one per `build_requests` row, full strings/arrays and all enrichment fields; intended canonical dataset.
- `docs/handoffs/build-request-failure-forensics.csv` — **899 data rows + header**, flattened columns for spreadsheets; list/dict fields JSON-encoded, multi-line error/why text whitespace-collapsed. Use JSONL if exact newlines matter.
- Source snapshot range: `2026-11-20T07:46:58Z` → `2026-12-16T19:02:52Z` (updated through 19:08:59Z). Built read-only from `brain.db` `build_requests`, `build_approvals`, `events`, `issue_attempts`, joined to retained `.dev/build-timings/game-dll-*.json` through `request_ids[]`.

### Status and outcome groups

| Status | Rows | Meaning for forensic denominators |
|---|---:|---|
| published | 383 | Successful generation; 383 requests map to 368 distinct generations (15 duplicate-generation pairs, 30 request rows with `published_duplicate_generation=true`). |
| failed | 258 | True recorded build failure population. |
| proposed | 116 | Never-started/unexecuted requests (113 blank wait_reason; 3 peer/CPU notes). Not build failures. |
| rejected | 53 | Administrative duplicates/superseded/already-covered (49), self-test cleanup (3), ledger-not-refreshed (1). Not compile/link failures. |
| superseded | 89 | 44 completed/released or failed-attempt superseded (43 completed-released + 1 failed-compile), 31 stale/orphan/gate cleanup, 14 other administrative. Do not lump into build failures. |

**True failed-build classification (n=258):**

| Failure class | Count | Share of failed |
|---|---:|---:|
| `compile_failed` | 94 | 36.4% |
| `codegen_check_failed` (`packet_registry_codegen.py`) | 62 | 24.0% |
| `changed_source_preflight` | 18 | 7.0% |
| `build_timeout_1080s` | 18 | 7.0% |
| `link_failed` | 14 | 5.4% |
| `host_resources_low` | 9 | 3.5% |
| `source_tree_changed_manifest` (`RuntimeError` repeated source tree change) | 9 | 3.5% |
| `dep_compile_failed` (RocketGPU/RocketSim/Bullet/RL core) | 8 | 3.1% |
| `disk_low` | 6 | 2.3% (5 on Dec16; 3 include Windows access-denied `blocked=` cleanup failures) |
| `source_changed_during_build` | 5 | 1.9% |
| `worker_internal_bug` | 4 | 1.6% |
| `pinned_dep_dirty` | 4 | 1.6% |
| `manifest_validation_error` | 2 | 0.8% |
| `snapshot_missing_headers` | 2 | 0.8% |
| `wait_for_other_build` | 2 | 0.8% |
| `codegen_other` | 1 | 0.4% |

- `wait_reason` is blank on 496 rows (all published + 113 proposed). `why` is empty on 20 rows. `why` is a human request description, not a failure cause. Failed rows are classified from the prefix/regex rules in the generator; 11 rows across failed/superseded residual `other_*` are flagged `needs_manual_review=true` for human adjudication.
- `build_attempt_id` is empty on all 899 rows. Event transitions are deduplicated per request: 759 `coord.build.finished` events match table status; 24 table rows (15 published + 6 rejected + 3 failed, all early Nov20–27) lack finished events. 116 proposed have no transition events. Approval table has 1,447 rows for 790 requests: ask 496, auto 808, objection 49, release 71, peer 18, human 4, build-owner 1; distinct request-level `approval_requested_reason` counts are peer_active 233, path_lease 26.
- `issue_attempts`: 1,431 rows total, 923 unknown, 264 pass, 215 fail, 29 blocked; 502 requests join by `build_id` (174 failed, 235 published, 37 proposed, 31 rejected, 25 superseded). `first_error` is populated mainly on fail rows and mirrors wait_reason; it adds little taxonomy.
- Retained timing summaries: **43 attempt files** in `.dev/build-timings` (Dec16 05:05–19:03Z), 16 success/27 failed. **32 request rows** join to summaries via `request_ids[]`; 11 summaries have no `request_ids`. Timing covers only the recent subset; `request_lifecycle` has approval/queue/building/terminal timestamps and durations. `11/43` summaries `why_missing=true`; failed phases: compile 10, pre-worker 9, changed_source_preflight 4, source_snapshot 2, dependency 1 (pinned dirty), link 1. Postmortem `failure_class` is `unclassified` for 9/27 failures — dataset preserves null/unclassified rather than inventing.
- **Duration caveat:** `lifecycle_duration_s = updated_utc - created_utc` includes queue, approval, waits and clock/cleanup outliers (published median 114.7 s, p95 1006.9 s, max 26,673 s due stale release; superseded max 56,671 s). Use `timing_*` fields/postmortem seconds for real build latency where available. `snapshot_source=source_manifest` exists only from Dec15 07:35Z (108 rows), so pre/post-era comparisons are time-confounded.
- **First forensic queries:** (1) `status == "failed"` grouped by `failure_class`; split by `source_manifest_capture_era`. (2) Exclude all non-`failed` from failure-rate denominators or report them separately as outcome groups. (3) Filter `has_timing_summary=true` for phase/duration/resource breakdown on the 32 recent rows; inspect `timing_stage_durations_seconds`, compile/link/publish/worker seconds, resource samples. (4) Rank `issue_id`/`agent` by true failed-build count and lifecycle. (5) Adjudicate `needs_manual_review=true` before claiming exhaustive classification.

### Infrastructure status

- `issue-0c3aff0eadfb`: code fixed in `b8e6581d7` (auto-approve non-conflicting snapshots while path lease still asks); issue is still `new` with no resolution. Close with policy test evidence.
- `issue-87fbb3b881fc`: dependency git checks fixed in `ff7bbe0f3` (hidden startup info/CREATE_NO_WINDOW in `rocketsim_dependency.py` and `rocketgpu_dependency.py`); issue still `new`. Close with code/test evidence.
- `issue-136d4553ff92`: in review; postmortem schema/timing/resource sampling delivered for 43 attempts; remaining gaps as above (no request lifecycle in 11 summaries, 7 why missing, unclassified failures, only recent attempts retained).
- `fb3915f52` snapshot hardlink fallback: unit tests 31/31, no recorded attempt exercising fallback (latest attempt/commit timestamps predate it). Do not claim validated by a real missing-header build yet.
- `issue-aa030847fd26`: post-build verification false-fails on stale dead client PID and failed preflight consumes pending notes; no fix commit found; next P0 fix.
- Command queue: investigation/read-only harness + production byte reader/instrumentation applied; earlier gen1309 failures occurred in host-drain/reader-thread semantics, standalone reader passes partial/delayed/concurrent/restart cases; runtime revalidation on a later generation is still needed.
- Current live owner state: no active leases, no open build requests, stale build_owner/runtime_registry, 39 stale active agents since Dec10. Preserve, do not trust without liveness check.

---

## 12. Relevant issues and evidence links

### Issue map (coordination state vs recovery judgement)

- `issue-e861af9f7a13` (Vehicle AI/Match): board `new`, no owner → Gate 1 passed, Gate 2 partial; evidence lives in handoffs/changelogs.
- `issue-7fa82d2dcce5` creative parent: board `new` → C01-C09 runtime-verified subsets, C10-C13 not started.
- `issue-54de55cb8e5e` C09: `done` → runtime-verified gen1352, but resolution cites older gen1334 Gate1 evidence; reconcile before gate claim.
- `issue-85403918c14e` C03: `done` → runtime-verified Gate1 subset; Gate2 not passed.
- `issue-56cb9a62608a` C07, `issue-55a96d192b8b` C06, `issue-5bff685c4248` C08: `assigned` but runtime evidence exists; C07 current-gen1352 canonical recovery run `20261217_004646` is strict FAIL 65/67 (provider crash + 14 preview-busy/frame_failed) despite valid real-3D MP4, C08 canonical UI rerun missing, human/gate gaps remain.
- `issue-0e45626f7eda` C02, `issue-7c09f9f8bea1` C01, `issue-bb26b5394484` C04, `issue-09ac398deea2` C05: `assigned` after runtime proof; C02 child task still open.
- `issue-e60d14559ef0` C10: `assigned` but no source and the external first-slice WIP is lost (concurrent recovery doc) → NOT STARTED/reimplement from spec. `issue-85aa7124fd13` C11, `issue-caa9d07795b2` C12, `issue-af4e159c96e5` C13: `new` → NOT STARTED.
- `issue-f672e2f8db63` C14: `assigned` → offline tooling implemented, live gate pack not executed. `issue-9e9f2c635018` C15: `assigned` → checker implemented, owner gates block.
- `issue-b3d7a9a0efb8` NPC/Lua: `plan_ready` → specified/audited only, 0/4306 semantic rows, implementation not started. Linked `issue-2b0780a4d20c` Lua random-weapon TDM is plan_ready/unimplemented; `issue-be1adb51b6ac` FCS behavior only old gen478 evidence; `issue-676d43d88c5a` Payload, `issue-a2f28921218c` nav/route spine, `issue-87d8c9c7ffb1` cart collision (proven at gen843, separate) remain.
- `issue-e5a086b0a441` RL: `in_review`; physics Gate2 baseline pinned/other RL work partial. `issue-0238d76dc3ed` followups `new` but gen1262 regression pass 10/10; human visual open. `issue-30da01e20757` delivery `in_review` but gen1268 default/hot-swap verified. `issue-a892256f441c` input/curves/training/goal editor `done` with 5 gen1283 evidence records.
- `issue-4db74b9fc9cf` / duplicate `issue-eb9b01f92524` Physics Lab: `new` → runtime-verified gen1267, human Take Control pending.
- `issue-7c963343e9bf` animation: `assigned`, no parent issue_evidence → partial runtime verification; gen1233 gold subset, 4/11 rows failing, bugs open; old `issue-1510df0047db` evidence gen957 only.
- `issue-fc2dadbf5bd3` live Lua disaster: `plan_ready` → specified, inventory/lifecycle done, authoring slice open. Linked `issue-769961174e17` stale-registration bug, `issue-72fedaa9334b` Wasp Swarm volume/damage, `issue-e3703b9886e9` round-phase context all `new`.
- `issue-0c3aff0eadfb` stale build policy: `new` despite `b8e6581d7` fix. `issue-87fbb3b881fc` stale git console: `new` despite `ff7bbe0f3` fix. `issue-136d4553ff92` build timing: `in_review` partial. `issue-aa030847fd26` post-build false failure: `new`, open. `issue-4192009048e0` P0 dev-loop delivery: `assigned`/open. `issue-40184b4eace1` old packet >2048 issue `new`, while `issue-6647edf90f72` is `done` with transport fix — verify current path before closing old issue. `issue-55bd775c8026` cross-mode client connect crash `in_review`; `issue-fca5eb0988fd` launch failure at client_reconciliation `new`. `issue-6e2d7b91e7d9` dev-loop dropped wait/watcher journal events `in_review`.
- `issue-f671d8d149fd` RPG vertical `in_review`; open task `rpg-monster-key-door-integration` unowned. `issue-5497c63600c2` remote shotgun audio variation `new`, enrichment only. `issue-9fcd3d35c0bc` old handling issue `new`, current RocketGPU reproduction unknown.

### Authoritative specs and evidence

- Vehicle AI/Match: `docs/specs/gamemodes/vehicle-ai.md`; `docs/handoffs/2026-12-16-vehicle-ai-milestones-handoff.md`; `docs/handoffs/2026-12-16-vehicle-ai-handoff.md`; `docs/evidence/vehicle-ai/*`; `docs/changelog/2026-12-16/20261216_{0210,0400,0735,0845,1800,1850}*.md`; `devscripts/scenarios/vehicle_{ai,match}_*.json`.
- RocketGPU/RL: `docs/specs/vehicles/rocketgpu-accepted-baseline.md`, `rl-physics-gate1.md`, `rocketgpu-backend.md`, `rocketgpu-verification-semantics.md`, `rocketgpu-divergence-events.md`; `config/reference/rocketgpu-accepted-baseline.json`; `docs/handoffs/2026-12-15-rl-gameplay-continuation-handoff.md`; RL Dec15 changelogs; `.dev/rl-physics-gate1/`; `.dev/rl-lab/`.
- Physics Lab: `docs/specs/tas/rocketgpu-physics-lab.md`; `docs/specs/gamemodes/rocket-league-mode.md`; `src/rl_lab/*`; `.dev/rl-physics-gate1/chronos-d01-s49/*`; `.dev/rl-lab/normal-run-20261215_011315-gen1267.json`.
- Creative/Video/Audio: `docs/specs/creator-tools/creative-platform-architecture.md`, `creative-video-compositor-export.md`, `video-editor.md`, `creative-platform-licensing.md`, `creative-suite-dashboard.md`, `creative-suite.md`, `mimita-daw.md`, `creator-studio.md`, `creative-everything.md`; `docs/investigations/2026-12-15-creative-*` and `2026-12-16-creative-platform-session-recovery.md`; `docs/evidence/creative-*` including `docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json`; `logs/2026-12-17/20261217_004646/`; `docs/measurements/2026-12-16-c09-real3d-{export,perf}.json`; C01-C09 2026-12-16 changelogs.
- NPC/Lua: `docs/specs/npc-behavior/npc-behavior.md`, `npc-tuning-inventory.md`; `docs/specs/mods/luau-scripting.md`, `docs/specs/mods/luau-api-reference.md`; `docs/handoffs/2026-12-15-npc-luau-*`, `2026-12-14-luau-npc-cold-agent-handoff.md`; `devscripts/npc-audit-queue.py`.
- Animation: `docs/handoffs/2026-12-13-animation-smoothness-{handoff,progress-handoff}.md`; `docs/regressions/animations/README.md`; `devscripts/check-animation-regressions.py`; `config/coverage/animation-regression-gate.json`.
- Build/coordination: `AGENTS.md`; `docs/ROUTER.md`; `docs/specs/dev-loop/agent-context-handoff.md`, `agent-coordination.md`, `agent-coordination.md`, `build-why-and-postmortem.md`; `docs/investigations/2026-12-16-agent-command-queue-investigation.md`; `.dev/build-timings/`; dataset files.
- Live Lua disaster: `docs/handoffs/2026-12-13-ai-authored-live-lua-disaster-{plan,readonly-handoff}.md`.
- Current artifact metadata: `build/game/current.json`, `ready.json`, `last-attempt.json`, `build/game/generation-*`, `.dev/build-snapshots/`, `.dev/baselines/vehicle-match-generation-1334/`.

---

## 13. Exact commands and verification patterns

All build/run commands below use the root dev-loop. Scenario file names are examples from the repository; substitute the new file only after registering it. Never call `build.py`, `build_agent.py`, `buildv2.py`, a worker, compiler, or a second dev-loop directly.

```powershell
# Coordination / read-only audit
python devscripts/agent-coord.py --json board
python devscripts/agent-coord.py issue show <issue-id>
python devscripts/evidence-watch.py list --json
python devscripts/dev-loop.py --status

# Independent module verification
python devscripts/module_verify.py whiskers_observation
python devscripts/module_verify.py model_runtime
python devscripts/module_verify.py whiskers_policy
python devscripts/module_verify.py model_service
python devscripts/module_verify.py agent_command_queue_reader --no-cache

# Vehicle Freeplay / Match scenarios
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_ai_whiskers_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_ai_normal_play_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_ai_teams_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_playable_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_state_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_score_1v1_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_score_2v2_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_score_3v3_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_save_1v1_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_save_2v2_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_save_3v3_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_soak_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_ui_1v1_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_ui_2v2_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_ui_3v3_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_ui_rounds_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/vehicle_match_ui_healthbar_v1.json

# RL / RocketGPU / Physics Lab (verify normal-launch lab trigger in spec/UI first)
python devscripts/check-dashboard-launch.py --force --json
python devscripts/quality/test_rocketgpu_regressions.py
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/rocket_rocketgpu_regressions_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/rocket_rl_input_timing_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/rocket_rl_input_trace_training_goal_v1.json
python devscripts/check-json-contracts.py --format text
python devscripts/check-json-contracts.py --self-test
python devscripts/rocketgpu-truth-compare.py --truth <truth.jsonl> --actual <actual.jsonl> --events <events.jsonl>

# Creative / Video editor (canonical script; do not revive deleted duplicate)
python devscripts/quality/test_creative_c07.py
python devscripts/quality/test_creative_c08_ui.py
python devscripts/quality/test_creative_c09.py
python devscripts/quality/test_replay_world.py self-test
python devscripts/quality/test_replay_presentation.py self-test
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/video_editor_slice_v1.json --json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/video_editor_audio_controls_v1.json --json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/creative_c09_video_export_v1.json --json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/creative_c09_real3d_perf_1080p60_v1.json --json
python devscripts/quality/verify_creative_c09.py --events <events.jsonl> --out <measurement.json>
python devscripts/creative-verify.py all
python devscripts/quality/test_creative_verification.py
python devscripts/luau-api-docs.py --check
python devscripts/quality/test_capability_registry.py

# NPC audit / animation / build/reliability
python devscripts/npc-audit-queue.py --summary
python devscripts/npc-audit-queue.py --file src/npc/npc.cpp --limit 1 --rows 8
python devscripts/check-animation-regressions.py --generation <N>
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/animation_camera_continuity_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/animation_arm_rate_bound_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/animation_pose_smoothness_walk_v1.json
python devscripts/quality/test_dev_loop_reliability.py
python devscripts/quality/test_agent_coord.py
python devscripts/quality/test_game_build_snapshot.py
python devscripts/check-vehicle-match-clean-checkout.py

# Dataset validation (read-only)
python -c "import json; rows=[json.loads(x) for x in open('docs/handoffs/build-request-failure-forensics.jsonl',encoding='utf-8')]; print(len(rows), len({r['request_id'] for r in rows}))"
python -c "import csv; rows=list(csv.DictReader(open('docs/handoffs/build-request-failure-forensics.csv',encoding='utf-8'))); print(len(rows))"
```

Builds, if a task needs one, follow `AGENTS.md` gate 0 only: queue a `build-note.py` change note, file `agent-coord.py build request --auto` with why/paths/issue/expected seconds, and run the approved request through the root dev-loop (`dev-loop.py --request agent-build --build-request <id>`). Never start a second loop or run a compiler directly. The existing dev-loop processes are not an agent-owned sacrificial test; run `20261216_204648` stopped via the daemon at `2026-12-17T00:46:45Z`, so do not restart/adopt its server without a fresh owner following dev-loop authority.

---

## 14. Missing information and unknowns

- **Old OpenCode conversations:** deleted/unavailable; no old DB backup/export found. Decisions never promoted to docs/issues/builds/runs cannot be recovered. Current OpenCode DB and desktop drafts are not used as development truth.
- **Current-HEAD clean-checkout proof:** absent; recorded pass is at commit `6e409ca`, not HEAD `8ccb85b00`. Source manifest matches working tree, but clean-checkout reproducibility at HEAD is unverified.
- **Human acceptance:** Vehicle Match Gate 2 checklist remainder; RL controller/camera/wheels/audio; Physics Lab Take Control; Creative/Video/Audio visual/feel/listening/responsiveness; animation visual review; any human Gate 2 for NPC/Lua disaster.
- **Exact in-game lab launch trigger/command and full R-RL-LAB-01..20 pass matrix** were not in recovered records. Inspect spec/UI before action.
- **Exact runtime scenario command for live-disaster slice** is not recorded; register/document it before running.
- **Root cause of transient gen1348 team-spawn crash** is unknown; no deterministic repro on gen1350.
- **Full C06 entity/HUD/weapon/projectile rendering in C09 video provider**, imported video decode, true temporal blur, MKV/AVI, and MP4-embedded package are not implemented/proven per recovered specs/changelogs.
- **C10 lost WIP:** the concurrent creative recovery report records that the external C10 first-slice implementation under `Temp/opencode/c10wip/` is absent/lost and never merged; only spec/design notes survive. Reimplement from the contract, do not assume recoverable fragments.
- **Current-generation C07 strict proof:** recovery run `20261217_004646` on gen1352 completed all steps and produced a valid 4 s real-3D MP4, but verdict is FAIL 65/67 (one provider process crash and 14 preview-busy/frame_failed events). A clean current-generation run and root cause of the provider child access violation remain open.
- **No in-game RocketGPU performance gate and no 8/20-vehicle profile** recovered.
- **NPC migration semantic completion:** 0/4306 rows reviewed; no reliable full percentage beyond lexical inventory; spec/capability ownership and FCS current repro unresolved.
- **Animation gate:** 4/11 rows not passing at gen1233; NPC rows untested/blocked; some reported user context cannot be independently pinned to a current deterministic run.
- **Build dataset limitations:** 11 manual-review rows; all `build_attempt_id` empty; timing join recent-only (32 request rows/43 attempts, 11 summaries lacking request IDs); historic attempt timing logs before Dec16 05:05Z absent; 24 early terminal rows lack finished events; auto-generated wait issues dominate issue counts.
- **Exact writer of current dirty video project files** at 23:29Z is unproven; preserve and coordinate.
- **Observed “active” process ownership:** dev-loop PIDs 7784/17892/26196 remained alive at finalization; server PID 21944 stopped via the dev-loop daemon at 2026-12-17T00:46:45Z. No live lease/registered owner is confirmed for the dev-loop processes. Preserve them and do not adopt them or restart the stopped server without a fresh owner following dev-loop authority.
- **No claim made** for areas not inspected in this recovery (e.g., website, unrelated old gameplay branches, all historic lane branches). Refer to older handoffs only if explicitly routed and then re-evidence on the current checkout.

---

## 15. Persistent agent continuation system — gap and minimal design

**What exists:** agent coordination issues, messages, activity rows, leases and attempts; handoff docs and durable wake adapter (`devscripts/agent-wake.py`); OpenCode prompt plugin that records user messages as context; build/run evidence. Existing handoff contract (`docs/specs/dev-loop/agent-context-handoff.md`) already requires current state, evidence, open items, ownership, commands, coordination state, limits.

**Demonstrated missing capability:** handoffs are mainly written near context exhaustion/manual boundaries, and activity rows were stale across many agents; liveness board status does not reliably reflect running processes. There is no regularly refreshed, structured per-agent checkpoint that is independent of one OpenCode session DB and that a fresh agent is guaranteed to read before acting. Session backups/exports would help, but must remain secondary; coordination/issue/handoff state must be primary.

**Minimal recommended extension (do not build a parallel tracker):**

1. Extend the existing coordination activity/checkpoint record with fields: objective, issue, current stage, files/snapshot hash, decisions and rationale, completed work, verification evidence (generation/run/event), remaining work, blockers, next executable action, updated timestamp. Reuse existing `agent-coord.py`/`brain.db` issue/handoff fields where possible.
2. Require checkpoint refresh at activation, each phase boundary, around build/runtime evidence, and session end; make resume/wake show the latest checkpoint and liveness check. Do not rely only on context-percentage triggers.
3. Generate/attach a concise human handoff from the same data when needed; keep wake adapter and issue discussion as notification/durable history.
4. Pilot on one active task: hide old session state, have a fresh agent resume from checkpoint+issue+AGENTS+ROUTER, prove it can execute the next action without conversation memory. Then make mandatory after measuring duplicate/overhead.
5. Treat automatic OpenCode session backups/exports as optional secondary recovery after the primary checkpoint mechanism is proven.

This recovery dashboard and JSON are the immediate cold-start fallback until that checkpoint system exists.

---

## 16. Cold-start continuation prompts

Give the listed prompt to a fresh agent. Each prompt tells it to read `AGENTS.md`, `docs/ROUTER.md`, the relevant JSON project/task, the authoritative spec, and the current process/build state; it explicitly forbids relying on stale agent ownership, disturbing the alive dev-loop processes or their run evidence, or modifying preserved baselines. The same prompts are machine-readable under `current-development-state.json` → `continuation_prompts`. Run `20261216_204648` had already stopped via the dev-loop daemon during finalization, so prompts say not to disturb the alive dev-loop processes and preserve the stopped run's journals rather than claiming the server is currently running.

### `CP-VEH-FREEPLAY` — Resume Whiskers/Vehicle Freeplay

```text
You are resuming the MiMITA Vehicle Freeplay/Whiskers project in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project vehicle-freeplay, task T-VEH-FREEPLAY-01), docs/specs/gamemodes/vehicle-ai.md, and docs/handoffs/2026-12-16-vehicle-ai-milestones-handoff.md. Work only in the shared checkout on the current branch via the root dev-loop; do not start another loop/compiler, do not disturb the alive dev-loop processes (server run 20261216_204648 has stopped), and do not touch the preserved generation-1334 baseline. Evidence says the Whiskers pipeline, normal-play auto-init, team rosters and 1v1-3v3 scenarios already pass on generations 1312-1350; no human Freeplay sign-off or 8/20-vehicle profile exists. First run the three existing scenarios and four module verifications pinned to the current generation. Then add model-independent 8/20-vehicle load evidence without claiming Whiskers competence above 3v3, or explicitly record why it is blocked. Follow build/lease rules, preserve unrelated dirty files, and update the issue/handoff with run IDs/generations/events. Do not modify accepted physics or human-owned work.
```

### `CP-VEH-MATCH` — Resume Vehicle Match closeout and Gate 2

```text
You are resuming MiMITA Vehicle Match in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project vehicle-match, task T-VEH-MATCH-01), docs/handoffs/2026-12-16-vehicle-ai-milestones-handoff.md and the two 2026-12-16 Vehicle Match changelogs. Gate 1 automated evidence passed (baseline generation 1334 preserved; UI verified on 1349; regressions/perf through 1350), but Gate 2 is only partial: the owner played 1v1 vs Whiskers; the remaining checklist is unchecked. First verify the canonical playable/state/score/save/UI scenarios on the current generation and check the live process state. Then launch the direct 1v1/2v2/3v3 presets for a human review session and record each checklist item, leaving unconfirmed items partial. If measurements confirm Lua polling remains the dominant tick cost, optimize scripts/modes/vehicle_match/init.luau without changing rules, physics or AI behavior. Investigate the transient gen1348 crash only if reproducible. Never mark Gate 2 passed without human confirmation; preserve existing dirty files, journals, the alive dev-loop processes and the generation-1334 baseline (game server run 20261216_204648 has stopped).
```

### `CP-RL` — Resume RocketGPU/RL gameplay

```text
You are resuming RocketGPU physics and Rocket League gameplay in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project rocketgpu-rl, task T-RL-01), docs/specs/vehicles/rocketgpu-accepted-baseline.md, docs/handoffs/2026-12-15-rl-gameplay-continuation-handoff.md and the 2026-12-15 camera/presentation changelogs. The physics baseline is pinned and human-accepted: do not change src/rl_physics or solver/arena/config identities. Input precision, training, goal editor and controller curves are runtime-verified; camera occlusion, presentation families, wheels/audio and several human checks remain partial. First run the launch/identity and existing regression scenarios, then work only on the highest-value unwired authoritative presentation family or the recorded human acceptance gaps. Do not reopen old pre-RocketGPU handling issues without checking current reproducibility. Use root dev-loop, fresh leases, and record exact run/generation/events. The stale presentation/RL-CAMERA agent records are not live ownership.
```

### `CP-RL-LAB` — Resume RL Physics Lab

```text
You are resuming the MiMITA RocketGPU Physics Laboratory in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project rl-physics-lab, task T-LAB-01), docs/specs/tas/rocketgpu-physics-lab.md and the recovered lab evidence in .dev/rl-lab/ and .dev/rl-physics-gate1/chronos-d01-s49/. The fixture/production selftests and authentic d01 s49 workflow are runtime-verified, but human physical-controller Take Control is not recorded and the full R-RL-LAB-01..20 matrix is unknown. First confirm the documented in-game lab launch trigger rather than guessing a command. Launch normally, load d01 s49, verify package events 4719/4719 exact fields and fault auto-pause, then have a human press Take Control and drive. Produce a row-by-row pass/partial/not-done matrix with run IDs. Preserve the accepted RocketGPU baseline and do not disturb the alive dev-loop processes; run 20261216_204648 has stopped.
```

### `CP-VIDEO` — Resume video editor and replay export

```text
You are resuming the MiMITA Video Editor project in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project video-editor, task T-VIDEO-01), docs/specs/creator-tools/video-editor.md and creative-video-compositor-export.md, the 2026-12-16 C07/C09 changelogs, and the concurrent recovery evidence docs/evidence/creative-c07/video_editor_slice_v1-recovery-20261217_004646-result.json plus logs/2026-12-17/20261217_004646/. Real 3D C07 evidence passed on generation 1351 (67/67) and C09 export/perf passed on generation 1352 (67/67, 11/11). A recovery rerun of the canonical editor on current generation 1352 (run 20261217_004646) completed every step and produced a valid 4 s real-3D MP4, but strict verdict FAILED 65/67 because one provider process.crash occurred and 14 preview-busy/frame_failed events were emitted; earlier post-merge reruns were blocked at logger.started and C08 proof used a deleted duplicate script. First confirm and root-diagnose those exact strict failures, then fix provider child teardown and preview-request backlog without weakening assertions; re-run canonical video_editor_slice_v1 and video_editor_audio_controls_v1 on generation >=1352. Preserve real 3D behavior, existing video project runtime data and concurrent recovery artifacts. Do not claim Gate 2/human acceptance or use old placeholder export evidence. Coordinate a lease on scripts/apps/video-editor.luau before editing.
```

### `CP-CREATIVE` — Resume creative platform C01-C15

```text
You are resuming the MiMITA Creative Platform program in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project creative-platform, task T-CREATIVE-01 and the C01-C15 matrix), docs/specs/creator-tools/creative-platform-architecture.md, the 2026-12-15 capability ledger/investigation and the C01-C09 changelogs. C01-C09 have runtime evidence for their scoped slices; C10 asset registry/offline modes/dashboard, C11 collaboration, C12 governance and C13 durability are not started; C14 is offline-only and C15 has owner legal gates. Do not repeat already-proven C01-C09 work unless a canonical rerun is missing. A concurrent creative recovery report records that the external C10 first-slice WIP under Temp/opencode/c10wip/ is lost; reimplement the smallest offline-first C10 local asset manifest/hash/verify/copy slice plus Creative Dashboard from the spec, reusing existing project stores, kernel ops, capability registry and Lua app UI. No new network/codec/library, no fake presence/convergence claims. Preserve concurrent recovery artifacts and note the separate canonical C07 current-gen run 20261217_004646 strict FAIL 65/67; do not overwrite that work. Run existing C01/C02/C03 regressions plus new tests/scenario, use root dev-loop, and update issue evidence honestly.
```

### `CP-NPC` — Resume Lua NPC migration

```text
You are resuming the MiMITA NPC-to-Lua migration in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project npc-luau, task T-NPC-01), issue-b3d7a9a0efb8, docs/handoffs/2026-12-15-npc-luau-audit-findings.md and docs/specs/npc-behavior/npc-behavior.md. This is currently specified/audited only: 4306 lexical candidates, 0 semantically reviewed, only four npc.* capabilities, no Lua NPC policy script or runtime proof. Do not claim migration percentage or behavior change from the audit. Use devscripts/npc-audit-queue.py to review the FCS goal path, obtain owner approval for the first slice/event contract, define only the generic observation/actuation/path capabilities needed, and implement a causal live-edit goal slice with rollback on malformed edits. C++ competing policy must be removed only after observed evidence. Run static checks and a registered scenario through the root dev-loop, record script hash->decision->accepted goal->movement, and preserve unrelated files.
```

### `CP-ANIM` — Resume animation smoothness

```text
You are resuming MiMITA animation/pose smoothness in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project animation-smoothness, task T-ANIM-01), issue-7c963343e9bf, docs/handoffs/2026-12-13-animation-smoothness-progress-handoff.md and docs/regressions/animations/README.md. Gold generation 1233 passes camera continuity and arm rate bound, but 4/11 gate rows were not passing, NPC rows were blocked by command-delivery timeouts, and arms-up/backward-arm defects remain. The prior animation-smoothness-impl registration/task claims are stale and expired. First check the command-queue reliability fix/current state, use a fixed NPC/actor set and path, add the arm target-direction discriminator, and fix only defects proven in steady state. Re-run animation_pose_smoothness_walk_v1 and gold scenarios, add proof/mutations, and wire the regression gate. Do not tune blindly or claim human visual acceptance without review.
```

### `CP-INFRA` — Resume build/dev-loop infrastructure

```text
You are resuming MiMITA build/dev-loop infrastructure in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project build-dev-infra, tasks T-INFRA-01 and T-INFRA-02), docs/specs/dev-loop/agent-context-handoff.md and the 2026-12-16 command-queue investigation. There are 899 historical build requests with a prepared dataset at docs/handoffs/build-request-failure-forensics.{jsonl,csv}; no build is currently open, no lease is active, and many agent records are stale-active. First read only and preserve the alive dev-loop processes and the stopped run 20261216_204648 evidence/journals. Fix the open false post-build failure/stale dead client PID and note-consumption defect (issue-aa030847fd26) with focused tests, verify that already-fixed issues 0c3aff0eadfb and 87fbb3b881fc have committed evidence and update their board state without redoing code, and use the dataset for the first build-failure forensic pass. All builds/validation must go through the existing root dev-loop; never call a compiler directly.
```

### `CP-DISASTER` — Resume AI-authored live Lua disaster

```text
You are resuming MiMITA AI-authored live Lua disaster work in C:/mimita-v9. Read AGENTS.md, docs/ROUTER.md, docs/handoffs/current-development-state.json (project ai-live-lua-disaster, task T-DISASTER-01), issue-fc2dadbf5bd3, issue-769961174e17, docs/handoffs/2026-12-13-ai-authored-live-lua-disaster-plan.md and the read-only handoff. Inventory/file-lifecycle tasks are done, but AI authoring, crate-fall slice, integrated Gate 1 and human Gate 2 are open; rejected edits can briefly register a stale disaster and Wasp Swarm event volume is reported but not verified. First fix/record the rejected-edit stale-registration evidence, then implement and prove the smallest crate-fall Lua authoring/activation slice with bounded events. No Gate 1 claim without a pinned scenario joining script hash to spawned objects/damage. Register and document the exact scenario command; use root dev-loop and fresh ownership. survive-luau-loop registration is stale, not live ownership.
```

---

**Bottom line for a fresh agent:** current published game is generation 1352 with preserved known-good Vehicle Match baseline 1334; the strongest completed work is the external Whiskers/Vehicle Match/UI + RocketGPU/Physics Lab + C01–C09 creative/video stack. The highest-priority unfinished work is human Vehicle Match Gate 2 and infrastructure reliability, followed by canonical video/creative closure, RL presentation acceptance, C10 platform work, NPC Lua implementation, animation proof, and live-Lua disaster authoring. Issue/agent status fields are often stale; trust the linked runtime/build evidence and this recovery snapshot only after revalidating the current tree.
