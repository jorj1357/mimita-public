// 2026-12-10 16:00 UTC
/* purpose
* record the Luau-first RPG migration decision, capability-gap audit, the
* profile.get/profile.grant capabilities, and the reward-audit red alert
* preserve the spec reasoning and the exact next proof steps
* this file DOES NOT claim runtime proof for the new capabilities
* this file DOES NOT rewrite historical changelogs
*/

# Luau-first RPG migration: specs, capability audit, profile capability, reward audit

# Task

- Task ID: `issue-f671d8d149fd` (RPG), related `issue-5534074d9309` (Luau)
- Session: `session-39360c42a569` (agent `rpg-luau-migration`)
- Focus: Luau as the mode-behavior language; RPG capability map; profile
  capability; reward audit red alert
- Summary: Recorded the decision that Luau becomes the behavior language for
  modes (RPG first), added a complete RPG native/Luau capability map, added
  `profile.get` and audited `profile.grant` to the Luau host and registry, and
  added the server-owned red/black reward-audit alert on a duplicate-kill
  reward anomaly.
- Status: specs and source complete; build requested. Runtime proof for the new
  capabilities is the next step and is not claimed here.
- Date: 2026-12-10
- Tree: shared checkout, uncommitted working changes

# Requested behavior

- Over time Luau becomes the language C++ calls for behavior; C++ keeps the
  mechanisms and authority.
- RPG mode is the first full-mode proving ground and should move to Luau
  incrementally.
- Data storage must keep the editable test profile separate from the
  server-accepted profile.
- N clients on one server replicate positions and server-authored profiles.
- Gold/economy security: a reward must carry its event chain; an unreasonable
  chain triggers a red server-disagree effect, loud sound, black smoke, ~1 s,
  visible to everyone, as a possible-cheating alert.

# Decision record

## Change: Luau is the mode-behavior language

- Problem/evidence: the hot-layer target says behavior must live in the hot
  layer, but the current Luau API is a narrow physics/NPC slice; without a
  decision, RPG work would keep landing in C++ and need rebuilds.
- Options:
  1. Keep RPG behavior in C++ and add Lua wrappers later - rejected: wrapper
     behavior still needs C++ edits and does not meet the hot-layer intent.
  2. Make Luau the behavior language now, with C++ mechanisms and a capability
     registry - chosen.
- Why: it matches the user-approved direction, gives live edits without C++
  rebuilds, and keeps authority/simulation in C++.
- Falsifiable check: a migrated behavior's decision logic is Luau, C++ is an
  atomic capability, and a 1:1 A/B run matches events/numbers with the old
  path.
- Rollback: keep the native policy path behind a flag until the Luau path
  passes; delete it only after proof.

## Change: profile capability

- Problem/evidence: the profile store owns gold/XP/items and revisions, but
  Luau had no way to read or grant audited rewards, so RPG rules could not be
  authored in Lua.
- Options:
  1. Let Lua set arbitrary balances - rejected: a direct cheat vector.
  2. Expose read-only `profile.get` and an audited `profile.grant` with a
     reason and source event, routed through `RpgProfileStore` - chosen.
- Why: one authority, monotonic revisions, positive deltas, and a reward-chain
  reference for the audit.
- Falsifiable check: a server script reads the session profile and a grant
  increments gold/XP exactly once at a new revision; invalid args or a missing
  profile emit `luau.profile.grant.rejected`.
- Rollback: remove the two registry entries and the host functions.

## Change: reward audit red alert

- Problem/evidence: the reward ledger already prevents duplicate payment, but
  a bad chain was only a zeroed reward and a log; the user asked for a visible
  server alert.
- Options:
  1. New alert/effect owner - rejected: duplicates the disagreement system.
  2. Reuse the existing `DisagreementEvent` broadcast and effect owner with a
     `suspicious reward` description and a red/black/loud style - chosen.
- Why: one replicated alert path, server-owned, visible to every client, no new
  packet or effect owner.
- Falsifiable check: a duplicate-kill anomaly emits `rpg.reward.audit.failed`
  and one `PACKET_DISAGREEMENT` with the red/black style; the reward is zeroed.
- Rollback: remove the audit call and the description-based style branch.

# Evidence

- Specs updated:
  - `docs/specs/mods/luau-scripting.md` (mode-behavior decision, VM swap,
    metric units, capability growth, reward audit).
  - `docs/specs/gamemodes/rpg.md` (RPG Luau proving ground, profile authority,
    reward audit/alert).
  - `docs/specs/hotreload/hot-layer-latency-and-language.md` (Luau first
    behavior runtime; bake-off remains for native-speed paths).
  - `docs/specs/data-saving/rpg-world-profile-sync.md` (server accepted
    namespace, reward-chain audit).
  - `docs/specs/mods/luau-rpg-capability-gap.md` (new: full native/Luau map,
    missing capabilities, three slices, 1:1 proof template).
- Capabilities: `config/luau/capabilities.json` now declares `profile.get` and
  `profile.grant`; `docs/specs/mods/luau-api-reference.md` and
  `config/luau/mimita-api.luau` regenerated (27 entries).
- Build attempts: `build-request-f30a6dedc040` failed pre-worker on a stale
  packet ledger (attempt `game-dll-20261210T163241239224Z-5c670d`, 16.7 s,
  no compile). The ledger was regenerated (`packet_registry_codegen.py
  --check` green, `packets=86`) and retry `build-request-054dbff0899b` was
  queued. The retry (attempt `game-dll-20261210T164938966450Z-a209e5`) then
  timed out at 1097.9 s with 8 compiled / 727 skipped and no compile error;
  generation stayed 1177. A cache-warm retry is the next build step.
- Not yet proven at runtime: the two profile capabilities and the alert
  trigger. Do not claim them until a pinned run shows `luau.profile.read` /
  `luau.profile.grant` and `rpg.reward.audit.failed`.

# Validation

- `python devscripts/luau-api-docs.py`: 27 entries generated.
- `python devscripts/quality/test_dev_loop_scenario_contract.py`: 14 tests pass
  (run before the build).
- `python devscripts/changelog.py --validate <this file>`: required.
- Build/postmortem: pending at the time of writing.

# Residual and next steps

- Runtime-prove `profile.get`/`profile.grant` by pinning a demo/project script
  that reads the session profile and grants through the audited path; assert
  the events and a monotonic revision.
- Implement the server accepted `profiles-server` save/load path and
  `profile.save`/`profile.load`; today the session profile is in memory.
- Extend the audit triggers beyond duplicate kill: zero-damage contributor,
  share-sum mismatch, grant without a source event, revision regression.
- Add `reward/shop` capabilities and compose the economy in Luau.
- Add `combat.on_hit`/`effect.spawn`/`ui.damage_number`/`camera.shake` and move
  combat feedback composition to Luau.
- Keep the native policy path until each 1:1 A/B proof passes.
