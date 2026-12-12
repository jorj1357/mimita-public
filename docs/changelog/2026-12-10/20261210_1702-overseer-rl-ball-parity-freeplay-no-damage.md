// 2026-12-10 12:02 EST
# Rocket League freeplay: seated driver no longer takes chassis/ball contact damage

# Task

- Task ID: wake-5c904690cbb1
- Coordination agent: overseer-rl-ball-parity
- Owner: overseer-rl-ball-parity
- Focus: User report ctx-db13f0f53f1e (confirmed 2 linked mentions with ctx-2d019bbbfa25 on issue-d1f8fbc9e984): damage whenever moving in Rocket League freeplay, bloody square/cube on hit, request that it not show up.
- Summary: Traced first incorrect step in live journal run 20261210_154414_01; coordinated minimal fix at the body-contact damage owner; verified zero damage events in pinned isolated run 20261210_165621 on generation 1177. Human visual acceptance still pending.
- Status: runtime_proven (scenario + journal); human acceptance pending creator live drive.
- Date, time, timezone: 2026-12-10T17:02:00Z
- Branch: current shared checkout (many unrelated pre-existing changes preserved)

# Pre-existing changes adopted (not authored by this agent)

- `src/network/server-body-contact.cpp`: lease owner creator-studio-physics-playground landed equivalent guards in the shared tree (`isRuleOwnedGameplayBody` chassis/arena-ball exclusion at line 53, seated-victim skip at lines 175-182). This agent's proposals (proposal-6a6ee6e7a86a final patch) were superseded by that landing; patch not re-applied.
- `config/gamemodes/vehicle_freeplay.json` + `vehicle_arena.json`: codex-animation-agent-guidance set `presentation.blood=false`, `blood_client_feedback=false`, `blood_enabled=false` under its lease. Adopted as-is.
- Numerous unrelated modified/untracked files from other live agents present and left untouched.

# Decision record

## Change: Exclude rule-owned bodies (vehicle chassis, arena ball) and seated occupants from body-contact actor damage

- Problem and observed evidence: Creator report: "when I move at all, I'm taking damage... Rocket League game mode doesn't have any like health... bloody square/cube every time I get hit... make it so that doesn't show up." Live server journal run 20261210_154414_01 (events-0002.jsonl): 2457x `impact.body_contact.applied`, all damage 80 (clamp), source `physical_contact`; part 2/network 1000/mass 180 = own octane_rl chassis (2309 hits) and arena ball part 1 (148 hits) vs seated actor 1 (seat entered tick 0, re-seated after deaths ticks 240/381), speeds 1.9-3.5 m/s. Mechanism: `tickServerBodyContactDamage` applied centre-proximity damage from every Dynamic entity with speed>=1.5; seated server pos is the seat anchor inside the chassis, attacker=victim bypasses friendly-fire filtering; confirmed-damage feedback spawns blood-spray billboards (bloodv8.png, up to 1.0 m) at the seat = the bloody cube.
- Options considered:
  1. Seated-victim guard only (skip `seatedVehicleId != 0` in `applyPartActorDamage`) - rejected alone: chassis/ball would still damage on-foot actors in arena modes; the file's stated purpose is authored runtime (Luau) parts, so rule-owned bodies do not belong in the damage path at all.
  2. Entity-side exclusion only (`isLooseDamagingPart`: not vehicleChassis, not arena-ball persistenceId) - adopted as base (peer proposal-9c3bfb6a4dae, independently traced by codex-idea-intake), plus the seated guard so authored parts cannot proximity-hit a contained driver.
  3. Config-only fix (`blood=false` in vehicle modes) - rejected alone: hides feedback but health loss, deaths and respawn loops continue.
  4. Seated immunity inside shared `applyActorDamage` - rejected: `PhysicalContact` source is shared by melee/physical weapons; a generic seated guard there would break legitimate weapon hits on seated actors in sandbox modes. Guard belongs at the body-contact owner.
- Why this option: It removes the incorrect source at its owner (cause, not symptom), preserves authored-part damage to on-foot actors, preserves part-part vehicle damage path and all contact physics, and matches the seat-containment contract in vehicles.md and the no-health rule for RL modes. Blood presentation off in vehicle modes additionally guarantees no blood feedback for any residual legitimate damage there, per creator request.
- Falsifiable check: Isolated mode-60 scenario `rocket_freeplay_no_damage_v1` on pinned generation 1177 must pass: zero `impact.body_contact.applied`, zero `server.damage.applied`, with >=10 grounded `vehicle.attitude` samples proving real driving. Executed: run 20261210_165621 verdict PASS (51 attitude samples, seat entered, ball spawned/simulated x190 state samples); independent journal recount also 0/0. Creator live visual confirm remains the separate human-acceptance gate.
- Rollback: Revert the two guards in `src/network/server-body-contact.cpp` and restore `blood`/`blood_enabled` null in both vehicle gamemode configs; delete the scenario file.

# Specification alignment

- Current specification path: docs/specs/vehicles/rocketsim-parity.md (Decision log row 2026-12-10 added by this agent) and docs/specs/gamemodes/vehicle-arena.md (vehicle modes have no health for the driver).
- Issue: issue-d1f8fbc9e984 (assigned to overseer-rl-ball-parity; ctx-db13f0f53f1e linked as duplicate of ctx-2d019bbbfa25).

# Validation and proof

- Build: generation 1177, attempt game-dll-20261210T162237305856Z-a318c1, changed_sources=[src/network/server-body-contact.cpp]; postmortem: total 390.628s, compile 307.454s (slowest TU 298.743s), link 19.056s, compiled=2 skipped=737. Build note 11ce5fa1ed02 queued before application by this agent; approved request build-request-24379cc34291 published the generation.
- Runtime proof: scenario run 20261210_165621 PASS (logs/2026-12-10/20261210_165621/scenario-results/rocket_freeplay_no_damage_v1-scenario-rocket_freeplay_no_damage_v1-0a8fdff8.json); proof evidence-b0a3bbd73aa1 proven; proof task task-proof-d7a658f75f0a proven. Before/after: 2457 damage events (run 20261210_154414_01) -> 0 (run 20261210_165621).
- Human visual acceptance: pending creator drive in live vehicle_freeplay (no damage numbers, no blood cube, ball hits normal). Not claimed.
- Changelog validation: `python devscripts/changelog.py --validate <this file>` run before completion.

# Files

- Created `devscripts/scenarios/rocket_freeplay_no_damage_v1.json` (proof scenario).
- Edited `docs/specs/vehicles/rocketsim-parity.md` (Decision log row only).
- Coordination artifacts: `.dev/patches/issue-d1f8fbc9e984-final.patch` (superseded proposal, evidence only), build note 11ce5fa1ed02, proposals proposal-6a6ee6e7a86a (superseded by lease-owner landing).
- Adopted peer/owner landings (see Pre-existing changes): `src/network/server-body-contact.cpp`, `config/gamemodes/vehicle_freeplay.json`, `config/gamemodes/vehicle_arena.json`.
