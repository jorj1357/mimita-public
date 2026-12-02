# Handoff: make performance time visible, then drive jugger_horde to 60 Hz / 240 FPS

Date: 2026-12-02 (written after gen 971). Previous agent: `horde-perf-1`.
Next agent: pick a name (`horde-perf-<n>`), run
`agent-coord.py begin`, `sync`, then follow §3 → §6 in order.

Related: `issue-8bfc1ca56222` (horde perf), `issue-1bb242d61fb0` (journal volume),
`docs/handoffs/2026-12-02-horde-60hz-240fps-continuation-handoff.md` (program
history and per-phase numbers).
Specs: `docs/specs/performance/performance.md`,
`server-tick-budget.md`, `culling-and-work-avoidance.md`,
`perf-evidence-automation.md`, `perf-report-overlay.md`.

---

## 1. Goal, in gate form

Server, jugger_horde, 99 actors, 10-minute quiet run:
`server.tick.rate >= 59.9 Hz` in every 1 s window (first second excepted),
99.99 % of fixed ticks ≤ 16.667 ms, **0 ticks > 100 ms**.

Client, 99 actors replicated, window **focused**, same run:
every rendered frame ≤ 4.167 ms, max ≤ 8.334 ms, jitter ≤ 1 ms; report
`display_hz`/`measurement_class` (this host is 144 Hz → the result is the
render-rate engineering metric, not a visible-240 claim).

Both from one build/generation with `perf_report 2` on. Configuration is the
dev-loop **debug** build (`-Og -g1`) by the user's decision; release `-O2` is
unmeasured and must be labelled as such. Do not lower the gate; if the ceiling
is below it, record the ceiling and the largest measured scope
(`performance.md` §"Performance acceptance goals").

## 2. Measured state at handoff (gen 971; perf accounting verified on gen 973)

**Server is close.** Quiet host (no other agent build/test): tick p50
**48.4–49.0 Hz, tick_avg 19.72 ms** → **3.05 ms above the gate**. Per tick:
NPC AI 12.0 (physics 4.97 of which collision 4.08; decision span 3.46 with
navigator 1.29 inside it; sense 0.64; path 0.45; untimed tail 0.99); the rest
(~7.7 ms/tick) is non-NPC tick work and is **not yet attributed**.
Four ticks ≥ 100 ms were seen: 687 ms and 324 ms in `navigator` (ticks 1 and
2039), 553 ms in the pre-dash decision span (tick 7285), 194 ms in `combat`
(tick 6556). Those alone fail the 0-over-100 ms gate.

**Client is far.** Focused horde p50 ~**30 ms**; named CPU scopes 18.5 ms at
53.6 drawn; **~11 ms is outside every reported scope**. Base frame with **zero
replicated actors** is already **3.5–5.7 ms** p50 (p95 4.6–8.5), so culling
actors alone can never reach 4.167 ms. Owner order at 53.6 drawn (focused,
band 50–75): PlayerBody 2.56, NetworkEntities loop self 2.41, PlayerAnimation
2.18, RemoteEntities 2.13, Cosmetics 1.15, RemoteWeapon draw 0.95,
Audio::StartSound 0.88, Effects 0.82, RemoteWeaponUpdate 0.64, Viewmodel 0.63,
Shadows 0.48, PostActors 0.41 (~0.18 ms per drawn actor total).

**Why the 11 ms was invisible** (FIXED in gens 972/973 — see §3): the perf
tables dropped data and said nothing.
- `src/perf/perf-frame.cpp:79` `WindowScopeStats scopes[128]` fills at 128
  names; a frame has ~155–158 distinct labels, so **639–895 scope entries are
  dropped per 60-frame window** (`scope_entries_dropped` in the journal proves
  it). Late-frame labels (render/present) are the ones most likely lost.
- `src/perf/perf-accounting.h:15` keeps only the **top 16** self-time scopes
  per frame; the rest are `continue`d silently.
- The window journal event prints only the **top 24**
  (`kResourceWindowTopScopes`), `performance.report` only the **top 8**, and
  `perf_report 2` draws only **5** scopes with no screen-height clamp.
- Nothing reports an exact "timed vs untimed" total, so a truncated list and
  untimed code look identical.

## 3. Immediate task: complete, self-proving perf accounting (DONE, gen 973)

**Result:** `scope_entries_dropped` 0 (was 639–895/window), window
`scoped_self_ms + other_ms == frame_average_ms` exactly, per-frame
`scope_self_total_ms == root_accounted_ms` with `other_ms` 0.069–0.092 ms, and
`dropped_self_ms` 0.05–0.075 ms. **The client frame is fully accounted — there
is no ~11 ms of untimed code; that number was the report cap.** The overlay now
shows `TIMED / OTHER / DROPPED` above a screen-clamped list, so the summary can
never be pushed off-screen.

Consequence for the plan: the per-frame owner ranking in §2 was built from the
truncated top-24 rows and understates owners ranked below it. Re-rank on a quiet
focused horde run from the complete list (24 rows + `omitted_self_ms`) before
choosing the next client change. The rest of this section is the record of what
was done, kept so it can be re-applied to another table.

1. `src/perf/perf-frame.cpp`
   - `WindowScopeStats scopes[128]` → `[256]` (155 labels fit; keep
     `scope_entries_dropped` — it must reach **0** for the run).
   - `ResourceWindow`: add `double scopedSelfMs = 0.0;` and
     `int scopeNamesDropped = 0;`. In `accumulateResourceFrame`, add each
     scope's `selfMs` to `scopedSelfMs` **whether or not** it fits the table,
     and count names that could not be added.
   - `emitResourceWindowSummary`: emit `scoped_self_ms` (per-frame average =
     scopedSelfMs / frames), `other_ms` = `frame_average_ms − scoped_self_ms`
     (clamp at 0), `scope_names_used`, `scope_names_dropped`, plus existing
     `scope_entries_dropped`. Keep the top-24 row list; add
     `scopes_omitted` and `omitted_self_ms` for what the row cap hid.
2. `src/perf/perf-accounting.h`: `kMaxScopes` 16 → 64; add
   `double selfTotalMs`, `int droppedScopes`, `double droppedSelfMs`.
3. `src/perf/perf.cpp` `finalizeFrameAccounting` (~lines 373–413): accumulate
   `selfTotalMs` for every scope; when a scope does not fit the 64 slots, add
   it to `droppedScopes`/`droppedSelfMs` instead of silently continuing. Emit
   `scope_self_total_ms`, `other_ms` (`frame_ms − scope_self_total_ms`),
   `dropped_scopes`, `dropped_self_ms` in `performance.report`.
4. `src/perf/perf-overlay.cpp` `renderSampledPerfReport` (~line 46):
   - add a fixed summary line right under the SWAP/SLEEP/UNACCOUNTED line:
     `TIMED: %.2f  OTHER: %.2f  DROPPED: %d (%.2fms)`;
   - clamp drawing to the screen: `maxLines = (int)((uiScreenH() - y - 8.0f) / lineH)`,
     draw at most that many, then one final line `... N more`;
   - keep mode 2's 5-scope cap if wanted, but the summary line means the
     remainder is always visible. Never let the list push the summary
     off-screen (summary is drawn first).

Acceptance for this task: one horde run where
`scope_entries_dropped == 0`, `scope_names_dropped == 0`,
`dropped_scopes == 0`, and `scoped_self_ms + other_ms == frame_average_ms`
within 0.5 %. Then record in `issue-8bfc1ca56222` what `other_ms` turned out to
be and which scope owns it. If `other_ms` is still large, it is untimed code:
wrap the biggest unnamed stage next (likely present/GPU sync, HUD, or frame
pacing); do not hide it by widening a parent scope.

Build/run: §7. This is a `-request agent-build` (game-DLL source) with a build
note; `perf_frame`/`perf` sources are game module sources.

## 4. Then the server lane (3.05 ms + spikes, gate is reachable)

1. **Kill the ≥100 ms ticks** (gate-fatal): 687/324 ms navigator (ticks 1 and
   2039), 553 ms in the pre-dash decision span (tick 7285), 194 ms combat
   (tick 6556). Name the inner op (path/navmesh cold start, first-use parse,
   projectile trace) and bound it with work caps only. Target: 0 ticks > 100 ms.
2. **Attribute the ~7.7 ms/tick that is not NPC AI** (snapshot build/send,
   world streaming, player physics, logging). Add bounded sub-scopes to the
   fixed tick's top stages; then cut ≥1 ms.
3. **Collision 4.08 ms/tick** — candidates are already p50 2, so candidate
   reduction is dead. Target the ~18 µs/solve fixed cost (broadphase 5 µs +
   sweep 7 µs + setup) with scratch/pool reuse; `server-tick-budget.md` §6
   already authorizes "cached broadphase, scratch reuse, no allocations".
   Never cap substeps, never cut fidelity, validate a human player.
4. **Pre-dash decision span ~2.17 ms/tick** (decision 3.46 minus navigator
   1.29): weapon visit cycle (`npc.cpp` 1864–2525), commitment (2542), goal
   mapping (2765), traversal (3009). Split with two more marks, then fix the
   named block (the weapon cycle does per-tick string registry lookups).
5. If still short: navigator flow field (Director, 1–4 Hz planning) and the
   journal family rate cap (`issue-1bb242d61fb0`, ~640 events/s at 99 NPCs
   because probes are 1 Hz **per actor**; needs an observability decision).

Knock-on: `npc.phase-window` double counts — `decision_ms` contains
`navigator_ms` (same `npcSlowMark` from `npc.cpp:1799` to `:3319`). Read
`decision_nav_ms`/`decision_dash_ms` as cumulative prefixes:
dash = dash − nav, cover+state = decision − dash.

## 5. Then the client lane (the real distance)

The frame is now fully accounted (`other_ms` ~0.07 ms, gen 973), so every
millisecond is in a named scope and the work is pure named-CPU reduction.

0. **Re-rank owners** on one quiet, focused horde run using the complete window
   list (24 rows + `omitted_self_ms`). Do not reuse the §2 ranking: it came from
   the truncated top-24 and misses owners below it.
1. **Base frame 3.5–5.7 → ≤2.0 ms with zero actors** (per-frame allocations,
   UI/HUD, skybox reload, present path). Prerequisite: 4.167 ms is impossible
   while the empty scene averages at the budget.
2. **Instanced actor rendering** — one draw per model/material with per-instance
   transforms, per-model not per-actor uploads. At 54 drawn: PlayerBody 2.56 +
   NetworkEntities loop 2.41 + RemoteWeapon 0.95 + Cosmetics 1.15 ≈ 7.1 ms →
   target ≤1.5 ms.
3. **Band work**: 75–150 m actors (most of this horde: ~33 of ~51 drawn) get no
   shadow/outline/cosmetics; animation stride is already in (gen 966).
   Effects/audio caps (2.2 ms now).
4. **Consistency**: steady-horde max frame is ~246 ms today; the gate says every
   frame ≤ 4.167. Find and remove the spikes.
5. Acceptance, or a recorded ceiling. 144 FPS (6.94 ms) is the realistic first
   hard target; 240 at 99 visible actors in a debug build is a
   ceiling-report candidate on this host.

Realistic expectation: server 60 Hz is reachable (3.05 ms + 4 named spikes);
client 240 at 99 actors needs instancing plus a base-frame overhaul and may end
as a recorded ceiling.

## 6. Measurement protocol (mandatory)

- One build at a time, one visible test run at a time, **quiet host** (stop your
  own runs first: `--stop-test-run <run>`); past 29–37 Hz server numbers were
  host-contended and are not comparable.
- Run: `python devscripts/dev-loop.py --start-test-run --test-profile
  networking-validation --test-launch-mode 44 --test-map dust2cyberiav4
  --test-build-id 2026-12-02T11:50:21.385428Z --test-game-generation <gen>`
  (pin the current EXE artifact; gen = the new DLL).
- Analyse: `python devscripts/perf-watch.py <run>`; for per-frame work use the
  60-frame `performance.resource-window.scopes` events and **filter by
  `focused`** (join to `performance.fps` by wall time — focused ~30 ms vs
  unfocused ~16 ms; never compare across focus).
- Band-match on `client.actors.budget.npcs_drawn` (now also `near`/`mid`/`far`);
  per-call scope ratios are scene-independent, per-frame totals are not.
- Journals rotate at 100 MB and prune: **persist the numbers in the issue at
  measurement time**.
- Keep rule: keep a change only if its target metric improves ≥20 % and nothing
  else regresses ≥10 %; otherwise revert and record why.

## 7. Build and record commands

```
python devscripts/agent-coord.py begin --agent <you> --task "..."
python devscripts/agent-coord.py sync
python devscripts/agent-coord.py edit begin <file>
#  ... edit ...
python devscripts/agent-coord.py edit commit <file>
python devscripts/build-note.py --agent <you> --changes "..." --why "..." \
  --expected-seconds 300 --files <file> [--header-fanout N] --proof "..."
python devscripts/agent-coord.py build request --kind integration --issue \
  issue-8bfc1ca56222 --paths <files...> --why "..." --expected-seconds 300 --auto
python devscripts/dev-loop.py --request agent-build --build-request <id>
# wait for published generation, then PINNED visible run above
```

After every build read `game-generation.ready.postmortem` /
`.dev/build-timings/<attempt>.json` (phase seconds, slowest TUs, resource
pressure) and act on the largest cause. One note per independent change; several
notes may share one attempt.

## 8. Traps

- `perf_frame.cpp` journal messages have a hard **16 KB** payload; an oversized
  table arrives as `{"raw": ...}`. Add scalars first, rows second.
- Raising the accounting list is not free: `perf.cpp` inserts by sorted position
  → O(scopes × N) per frame. 64 is fine, 999 is a 0.1–0.3 ms measurement tax.
- `MAX_SCOPES_PER_FRAME` is 1024 distinct call-site captures and is **not** the
  limiter (measured max 158/frame). The 128 window-name table was.
- `npc.slow-update` only fires for actor-updates over budget; use it for spikes,
  not for averages.
- The agent-build approval race: approve then build; if the dev-loop says
  `request_rejected`, re-check the request status.
- Three agents showed `active` on the board but were stale since 2026-12-01 with
  no leases; do not treat a stale phase as an owner. `structured-log.cpp` has
  no lease now.
- `display_hz`/`measurement_class` exist since gen 966; `npcs_active` in
  `performance.fps` is the client-local NPC system (reads 0–5 with 99 actors) —
  use `client.actors.budget`.

## 9. Guardrails

- No fidelity cuts: no lower tick rate, no capped substeps, no dropped contacts,
  no near-field quality reduction, no lowered visual settings.
- Client stays non-authoritative; hit validation untouched.
- Acceptance runs are focused and on a quiet host; record competing processes.
- One checkout, one branch, one dev-loop; no worktrees/lanes.
- Do not leave the tree unbuildable; fix the minimal cause if another agent's
  file breaks the build and record what you changed.
- Stop only your own runs.
- Visual checks (LOD stepping at 25–150 m, 150 m far-cull pop-in) are still
  human-pending; do not claim them from journal data.
