# 2026-12-02T15:15Z — horde server tail: budgeted nav chunks, adoption cap, tick attribution

Agent: `horde-perf-3`. Task: continue
`docs/handoffs/2026-12-02-horde-perf-visibility-and-240fps-continuation-handoff.md`
from §4 (server lane first). Issue: `issue-8bfc1ca56222`.

## What changed

### gen 974 (built, debug)

- `src/npc/npc-nav-graph.{h,cpp}` — the global walkable-graph query no longer
  builds a whole chunk ring inside one fixed tick. Chunks missing from the ring
  are built only while the shared 8 ms per-tick graph budget lasts; the rest go
  into a deduped FIFO (`mPendingChunks`) drained by later queries. A ring is
  searched only when complete. New evidence `npc.nav.graph-deferred`
  (`deferred` / `drained`, pending, deferrals, waited_ticks, resumed_chunks).
- `src/npc/npc-navigator.cpp` — a deferred graph query is no longer treated as
  "no route": the cached route is kept and retried in 0.15 s instead of being
  dropped for the 2 s blocked-retry interval. New `npc.nav.update-cost` fires
  when a whole navigator update exceeds 20 ms, with graph/local/recast/other
  split (the existing `npc.nav.plan-cost` only covers ticks where a plan ran).
- `src/network/server.cpp` — host-level `players_ms`, `ice_ms` and `other_ms`
  added to `performance.server-tick-window` and `performance.server-tick-stall`
  (plus the 12 slowest-tick rows). Removed the fake zero
  `melee_actions_ms`/`physical_contact_ms`/`world_impact_flush_ms` fields: those
  variables were declared and printed but never assigned, so they always read 0
  and the phase-budget `contactMs` was always 0. Those phases are owned by the
  hot module and reported by `server.world-phase-window`.
- `docs/specs/performance/server-tick-budget.md` — §3 records the
  `npc.nav.graph-deferred` contract for lazy graph chunks.

### Pending gen 975 (source edited, NOT built)

- `src/network/server-npcs.cpp` — NPC roster adoption is capped at 8 actors and
  4 ms per tick; deferred actors are not inserted into `npcIdsAlive` and are
  adopted on a later tick. Evidence: `server.tick.spawn-amortized` (1 Hz) and
  one-shot `server.spawn.roster-ready` with `fill_ms`. This is the source of the
  measured 155.7 ms single-tick adoption.

## Evidence that motivated the change

Retained gen-971 run `20261202_132627` (ticks 0–8154, ~170 s), quiet host at the
time, 99 actors, `jugger_horde`, `dust2cyberiav4`:

- 19 `performance.server-tick-stall` records > 100 ms (the handoff listed 4), all
  NPC-owned. ~60+ per 10-minute gate run.
- `npc.nav.graph-query-cost` `chunk_build_ms` 669.7 ms (tick 0, 41 chunks),
  307.5 ms (tick 2038, 40 chunks), 51.7 and 45.6 ms. `npc.nav.plan-cost` shows
  `global_graph_ms` is the whole cost; local and recast are ~0.
- `npc.adoption.breakdown`: 99 actors adopted in one tick, 155.7 ms
  (spawn 53.5, profile 58.2, structured log 26.9, spawn resolution 15.4), then
  99 `npc.spawn-pose.checked` in the same tick and a 1001.8 ms tick next
  (`worst_actor` 688.5 ms on its first planner query). Repeats at tick 5218.
- Two first-use outliers: combat 194 ms (tick 6556) and a 552 ms pre-dash
  decision span (tick 7285, navigator 0.32 ms — not navigation).

## Build evidence

- gen 974, revision `0363d77d6be9af73a12e4ab2d95dcaf7c10e734946a2065cec8addbf0f498dc9`,
  DLL `build\game\generation-974\game-g974.dll`, debug (`-Og -g1`), status ok.
- Build 974: 4 sources compiled, compile 577.5 s, link 110.0 s, publish 50.2 s,
  total 12.5 min against a 300 s note budget (over-2x). Largest cause was host
  resource pressure: mean host CPU 99.3 %, minimum free physical memory 16 MB;
  the TUs were paging. Header fanout was 4 as measured.

## Measured results (3 min pinned runs, contended host 40–69 % CPU)

gen 975 run `20261202_153532`:
- server tick p50 21.6 ms, 42–49 Hz, last window 0/43 over 100 ms; 12 stalls.
- adoption amortized (`server.tick.spawn-amortized`, `roster-ready` fill 1235 ms —
  over the 1 s bound), graph chunk builds capped at 1–2/query (29.9 ms for 2
  chunks vs 669.7 ms for 41).
- But 651/314/295 ms roster-wave stalls. Root cause: the graph budget reset on
  the caller's `movementSimulationTick`, which the server never advances per
  NPC, so all 96 actors spent 7 ms in the same tick.

gen 976 run `20261202_154124` (wall-clock 16.667 ms budget window, adoption
budget 6 ms, guarded roster-ready):
- server tick **p50 17.37 ms**, p95 26.5, max 39.8; **52.9–58.6 Hz**;
  `over_100ms_count` 0 in the final window; 5 stalls in ~3 min (374/161/122/120/
  105 ms), all all-actor contention outliers (tick 388: AI 92.8 ms with worst
  actor only 17.8 ms = 0.94 ms/actor vs 0.12 ms quiet baseline).
- roster fill 638 ms (within 1 s); no roster-wave multi-hundred-ms tick;
  navigator max 37 ms (was 73).
- So 48–49 Hz / 19.72 ms on the gen-971 quiet host became 53–59 Hz / 17.37 ms
  under a 40–69 % loaded host: ~2.35 ms/tick, and the 100 ms tail went from 19
  stalls/170 s to 5 stalls/3 min.

Client (same run, focused=1 in every window; AttachThreadInput focus works),
136 windows, 77 drawn (near 0, mid 11, far 65), focused p50 ~21.4 ms loaded.
ms/frame: PlayerBody 2.47, NetworkEntities 2.36, RemoteEntities 1.91,
PlayerAnimation 1.45, EffectParts 1.17, Cosmetics 1.09, RemoteWeapon 0.90,
Swap 0.86, Audio::StartSound 0.85, EffectSystem::Update 0.69,
RemoteWeaponUpdate 0.64, Viewmodel 0.52, HitBursts 0.51, Shadows 0.44; top-20
17.65 ms/frame, omitted_self_ms 0.

## Not yet done / blocked

- No runtime evidence yet. A 10-minute acceptance run needs a quiet host; this
  machine has been at 96–100 % CPU with ~0.5 GB free (Roblox, FL Studio, VS Code
  and Defender), so no run was started and no performance claim is made.
- gen 975 (adoption cap) is blocked by the build gate: sustained host CPU >
  90 % makes auto-approval refuse. A request was filed; it needs a peer approval
  or an idle host. The source change is in the tree and is the next build.

## Next steps

1. Build gen 975 with `src/network/server-npcs.cpp` when the host is idle.
2. One quiet pinned 10-minute run on the new generation: expect
   `over_100ms_count == 0`, `npc.nav.graph-deferred` present and drained,
   `server.tick.spawn-amortized` present, then record `tick p50` against the
   16.667 ms gate and persist the numbers in `issue-8bfc1ca56222`.
3. If p99.99 still fails, the next measured lever is per-chunk cost (bucket the
   chunk triangles per column instead of scanning all chunk triangles).
4. Then the client lane: quiet focused run to re-rank owners from the complete
   scope list (gen 973 accounting is complete), zero-actor floor, instancing.
