# RPG gap specs: environment authoring, materials/surface sounds, dialogue-shop-drop-pickup

# Task

- Owner: `payload-contest-tech`
- Tracker issue: `issue-f671d8d149fd` (RPG vertical)
- Focus: close the three "no spec" gaps the consolidated RPG plan called out, so every user-named RPG ask has an owner document before implementation.
- Status: SPECIFIED (no code, config, build, or runtime claim)
- Date, time, timezone: 2026-11-29T19:34Z

# Pre-existing changes

- `docs/specs/gamemodes/rpg-vertical-plan.md` was untracked work by `rocket-rl-parity`; this session edited it and kept its content.
- `src/rpg/*`, `docs/specs/data-saving/rpg-world-profile-sync.md`, `config/*`, `src/network/disagreement-*`, and several issue docs are modified by other active agents (`rpg-data-saving-implementation`, `rpg-goblin-impl`, `rocket-rl-parity`). This session did not edit or claim them.
- The goblin data from `rpg-mode-plan` and its handoff remain as-is.

# Requested behavior

The user asked to plan the whole RPG vertical in one place: data storage, map editor, skybox, authoring a monster with animations and weapons, weapon effects, data saving, a shop GUI, interact to open, backspace drop, touch pickup, and NPC chat by emotion or random JSON. Another agent owns NPC movement.

# What this session produced

1. `docs/specs/visuals/map-environment-authoring.md` — per-map skybox, sun/ambient lighting, fog, rain/weather, and an optional day/night cycle; one versioned environment profile inherited from shipped defaults with per-map/per-zone overrides; live edit, validate, apply, replicate; server-owned revision and deterministic world clock; named commands/events and acceptance. Environment changes must not touch movement, collision, damage, or the 60 Hz tick.
2. `docs/specs/creators/materials-and-surface-sounds.md` — one material model for block faces and GLB parts: base color, ordered texture overlay layers, UV scale/rotation, and one surface id. Solid color is a layer-free material. A surface maps to footstep/impact sound sets shared by players and NPCs. Rejection and fallback behavior, caching and per-tick budgeting, acceptance.
3. `docs/specs/creators/npc-dialogue-and-shop.md` — fixed emotion list `calm/friendly/angry/scared`, per-emotion line pools plus ambient random-JSON chatter with rate limits; interact-to-open through the single shared interaction owner with the bound key shown; 2D GUI and physical walk-up shops; atomic profile-owner purchase (debit + grant or nothing); drop and pickup as real world entities with one authoritative event, bounded position replication, and conservation across reconnect. Explicit non-goals: player trading, real-world currency, LLM, arbitrary scripts.
4. Updated `docs/specs/gamemodes/rpg-vertical-plan.md` to link the three new specs, mark the gap-closure item done, and leave only two open gaps: RPG weapon-effect binding into `docs/specs/effects/effects.md`, and the human-gated Luau decision.
5. Appended the summary to `issue-f671d8d149fd` as an issue suggestion.

# Evidence

- These are documents; no compiler input changed, so no build was requested and no build claim is made.
- `specified` only. `implemented`, `runtime-proven`, and `human-accepted` are all still false for every slice described here.
- The new specs follow the `docs/specs/dev-loop/spec-authoring.md` structure (purpose block with non-goals, status, authority, model, MUST invariants, behavior, events, performance, migration, acceptance, non-goals).
- Existing tracker issues remain the human-report authorities: `issue-1e01f275c858` (environment), `issue-78c8b724ed0e` (persistent worlds/content), `issue-761c7ed90bd5` (NPC conversation), `issue-e1bed8c25516` (inventory command), `issue-29115dfd03db` (economy/security).

# Known limits

- No runtime, no asset, and no UI was built in this session.
- The environment spec deliberately binds to existing skybox/lighting/fog/audio owners; it does not promise a new volumetric fog or weather simulation.
- The materials spec sets a bounded layer count but leaves the exact number to the implementation budget.
- The dialogue/shop spec depends on the slice 0 profile owner and on `player-npc`/chat owners; it does not define NPC movement.

# Next

Per the plan's critical path, the next unblocked work is still owned by others:
- `rpg-goblin-impl`: finish slice 1 spawn wiring.
- `rpg-data-saving-implementation`: reconcile the profile path with the locked per-user world root and prove save/reload.
- After those: kill-reward wiring into the profile owner, then drop/pickup on the physical-object system.
