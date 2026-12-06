# Lane A — automated 60 Hz / 240 FPS acceptance gate

- Recorded: 2026-12-06 UTC
- Lane owner: `perf-gate`
- Program umbrella: `docs/handoffs/2026-12-06-performance-program-master.md` (Agent 3, `infra-evidence`)
- Primary issues: `issue-067bf728d818` (server rate), `issue-8bfc1ca56222` (60 Hz / 240 FPS history)
- Read first: `AGENTS.md`, `docs/ROUTER.md`, the program master, then this file
- Repo: `C:\mimita-v9`, branch `codex/creative-studio`, HEAD `00d731575221effe0cfd1f3b83ca7d8367f6f69f`
- Published game DLL: generation **1065**
- The working tree carries other agents' uncommitted changes. Do not revert or claim them.

## 0. Position in the four lanes

This is one of four continuation lanes under the same program:

- **Lane A (this file)** — acceptance gate and report.
- Lane B — `docs/handoffs/2026-12-06-lane-b-npc-arrival.md` (Payload NPC arrival).
- Lane C — `docs/handoffs/2026-12-06-lane-c-server-tick.md` (server tick cost + telemetry).
- Lane D — `docs/handoffs/2026-12-06-lane-d-client-ai.md` (client AI controller).

These lanes do not create a second program or a second dev-loop. The program master remains the umbrella; each lane is a file-level lease under one of its three owners.

## 1. Mission

One command must answer, repeatably and durably:

> Did the current build hold 60 Hz on the authoritative server and 240 FPS on the
> client for the canonical scene, and if not, which owner phase/function failed?

It must run after every change, not require a human to read a journal, distinguish "measured a dip" from "evidence is invalid", and persist a report after journals are pruned.

User intent (paraphrased, 2026-12-06): run the test each time; if it dips below 60 Hz or the 240 FPS target, do something different — name the specific function and make it more efficient.

## 2. Reconciliation with the program (do this before editing)

The program master assigns `devscripts/**` to Agent 3 (`infra-evidence`). This lane is a continuation of that owner, not a competing one:

- Announce yourself as `perf-gate` (lane) under owner `infra-evidence`.
- Lease each file with `agent-coord.py edit begin <path>` before writing.
- Do not edit files Agent 3 is actively editing; check `agent-coord.py board` and the leases.
- If the master's Agent 3 needs `devscripts/**` at the same time, serialize: one of you holds the lease, the other waits or amends.

You need no game build for Python/spec changes. If you touch `src/perf/perf.cpp`, that is a cross-lane change; use `edit propose` and notify the owner.

## 3. What already exists (verified)

- `devscripts/perf-goal-gate.py` (40 KB) enforces: 60 s common window, every 1 s rate window in 59.9–60.1 Hz, every raw tick ≤ 16.667 ms, every raw frame ≤ 4.167 ms, ≥ 14,400 frames, uncapped (`max_frames = 0`), focused, visible and non-minimized window observations, no headless args, continuous frame/tick/rate sequences, and NPC spawn/movement/pursuit/combat events. Status: PASS (0), FAIL (1), INCONCLUSIVE (2).
- Self-test run read-only on 2026-12-06: `python devscripts/perf-goal-gate.py --self-test` → `PASS (16 failure mutations rejected)`.
- It is **Juggernaut-Horde only**: `analyze()` rejects modes without `juggernaut` / `jugger_horde` (around line 448).
- It is **manual**: the dev-loop test-run finalizer does not call it, and nothing samples the visible window for the whole run.
- Journals are pruned quickly. A 4-minute payload run from 2026-12-06 14:16 lost both journals within hours.
- `server.tick.rate` and raw `tick_samples` live in `src/network/server.cpp`, which compiles into the **EXE**, not the hot DLL. A DLL-only build cannot prove 60 Hz.

## 4. Boundary

Owns:

- `devscripts/perf-goal-gate.py`
- `devscripts/performance-scenes.json` (new)
- `devscripts/scenarios/payload_npc_perf_gate_v1.json` (new)
- `devscripts/perf-attribution.py` (new, or a subcommand of the gate)
- a minimal additive post-run hook in `devscripts/dev-loop.py` (coordinate with Agent 3)
- `config/invariants/performance.json` (optional, new)
- rule/wording edits in `docs/specs/performance/perf-report-overlay.md`, `performance.md`, `server-tick-budget.md` (coordinate with Lane C)
- this lane's issue record and changelog

Must not edit:

- `src/npc/**`, `src/network/server.cpp`, `src/combat/**` (Lane C, under `npc-server-perf`)
- `src/npc/npc.cpp`, `npc-navigator.cpp`, `npc-traversal.cpp`, `server-gamemode.cpp`, `server-npcs.cpp` (Lane B)
- `src/actor/player-ai.*` (Lane D / `client-perf`)
- client render files (`client-perf`)

## 5. Rule trace (mandatory)

Do not invent a second acceptance rule. The behavior is already owned:

- `R-PERF-CLIENT-240-01` in `docs/specs/performance/performance.md:96` owns the client per-frame gate.
- `R-NPC-SERVER-60HZ-01` in `docs/specs/npc-behavior/npc-brain.md:80` owns the server fixed-tick production gate (≥59 Hz on the 24-actor payload scene, `server.tick.catchup` absent).
- `R-NPC-TICK-WINDOW-01`, `R-NPC-RELEVANCE-01`, `R-SERVER-PROJECTILE-01` own the phases the gate reports.

The gate tool may add a tooling rule `R-PERF-GATE-01` for its own PASS/FAIL/INCONCLUSIVE report shape, but it must reference the two behavior rules above and must not restate or weaken their numbers. If you add it, put it in `perf-report-overlay.md` with `Status`, `Applies`, `Owner`, `Supersedes`, `Last reviewed`, `Numbers`, `Good events`, `Bad events`, `Falsifier`.

- Numbers, config-owned: 59.9–60.1 Hz, 16.667 ms, 4.167 ms, 60 s, 14,400 frames, 0 dropped steps, 0 simulation drift.
- Good events: `perf.gate.pass` (scene, run_id, exe_build_id, dll_generation, window_s, min_hz, max_hz, max_tick_ms, max_frame_ms, frames, ticks).
- Bad events: `perf.gate.fail` (`owner_phase`, `owner_function`, slowest ticks/frames), `perf.gate.invalid` (`reason`: headless, capped, unfocused, minimized, stale_exe, host_contention, sample_gap).
- Falsifier: every good event fires while a human or independent clock sees a dip; or PASS from fewer samples than required.
- One sampled source per quantity: server rate only from `performance.server-tick-window` raw `tick_samples` + `server.tick.rate`; client FPS only from `performance.fps` raw `frame_samples_ms`. Never recompute from `PERFORMANCE_FRAME`, `performance.resource-window`, or wall-clock loops.

Every build note, changelog, and touched source header carries `R-PERF-GATE-01`.

## 6. Work plan

### A1 — Read

`perf-goal-gate.py`, `perf-report-overlay.md`, `performance.md`, `server-tick-budget.md`, `docs/specs/dev-loop/continuous-evidence-and-regression-loop.md`, `docs/specs/dev-loop/dev-loop.md`, and the 2026-12-05 Horde gate changelogs.

### A2 — Scene-independent gate

- Add `--scene <id>` reading `devscripts/performance-scenes.json`.
- Scenes: `payload-mimita-pipes-24` (launch mode 33 or 21 until mode 79 is fixed; 24 NPCs), `horde-99` (existing behavior), `idle-control` (0 NPCs).
- Replace the hard-coded Juggernaut mode check with per-scene `required_mode`, `required_events`, `min_npcs`, `max_npcs`, `gameplay_events`.
- Keep all existing checks and the 16 self-test mutations; add scene-config mutations.

### A3 — Visible-window sampler

- `--watch-visible --interval 1` appends `visible-window-checks.jsonl` for the run duration using read-only Win32 window queries (no focus, no control).
- Record `observed_utc`, `pid`, `window_visible`, `minimized`, `window_title`.
- A gap over 1.5 s invalidates the run.

### A4 — One command

- `payload_npc_perf_gate_v1.json`: launch the payload scene, wait active, warm 10 s, run 60 s with the client AI active, stop.
- Dev-loop post-run: run the gate, write `<run>/perf-goal-gate.json`, emit `dev-loop.perf-gate.<status>` with the report path, return the gate exit code.
- A missing measurement must never become PASS.

### A5 — Attribution report

Write `<run>/perf-attribution.json` and print one human line. Map failure to owner:

| Signal | Owner | Next probe |
|---|---|---|
| `npc_avg_ms` dominant | Lane B/C | `npc.server-phase-window`, `npc.phase-window`, `npc.tick-cost`, `npc.nav.recast-query-breakdown`, `npc.nav.graph-query-cost` |
| `projectile_avg_ms` dominant | Lane C | `server.projectile.tick-cost` (live, steps, skipped, entity candidates) |
| `contact_weapon_avg_ms` dominant | Lane C / physics | pair candidates per tick |
| `snapshot_avg_ms` dominant | Lane C | snapshot size/dirty counts |
| `gamemode_avg_ms` dominant | Lane B | `server-gamemode.cpp` objective/guard-plan work |
| `other_ms` large | unknown | missing scope; add one |
| low Hz, phases small | server loop owner | `performance.server-loop-window` loop vs sleep |
| any `dropped_steps` | never a pass | catch-up hides slowness |
| client frame fail | `client-perf` / Lane D | `performance.resource-window` scopes, largest first |
| p50 fine, max bad | spikes | raw `frame_samples_ms`, `slowest_ticks`, allocations, shader compile, logging |

Invalid evidence first: headless, `max_frames != 0`, unfocused, minimized, stale EXE, sample gap, other MiMITA runs or host CPU > 90 %, active build.

### A6 — Prove the gate

1. Self-test PASS.
2. One known-bad run must FAIL, not INCONCLUSIVE.
3. One valid payload run must be INCONCLUSIVE or FAIL with a named owner until B/C/D finish, then PASS.
4. Persist the reports and link them from the issue and changelog.

### A7 — 240 FPS

Run the payload scene at `max_frames = 0`, focused. On a 144 Hz display the result is `visual_144`/engineering and must not be reported as visible 240. Report the largest `performance.resource-window` scope and hand the fix to `client-perf`; do not edit its files.

## 7. Evidence contract

Good: `perf.gate.pass` once per evaluated run with scene/run/EXE build/DLL generation/SHA/window/min-max Hz/max tick/max frame/counts; `dev-loop.perf-gate.pass` with the report path.

Bad: `perf.gate.fail` with owner phase/function and up to 12 slowest ticks/frames; `perf.gate.invalid` with reason; any PASS with `dropped_steps > 0`, missing raw samples, or a gap.

Persist `<run>/perf-goal-gate.json`, `<run>/perf-attribution.json`, `<run>/visible-window-checks.jsonl`, and copy the report to a durable artifact. Journals are pruned.

## 8. Build / run protocol

- `agent-coord.py begin --agent perf-gate --task ...` (or the program's session) and `sync` at each phase boundary.
- `edit begin` per file; `edit commit`/`edit abort` when done.
- No game build needed for Python/spec work. If `src/perf/perf.cpp` is required, coordinate with `client-perf` and use the approved build path.
- One build at a time; never a second dev-loop; never `build.py` or a compiler.
- Test runs visible, pinned generation, no headless proof.
- After a build, read the postmortem and append the measured cause to the issue.

## 9. Coordination

- Create one issue: "Automated 60 Hz / 240 FPS acceptance gate for the canonical payload scene" with full fields and links to `issue-067bf728d818` and `issue-8bfc1ca56222`.
- Message B, C, D with the report path on the first payload evaluation.
- Coordinate the dev-loop hook with Agent 3 (`infra-evidence`), who owns `devscripts/**`.
- Ask once with exact evidence if blocked; then apply the liveness rule.

## 10. Do not

- Do not change thresholds to pass.
- Do not accept Horde-only as payload proof or a DLL-only build as 60 Hz proof.
- Do not infer FPS/Hz from wall-clock or missing samples.
- Do not start a second dev-loop, compiler, `build.py`, or override `MIMITA_BUILD_OVERRIDE`.
- Do not edit another lane's files to unblock yourself.

## 11. Handback

Changelog with Decision record: problem/evidence, options and rejected alternatives, chosen option, falsifiable check, exact commands, persisted report paths, issue links. `python devscripts/changelog.py --validate <changelog>` must pass. State PASS/FAIL/INCONCLUSIVE as measured.
