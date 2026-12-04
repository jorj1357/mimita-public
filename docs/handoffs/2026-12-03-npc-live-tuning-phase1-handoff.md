# NPC live tuning Phase 1 — handoff (2026-12-03)

Status: source/config/spec implementation done; build in progress; runtime proof pending.
Owner at handoff: `npc-tuning-build`.
Tracking issue: `issue-efeaa9effcc3` — “NPC behavior numbers are live-editable and NPCs navigate vertical objectives and varied movement”.

## What is implemented

- `docs/specs/npc-behavior/npc-behavior.md` now states the permanent rule:
  decision logic in C++; every tunable gameplay number in JSON; hot-reloaded.
  It includes the human JSONC editing contract, Phase 1 literal scope, startup
  missing-tier rule, literal-gate baseline, `npc.technique` / `npc.drop-step`
  evidence, and the 3D level-aware arrival rule.
- `docs/specs/npc-behavior/npc-tuning-inventory.md` is the Phase 1 checklist.
- `config/behavior-profiles.json` has `skill_tiers` (elite, ultra_elite,
  advanced, intermediate, beginner, idle) and per-tier `techniques`.
  `ultra_elite` starts at dash optional_chance 0.15 / cooldown 8 s, bhop start
  0.03, rocket optional 0.02.
- `config/npc-difficulty.json` has the global `techniques` fallback (dash,
  bhop, air_strafe, slope_launch, down_dash, rocket_jump, navigation, traversal).
- `src/npc/npc-technique-tuning.h` defines the typed reader.
- `src/npc/npc-behavior.cpp` loads tier definitions from JSON, no longer carries
  tier numbers in `applySkillTier`; `resolveNpcBehavior` resolves profile > tier
  > global > struct defaults.
- `src/npc/npc.cpp`, `npc-traversal.cpp`, `npc-combat.cpp`, `npc-navigator.cpp`
  read the resolved technique values for optional dash, bhop, air strafe, slope
  launch, down-dash, rocket jump, arrival tolerances, probes, and traversal
  gates.
- `npc.technique` emits the chosen technique with config revision and resolved
  chances.
- 3D navigation: planar + vertical arrival, path endpoint level check,
  `findDropStep`, climb/drop step selection, final vertical node retention, and
  `npc.nav.level-mismatch`.
- `devscripts/npc-tune.py` is the comment-preserving JSONC writer
  (`show`, `set`, `validate`, `--self-test`). Real-file nested edit preserved
  comments.
- `devscripts/check-npc-tuning-literals.py` and
  `config/coverage/npc-tuning-literals.json` are the Phase 1 literal gate and
  baseline.

## Build state

- Current approved request: `build-request-c49f6db83295`.
- Attempt `game-dll-20261203T211928217032Z-3c42fa` **published generation 1001**
  (`build/game/generation-1001/game-g1001.dll`, exit 0). `server-npcs.cpp`
  compiled (94.0 s) after the targeted cache move; total 134 s, no compile/link
  errors. This is the build that must be used for the next runtime attempt.
- Generation 1000 published but **crashed at startup** with `0xC0000374`
  STATUS_HEAP_CORRUPTION during NPC world/navmesh prewarm. Six runs on
  2026-12-03 share the signature. The build that published gen 1000 compiled
  only 2 objects; `server-npcs.cpp` (which constructs `std::vector<Npc>`) was
  skipped even though `npc.h` changed. Stale `Npc` layout is the leading cause.
  The seven `server-npcs` object/dependency cache pairs were moved to
  `build/game/objects/b10e3a31b3ae8637/server-npcs.bak-20261203T211901Z` to
  force a clean rebuild. This was a cache repair, not a source edit.
- Prior attempt `game-dll-20261203T204714990083Z-57450b` failed at **link**:
  - `serverRequestPlayerCarSpawn(unsigned int)`
  - `isVehicleArenaMode(std::string const&)`
  - `serverResetSeatPolicyForPlayer(unsigned int)`
  - all three are defined in `src/network/vehicle-networking.cpp:1337-1366`.
  - That TU compiled (276 s) but its object was missing from the link set;
    this matches `docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md`.
  - Postmortem: `.dev/build-timings/game-dll-20261203T204714990083Z-57450b.json`
    (compile 451.5 s, link 5.8 s, min free RAM 301 MB, mean CPU 86%).
- Self-repair action: `proposal-4a15dfe82692` to `rl-controls` proposed a
  one-line comment at the top of `vehicle-networking.cpp`. The owner did not
  respond within the 10-minute liveness window and the source lease remained
  active, so the source was not edited. Instead, the five matching
  `vehicle-networking` object/dependency cache pairs were moved to
  `build/game/objects/b10e3a31b3ae8637/vehicle-networking.bak-20261203T210936Z`.
  This forces that TU to recompile without wiping the whole object cache.
  The new attempt `game-dll-20261203T211007152212Z-dd6fb2` must prove the three
  symbols now link.
- Previous attempts failed on unrelated shared-tree work:
  - `game-dll-20261203T203619387583Z-f311cf` — `npc-navigator.cpp`
    `nav.traversal` typo (fixed by this task).
  - `game-dll-20261203T204446874916Z-13c014` —
    `src/network/server-gamemode.cpp:3378` unqualified `DisasterDefinition`.
    Another agent fixed it to `MimitaGamemode::DisasterDefinition`; the file is
    leased by `survive-core`.
- The next build must include the same NPC request paths and the vehicle TU
  rebuild. Do not start a second build while one is approved/queued/building.

## Runtime blocker (critical, shared)

Generation 1001 is published but the pinned mimita-pipes TDM run
`20261203_212447` died with `3221226356` = `0xC0000374` STATUS_HEAP_CORRUPTION.
The server journal stops at `npc.navmesh.prewarm` result=started
(triangle_count=17622), before `network.server.local-gameplay-ready`. Generation
1000 run `20261203_211317` has the same signature. Recompiling
`server-npcs.cpp` did not fix it.

This is tracked as critical issue `issue-285dfe0720b5` (“Server startup hangs
after npc.navmesh.prewarm started in every mode”). It blocks every gameplay
run and every runtime proof, not only this task. Do not remove the prewarm or
change another owner's recast code without the NPC owner's decision.

### 2026-12-03 22:01Z update: prewarm fixed; adoption crash remains

The two stale `recast-navigation` object/dependency pairs were moved to
`build/game/objects/b10e3a31b3ae8637/recast-navigation.bak-20261203T215735Z`.
Build `game-dll-20261203T220042478746Z-32b4cd` published generation 1007 and
compiled `recast-navigation.cpp`. The prewarm stall is gone: the journal now
shows `npc.navmesh.prewarm` started → `allow_recast_prewarm=true` →
`server.policy.recast.prepare-skipped`, then continues through spawn resolved,
roster, avatar selection, and ICE startup.

The run still does not reach gameplay. It crashes at
`game-g1007.dll+0x84e24e`, which resolves to `adoptNewServerNpcs` at
`server-npcs.cpp:708` (the `n.id == kv.first` comparison). That is the separate
known adoption crash, tracked as `issue-867117dc2f01` and actively discussed by
`survive-core`/`shot-and-swarm-2`. The leading cause is the same object-cache
incoherence: not every `npc.h`/`npc-behavior.h` dependent was recompiled, so
`Npc`/`BehaviorProfileDefinition` layouts can differ across objects.

Repair performed: all object/dependency pairs whose `.d` names an affected
`npc.h` or `npc-behavior.h` dependent were moved to
`build/game/objects/b10e3a31b3ae8637/npc-header-dependents.bak-20261203T221219Z`
(101 sources, 200 object ids, 400 files). Build note `36f0858e53a5` and request
`build-request-a05f76e11f9a` are queued for one coherent rebuild. A background
agent is waiting for the shared build slot, then will build and run pinned
mimita-pipes TDM. Do not start a competing build while `survive-core` has one
active.

## Next steps

1. Resolve `issue-285dfe0720b5` (prewarm heap corruption) or obtain the NPC
   owner's decision to skip/bound the prewarm for proof runs.
2. Once a server reaches `network.server.local-gameplay-ready`, use generation
   1001 or newer and run the pinned mimita-pipes TDM test.
3. Extract `npc.movement-metric`, `npc.technique`, `npc.rocket-jump`,
   `npc.slope-launch`, `npc.nav.level-mismatch` with
   `devscripts/measure-events.py --out ...`.
4. Compare with baseline run `20261203_181844` (dash 299–450/min, bhop
   5–20/min, air gain 0–11 m/s, 0 rocket jumps in sample).
5. Run a live JSON edit through `devscripts/npc-tune.py set ...` and confirm the
   next `npc.technique` uses the new value without a rebuild.
6. Update `issue-efeaa9effcc3` with the pinned run and numbers.

## Runtime evidence (generation 1009)

The coherent rebuild published generation 1009 and fixed the adoption crash.
Run `20261203_223110` was online for 319 s on mimita-pipes TDM with 9 NPCs,
zero crashes, and live evidence:

- `npc.technique` 21,815 samples: air_strafe 6003, walk 5873, down_dash 4080,
  dash 3102, slope_launch 1500, bhop 821, jump 436. Dash ~14%, not dominant.
- movement medians: dash 164/min, bhop 23/min, down-dash 100/min, air-strafe
  gain 6.85 m/s, jump 42/min.
- `npc.nav.level-mismatch` 109, `npc.drop-step` 141, `npc.climb-step` 23;
  samples show 33–44 m vertical deltas and drop targets 4–10 m below the pipe.
- server tick latest p50 6.58 ms, p95 17.84 ms, max 42.10 ms, 0 stalls >100 ms.

Rocket jump was still 0 because the configured optional chance was not wired.
Build request `f54e78dc3a5c` adds that wiring and sets ultra_elite optional
chance to 0.06; the final proof run also performs one live JSON edit.

### 2026-12-03 23:10Z update: rocket loadout and writer fix

Generation 1011 compiled the optional rocket-jump wiring, but the proof run
still emitted zero `npc.rocket-jump`. Root cause: `elite_npc` had no
`weapon_set`, so the role resolver fell back to `{revolver, nothing}` and no
NPC could ever hold a rocket launcher. `config/roles.json` now gives
`elite_npc` the authored `elite_arsenal` set. `ultra_elite`
`rocket_jump.optional_chance` is back to the spec default 0.02.

`devscripts/npc-tune.py` profile-level `set` was also broken: every non-final
profile object in the `profiles` array ends with `},`, and the isolated text
was parsed with the comma. `find_named_object` now strips the trailing comma;
the self-test has two profiles so the first-profile path is covered.

A new pinned mimita-pipes TDM run is starting on generation 1011 to prove at
least one rocket jump, confirm `elite_arsenal` in the roster records, and do one
profile-level live edit (`tdm_ultra techniques.dash.optional_chance`) without a
rebuild.

### 2026-12-03 23:55Z update: avoid header churn; use min_health

The literal gate caught the `+ 20.0f` health margin in `npc.cpp`. Adding a new
`health_margin` field to `npc-technique-tuning.h` forced a 95-source header
rebuild; that build attempt (`game-dll-20261203T232456303034Z-e250cd`) timed out
at 1086 s under 97.8% host CPU and published nothing.

The final patch is smaller: the optional gate uses `rocket_jump.min_health`
directly, and `ultra_elite` now sets `min_health: 65` (normal profiles keep 45).
No header or parser change remains; only `npc.cpp` and the two config files
differ from generation 1012. The literal gate passes.

Build `build-request-34d3a055e26c` (note `5805d4e73186`) published generation
1014 (attempt `game-dll-20261203T234658684512Z-4ad877`) in 162.2 s. `npc.cpp`
compiled in 56.5 s; the 94-dependant header fanout did not rebuild. Two leftover
network TUs from the timed-out attempt also compiled. The final proof run is
starting on generation 1014 with the current EXE first; the fresh network TUs
may also fix the missing `network.mode.active` readiness symptom.

### 2026-12-03 23:35Z update: rocket path proven; TDM roster readiness blocked

Run `20261203_231515` reached live gameplay for ~68 s on the current EXE build
and emitted six `npc.rocket-jump` events (actor 1004, `rocket_launcher`, hp 100,
ammo ~660) with no death within 5 s. Technique mix: walk 190, air_strafe 96,
dash 101, jump 31, down_dash 28, rocket_jump 6; dash is not dominant.

But only the duel-warmup bot spawned. The client journal has no
`network.mode.active`, so the readiness gate killed four runs at ~2409 ticks and
the TDM team-roster NPCs never spawned. `--test-game-generation 1011` is also
hot-swapped to the current published generation (1012) at runtime. This is
tracked in `issue-fa63aa4e218f`, not in the NPC tuning code. The next attempt
uses the known-good 21:14 EXE artifact with the new published game DLL to get
the 9-NPC roster and the profile-level live edit; if that still fails, the
blocker is the readiness/mode handshake, not the tuning change.

### 2026-12-04 00:10Z update: final proof PASS

Run `20261203_235253` (generation 1014, mimita-pipes, `tdm npc elite`, 9 NPCs)
was online for 477 s with 0 crashes:

- 20 `npc.roster-profile-resolved` records, all `role=elite_npc`; 10 resolved to
  `profile=tdm_ultra` and every record includes `rocket_launcher` in `weapons`.
- `npc.rocket-jump` 674; samples use `projectile_rifle`, hp 100, ammo ~998.
  Two jumpers died 2.6 s and 3.5 s after a jump, both killed by an opponent's
  shotgun, not by self-damage.
- Technique mix: walk 9274, air_strafe 6994, dash 5003, down_dash 3851,
  slope_launch 1929, bhop 1366, rocket_jump 674, jump 649. Dash ~17%, not
  dominant.
- Vertical traversal: `npc.nav.level-mismatch` 266, `npc.drop-step` 329,
  `npc.climb-step` 69; samples show 28-58 m level changes.
- Server tick: p50 8.02 ms, p95 18.43 ms, max 29.06 ms, 0 windows over 100 ms.
- Live edit: `npc-tune.py set tdm_ultra techniques.dash.optional_chance 0.08`
  changed `npc.technique.dash_chance` from 0.10 (rev 1) to 0.08 (rev 2) on the
  next samples; restored to 0.10 and validated. Comments survived.
- Fire cadence: confirmed on a larger sample. With
  `fire_cadence_multiplier` 1.5 the `big_shotgun` burst floor was ~0.667 s
  (median 0.743 s); at 2.0 it moved to ~0.507 s (median 0.650 s), matching the
  predicted `1.0 / multiplier` floor. Hot reload was observed 70 ms after the
  write (`config_revision` 5 -> 6 -> 7). Shots/min rose less than the nominal
  33% because target acquisition/LOS/reload gates many gaps; the multiplier
  moves the cadence ceiling reliably, but DPS gain is situational.
- Persisted measurement reports:
  `docs/measurements/20261203_235253-npc-phase1-segment0024.json` and
  `docs/measurements/20261203_235253-npc-phase1-steady.json`.

The earlier readiness blocker was cleared by generation 1014 (fresh
`multiplayer-interpolation.cpp` / `confirmed-damage-presentation.cpp`); the run
needed a pinned `--test-build-id 2026-12-03T23:03:43.407242Z` because the dirty
cold-input guard falsely flagged older files.

## Open items

- Hot-module technique arbiter (`TechniqueChoiceV1`) is the architectural
  follow-up. The current host-side gating is the transitional implementation
  named in the spec.
- Optional rocket jump is 0.02 for `ultra_elite`, 0 otherwise; the 1014 run
  showed no self-damage deaths, only two opponent kills within 5 s of a jump.
- Phase 2 literal migration: utility/targeting scoring weights and remaining
  state-machine thresholds are still in the gate baseline.
- `server-gamemode.cpp` / `disaster-primitives.h` are other agents' active
  scope; do not adopt or overwrite their content.

## Files changed by this task

Specs/docs:
`docs/specs/npc-behavior/npc-behavior.md`,
`docs/specs/npc-behavior/npc-tuning-inventory.md`, `docs/ROUTER.md`.

Config:
`config/behavior-profiles.json`, `config/npc-difficulty.json`,
`config/roles.json`, `config/coverage/npc-tuning-literals.json`.

Source:
`src/npc/npc-technique-tuning.h`, `src/npc/npc-behavior.h`,
`src/npc/npc-behavior.cpp`, `src/npc/npc-difficulty-config.h`,
`src/npc/npc-difficulty-config.cpp`, `src/npc/npc.h`, `src/npc/npc.cpp`,
`src/npc/npc-traversal.cpp`, `src/npc/npc-combat.cpp`,
`src/npc/npc-navigator.cpp`.

Tools:
`devscripts/npc-tune.py`, `devscripts/check-npc-tuning-literals.py`.
