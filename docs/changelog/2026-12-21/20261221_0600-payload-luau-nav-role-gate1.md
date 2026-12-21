# Payload Luau map-bound policy + navigation/role ownership Gate 1

- Agent `payload-luau-full` (session `session-b6f51f7f823a`,
  work `work-423e8667e289`)
- Task: `issue-676d43d88c5a` / parent `issue-b3d7a9a0efb8`; Payload loads its
  Luau policy on `mimita-pipes`, Luau owns navigation and attacker/defender
  role goals, native Payload role/Return/home-press policy is suppressed for
  script-owned actors, and live edit/rollback/mutation are proven.

## Decision record

Problem/evidence: the Payload policy file existed as a loose script under
`scripts/modes/payload/`, but the server only loads WorldProjectStore working
scripts and had no link to the map. Native `server-gamemode.cpp` role slots,
guard anchors, Return latch, travel slots and `npc.cpp` home-press/Payload
utility policy also competed with a script goal. Generation 1443 loaded the
map-bound project but failed at script runtime because inserting
`objective.get_state` inside the contiguous `world.*` block of `kApiFunctions`
split the `mimita.world` table and erased `world.get_time`.

Options considered: (a) hardcode the `scripts/modes/payload` path in C++ -
rejected because it is not the editable world-project source and would be a
mode-specific binding; (b) require `--luau-project` for every Payload run -
rejected because default Payload launch would not load its script; (c) leave
native Payload role/Return/home-press active beside a script goal - rejected
because it silently competes with the accepted script decision; (d) bind a
server with no explicit override to the WorldProjectStore project whose ID
equals the loaded map ID, label accepted goals with script intent, and mark
script-owned actors so native Payload role/Return/travel-slot/home-press paths
skip for them - chosen.

Chosen option and why: generic map-ID project binding makes any map project
editable in the existing world-project integration without C++ mode branches;
optional goal `label` joins script role intent through the existing
`luau.world.npc_goal` / `npc.goal-changed` / `npc.goal.outcome` chain; edge
events `npc.policy-owned`/`npc.policy-released` make native suppression
observable. The design lives in `R-PAYLOAD-LUAU-NAV-01`
(`docs/specs/gamemodes/payload-luau-npc.md`), `R-NPC-GOAL-01`
(`docs/specs/npc-behavior/npc-behavior.md`) and the 2026-12-21 decision log in
`docs/specs/mods/luau-scripting.md`.

Falsifiable check: Payload on `mimita-pipes` loads world project
`mimita-pipes` with no launch override; script goals carry attacker/defender
role labels; same actor 100009 adopts a changed goal under a live edit with no
respawn; invalid syntax keeps the prior hash; a 40 m wrong-policy mutation
fails the 12 m cart-radius assertion; owned actors have zero native Payload
role/Return rows after ownership. Reported by runs `20261221_055517` (positive)
and `20261221_055545` (mutation) on generation 1444.

## Changes

- `src/luau/luau-script-host.cpp`: server default project resolution by loaded
  map ID when a matching WorldProjectStore project exists; optional bounded
  `label` on `npc.request_goal`; fixed `objective.get_state` placement so
  `world.*` API bindings stay grouped.
- `src/npc/npc.cpp`, `src/npc/npc-internal.h`: script goal trace label,
  `npc.policy-owned` / `npc.policy-released` edges, script destination
  authoritative over combat movement while owned, native Payload home-press
  skipped for script-owned actors.
- `src/network/server-gamemode.cpp`: native Payload role/guard/travel-slot and
  Return latch skipped for actors with an active script goal.
- `config/luau/capabilities.json`: `objective.get_state` emitted event and
  `npc.request_goal` label contract.
- `scripts/modes/payload/npc_navigation.luau`: complete navigation/role
  policy for Payload with `attacker_push`/`defender_contest` role labels,
  off-level route return labels and bounded one-second goal renewal.
- `devscripts/scenarios/payload_luau_nav_driver.py`,
  `devscripts/scenarios/payload_luau_soak_measure.py`,
  `devscripts/dev-profiles/payload-luau-proof.json`: Gate 1 positive/mutation
  driver and 75 s soak measurement helper.
- `docs/specs/gamemodes/payload-luau-npc.md`,
  `docs/specs/npc-behavior/npc-behavior.md`,
  `docs/specs/mods/luau-scripting.md` and the evidence summary
  `docs/measurements/20261221-payload-luau-nav-summary.md`.
- `config/hot-reload/packet-ledger.json`: regenerated after source edits.
- Disk recovery for the build gate: removed 52 obsolete
  `.dev/hotswap-rollback` DLL copies (kept newest two), raising C: free from
  ~0.23 GB to 9.99 GB after attempt `game-dll-20261221T053335300121Z-6fc44b`
  failed `disk_low`.

## Validation

- Builds: `build-request-5f1addd79309` published gen 1443 (attempt
  `game-dll-20261221T053920700843Z-286b23`); `build-request-62dff88dd67a`
  published gen 1444 (attempt `game-dll-20261221T055019223458Z-2bc8dc`, DLL
  sha256 `81e169fdbae42a9d7c9e528c5dda44ef6742421a860d6441a32ace796661380e`).
  First attempt `build-request-4ef9b867d449` failed pre-compile at the disk
  gate (`disk_low: 314 MB free, need 2048 MB`).
- `python devscripts/scenarios/payload_luau_nav_driver.py --phase positive
  --build-id 2026-12-20T23:22:33.198663Z --game-generation 1444` → PASS, run
  `20261221_055517`.
- `python devscripts/scenarios/payload_luau_nav_driver.py --phase mutation
  --build-id 2026-12-20T23:22:33.198663Z --game-generation 1444` → PASS as
  designed, run `20261221_055545`.
- Soak run `20261221_055648` (75 s): 24 owned actors, 0 native Payload
  role/Return rows after ownership, both role label families emitted, 11/12
  defenders moved >20 units and 10/12 descended levels; full 90% cart
  occupancy and steady-state tick budget remain open.
- `python devscripts/packet_registry_codegen.py --check` passed (packets=89).

## Remaining work and human review

Full Payload acceptance and parent migration remain open: native combat, aim,
weapon selection, target selection, perception, state machine and traversal
policy still execute for script-owned actors; clean-machine world-project
seeding, in-game editor UI save proof, visible/human Gate 2 review and
steady-state tick budget proof remain. See
`docs/measurements/20261221-payload-luau-nav-summary.md`.
