# Survive the Disasters: disaster primitives runtime, Avalanche, Jason + fog

Date: 2026-12-03. Agent: `survive-disaster-primitives`. Issue:
`issue-18d36b1868bd`. Handoff:
`docs/handoffs/2026-12-03-survive-disaster-primitives-handoff.md`.

## What was asked

User, verbatim:

> yes thats fine  just coord with other agnets to see who owns what, implemenet

Follow-up user rule, verbatim:

> if u are waiting for a build, never wait, how to put that in agent
> instructiosn like for opencode in sepcific, let a sub agent run and then when
> teh event fires it will alert u , instaed of u waiting for it
>
> put that in agents md and as an issue for agents to figure out how to make ti
> better bc its a hack fix for right now

## What changed

### New primitive runtime

- `src/gamemode/disaster-primitives.{h,cpp}`: the five hooks
  (`Validate`, `Begin`, `Tick`, `End`, `Report`), a self-arming lifecycle, and
  the first compiled primitive set:
  - `spawn_physics_body` through the existing `PhysicalEntitySystem` (dynamic,
    server-simulated, replicated; sphere/box; mass/density, friction,
    restitution, damping, spawn region, velocity, lifetime).
  - `contact_damage`: fixed-tick body-vs-actor capsule query, `(body, actor)`
    contact episodes, momentum damage, knockback, damage interval, one visible
    effect per accepted contact, separation end.
  - `spawn_npc`: runtime Jason through the shared `NpcSystem` +
    `finalizeServerNpcSpawn`, role `vs_jason_jason`, behavior
    `vs_jason_chase`, hostile team, cleanup.
  - `fog`: per-disaster environment override, broadcast to all clients,
    restored at end.
  - `cleanup`: removes every runtime body/NPC, verifies orphans, reports
    `disaster.cleanup.done`.
  - Budget, invalid-entry, orphan, duplicate-suppression and tick-overrun
    evidence.

### Disaster package catalog

- `src/gamemode/disaster-package.{h,cpp}`: scans
  `config/disasters/<catalog>/<id>/config.json` (folder wins over a single
  file), validates schema 2, duration, primitive types, budgets, contact
  factors, and environment. A bad package is skipped and reported; it never
  takes down the mode pack.
- `src/gamemode/mode-pack.{h,cpp}`: `disaster_catalog` field and an append of
  validated catalog packages to the pack's `disasters[]` so the existing
  deterministic selector can pick them.
- `config/disasters/survive/avalanche/config.json`: 30 falling 2.5 m snow
  spheres, 1200 kg, ~60 m/s, restitution 0.25, contact damage `0.007 * mass *
  speed` (~500 on a clean hit), 40 s lifetime.
- `config/disasters/survive/jason_fog/config.json`: one Jason + black fog
  (2 m/10 m, fade in/out) + cleanup.

### Replication and presentation

- New packet ids 84/85: `PACKET_DISASTER_WORLD_EFFECT` and
  `PACKET_DISASTER_ENVIRONMENT`, reliable, with client handlers in
  `multiplayer-tick.cpp`.
- `src/gamemode/disaster-environment.{h,cpp}`: client fog override singleton
  with fade in/out; `render-world-mesh.cpp` applies it over map/mode fog;
  `engine-tick-render.cpp` advances the fade; map change resets it.
- `physical-entity-replication.cpp` + `multiplayer-physical-entities.cpp`:
  reserved bit 8 carries `collidesWithActors=false` so a hazard body stays
  non-solid on the client mirror too.
- Packet registry/ledger regenerated with
  `devscripts/packet_registry_codegen.py` (82 packets; codegen check passes).

### Coordination / integration

- Handshake with `survive-core`: core owns the `server-gamemode.cpp` call sites
  (Begin at GO, Tick in ACTIVE, one RESULTS cleanup tick, Validate in
  `prepareSurviveRound`). A temporary `simulateSharedNpcs` hook was removed to
  avoid double-ticking; the runtime remains idempotent and self-arming.
- Build self-repair: `server-gamemode.cpp:3378` compiled with an unqualified
  `DisasterDefinition`; fixed minimally to
  `MimitaGamemode::DisasterDefinition` in the core-owned file and recorded in
  the issue.

### Test-startup workaround

- Applied rl-controls' `proposal-f260a70d3a67` to `src/network/server-npcs.cpp`:
  `MIMITA_NPC_NAV_PREWARM=0/false` skips the async Recast prewarm so a test
  server does not stall after `npc.navmesh.prewarm result=started`. Default
  behavior is unchanged; the skipped event reports `prewarm_disabled`.
- `devscripts/dev-launch-modes.json` mode 78 (survive core loop) sets that env,
  matching mode 60's existing workaround.
- The dev-loop daemon was restarted once so it re-read the updated launch-mode
  file: old daemon pid 2848, new daemon pid 9116; no game pair was running at
  the time, so nothing was replaced.

### Build-wait workflow (temporary hack)

- `AGENTS.md` gate 5b now forbids the main agent from waiting on a build and
  names the OpenCode mechanism: launch a background subagent with the `task`
  tool and use its completion notification as the wake event.
- `issue-15e04a1c9d6e` records the first-class replacement: a durable
  build-completion event that wakes the requester with build id, generation,
  status, first error, postmortem, and artifact, exactly once.

## Evidence

- Source: the files above.
- Packet preflight: `python devscripts/packet_registry_codegen.py --check` →
  `ok packets=82`.
- Build `game-dll-20261203T204714990083Z-57450b` (gen 998): compile clean for
  `server-gamemode.cpp` (49.4 s); link failed on unrelated rl-controls
  seat-policy symbols (global refs vs `MimitaNet::` definitions). My disaster
  files were cache-fresh in that attempt; no disaster compile error was named.
- Earlier build `game-dll-20261203T201554145956Z-e5653c` timed out at 1080 s
  after compiling 534+ of 664 TUs under host saturation (CPU 83–100 %, min free
  ~352 MB).
- Postmortems: `.dev/build-timings/game-dll-*.json`.
- Build-friction evidence: queue waits up to 385.8 s; compile 451.5 s vs link
  5.8 s; slowest `server-packets.cpp` 283.2 s.

## Runtime proof status (leave-open, not claimed)

- Gen 1005 startup workaround works: `npc.navmesh.prewarm` allowed and
  `server.policy.recast.prepare-skipped` both logged; server reaches
  `network.server.local-gameplay-ready` and loads both disaster packages.
- A no-NPC server run survived >60 s in `survive_disasters`.
- Every run that spawns the startup NPC then crashes on the first tick:
  `0xc0000005` write at `0x0`, `game-g1005.dll+0x9a2f9b`, stack through
  `GetMimitaNpcPerceptionModuleAPI` / `GetMimitaNetworkPolicyModuleAPI`.
  Identical offset on runs `213957` and `214724`. Crash reports under
  `.dev/crashes/20261203_214724/` and `.dev/crashes/20261203_213957/`.
- No `survive.*` or `disaster.*` runtime event has ever been emitted; 0 rounds.
- `shot-and-swarm-2` has build request `build-request-d5c20c22f648` to enable
  off-thread prewarm while the sync bake stays skipped, intended to clear the
  first-tick crash. A watcher will launch and collect evidence when it
  publishes. Until then the primitives remain compiled but unproven.

## Issue audit and canonical names (2026-12-04)

- Manual-join evidence: run `20261203_230922` (gen 1012, server 11612, client
  19284) played ~46 minutes and reached disaster 37; client was Connected with
  `local_player_id=1` and 390k packets. Avalanche selected and began, with 14
  `disaster.primitive.spawn` spheres (mass 1200, radius 2.5, velocity -60), no
  crashes.
- `issue-d073a0da3e34` re-scoped **HARNESS-ONLY** (manual join works; scripted
  test client never sends hello) and priority lowered to normal.
- `issue-0c119b52445f` marked **LIKELY-FIXED** (no crash on gen 1012; one fresh
  NPC run still needed). `issue-285dfe0720b5` is already **DONE** via cache
  repair. `issue-15e04a1c9d6e` remains **STILL-ACTUAL**.
- New meta issue `issue-862af3eb9ad9`: stale issues require current-generation
  repro identity (generation, run ID, journal, date) and a revalidation label.
- New `docs/architecture/naming/canonical-names.md` fixes ids, display names,
  events, packets, files, lanes, and deprecated aliases. Linked from
  `docs/ROUTER.md`, `AGENTS.md`, and the disaster-primitives spec. Naming issue:
  `issue-3df695f8994a`.
- New `issue-b2f29f2f7bac`: invalid selected disaster is logged but still runs
  (`server-gamemode.cpp:3423-3434`).

## Still needed (not claimed as done)

- A shared build that publishes a generation containing the post-commit edits.
- Isolated `survive-core` server/client run across enough rounds to observe
  Avalanche and Jason: `disaster.primitive.spawn`, `disaster.contact.begin/
  damage/end`, `disaster.environment.apply`, `disaster.cleanup.done`, zero
  `disaster.primitive.orphan` / `disaster.contact.duplicate`.
- Core gap flagged: an invalid/over-budget selected disaster is logged but not
  skipped in `server-gamemode.cpp`; owned by `survive-core`.

## Human review still needed

- Visual acceptance of the falling spheres, contact spark/snow burst, Jason
  chase, and black fog on a real client, plus whether the Avalanche tuning is
  fun rather than instantly lethal.
