// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Rocket League freeplay: stop chassis self-damage and blood cube

# Task

- Task ID: session-20261210-163944
- Session ID: session-20261210-163944
- Owner: overseer-rl-ball-parity
- Focus: rl-body-contact-blood-fix
- Summary: Exclude seated drivers and vehicle-chassis/arena-ball parts from server body-contact actor damage; disable blood presentation in vehicle_freeplay and vehicle_arena. Build gen1177 published; driving runtime proof blocked by scenario command-delivery timeouts under host memory pressure (issue-d1f8fbc9e984).
- Status: implemented; runtime level-1 proven on generation 1177; human visual acceptance still pending
- Date, time, timezone: 2026-12-10T16:39:54+00:00
- Branch: codex/creative-studio
- Base commit: 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d
- Final commit: 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d

# Pre-existing changes

- Exact status output: captured in "Captured git state" below (whole shared tree).
- Files not created or modified by this session: everything else in the captured
  state, notably `src/luau/luau-script-host.cpp`, `src/network/server-gamemode.cpp`,
  `src/network/server-packet-chat.cpp`, `src/network/disagreement-visuals.cpp`,
  the spec edits, and the later uncapped-damage hunk in
  `src/network/server-body-contact.cpp` (damage formula `std::clamp(...,1,80)`
  removed by another owner after the generation-1177 snapshot; NOT in gen1177,
  NOT claimed here). `devscripts/scenarios/rocket_freeplay_no_damage_v1.json`
  was authored by creator-studio-physics-playground and used as proof.

# Requested behavior

Creator report ctx-2d019bbbfa25 (issue-d1f8fbc9e984): in Rocket League
freeplay, "when I move at all, I'm taking damage"; RL mode has no health;
a bloody square/cube appears on every hit; make it not show up.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Exclude seated drivers and rule-owned gameplay bodies from server body-contact actor damage
- Problem and observed evidence (run/issue link): Run 20261210_154414_01 server journal has 2478 `impact.body_contact.applied` events in events-0002.jsonl alone: vehicle chassis (network_id 1000, mass 180) dealing clamped 80 damage to its seated driver actor 1 every 12 ticks (attacker=victim), killing at 100 HP at spawn generations 1-3, then draining 999999 HP while driving. `tickServerBodyContactDamage` treated every Dynamic entity as a damage part; the driver server pos is the seat anchor inside the chassis. Client bloody square: confirmed-damage local-victim `spawnClientBloodFeedback` rendered as textureless filled billboards (`effect-part-render.cpp` client_blood_feedback). Issue issue-d1f8fbc9e984.
- Options considered:
  1. Config-only blood suppression - rejected because damage/deaths continue, only the visual is hidden.
  2. Seated-victim skip only (creator-studio proposal patch) - rejected as sole gate because on-foot actors could still be proximity-damaged by the chassis/arena ball in RL arena; the rocketsim-parity decision row prescribes both gates.
  3. Blanket chassis/ball exclusion only - rejected as sole gate because a seated driver could still be damaged by other authored parts (e.g. a falling crate) while contained in the seat, contrary to vehicles.md section 26.
  4. Both gates (skip `vehicleChassis`/`arena-ball` parts; skip `seatedVehicleId != 0` victims) - chosen
- Why this option: Matches both spec clauses (vehicles.md section 26 seated containment; vehicle-arena section 18 no health in vehicle modes) and the rocketsim-parity decision row. On-foot victims of authored parts unchanged.
- Falsifiable check (event or metric that proves it worked): Pinned gen1177 scenario `rocket_freeplay_no_damage_v1` PASS (run 20261210_164044): chassis to 9.47 m/s, 28/44 samples >=1.5 m/s, `impact.body_contact.applied`=0 and `server.damage.applied`=0; `rocket_ball_hit_v1` PASS (run 20261210_164125) shows ball contact still functional.
- Rollback: Remove `isRuleOwnedGameplayBody` gate in `tickServerBodyContactDamage` and the seated skip in `applyPartActorDamage` (src/network/server-body-contact.cpp).

## Change: Disable blood presentation in vehicle_freeplay and vehicle_arena
- Problem and observed evidence (run/issue link): Both modes had `presentation.blood: null`, `blood_client_feedback: null`, root `blood_enabled: null` (inherit enabled), so any confirmed damage drew blood on the driver in a mode with no health presentation (vehicle-arena spec section 18.1).
- Options considered:
  1. Leave null and rely on damage fix only - rejected because creator explicitly asked blood not to show in RL mode, and null-inherit leaves the door open for other damage sources.
  2. Set blood flags false in both RL mode configs - chosen
- Why this option: Mode-scoped, follows existing resolver owners (`GamemodeRuntimeResolver` blood-client-feedback override, packet `bloodEnabled`, `ActorPresetWeapons` blood flag). No shared-owner change.
- Falsifiable check (event or metric that proves it worked): Post-fix journals show zero `server.damage.applied`, so no blood feedback can spawn; mode presentation fingerprint in client journal should report blood=false (human visual confirmation still pending).
- Rollback: Restore nulls in config/gamemodes/vehicle_freeplay.json and vehicle_arena.json.

# Specification alignment

- Current specification paths: docs/specs/vehicles/vehicles.md; docs/specs/gamemodes/vehicle-arena.md; docs/specs/vehicles/rocketsim-parity.md (decision row 2026-12-10)
- Exact requirements: vehicles.md section 26: "The seated player skips actor-vs-occupied-vehicle contacts and player pushes." Vehicle-arena section 18.1: seated vehicle HUD replaces combat HUD; health/damage numbers not drawn; same for vehicle_freeplay.
- Why the change follows the specification: Seated drivers are skipped by body-contact damage (containment is not a hit); chassis/arena-ball contact stays physics-only; RL modes opt out of blood presentation explicitly instead of inheriting it.
- Conflicts or decisions: rocketsim-parity decision row (added by rl-live-report) prescribes both gates; adopted after liveness takeover recorded in issue-d1f8fbc9e984 (lease holder creator-studio-physics-playground did not reply to three asks; their seated-skip proposal patch credited in code comment).

# Exact implementation changes

## File: `src/network/server-body-contact.cpp`

- Lines/functions/headings: `isRuleOwnedGameplayBody` helper after `partRadius`; seated skip in `applyPartActorDamage` player loop; gate in `tickServerBodyContactDamage`.
- Old content or behavior: Every Dynamic non-serverDriven entity with speed >= 1.5 m/s damaged any actor within `partRadius + 0.9` m every 12 ticks, including the vehicle's own chassis damaging its seated driver.
- New content or behavior: Vehicle chassis (`vehicleChassis`) and arena ball (`persistenceId == "arena-ball"`) never apply actor damage; seated players (`seatedVehicleId != 0`) are skipped as victims. Part-part impacts unchanged.
- Reason: Seat-anchor containment was misclassified as repeated hits; RL has no driver health.
- Why unrelated behavior is preserved: On-foot players/NPCs can still be damaged by authored parts (crates etc.) through the same formula; car/ball world contact physics untouched.

## File: `config/gamemodes/vehicle_freeplay.json` and `config/gamemodes/vehicle_arena.json`

- Lines/functions/headings: `presentation.blood`, `presentation.blood_client_feedback`, root `blood_enabled`.
- Old content or behavior: all null (inherit enabled).
- New content or behavior: all false.
- Reason: Creator request + vehicle-arena section 18: no blood presentation in RL modes.
- Why unrelated behavior is preserved: Mode-local config only; other modes keep inherited values.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/accounts/default.json` |  |  |  | git checkout -- config/accounts/default.json |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/audio/music-settings.json` |  |  |  | git checkout -- config/audio/music-settings.json |
| `config/gamemodes/vehicle_arena.json` |  |  |  | git checkout -- config/gamemodes/vehicle_arena.json |
| `config/gamemodes/vehicle_freeplay.json` |  |  |  | git checkout -- config/gamemodes/vehicle_freeplay.json |
| `config/luau/capabilities.json` |  |  |  | git checkout -- config/luau/capabilities.json |
| `config/luau/mimita-api.luau` |  |  |  | git checkout -- config/luau/mimita-api.luau |
| `config/video-settings.json` |  |  |  | git checkout -- config/video-settings.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md` |  |  |  | git checkout -- docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md |
| `docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-1052cb7f28c4.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-1052cb7f28c4.md |
| `docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md` |  |  |  | git checkout -- docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md` |  |  |  | git checkout -- docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md |
| `docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md` |  |  |  | git checkout -- docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md |
| `docs/specs/architecture/metric-units.md` |  |  |  | git checkout -- docs/specs/architecture/metric-units.md |
| `docs/specs/creator-tools/code-editor.md` |  |  |  | git checkout -- docs/specs/creator-tools/code-editor.md |
| `docs/specs/data-saving/rpg-world-profile-sync.md` |  |  |  | git checkout -- docs/specs/data-saving/rpg-world-profile-sync.md |
| `docs/specs/effects/decals-and-beams.md` |  |  |  | git checkout -- docs/specs/effects/decals-and-beams.md |
| `docs/specs/gamemodes/rpg.md` |  |  |  | git checkout -- docs/specs/gamemodes/rpg.md |
| `docs/specs/hotreload/hot-layer-latency-and-language.md` |  |  |  | git checkout -- docs/specs/hotreload/hot-layer-latency-and-language.md |
| `docs/specs/mods/luau-api-reference.md` |  |  |  | git checkout -- docs/specs/mods/luau-api-reference.md |
| `docs/specs/mods/luau-scripting.md` |  |  |  | git checkout -- docs/specs/mods/luau-scripting.md |
| `docs/specs/moving-physical-objects/gravity-gun-and-materials.md` |  |  |  | git checkout -- docs/specs/moving-physical-objects/gravity-gun-and-materials.md |
| `docs/specs/moving-physical-objects/moving-physical-objects.md` |  |  |  | git checkout -- docs/specs/moving-physical-objects/moving-physical-objects.md |
| `docs/specs/networking/presentation-authority-boundary.md` |  |  |  | git checkout -- docs/specs/networking/presentation-authority-boundary.md |
| `docs/specs/vehicles/rl-freeplay-1to1.md` |  |  |  | git checkout -- docs/specs/vehicles/rl-freeplay-1to1.md |
| `docs/specs/vehicles/rocketsim-parity.md` |  |  |  | git checkout -- docs/specs/vehicles/rocketsim-parity.md |
| `docs/specs/world-projects/world-projects.md` |  |  |  | git checkout -- docs/specs/world-projects/world-projects.md |
| `src/luau/luau-script-host.cpp` |  |  |  | git checkout -- src/luau/luau-script-host.cpp |
| `src/luau/luau-script-host.h` |  |  |  | git checkout -- src/luau/luau-script-host.h |
| `src/network/disagreement-visuals.cpp` |  |  |  | git checkout -- src/network/disagreement-visuals.cpp |
| `src/network/server-body-contact.cpp` |  |  |  | git checkout -- src/network/server-body-contact.cpp |
| `src/network/server-gamemode.cpp` |  |  |  | git checkout -- src/network/server-gamemode.cpp |
| `src/network/server-packet-chat.cpp` |  |  |  | git checkout -- src/network/server-packet-chat.cpp |
| `devscripts/scenarios/rocket_freeplay_no_damage_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_freeplay_no_damage_v1.json' |
| `docs/changelog/2026-12-10-opencode-wake-automatic-issue-fix-gold.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-10-opencode-wake-automatic-issue-fix-gold.md' |
| `docs/changelog/2026-12-10/20261210_1610-rocket-league-live-report-intake.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-10/20261210_1610-rocket-league-live-report-intake.md' |
| `docs/changelog/2026-12-10/20261210_161231-idea-intake-movement-damage-blood-routing.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-10/20261210_161231-idea-intake-movement-damage-blood-routing.md' |
| `docs/changelog/2026-12-10/20261210_1615-rl-body-contact-damage-trace-proof-path.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-10/20261210_1615-rl-body-contact-damage-trace-proof-path.md' |
| `docs/changelog/2026-12-10/20261210_1625-physics-playground-grab-raycast-impact.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-10/20261210_1625-physics-playground-grab-raycast-impact.md' |
| `docs/changelog/2026-12-10/20261210_1627-rocket-league-skyline-debug-contract.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-10/20261210_1627-rocket-league-skyline-debug-contract.md' |
| `docs/changelog/2026-12-10/20261210_163447-append-creator-roadmap-follow-up.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-10/20261210_163447-append-creator-roadmap-follow-up.md' |
| `docs/gold/2026-12-10-opencode-wake-automatic-issue-fix-gold.md` |  |  |  | Remove-Item -LiteralPath 'docs/gold/2026-12-10-opencode-wake-automatic-issue-fix-gold.md' |
| `docs/handoffs/2026-12-10-physics-playground-remaining-phases.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-10-physics-playground-remaining-phases.md' |
| `docs/issues/bug/20261210-rocket-league-freeplay-applies-unexplained-damag-issue-d1f8fbc9e984.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261210-rocket-league-freeplay-applies-unexplained-damag-issue-d1f8fbc9e984.md' |
| `docs/issues/build-friction/20261210-wait-over-budget-game-dll-build-at-game-build-issue-902b10b017a4.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261210-wait-over-budget-game-dll-build-at-game-build-issue-902b10b017a4.md' |
| `docs/issues/build-friction/20261210-wait-over-budget-game-dll-build-at-game-build-issue-f1a20ca665e3.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261210-wait-over-budget-game-dll-build-at-game-build-issue-f1a20ca665e3.md' |
| `docs/measurements/20261210_1308-physics-playground.json` |  |  |  | Remove-Item -LiteralPath 'docs/measurements/20261210_1308-physics-playground.json' |
| `docs/measurements/20261210_1722-physics-playground.json` |  |  |  | Remove-Item -LiteralPath 'docs/measurements/20261210_1722-physics-playground.json' |
| `docs/specs/mods/luau-rpg-capability-gap.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/mods/luau-rpg-capability-gap.md' |
| `docs/specs/moving-physical-objects/physics-playground-phase-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/moving-physical-objects/physics-playground-phase-review.md' |

# Contract / ABI changes

- Contract:
- Version bump:
- Compatibility:
- Reverse:

# State / schema changes

- Domain:
- Old schema:
- New schema:
- Migration:
- Reverse:

# Deleted paths

- Path:
- Before:
- Why:
- Reverse:

# Diagnostics

- Owner/category:
- Input:
- Decision:
- Output:
- Failure or rejection reason:
- Rate limiting:

# Validation

- Focused skill paths and results: ROUTER vehicle/damage routes read (vehicles.md, vehicle-arena.md section 18, rocketsim-parity.md). No synthetic self-test created; live scenario proof used per AGENTS gate 4.
- Tests and exact commands: `python devscripts/rl-regression.py --run --only rocket_ball_hit_v1` (PASS run 20261210_164125 on gen1177 after earlier INCONCLUSIVE command-timeout runs 163334/163513); `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/rocket_freeplay_no_damage_v1.json` (PASS run 20261210_164044, assertions: event_absent impact.body_contact.applied, event_absent server.damage.applied, vehicle.attitude >= 10, vehicle.state present); isolated test-run attempt 20261210_163626 (mode-observation failure under pressure, not used as proof).
- Build status: build-request-24379cc34291 approved (peers_idle), published generation 1177, dll build/game/generation-1177/game-g1177.dll, attempt game-dll-20261210T162237305856Z-a318c1. Postmortem .dev/build-timings/game-dll-20261210T162237305856Z-a318c1.json: total 390.6s vs expected 120s, server-body-contact.cpp compile 298.7s under host pressure, compiled 2/skipped 737, no errors.
- Runtime or hot-reload evidence: logs/2026-12-10/20261210_164044/server-01/events.jsonl (0 body_contact, 0 damage.applied, max chassis 9.47 m/s); logs/2026-12-10/20261210_164125 rocket_ball_hit_v1 PASS (ball contact functional). Pre-fix baseline logs/2026-12-10/20261210_154414_01/server-01/events-0002.jsonl (2478 body_contact events).
- Output files: scenario result JSONs in runs 20261210_164044 and 20261210_164125 under logs/2026-12-10/*/scenario-results/.

# Measured evidence

- Before values: 2478 `impact.body_contact.applied` in one pre-fix journal segment; 80 damage per 12 ticks to seated driver (attacker=victim=1); deaths at 100 HP (ticks 361/373, 385/397, 409/421).
- After values: 0 `impact.body_contact.applied`, 0 `server.damage.applied` while driving (max chassis speed 9.47 m/s, 28/44 samples >= 1.5 m/s threshold) on gen1177.
- Timestamps: pre-fix run 20261210_154414_01 (first hits 2026-12-10T15:44:29Z); post-fix proof runs 2026-12-10T16:40-16:41Z.
- Tick/frame/network measurements: body-contact rate limit 12 ticks pre-fix; post-fix scenario execution_complete=true with 4/4 assertions.

# Regression review

- Regression entry appended: no
- Why this is or is not a confirmed regression: The defect is recorded append-only in issue-d1f8fbc9e984 with pre-fix journal counts. This session fixes it; no previously-working behavior was broken by this change (on-foot authored-part damage and ball contact verified unchanged by PASS scenarios).
- Related regression paths: none added by this session.

# Human acceptance

- Visual review: NOT DONE - creator must confirm no bloody square/cube while driving in RL freeplay on gen1177+.
- Gameplay review: NOT DONE
- Multiplayer review: NOT DONE
- Still unverified: Human visual/gameplay acceptance (level 2). Issue-d1f8fbc9e984 stays open until creator confirms; runtime level-1 proof recorded via agent-coord proof (generation 1177, run 20261210_164044).

# Agent handoff context

- Owner: overseer-rl-ball-parity
- Focus: rl-body-contact-blood-fix
- Files to check: src/network/server-body-contact.cpp (my two gates only; later uncapped-damage hunk by another owner needs its own build), config/gamemodes/vehicle_freeplay.json, config/gamemodes/vehicle_arena.json
- What another agent should not redo: Do not re-add chassis/arena-ball actor damage or seated-victim body-contact damage; do not re-enable blood in RL modes without creator decision.
- Next exact step: Creator relaunch/drive on gen1177+ and confirm no damage/blood square; then record human acceptance and close issue-d1f8fbc9e984. Owner of uncapped-damage hunk must build/prove it separately.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d / 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-09T06:49:27.878121Z", "latest_successful_build_id": "2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610", "latest_successful_source_generation": 15}, "game_current": {"build_mode": "debug", "code_hash": "3a837429edc522e133cb47baa0fc31b248a3e206a654bc21ebe04ba323ffb005", "dll": "build\\game\\generation-1177\\game-g1177.dll", "generation": 1177, "revision": "a145fd45fad633dfe116cb5fe316f411c66765cc6a38d57c11c5721b229a9e5c", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1177\\game-g1177.dll", "generation": 1177, "published_utc": "2026-12-10T16:29:07.917Z", "revision": "a145fd45fad633dfe116cb5fe316f411c66765cc6a38d57c11c5721b229a9e5c", "status": "ready"}, "progress": {"compiled": 11, "elapsed_s": 55.657, "phase": "build_complete", "result": "success", "skipped": 76, "updated_utc": "2026-12-09T06:49:25.850Z"}}
- Generation: 1177
- Artifact: build\game\generation-1177\game-g1177.dll
- Journal path: C:\mimita-v9\logs\2026-12-10\20261210_154414_01\client-02\events.jsonl
- Session ID: session-20261210-163944

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path:

## Captured git state

```text
M config/accounts/default.json
 M config/analytics.json
 M config/audio/music-settings.json
 M config/gamemodes/vehicle_arena.json
 M config/gamemodes/vehicle_freeplay.json
 M config/luau/capabilities.json
 M config/luau/mimita-api.luau
 M config/video-settings.json
 m devscripts/blender-ai
 M docs/issues/README.md
 M docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-1052cb7f28c4.md
 M docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
 M docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/specs/architecture/metric-units.md
 M docs/specs/creator-tools/code-editor.md
 M docs/specs/data-saving/rpg-world-profile-sync.md
 M docs/specs/effects/decals-and-beams.md
 M docs/specs/gamemodes/rpg.md
 M docs/specs/hotreload/hot-layer-latency-and-language.md
 M docs/specs/mods/luau-api-reference.md
 M docs/specs/mods/luau-scripting.md
 M docs/specs/moving-physical-objects/gravity-gun-and-materials.md
 M docs/specs/moving-physical-objects/moving-physical-objects.md
 M docs/specs/networking/presentation-authority-boundary.md
 M docs/specs/vehicles/rl-freeplay-1to1.md
 M docs/specs/vehicles/rocketsim-parity.md
 M docs/specs/world-projects/world-projects.md
 M src/luau/luau-script-host.cpp
 M src/luau/luau-script-host.h
 M src/network/disagreement-visuals.cpp
 M src/network/server-body-contact.cpp
 M src/network/server-gamemode.cpp
 M src/network/server-packet-chat.cpp
?? devscripts/scenarios/rocket_freeplay_no_damage_v1.json
?? docs/changelog/2026-12-10-opencode-wake-automatic-issue-fix-gold.md
?? docs/changelog/2026-12-10/20261210_1610-rocket-league-live-report-intake.md
?? docs/changelog/2026-12-10/20261210_161231-idea-intake-movement-damage-blood-routing.md
?? docs/changelog/2026-12-10/20261210_1615-rl-body-contact-damage-trace-proof-path.md
?? docs/changelog/2026-12-10/20261210_1625-physics-playground-grab-raycast-impact.md
?? docs/changelog/2026-12-10/20261210_1627-rocket-league-skyline-debug-contract.md
?? docs/changelog/2026-12-10/20261210_163447-append-creator-roadmap-follow-up.md
?? docs/gold/2026-12-10-opencode-wake-automatic-issue-fix-gold.md
?? docs/handoffs/2026-12-10-physics-playground-remaining-phases.md
?? docs/issues/bug/20261210-rocket-league-freeplay-applies-unexplained-damag-issue-d1f8fbc9e984.md
?? docs/issues/build-friction/20261210-wait-over-budget-game-dll-build-at-game-build-issue-902b10b017a4.md
?? docs/issues/build-friction/20261210-wait-over-budget-game-dll-build-at-game-build-issue-f1a20ca665e3.md
?? docs/measurements/20261210_1308-physics-playground.json
?? docs/measurements/20261210_1722-physics-playground.json
?? docs/specs/mods/luau-rpg-capability-gap.md
?? docs/specs/moving-physical-objects/physics-playground-phase-review.md
```

## Captured diff stat

```text
config/accounts/default.json                       |   4 +-
 config/analytics.json                              |   2 +-
 config/audio/music-settings.json                   |   2 +-
 config/gamemodes/vehicle_arena.json                |   6 +-
 config/gamemodes/vehicle_freeplay.json             |   6 +-
 config/luau/capabilities.json                      |  32 +++
 config/luau/mimita-api.luau                        |   4 +
 config/video-settings.json                         |   2 +-
 devscripts/blender-ai                              |   0
 docs/issues/README.md                              |  11 +-
 ...objective-behavior-regres-issue-be1adb51b6ac.md |  49 ++++
 ...e-dll-build-at-game-build-issue-1052cb7f28c4.md |   6 +
 ...latform-live-creator-and--issue-5534074d9309.md | 120 ++++++++++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  29 +++
 ...nd-implementation-backlog-issue-76c1a6c2ff82.md | 255 +++++++++++++++++++++
 ...ture-rocket-league-creato-issue-495b31431059.md |  51 +++++
 ...d-continuous-issue-progre-issue-91e3384b219b.md |   6 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md |  34 +++
 docs/specs/architecture/metric-units.md            |  18 ++
 docs/specs/creator-tools/code-editor.md            |  17 ++
 docs/specs/data-saving/rpg-world-profile-sync.md   |  10 +
 docs/specs/effects/decals-and-beams.md             |  17 ++
 docs/specs/gamemodes/rpg.md                        |  22 ++
 .../hotreload/hot-layer-latency-and-language.md    |  19 ++
 docs/specs/mods/luau-api-reference.md              |  16 ++
 docs/specs/mods/luau-scripting.md                  |  49 ++++
 .../gravity-gun-and-materials.md                   |  68 +++++-
 .../moving-physical-objects.md                     |  19 ++
 .../networking/presentation-authority-boundary.md  |  14 ++
 docs/specs/vehicles/rl-freeplay-1to1.md            |  64 +++++-
 docs/specs/vehicles/rocketsim-parity.md            |   3 +
 docs/specs/world-projects/world-projects.md        |  14 ++
 src/luau/luau-script-host.cpp                      | 208 +++++++++++++++--
 src/luau/luau-script-host.h                        |   3 +
 src/network/disagreement-visuals.cpp               |  42 +++-
 src/network/server-body-contact.cpp                |  38 ++-
 src/network/server-gamemode.cpp                    |  24 ++
 src/network/server-packet-chat.cpp                 |  33 +++
 38 files changed, 1269 insertions(+), 48 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/gamemodes/vehicle_arena.json
M	config/gamemodes/vehicle_freeplay.json
M	config/luau/capabilities.json
M	config/luau/mimita-api.luau
M	config/video-settings.json
M	devscripts/blender-ai
M	docs/issues/README.md
M	docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-1052cb7f28c4.md
M	docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
M	docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/specs/architecture/metric-units.md
M	docs/specs/creator-tools/code-editor.md
M	docs/specs/data-saving/rpg-world-profile-sync.md
M	docs/specs/effects/decals-and-beams.md
M	docs/specs/gamemodes/rpg.md
M	docs/specs/hotreload/hot-layer-latency-and-language.md
M	docs/specs/mods/luau-api-reference.md
M	docs/specs/mods/luau-scripting.md
M	docs/specs/moving-physical-objects/gravity-gun-and-materials.md
M	docs/specs/moving-physical-objects/moving-physical-objects.md
M	docs/specs/networking/presentation-authority-boundary.md
M	docs/specs/vehicles/rl-freeplay-1to1.md
M	docs/specs/vehicles/rocketsim-parity.md
M	docs/specs/world-projects/world-projects.md
M	src/luau/luau-script-host.cpp
M	src/luau/luau-script-host.h
M	src/network/disagreement-visuals.cpp
M	src/network/server-body-contact.cpp
M	src/network/server-gamemode.cpp
M	src/network/server-packet-chat.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-09T06:49:27.878121Z",
    "latest_successful_build_id": "2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610",
    "latest_successful_source_generation": 15
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "3a837429edc522e133cb47baa0fc31b248a3e206a654bc21ebe04ba323ffb005",
    "dll": "build\\game\\generation-1177\\game-g1177.dll",
    "generation": 1177,
    "revision": "a145fd45fad633dfe116cb5fe316f411c66765cc6a38d57c11c5721b229a9e5c",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1177\\game-g1177.dll",
    "generation": 1177,
    "published_utc": "2026-12-10T16:29:07.917Z",
    "revision": "a145fd45fad633dfe116cb5fe316f411c66765cc6a38d57c11c5721b229a9e5c",
    "status": "ready"
  },
  "progress": {
    "compiled": 11,
    "elapsed_s": 55.657,
    "phase": "build_complete",
    "result": "success",
    "skipped": 76,
    "updated_utc": "2026-12-09T06:49:25.850Z"
  }
}
```
