# Creative RPG continuation handoff after perf scope crash fix — 2026-12-19

## 1. Task and session identity

- **Continuation issue:** `issue-565902eed8a7` under parent `issue-7fa82d2dcce5`.
- **Crash issue:** `issue-3d8e64aefe02` (owner `creative-rpg-cont`, tasks
  `goblin-npc-crash-investigation`, `fresh-process-reopen-abrupt-exit`, both
  `done` with verified proof tasks `task-proof-f6c3f45c3114` and
  `task-proof-13f0b8d866f2`).
- **Previous agent/session:** `creative-rpg-cont`, session `work-de0599c76e6c`,
  ended after this handoff.
- **Checkout:** `C:\mimita-v9`, branch `codex/creative-studio`, HEAD `85e1976ac`.
- **Working tree:** shared/dirty with other agents' work and docs (preserve
  everything unrelated). Our session's files are listed in section 5.
- **Current published artifact (`build/game/current.json`):** generation
  `1392`, `build/game/generation-1392/game-g1392.dll`, sha256
  `908a3bc759df4021c3bb71d83f63b2b4f9b3235dccfaa1feaf56bce1ef8ba2b0`,
  published by `build-request-ed32c9858078`.
- **Postmortem:** `.dev/build-timings/game-dll-20261219T151848430640Z-41a1f7.json`.
  Total 74.937 s, compile 20.359 s, link 18.437 s, object_scan 5.063 s,
  publish 1.656 s, 3 changed sources, 4 compiled / 783 skipped; host CPU peak
  100%, min free RAM 2727.9 MB. Suggestion: move concurrent builds/tests off
  the critical path.

## 2. Current state

### Root-caused and proven fixed in generation 1392

- The generation-1390/-1391 editor Play Test crash (`issue-3d8e64aefe02`) and
  the run `20261219_061221` abrupt-exit shape were caused by a shared-process
  thread race in the perf scope globals, not by goblin avatars:
  - `MapEditor::playTest` starts `MimitaNet::startListenServer`, spawning the
    in-process `listen-server-sim` thread (`src/network/server.cpp:2518`).
  - That thread entered `PerfScopeGuard`/`Perf::endFrame`-shared globals while
    the main client thread was in `perfAggregateScopes` (`src/perf/perf-spike.cpp`).
  - Minidump proof: run `20261219_060930` had `childInclusiveSum` = 157 doubles
    (1256 bytes) but `entries` = 161 × 32-byte entries (5152 bytes); run
    `20261219_150332` had 167 doubles (1336 bytes) vs 170 entries (5440 bytes).
    The scope count grew mid-function; `childInclusiveSum[cap.parentIndex]`
    wrote past its heap allocation, corrupting heap metadata; free faulted in
    `ntdll.dll` (+0x9566/+0x9569, read at `0xffffffffffffffff`).
  - Same failure occurred with `counter_terrorist`/`abusiveboy` avatars
    (`20261219_150512` and the `061221` shape) proving goblin was incidental.
- Fix (`R-PERF-SCOPE-THREAD-01`, `docs/specs/performance/performance.md`):
  `PerfScopeGuard`/correlation push-pop only record on the frame owner thread
  (`perfBindScopeThreadToCurrent` from `Perf::beginFrame`), and
  `perfAggregateScopes`/`perfWriteSpikeReport`/`perfCaptureFrame`/
  `currentScopeSelfMs` snapshot `scopeCount` once.
- Secondary hardening (`R-PERF-SPIKE-REPORT-BOUND-01`): bounded
  `perfBoundedAppend` for `perfWriteSpikeReport`'s `char msg[8192]`; it was
  included in generation 1391, and gen 1391 still crashed in `150332`,
  confirming it was not the root cause. Its evidence note was corrected in the
  issue and spec (8320-byte message = 8189-byte body + 131-byte status suffix).
- Changelog:
  `docs/changelog/2026-12-19/20261219_1525-creative-rpg-perf-scope-crash-fix.md`
  (validated). Evidence:
  `docs/evidence/creative-rpg/npc-scope-crash-fix-20261219.md` plus
  `measure-20261219_152104.md`, `measure-20261219_152215.md`,
  `measure-20261219_152520.md`.

### Proven in pinned runtime on generation 1392

| Run | Scenario | Result | Key events |
|---|---|---|---|
| `20261219_152104` | `rpg_creator_goblin_crash_repro_v1` (create+playtest, 2 goblin NPCs) | PASS 12/12 | spawn ×2 (actors 100/101, avatar/role goblin), activate ×2, announce ×2, returned, 0 `process.crash`, 14 NPC animation event kinds |
| `20261219_152215` | `rpg_creator_restart_reopen_goblin_v1` (fresh process) | PASS 9/9 | open saved `rpg_goblin_probe`, persisted script, spawn ×2, activate ×2, announce ×2, returned, crash 0 |
| `20261219_152257` | `rpg_creator_restart_reopen_goblin_v1` (fresh process) | PASS 9/9 | same full flow; crash 0 |
| `20261219_152342` / `152419` | `rpg_creator_restart_reopen_v1` | functional flow complete; only stale `A-EDITOR` assertion failed | spawn ×2 `abusiveboy`/`counter_terrorist`, activate ×2, announce ×2, returned, crash 0 |
| `20261219_152520` | `rpg_creator_restart_reopen_v1` (assertion corrected) | PASS 8/8 | fresh-process open `rpg_slice5_probe`, persisted script, spawn ×2, activate ×2, announce ×2, returned, crash 0 |

- Pre-fix comparison: gen 1390 `20261219_060930` crashed; gen 1391
  `20261219_150332` crashed; `20261219_150512` lost client before interact;
  gen 1391 `20261219_150658` passed. Gen 1392: 6/6 runs without
  `process.crash`; 4 fresh-process reopen runs completed dialogue+return.
- Proof records: `evidence-9e88c90e0df8`, `evidence-9a835ffe38ff`,
  `evidence-a68dc56565b1` (all `result=proven`).

### Still open / not implemented (from original handoff)

- **Authored NPC idle animation + template update modes:** not implemented or
  proven. No authored animation clip linked to an NPC template with save/reopen
  playback. Resolve template update/state-migration policy before Mode 1
  updates.
- **Script safety and reload semantics:** malformed-reload line/column/reason,
  last-valid script preservation, memory quota, infinite-loop quarantine, and
  no server starvation remain unproven.
- **Continuous Play/Pause authoring:** editing while playing and while paused,
  pause freezing simulation/movement while chat/file transfer/editor continue,
  same-world save, pause scope/transient state/rollback/permissions owner
  decisions remain open.
- **Two-client collaboration:** live-edit session acceptance/rejection,
  competing edits/conflict window N, author-scoped undo, reconnect
  convergence, permissions/override, pause-preserving chat/file transfer, host
  authority remain unproven.
- **RPG reward/profile/inventory persistence:** scripted reward once with
  duplicate dedupe, inventory persisted across reconnect/restart, world-lineage
  profile scope, no offline/account-wide fallback remain unproven.
- **Final combined RPG acceptance:** build village → script healing pool →
  create NPC → two-client play → earn reward → save/restart/reopen → verify
  inventory/world still open; `rpg-final-acceptance-proof` must stay open.
- **Human visible/Gate 2 acceptance** not claimed for this session; scenarios
  used `visibility=visible` but no screenshots/human review recorded.

## 3. Evidence paths (all under `logs/2026-12-19/<run>/`)

- `20261219_152104`: `scenario-results/rpg_creator_goblin_crash_repro_v1-*.json`,
  `client-01/events.jsonl`, `server-01/events.jsonl`.
- `20261219_152215`, `20261219_152257`: `scenario-results/*restart_reopen_goblin*`,
  client/server journals.
- `20261219_152520`: `scenario-results/*restart_reopen_v1*`, client/server journals.
- Pre-fix crash artifacts (retained):
  `logs/2026-12-19/20261219_150332/crashes/crash-2026-12-19_10-04-00-27224.{txt,dmp}`
  and `logs/2026-12-19/20261219_060930/crashes/crash-2026-12-19_01-09-57-908.{txt,dmp}`.
- Note: old run journals `060930`/`061221` were pruned; their scenario-results
  and command queue files remain (`.dev/agent-command-20261219_060930-client-01.jsonl` etc).

## 4. Open items / ordered next steps

1. **Authored NPC animation + template modes** (reuse actor-preset, animation,
   `src/entities/player-avatar-animations.cpp`, `src/creative/creative-time.h`,
   timeline owners; no parallel animation system). Author idle clip for an NPC
   template, spawn two distinct instances, prove dialogue + animation after
   save/reopen. Resolve template state-migration policy in owning spec.
2. **Script safety and reload semantics** (reuse `src/luau/luau-script-host.cpp`,
   capability registry, creative kernel). Prove malformed source error
   line/column/reason, last-valid preservation, memory quota, infinite-loop
   budget/termination, no server starvation.
3. **Continuous Play/Pause authoring** (reuse `src/worldproject/world-edit-session.cpp`,
   server gamemode owners, C10–C13). Implement/prove paused authoring and pause
   semantics; record owner decisions (pause scope, transient state persistence,
   rollback of runtime vs authored state, pause permissions).
4. **Two-client collaboration** (reuse `issue-421c5be1669f` tasks
   `live-edit-session`, `live-edit-defer`, `live-collab-proof`, C10–C13). Prove
   accepted/rejected edits, conflict window N, author-scoped undo, reconnect
   convergence, pause-preserving chat/file transfer, permissions/host authority.
5. **RPG reward, profile, inventory persistence**
   (`docs/specs/data-saving/rpg-world-profile-sync.md`, `docs/specs/gamemodes/rpg.md`,
   `src/rpg/rpg-profile-store.cpp`, `rpg-shop.cpp`, `src/network/server-rpg-drops.cpp`).
   Prove scripted reward once/deduped, inventory persistence across
   reconnect/restart, world-lineage scope, no silent offline/account-wide totals.
6. **Final combined RPG acceptance** per handoff section 6 item 8; keep
   `rpg-final-acceptance-proof` open until observed.

## 5. File ownership

### Changed by this session (preserve; do not overwrite blindly)

- `src/perf/perf-spike.cpp` (owner-thread scope binding, bounded spike report)
- `src/perf/perf.cpp` (`Perf::beginFrame` bind)
- `src/perf/perf-frame.cpp` (scope count snapshot)
- `docs/specs/performance/performance.md` (new rules/decision log)
- `docs/changelog/2026-12-19/20261219_1525-creative-rpg-perf-scope-crash-fix.md`
- `docs/evidence/creative-rpg/npc-scope-crash-fix-20261219.md` and
  `measure-20261219_152104.md`, `measure-20261219_152215.md`,
  `measure-20261219_152520.md`
- `devscripts/scenarios/rpg_creator_goblin_crash_repro_v1.json` (new)
- `devscripts/scenarios/rpg_creator_restart_reopen_goblin_v1.json` (new)
- `devscripts/scenarios/rpg_creator_restart_reopen_v1.json` (generation pin +
  corrected `A-EDITOR` assertion)
- `devscripts/scenarios/rpg_creator_slice5_npc_dialogue_v1.json` (pinned 1392)
- `docs/handoffs/2026-12-19-creative-rpg-perf-fix-handoff.md` (this file)

### Previous creative session files (carry forward)

- `src/gamemode/map-config.{h,cpp}`, `src/mapeditor/map-editor*.{h,cpp}`,
  `src/luau/luau-script-host.{h,cpp}` (also touched by other agents — check
  leases/sync before editing), `devscripts/scenarios/rpg_creator_slice1_*`,
  `rpg_creator_slice4_*`, `rpg_creator_restart_reopen_v1.json`,
  `docs/evidence/creative-rpg/slice4-healing-20261219_060628.md`,
  `docs/changelog/2026-12-19/20261219_0615-creative-rpg-editor-slice.md`,
  `docs/issues/bug/20261219-goblin-avatar-npc-spawn-in-creator-playtest-cras-issue-3d8e64aefe02.md`.

### Other agents' dirty work (preserve)

- Fullscreen/video/graphics: `src/render/post-fx.cpp`, `src/render/postfx-commands.cpp`,
  `src/video/video-settings.cpp`, `src/video/video-presentation.h` (untracked),
  `src/gui/ui-system.cpp`, `src/engine/engine-tick*.cpp`,
  `src/debug/debug-visuals-labels.cpp`, `devscripts/scenarios/fullscreen_full_frame_v1.json`.
- Network/projectile variants: `src/network/network-weapons.cpp`,
  `src/network/server-npcs.cpp`, `config/weapons/projectile_revolver/`,
  `config/weapons/projectile_shotgun/`, `config/weaponsets.json`,
  `config/maps/grasslands.json`, `config/analytics.json`, `config/camconfig.json`.
- Active peers observed earlier include `RL-CAMERA-GAMEPLAY`, `map-gizmo-input`
  (may hold `src/mapeditor/map-editor.cpp`), `animation-smoothness-impl`,
  `human-usability-wave`, `ui-scale-coordinator`, `vehicle-ai-impl`,
  `survive-luau-loop`, and many more. Run `agent-coord.py sync` and
  `agent-coord.py board` before editing shared files.

## 6. Build/run/coordination instructions

- Activate: `python devscripts/agent-coord.py begin --agent <name> --issue issue-565902eed8a7 --task "..."`;
  run `sync --agent <name>`; inspect `brain_check` and active leases.
- Before source edits on shared files: `agent-coord.py edit begin <path> --task ...`;
  commit/abort lease with `edit commit <path> --hash <sha>` / `edit abort <path>`.
- Before compiler-input edits: `python devscripts/build-note.py --agent <name> --changes "..."
  --why "..." --files <paths> --expected-seconds <n> --risk "..." --proof "..."`.
  `--changes` max 240 characters.
- Build request: `python devscripts/agent-coord.py build request --auto --kind integration
  --issue <id> --why "..." --expected-seconds <n> --paths <paths>`.
  If approved, request through root dev-loop:
  `MIMITA_AGENT_ID=<name> python devscripts/dev-loop.py --request agent-build --build-request <request>`.
  Never call compiler/build.py/module worker/second loop.
- Read `.dev/build-timings/<attempt>.json` postmortem after every build;
  append largest cause/suggestion to issue and act on it.
- Isolated scenario run:
  `MIMITA_AGENT_ID=<name> python devscripts/dev-loop.py --scenario-file devscripts/scenarios/<scenario>.json`.
  Current scenario files are pinned to generation 1392; update
  `launch.game_generation` after any new build and verify
  `game_dll_identity.loaded_generation`/SHA in scenario results.
- Fixed-ID probe projects live in `%LOCALAPPDATA%\Mimita\WorldProjects\`.
  `rpg_goblin_probe` and `rpg_slice5_probe` currently exist with saved scripts
  from the proof runs; clean only these probe dirs before rerunning scenarios
  that create the same fixed ID (`mapeditor_create` fails if project exists).
- `measure-events.py <run> ... --out docs/evidence/...` extracts persisted
  metrics. Changelog validation:
  `python devscripts/changelog.py --validate <path>`.
- Root dev-loop / other runs: at handoff check root dev-loop was running active
  run `20261219_150122` (mode 31) and `build-wait` wakes were deferred because
  the daemon saw `building=true`/`batch_build_pending`; check
  `dev-loop.py --status` before launching and preserve unrelated runs.
- Tree compiles: generation 1392 built from the snapshot including this
  session's source edits; only docs/scenarios changed after that build.

## 7. Coordination state

- `issue-3d8e64aefe02`: proof records and task proofs appended; tasks
  `goblin-npc-crash-investigation` and `fresh-process-reopen-abrupt-exit` are
  done; issue remains open/unowned? check `issue show` for exact state and
  claim with `next --claim` if continuing. `issue-565902eed8a7` is `in_review`
  with remaining open task families.
- `agent-wake.py status` at handoff: daemon pid 28604; manual wake not yet
  queued by this handoff file (next agent should be started via the durable
  OpenCode wake adapter as required by `docs/specs/dev-loop/agent-context-handoff.md`).
- No query or message left unanswered by this session; other agents' leases
  were not touched/overwritten.

## 8. Known limits / do not claim

- Do not claim human visible/Gate 2 acceptance, authored NPC animation
  clip/template update proof, script safety, continuous Play/Pause,
  two-client live collaboration, RPG reward/inventory persistence, or final
  combined RPG acceptance until observed and pinned.
- Do not claim the `perfWriteSpikeReport` bound change was the crash root
  cause; it was hardening, and gen 1391 with that change still crashed.
- Keep `issue-3d8e64aefe02` open for the unproven remaining scope if the user
  requires all acceptance criteria; the specific editor-playtest crash and
  fresh-process reopen dialogue are proven fixed on gen 1392.
