# TDM NPC spacing, route diversity and stuck baseline (generation 1764)

Date: 2026-12-31
Issue: `issue-734b62c71cd1`; parent `issue-df8a47013261`
Build: game generation **1764**, EXE artifact
`2026-12-31T07-40-12.041170Z` (SHA-256
`d0284707dd94b823377769dcf112c5eb173de01b7491ebbfb2bc5f740dd4556c`),
DLL `build/game/generation-1764/game-g1764.dll` (SHA-256
`d81e57a43d62325cea952c6c293743ae4e48e619f84e867a4974b4dde789b585`).

This is a pre-change baseline and a Luau policy comparison on the same pin.
It is not the final two-client project-map proof, which requires the map
loader build described below.

## Baseline: unmodified TDM script

Run **`20261231_200430`**, profile `tdm-validation`, launch mode 41, map
`dust2cyberiav4`, two visible clients. Server and both clients recorded
`map.server-load-success` / `map.load-success` for
`assets/maps/dust2cyberiav4.glb`; server `network.mode.start` and client
`network.mode.active` reported `dust2cyberiav4`; TDM project script hash
`52e0b833ffc474ff30e748babf5128caf9b3404b9e1b15caefb28856b764e832` loaded and
reached `active`.

Equal 11,760-tick measurement window from
`logs/2026-12-31/20261231_200430/server-01/events*.jsonl` using
`python devscripts/analyze-tdm-npc.py logs/2026-12-31/20261231_200430
--max-tick 11760 --json-out docs/evidence/tdm-map-npc/20261231_200430-baseline.json`:

| Metric | Baseline |
| --- | ---: |
| nearest-neighbor samples | 16,117 |
| nearest p01 / p05 / median / min | 0.816 / 1.467 / 5.426 / 0.001 m |
| samples below 1.2 m | 295 |
| distinct 4 m goal cells | 310 |
| distinct 4 m nav-result cells | 69 |
| `npc.corner-stuck` | 43 |
| `npc.movement-progress-failed` | 306 |
| `npc.stuck-recovery` | 165 |
| `npc.stuck-episode` (recovered episodes) | 59 |
| script detours | 0 |

Positions are sampled server-side from `npc.move-input.applied`,
`npc.nav.result`, `npc.goal-changed`, `npc.target-changed`,
`npc.utility-decision` and `npc.attack-gate`, accumulating each actor's last
known position; nearest-neighbor distances are computed when an actor emits a
position update.

## Policy candidates tested in the editable TDM project script

Both candidates were loaded through the existing external working-script
watch and live reload on generation 1764, without touching the leased source
file. The repository source patch remains a proposal to the active animation
owner (`scripts/modes/tdm/init.luau` lease).

### Candidate A — direct move input (rejected)

Run **`20261231_202004`**, one headless client, profile `tdm-validation`,
map `dust2cyberiav4`. Working script hash
`fb7650eca50a249626c4aec13d7834c438c3122c793c503423423a0a42973be9` reloaded
at tick 1049. Script targeted with a load penalty, unique ring sectors,
separation and direct `npc.set_move_input`; script location
`TDM NPC detour actor=...`.

Over 15,780 ticks: nearest median 6.119 m, p05 1.908 m, 4/6,494 samples below
1.2 m; goal cells 361; corner-stuck 22, progress-failed 86, recovery 9,
stuck-episode 169; **114 script detours**. Rejected because direct steering
still required excessive per-actor detours and produced worse spacing than
native-navigation routing.

### Candidate B — Luau destinations through native navigation (selected)

Run **`20261231_202245`**, one headless client, profile `tdm-validation`,
map `dust2cyberiav4`. Working script hash
`40f08bd4daf240e895c8c0a69821e03150bde46268c5c0857278774825311320` reloaded
at tick 735. Outside engagement range the script calls `npc.request_goal`
with a load-balanced target sector and separation offset; native Recast
computes the path. Inside engagement range it owns orbit input through
`npc.set_move_input` with a 0.2 s bound. A 0.8 s no-progress window rotates
the actor's sector by 90 degrees and logs one `TDM NPC detour` message.

Equal 11,760-tick measurement window:

| Metric | Baseline | Candidate B |
| --- | ---: | ---: |
| nearest-neighbor samples | 16,117 | 14,750 |
| nearest p01 / p05 / median / min | 0.816 / 1.467 / 5.426 / 0.001 m | 1.514 / 2.466 / 13.791 / 0.307 m |
| samples below 1.2 m | 295 | 72 |
| distinct 4 m goal cells | 310 | 529 |
| distinct 4 m nav-result cells | 69 | 190 |
| `npc.corner-stuck` | 43 | 5 |
| `npc.movement-progress-failed` | 306 | 15 |
| `npc.stuck-recovery` | 165 | 4 |
| `npc.stuck-episode` | 59 | 158 |
| script detours | 0 | 36 |

At 14,580 ticks the same run had 529 goal cells, 190 nav cells and 36
script detours, with p05 2.466 m and 72/14,750 samples below 1.2 m. The
`npc.stuck-episode` event fires after a wall-contact stuck episode clears and
reports net displacement; the rise is consistent with more actors traversing
the map, while corner-stuck, progress-failed and recovery events fell
sharply. This metric is therefore reported separately from unresolved stuck
behavior and is not used alone as a pass criterion.

Artifacts:

- `docs/evidence/tdm-map-npc/20261231_200430-baseline.json`
- `docs/evidence/tdm-map-npc/20261231_202245-nav-goal-policy.json`
- `docs/evidence/tdm-map-npc/20261231_202004-direct-move-policy.json`
- Journals: `logs/2026-12-31/20261231_200430/`,
  `logs/2026-12-31/20261231_202245/`, `logs/2026-12-31/20261231_202004/`

Limits: headless policy runs used one client (still the full nine-NPC TDM
roster); final two-client proof and human visual review remain separate.
