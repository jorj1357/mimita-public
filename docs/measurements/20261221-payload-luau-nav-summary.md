# Payload Luau navigation/role slice — Gate 1 evidence summary (2026-12-21)

Issue `issue-676d43d88c5a`; parent `issue-b3d7a9a0efb8`; rule
`R-PAYLOAD-LUAU-NAV-01` in `docs/specs/gamemodes/payload-luau-npc.md`.

Scope proven: **Payload on `mimita-pipes` loads its map-bound world-project
Luau policy without `--luau-project`; script-authored attacker/defender role
goals drive navigation; native Payload role/guard/Return/travel-slot/home-press
policy does not act for script-owned actors; live edit, syntax rollback,
repair and deliberate wrong-policy mutation work on the same living actor.**
This is not full Payload combat ownership or human Gate 2 acceptance.

## Pinned candidate

| Item | Value |
|---|---|
| EXE artifact | `2026-12-20T23:22:33.198663Z` |
| Game DLL generation | `1444`, `build/game/generation-1444/game-g1444.dll`, sha256 `81e169fdbae42a9d7c9e528c5dda44ef6742421a860d6441a32ace796661380e` |
| Build request / attempt | `build-request-62dff88dd67a` / `game-dll-20261221T055019223458Z-2bc8dc` (`build-request-5f1addd79309` published 1443 first; 1444 fixed an API namespace ordering bug) |
| Profile / launch | `payload-luau-proof`, launch mode 33, map `mimita-pipes`, mode `payload`, headless isolated run |
| World project | `%LOCALAPPDATA%/Mimita/WorldProjects/mimita-pipes/working/scripts/payload-npc-policy.luau` |
| Policy source mirror | `scripts/modes/payload/npc_navigation.luau` |
| Driver | `python devscripts/scenarios/payload_luau_nav_driver.py --phase {positive,mutation} --build-id 2026-12-20T23:22:33.198663Z --game-generation 1444` |
| Positive run | `20261221_055517` — `docs/measurements/20261221_055517-payload-luau-nav-positive.json` (PASS) |
| Mutation run | `20261221_055545` — `docs/measurements/20261221_055545-payload-luau-nav-mutation.json` (PASS as designed) |
| Soak run | `20261221_055648` — `docs/measurements/20261221_055648-payload-luau-soak.json` (75 s) |

## Positive run assertions (all PASS)

- `PAYLOADLUA-LOAD-01`: `luau.script.loaded` `payload-npc-policy` hash
  `83066459…` in world `mimita-pipes` at tick 0 with no launch project override.
- `PAYLOADLUA-ROLE-01`: accepted script goals with `attacker_push`,
  `attacker_push_return`, `defender_contest` and `defender_contest_return`
  labels; `npc.policy-owned` emitted.
- `PAYLOADLUA-GOAL-01`: `npc.goal-changed` joins actor 100009, decision 67,
  `goal_source=script`, `goal_script_hash=83066459…`, label `attacker_push`.
- `PAYLOADLUA-NATIVE-SUPPRESS-01`: zero `npc.payload-role` or
  `payload.npc-return` rows after ownership for script-owned actors.
- `PAYLOADLUA-EDIT-01`: live save to H2 `f6c46af3…` → `luau.script.reloaded`
  host `reload_latency_ms=9.0`, measured save-to-activation 40.1 ms.
- `PAYLOADLUA-EDIT-SAME-ACTOR-01`: same living actor 100009 (zero
  `npc.respawn`), H2 decision 115, goal moved 2.975 units when the script's
  role radius constants changed.
- `PAYLOADLUA-EDIT-ACTION-02`: `npc.goal-changed` joins H2 decision 115 and
  new goal position.
- `PAYLOADLUA-ROLLBACK-01/02`: invalid syntax rejected (`Expected identifier
  ... got '='`), active hash stayed H2, zero decisions used the bad hash, H2
  continued emitting API calls.
- `PAYLOADLUA-REPAIR-01`: repaired H3 `ba964ff2…` reloaded and changed the next
  decision (163) for the same actor.

## Mutation and soak evidence

- Mutation run: wrong policy radius constants (40 m) produced 99 wrong goals,
  all outside the 12 m cart radius; `PAYLOADLUA-MUTATION-RADIUS-01` failed as
  intended. Live restore Hwrong→H3 produced accepted H3 goals (decision 100).
- Soak run: 24 `npc.policy-owned`; 0 native Payload role/Return rows after
  ownership; 1,875 goal outcomes and 1,899 accepted goals with both attacker
  and defender role labels; 11/12 defenders moved >20 units and 10/12 descended
  >5 units along the authored route; all 12 attackers moved toward/around the
  cart. `payload.cart-trace` (76 samples) mean in-cart-height-band ratio 0.328,
  mean in-volume ratio 0.085 — full 90% cart occupancy acceptance is **not**
  met by this navigation/role slice.
- Server tick windows in the soak include startup: max `total_p99_ms` 6128.8,
  later windows 22–49 ms; 7 `luau.tick.budget_exceeded` rows. Clean steady-state
  budget proof remains open.

## Known gaps / remaining work

- Script sources live in the world-project store; the map-ID auto-binding only
  loads a project that exists. A clean machine needs a generic seed/install path
  for the `mimita-pipes` project (or creator opens/creates it in the editor).
- The live edit proof used an atomic working-file write (same external-edit
  reload path as the editor). Opening the in-game code editor and saving there
  on the same run is still a separate UI proof.
- Native NPC combat, aim, weapon selection, target selection, state machine,
  perception and traversal policy still run for script-owned actors; only the
  Payload role/Return/guard/travel-slot/home-press and navigation destination
  ownership were removed here. Their removal is the next parent-issue slice.
- Headless isolated run only; visible human Gate 2 review and visual capture
  remain open.
