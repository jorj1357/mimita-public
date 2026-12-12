# Handoff — Luau-first RPG migration (2026-12-10)

From: `rpg-luau-migration` (session `session-39360c42a569`)
Issue: `issue-f671d8d149fd` (RPG), related `issue-5534074d9309` (Luau)
Contexts: `ctx-92ce7638086f` (Luau authoring answers), `ctx-ef2ae940da0e`
(metric units + events.jsonl + live edit), `ctx-1a598d74550f` (this request).
Branch/tree: shared checkout, uncommitted working changes.

## Read first

`AGENTS.md`, `docs/ROUTER.md`, `docs/specs/mods/luau-scripting.md`,
`docs/specs/mods/luau-rpg-capability-gap.md`,
`docs/specs/gamemodes/rpg.md`,
`docs/specs/data-saving/rpg-world-profile-sync.md`,
`docs/specs/hotreload/hot-layer-latency-and-language.md`, and
`docs/handoffs/2026-12-10-luau-world-authoring-continuation-handoff.md`.

## Done in this activation

- Spec decisions recorded:
  - Luau is the mode-behavior language; C++ keeps mechanisms; the capability
    registry is the stable VM-swap boundary.
  - RPG is the first full-mode Luau proving ground.
  - Real-world metric units (0.01 m to 999,999 m) for new/migrated
    capabilities.
  - Server accepted profile uses `profiles-server/<account>`; local test file
    never silently replaces it.
  - Reward audit holds/denies an unreasonable reward and broadcasts a
    server-owned red/black/loud alert.
- New audit doc `docs/specs/mods/luau-rpg-capability-gap.md` maps every RPG
  acceptance item to native/Luau, lists missing capabilities/owners, defines
  the three slices, and the 1:1 proof template.
- Code:
  - `src/luau/luau-script-host.cpp`: `mimita.profile.get(player_id)` and
    `mimita.profile.grant(player_id, gold, xp, reason, source_event_id)`.
    `get` is read-only session profile; `grant` is an audited positive delta
    through `RpgProfileStore::storeSessionProfile`, with a required reason and
    source event.
  - `config/luau/capabilities.json` + regenerated
    `docs/specs/mods/luau-api-reference.md` / `config/luau/mimita-api.luau`
    (27 entries).
  - `src/network/disagreement-visuals.cpp`: a `suspicious reward` description
    uses red pulse/text, black rising smoke, loud low cue, ~1 s.
  - `src/network/server-gamemode.cpp`: duplicate-kill reward anomaly emits
    `rpg.reward.audit.failed` and broadcasts the red/black alert, zeroing the
    duplicate reward, rate-limited per victim.
- Changelog: `docs/changelog/2026-12-10/20261210_1600-luau-rpg-migration-specs-profile-audit.md`.

## Build state

- First attempt `build-request-f30a6dedc040` failed pre-worker on a stale
  packet ledger; the ledger was regenerated (`packet_registry_codegen.py
  --check` = `ok packets=86`).
- Retry `build-request-054dbff0899b` (attempt
  `game-dll-20261210T164938966450Z-a209e5`, generation 1178) **timed out** at
  1097.9 s (`attempt_timeout`, 8 compiled / 727 skipped, no compile error or
  file:line). Current generation remains 1177. The 8 compiled TUs are in the
  object cache; a retry should mostly cache-hit the rest.
- **Retry once with the same paths** (`src/luau/luau-script-host.cpp`,
  `config/luau/capabilities.json`, `src/network/disagreement-visuals.cpp`,
  `src/network/server-gamemode.cpp`). If it fails on a named compile error, fix
  only that cause. Do not start a second build while one is approved/queued/
  building. Record the postmortem cause in the issue.
- Check `python devscripts/agent-coord.py build list --json` and
  `build/game/current.json` for the terminal generation.
- The new profile capabilities and the alert trigger are **not runtime-proven**
  until a pinned run shows the events below.

## Exact next proof: profile capability

The fastest path uses the existing `luau-gravity-demo` project under
`%LOCALAPPDATA%/Mimita/WorldProjects/luau-gravity-demo`. The probe script and
manifest entry are already prepared (source hash `74bf865a…`, 343 bytes,
capabilities `profile.get`, `profile.grant`, `log.info`), and the scenario is
`devscripts/scenarios/luau_profile_capability_v1.json`. Set its
`game_generation` to the published generation and run it. If the project was
cleaned, recreate it as follows.

1. Add `working/scripts/profile-probe.luau`:
   ```lua
   -- @bind world
   local p = mimita.profile.get(1)
   if p then
     mimita.log.info("profile gold=" .. tostring(p.gold) ..
                     " xp=" .. tostring(p.xp) ..
                     " rev=" .. tostring(p.revision))
     mimita.profile.grant(1, 10, 5, "handoff-proof", 1)
   end
   ```
2. Add its manifest entry to `working/scripts.json`:
   `script_id=profile-probe`, `context=server`, `kind=world`, `api_version=1`,
   `capabilities=["profile.get","profile.grant","log.info"]`,
   `byte_length=<bytes>`, `source_sha256=<sha256>`. The host validates the
   source before applying; a mismatch is a rejected edit.
3. Run an isolated RPG scenario: enable `rpg_profile_sharing 1`, seed
   `data_profile gold 1000`, wait for the profile to load, run
   `luau_project luau-gravity-demo`, then wait for `luau.profile.read`,
   `luau.profile.grant`, and a monotonic `profile_revision`.
4. Negative check: call `mimita.profile.grant(1, -1, 0, "", 0)` and assert
   `luau.profile.grant.rejected` with `invalid-arguments`.
5. Record the run id/journal in the issue; verify the task proof. Do not claim
   the runtime behavior until this passes.

## Next slices (in order)

1. **Profile rejoin** (this slice): implement the server accepted
   `profiles-server` save/load path; add `profile.save`/`profile.load`
   capabilities that queue the existing store ops; prove leave/rejoin and
   death-preservation. Native store/authority, Luau rejoin/death rule.
2. **Rewards/shop**: add `reward.on_kill`, `reward.get_share`,
   `shop.offers`, `shop.purchase`, use `profile.grant` for audited payouts;
   compose reward values/curves and upgrades in Luau; prove 50/50, 100/0,
   duplicate-not-paid, upgrade purchase/persistence, reward visual on every
   client. Extend the audit triggers: zero-damage contributor, share-sum
   mismatch, grant without source event, revision regression.
3. **Combat feedback**: keep hit/phase/damage in C++; add `combat.on_hit`,
   `effect.spawn`, `ui.damage_number`, `camera.shake`; compose feedback in
   Luau; prove server-confirmed hits drive the same effects on every client.
4. **RPG content/world**: author the healing pool, zones, shop placement, and
   goblin/thief/monster rules in Lua over native capabilities.
5. **1:1 mode migration**: use the proof template; Rocket League next after
   RPG.

## Constraints

- One shared checkout, one root dev-loop, one approved build at a time.
- A build note before compiler edits; `packet_registry_codegen.py --check`
  before sealing if packet-referencing sources changed.
- Do not use a header change for a new alert reason unless you accept the
  fanout; the alert intentionally reuses `DISAGREEMENT_INVALID_STATE` plus the
  `suspicious reward` description to avoid `packet-common.h` fanout.
- Proofs use pinned isolated runs; a build is not behavior proof.
- Preserve the dirty tree and other agents' changes.

## File ownership / changed paths

`docs/specs/mods/luau-scripting.md`,
`docs/specs/mods/luau-rpg-capability-gap.md`,
`docs/specs/mods/luau-api-reference.md`,
`docs/specs/gamemodes/rpg.md`,
`docs/specs/hotreload/hot-layer-latency-and-language.md`,
`docs/specs/data-saving/rpg-world-profile-sync.md`,
`config/luau/capabilities.json`, `config/luau/mimita-api.luau`,
`src/luau/luau-script-host.cpp`,
`src/network/disagreement-visuals.cpp`,
`src/network/server-gamemode.cpp`,
`docs/changelog/2026-12-10/20261210_1600-luau-rpg-migration-specs-profile-audit.md`.
