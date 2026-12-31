# RPG part-bound spawner and live proof

## Changes

- `src/luau/luau-script-host.cpp:11258-11278` exposes the anchored block parent to its attached Script. Before, `installApi(state);` was followed by `lua_newtable(state);`. The addition includes `lua_setglobal(state, "script");` and the block ID and position fields.
- `scripts/creators/monsterspawner.luau:37-47,90-97,113-150` uses `position = { x = script.parent.x, y = script.parent.y, z = script.parent.z }`, checks proximity every second, and adopts named survivors after reload. The previous proximity handler contained `if state and event.actor_type == "player" and state.sequence < state.count then` and activated once.
- `docs/specs/creators/monster-spawner-luau.md:17-56` adds the part-bound contract, proof instructions and reload limits. The prior decision described `The existing \`monsterspawner\` is the proximity baseline.`
- New `config/world-projects/templates/rpg-spawner-proof/template.json:2` adds `"template_id": "rpg-spawner-proof"`. New `mode.json:2` adds `"id": "rpg"`. New `map.json:93,1518-1541` adds the marker, radius ring and Script attachment with `"parent_id": "goblin-spawner"`.
- New `devscripts/scenarios/rpg_spawner_part_proof_v1.json:78-100` adds the `"id": "reload"` step alongside the teleport and cap checks.
- New `devscripts/spawner-proof.py:7-63` adds the journal summary and `Cap observed` and `Limit violations` checks.
- New `docs/evidence/rpg-spawner/20261230_065347.md` and `20261230_070315.md` add `Native-confirmed spawns: 10 / 10 reported` and the timestamped state transitions.
- `devscripts/dev_loop/dashboard_host.py:186-189` replaces `if not started or _process_identity(pid).get("process_started_utc") != started:` with `if not same_process_identity(expected, {"pid": pid, **identity}):` and constructs the expected identity.
- `devscripts/quality/test_dashboard_themes.py:59-70` adds `def test_attach_compares_start_time_at_launcher_precision(self):` and checks matching and changed milliseconds. There was no prior test for this case.
- `docs/specs/dev-loop/dashboard.md:83-87` adds `2026-12-30, RPG spawner live review. Compare the dashboard row's process start` and the identity acceptance contract. There was no prior clarification for this case.

## Evidence

Build request `build-request-5093c066975d` published generation 1719. Build attempt `game-dll-20261230T065139865985Z-5adfb8` completed in 48.535 s. The postmortem in `.dev/build-timings/game-dll-20261230T065139865985Z-5adfb8.json` identifies 37.013 s for the Luau host source and 3.970 s linking. The shared build used the existing root dev-loop.

Run `20261230_070315` passed 7 scenario assertions. Its journal confirms 10 native spawns, outside/active/at-limit transitions and a reload at the cap with no additional spawns. See the [readable report](../../evidence/rpg-spawner/20261230_070315.md) and `logs/2026-12-30/20261230_070315/scenario-results/`. Earlier run `20261230_070114` timed out at the cap as the player moved outside the radius. The successful run started closer to the marker.

Live run `20261230_070742` was opened and teleported inside for review. The dashboard initially rejected a matching process due to timestamp precision. After the fix, six dashboard tests passed and the game was visibly rendered inside Client windows. The performance overlay was disabled successfully. A previous live run `20261230_070430` crashed after a repeated teleport. The cause remains unknown and is recorded in `issue-c665496f3fec`. Human visual acceptance, multiplayer occupancy and replacement after a kill remain unverified.

## Decision record

Problem and evidence. The previous script used fixed positions and one-time proximity activation. A visible region alone could not prove the actual living cap.

Alternatives considered. A second native spawner would duplicate NPC ownership. Fixed coordinates would make copied parts difficult to reuse. Journal inspection alone would make proof cumbersome.

Chosen option. Expose the existing authored block parent to Luau, keep spawn policy in the script, and summarize native-confirmed events in a small command. This keeps the existing NPC owner and makes the proof readable.

Falsifiable check. The visible playtest must enter and leave the radius, reach 10 living NPCs, reload without duplicate spawns, and match every reported spawn to a native event. The [spec decision log](../../specs/creators/monster-spawner-luau.md) records the ownership and limitations.

Dashboard decision. Raw timestamp precision prevented hosting the live client. Reuse the existing identity comparison because bypassing identity validation could host a different process. The focused test must accept equal milliseconds and reject a changed millisecond, and the client must render in the dashboard.
