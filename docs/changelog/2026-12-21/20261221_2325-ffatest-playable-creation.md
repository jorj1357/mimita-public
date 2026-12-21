# Implement playable ffatest creation slice and head-only FFA proof

- Session ID: ses_d65b8dabdffeKpqu5i1mSHG00A
Owner: ffatest-impl
Date: 2026-12-21
Issue: `issue-66dded389b23`

## Summary

Implemented the first complete playable `My Creations > ffatest` slice through
the existing creation/Luau workflow and proved it on generation 1459:

- Creation-owned `working/mode.json` is copied from the `ffatest` template,
  resolved by `MapEditor::playTest`, loaded into `GamemodeRegistry` by
  `serverPolicyStartup`, and accepted by exact-match community mode resolution.
- Generic `win_condition: "free_for_all"` routes the creation-owned mode through
  native FFA lifecycle, scoring, results, timeout-stalemate and repeat owners.
- Added the `ffatest` template (map/mode/Luau script), actor preset, sniper and
  rifle weapon presets, movement preset, and weapon set 38.
- Added a generic mode-scoped `aim.origin` policy (`muzzle` default, `camera`
  opt-in). `ffatest` uses crosshair aim with camera/head origin so the visible
  crosshair matches the authoritative trace.
- Custom JSON hitscan weapons now route through the generic `AttackRequest`
  family; server claim validation classifies the validated body box and rejects
  disallowed body parts, while zero-damage shots do not send clamped 1-damage
  claims.
- Fixed remote NPC hitscan result damage and documented remaining gaps in the
  spec.

Changed files:

| Path | Change |
|---|---|
| `src/network/network-weapons.cpp` | custom JSON hitscan routing family fallback |
| `src/network/server-attack.cpp` | claim body-part classification, allowed-part rejection, claim diagnostics, kill weapon id |
| `src/config/gameplay-config.h` / `.cpp` | mode-scoped aim origin policy |
| `src/gamemode/gamemode.h` / `.cpp` | parse `aim.origin` |
| `src/gamemode/gamemode-runtime-resolver.cpp` | apply/clear aim origin override |
| `src/network/community-match-client.cpp` | expose aim origin in presentation evidence |
| `src/combat/weapon-fire-hit.cpp` | camera-origin hitscan origin for single and multi-pellet traces |
| `src/combat/weapon-fire-damage.cpp` | remote NPC result damage |
| `src/terminal/weapon-commands.cpp` | camera-origin clearance bypass, zero-damage claim gating, claim diagnostics |
| `config/world-projects/templates/ffatest/mode.json` | crosshair aim, camera origin, FFA settings, weapon set 38 |
| `config/gamemodes/masterlist/gamemode-masterlist.json` | `aim.origin` schema |
| `devscripts/scenarios/ffatest_v1.json` | creation/mode/NPC/aim-origin/phase assertions |
| `devscripts/scenarios/ffatest_combat_v1.json` | torso rejection + head kill proof |
| `devscripts/scenarios/ffatest_lifecycle_win_v1.json` | win/results/repeat proof |
| `devscripts/scenarios/ffatest_lifecycle_timeout_v1.json` | timeout stalemate/results/repeat proof |
| `docs/specs/gamemodes/headshot-ffa-luau.md` | decisions, runtime proof, remaining gaps |

## Evidence

- Build identity: generation 1459, `build/game/generation-1459/game-g1459.dll`,
  SHA-256 `4d5ce55e10e0514588c0fbac95ac414e27012f8f58ea3e2dff9f8329d4201464`,
  build request `build-request-bf1457cb2f8b`, attempt
  `game-dll-20261221T231520387152Z-0dfde9`.
- Creation/mode/NPC/phase proof: `ffatest_v1` passed 18/18 on run
  `20261221_231746`; journal
  `logs/2026-12-21/20261221_231746/client-01/events.jsonl`; screenshot
  `logs/2026-12-21/20261221_231746/client-01/screenshots/3380-ffatest_play.png`;
  evidence `evidence-d6dd28163485` (proven).
- Head-only combat proof: `ffatest_combat_v1` passed 9/9 on run
  `20261221_231704`; torso shot produced local hit part torso with
  `primary_damage=0` and no authoritative `weapon.shot.hit` or
  `server.damage.applied`; head shot claimed target 102 head damage 325 and
  produced `weapon.shot.hit` head 325, `server.damage.applied` head 325 killed,
  and `kill.reward` `ffatest_sniper`; screenshot
  `logs/2026-12-21/20261221_231704/client-01/screenshots/4333-ffatest_combat.png`;
  evidence `evidence-b3a690ee0cad` (proven).
- Win/results/repeat proof: `ffatest_lifecycle_win_v1` passed 7/7 on run
  `20261221_232008` with temporary working settings goal 1 and 1s timers;
  evidence `evidence-ea87b4f97e37` (proven); screenshot
  `logs/2026-12-21/20261221_232008/client-01/screenshots/5444-ffatest_lifecycle_win.png`.
- Timeout stalemate/results/repeat proof: `ffatest_lifecycle_timeout_v1`
  passed 5/5 on run `20261221_232050` with temporary working setting time limit
  3s; evidence `evidence-27c47ff54675` (proven); screenshot
  `logs/2026-12-21/20261221_232050/client-01/screenshots/3185-ffatest_lifecycle_timeout.png`.
- Local `ffatest` working mode/script were restored to the template after the
  temporary lifecycle settings were used.
- Issue workflow: stale research findings were superseded, readiness returned
  true before Gate 1, regression attempt 1875 passed, technical review finding
  `finding-cea9fd00451d` passed, and Level 1 milestone
  `milestone-327d25c286be` was recorded. Gate 2 human visual review remains
  pending and was not fabricated.
- Build postmortems: generations 1454–1459 measured; the 348.9s generation
  1455 build was caused by 57-source `gamemode.h` header fanout and was
  recorded in the issue.
- Changelog validation: `python devscripts/changelog.py --validate <this file>`.

# Decision record

### Change: Keep ffatest creation-owned and add only generic mode-scoped aim/claim capabilities

- Problem and observed evidence: the user requires a playable `My Creations >
  ffatest` mode editable in-game, with competitive avatars, forced first
  person, head-only scoring, configurable Luau NPC behavior, and repeating FFA
  rounds. Initial proof runs showed custom JSON hitscan weapons were dropped
  client-side, then showed the shared physical-aim viewmodel muzzle placed
  ffatest shots several meters ahead of the camera and missed crosshair
  targets; after camera-origin aiming, accepted head claims still logged the
  server trace torso actor part and zero-damage shots emitted clamped 1-damage
  claims.
- Options considered: hardcoding a permanent native `config/gamemodes/ffatest.json`
  mode was rejected because the mode must live in the creation project and be
  live-editable; changing shared hitscan to always use the camera origin was
  rejected because `docs/specs/weapons/weapons.md` requires the shared muzzle
  origin for other modes; leaving ffatest on physical aim was rejected because
  it did not satisfy the camera/head origin and "u see it = u shooting at it"
  requirement; trusting client claim body parts without classification was
  rejected because it would allow a torso hit to be reported as a head hit.
- Chosen option: keep ffatest creation-owned via `working/mode.json`, reuse
  generic `win_condition: "free_for_all"`, add an opt-in mode-level
  `aim.origin="camera"` policy with `crosshair` aim, route custom JSON hitscan
  weapons through the existing generic `AttackRequest` family, classify the
  validated claim body box on the server, and skip zero-damage shot claims.
- Why this option: it preserves shared muzzle-origin behavior for existing
  modes, keeps the creation editable without engine rebuilds, reuses existing
  FFA/scoring/avatar/weapon owners, and makes authoritative head-only results
  match the visible crosshair while rejecting body hits.
- Falsifiable check: on generation 1459, `ffatest_v1` reports mode `ffatest`,
  camera-origin crosshair aim, 8 actors and FFA phases; `ffatest_combat_v1`
  reports zero torso hit/damage events and a head hit/damage/kill with
  `body_part=head` and `weapon=ffatest_sniper`; win and timeout lifecycle
  scenarios report results phase 6, repeat countdown and active phases.
- Rollback: revert the new template/preset data, creation-mode loader changes,
  `aim.origin` policy, generic hitscan claim classification/gating changes, and
  proof scenarios; preserve unrelated shared-checkout edits and existing mode
  data.

## Unresolved gaps

- Full local body hiding in first person (currently head/cosmetics only) and a
  camera-attached equipment viewmodel presentation remain incomplete.
- AWP charge curve, aim/crouch movement speed modifiers, crouch recoil scaling,
  script-commanded NPC aim/attack, replicated scripted shot visuals, and live
  mode/weapon policy reload remain unimplemented or partial.
- Rifle cadence (0.03s vs 5 ticks), avatar-pair hit volume normalization, and
  native FFA simultaneous threshold/disconnect/respawn policies remain open
  decisions.
- Gate 2 human visual acceptance has not been recorded; the agent does not
  claim visual acceptance from screenshots alone.
