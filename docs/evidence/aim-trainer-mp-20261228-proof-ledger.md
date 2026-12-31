# Aim Trainer multiplayer proof ledger — 2026-12-28

Issue: `issue-61d8a9f0c427`
Spec: `docs/specs/gamemodes/aim-trainer-multiplayer.md`
Proof contract: `docs/specs/gamemodes/aim-trainer-multiplayer-proof.md`

All runs below were launched through the root dev-loop as isolated test runs
with `run.json` pinned to the published game DLL generation stated. Build
evidence, runtime scenario verdicts, and human acceptance are kept separate.
A scenario PASS is not human visual/multiplayer acceptance.

## Published generations

| Generation | Attempt | Result | Notes |
| --- | --- | --- | --- |
| 1705 | `game-dll-20261228T212113267747Z-ac3a5a` | BROKEN RUNTIME | Compiled/linked, but every run crashed at ~tick 600 in host EXE `HostServerEntityAdapter::readPlayerSession`. Root cause: `ServerPlayer`/`ServerInput` layout changed while resident `mimita.exe` is older; fixed by restoring `src/network/server-player.h` to HEAD layout and moving secondary/held + duel spawn yaw to DLL-only `src/network/server-player-aux.h`. |
| 1706 | `game-dll-20261228T215545176911Z-d4bfd9` (request `build-request-386f5dc17fb5`) | OK | Restores EXE ABI and includes A/B/C/TDM diffs + TDM `weapon.define`/`installApi`; 123 TUs, compile 1314.8s, link 8.5s. Survives tick 600; `game.state.domain-parity` emitted. |
| 1707 | `game-dll-20261228T224635547784Z-9c88dd` (request `build-request-e567162e2f56`) | OK | A follow-up fixes: aimtrainer spawn ownership in `server-gamemode.cpp` (native countdown no longer relocates script player/NPCs), scheduled/scenario input bypass for unfocused/cursor_mode!=2 windows, session request drain independent of input block. Compile 471.9s. |
| 1708 | `game-dll-20261228T232611365299Z-128dd6` (request `build-request-f21ec16958a9`) | OK | B grapple fix: downward gravity in tool projectile and authoritative grapple pull pose so client movement reports do not overwrite pull; single/limited TU incremental. |
| 1709 | `game-dll-20261228T233559921761Z-216f19` (request `build-request-4882bd2a36a3`) | OK | B moving-anchor preset/debug-kill cleanup change in `src/tools/aim-tool-runtime.cpp`; single-file compile 23.2s. Cleanup_v1 PASS on 1709. |
| 1711 | `game-dll-20261228T234607665862Z-60cec2` (request `build-request-795839449f07`) | OK | B fixed preflight compile for `moveanchor` debug hook after failed request `build-request-626073546b0b` (attempt `game-dll-20261228T234259832690Z-d15db8`, `RuntimeState`/`GrappleState`/`updateVisualRevision` out-of-namespace errors); current published generation, tree compiles. |

## Scenario results

| Scenario | P rows (expected) | Gen | Run ID | Verdict | Observed values / notes |
| --- | --- | --- | --- | --- | --- |
| `aimtrainer_mp_session_v1` | P04, P09/P10 role path, P33 cleanup | 1706 | `20261228_221936` | PASS | 9/9 assertions: `luau.session.joined` 2, `state.published` 2, `state.received` 2, script ready 1, `aim.mode.started` 1, `aim.arena.assigned` 1, no script fail, no process crash. Journals: `logs/2026-12-28/20261228_221936/{server-01,client-01}/events.jsonl`, `dev-loop/events.jsonl`. |
| `aimtrainer_mp_session_v1` | P04/P33 | 1706 | `20261228_223406` | PASS | Repeat PASS by worker A on gen 1706 after TDM released files. |
| `aimtrainer_mp_modes_targets_v1` | P07/P08/P14/P15/P16 | 1706 | `20261228_222104` | PASS | 8/8 assertions: mode started 1, target spawned 4, target sample 228, score changed 2, shot 1, no bounds violation, no script fail/crash. Journals under `logs/2026-12-28/20261228_222104/`. |
| `aimtrainer_mp_beam_v1` | P17/P18 | 1707 | `20261228_225738` | PASS | 17/17 assertions. 43 `luau.tool.beam.sample` (33 `hit_kind=npc` target 100 `damage_applied=1` each, 10 `hit_kind=world` miss `damage_applied=0`, ammo 999999→999969); 43 `luau.tool.beam.rendered`; 34 `server.damage.applied`/`luau.combat.hit` incl. duplicate probe; 1 `luau.tool.beam.duplicate_damage`; 0 mismatch; 0 crash; bad config rejected. Journals: `logs/2026-12-28/20261228_225738/{client-01,server-01}/events.jsonl`. |
| `aimtrainer_mp_beam_v1` | P17/P18 | 1706 | `20261228_222337` | FAIL (15/17) | Pre-fix evidence: spawn relocation by native countdown moved player/NPCs; all 30 samples hit world; duplicate probe damaged NPC; led to A spawn ownership fix + C spawn pin. |
| `aimtrainer_mp_gui_v1` | P01–P03 | 1706 | `20261228_224256` | FAIL (13/16) | Solo run after connection healthy: menu open/render, locked click rejected, click-outside no-op, cursor release, friendly_fire request id 370849055 applied rev3, slider request 370849056 applied rev5, text_input changed. Remaining: `A-P03-APPLIED` third request rejected `invalid_allowed_tools` (scenario typed duplicate/invalid list); `A-P02-CURSOR-RESTORED` expected cursor_mode=2 but isolated playtest started unlocked (0); `A-P02-KEYBOARD-CLOSE` no `menu_close` keyboard click (Tab/Enter focused wrong widget). Runtime Lua/scenario fixes pending, then rerun. |
| `aimtrainer_mp_scope_v1` | P19–P22 | 1707 | `20261228_230318` | PASS | 22/22 assertions: scope on FOV/sensitivity/speed 0.5, unscoped min body 15/head 45, full charge body 75/head 225, partial 19..60, full charge at 60, charge reset 0 on fire, resumes, unscoped clears charge, view punch 5 with rejected shot not adding punch, empty clip rejected, no mismatch/crash. Journals under `logs/2026-12-28/20261228_230318/`. Earlier 230051 failed 2 head assertions (aim z=2.9 hit torso); fixed. |
| `aimtrainer_mp_scope_render_rate_v1` | P20 | 1707 | `20261228_230436` | PASS | Full charge 2 events, full body 75, reset 0, punch 1, no mismatch/crash; render-rate independence. |
| `aimtrainer_mp_duel_v1` | P11 | 1707 | `20261228_230342` | PASS | 6/6: `aim.npc.configured` 16, `aim.respawned` 15, `aim.score.changed` 30, zero NPC attack actions while disabled, no script fail/crash. One NPC replacement per elimination. |
| `aimtrainer_mp_npc_v1` | P12/P13 | 1707 | `20261228_230734` | PASS | 7/7: `aim.npc.configured` 1, `aim.npc.policy` 791, `aim.npc.action` 39 (>=2), zero rejected actions/policy violations, no script fail/crash. |
| `aimtrainer_mp_modes_targets_v1` | P07/P08/P14–P16 | 1707 | `20261228_230638` | PASS | Repeat on 1707: 8/8 (targets 4, samples 140, score changed 1, shot 2, no bounds violation/crash). |
| `aimtrainer_mp_session_v1` | P04/P33 | 1707 | `20261228_230548` | PASS | Repeat on 1707 with A fixes: 9/9 (joined 3, state published 3, state received 3, script ready/mode started/arena assigned 1, no fail/crash). |
| `aimtrainer_mp_bow_v1` | P23/P24 | 1707 | `20261228_230844` | PASS | 20/20: charged-1 3, charged-60 1, fired speeds 10 and 50 m/s, visible/collision radius 0.15, contact 1, resolved 1, damage owner 1, expired 2, rendered 208, cancel 1, clip 999/reserve 9999, bow modifiers 3, no dup/mismatch/tunnel/crash. Earlier 230701 failed float-equality assertion (fixed with approx `value` key). |
| `aimtrainer_mp_gui_v1` | P01–P03 | 1707 | `20261228_232458` | PASS | 18/18 with focused visible window and A runtime menu/scenario fixes: menu render/open/close, locked cursor click rejected/no-op, cursor capture restore, checkbox/slider/text_input changes, 3 settings.update requests received+applied, keyboard close, screenshots captured. Earlier 224256/231038/232001 failed subset (documented above); human visual acceptance still required. |
| `aimtrainer_mp_npc_parity_beam_v1` | P28 | 1707 | `20261228_232433` | PASS | NPC beam parity scenario all assertions pass. |
| `aimtrainer_mp_npc_parity_bow_v1` | P28 | 1707 | `20261228_232523` | PASS | NPC bow parity scenario all assertions pass. |
| `aimtrainer_mp_npc_parity_grapple_v1` | P28 | 1707 | `20261228_232618` | PASS | NPC grapple parity scenario all assertions pass (superseded for gravity fix by gen 1708 rerun pending). |
| `aimtrainer_mp_npc_parity_rifle_v1` | P28 | 1707 | `20261228_232702` | PASS | NPC rifle parity scenario all assertions pass. |
| `aimtrainer_mp_isolation_private_v1` | P07 | 1708 | `20261228_232831` | PASS | Private arena scenario PASS on gen 1708 (after 231626 startup BLOCKED); journals preserved. |
| `aimtrainer_mp_join_v1` | P06 | 1708 | `20261228_232913` | PASS | Repeat PASS on gen 1708 (password-protected join + no password leakage); also PASS `231511` on 1707. |
| `aimtrainer_mp_cleanup_v1` | P33 | 1707 | `20261228_232210` | FAIL (scenario assertion mismatch) | Journal actually has `luau.session.cleaned` 1, `aim.session.cleaned` 2, `luau.tool.cleaned` 3, `luau.actor.remove` 1, world part removed 2, no crash/script fail; scenario asserted `luau.script.stopped`/`cleanup` which are not emitted on `mapeditor return` (script.cleanup only with ownedParts). C updating scenario to canonical contract events and rerunning. |
| `aimtrainer_mp_creator_workflow_v1` | P31 | 1707 | `20261228_232112` | INCONCLUSIVE | `edit_probe_v2` used wrong project id `aimtrainer_mp_creator` vs created `aimtrainer_mp_creator_workflow_v1`; save rejected "cannot read file". C fixing scenario project ids and rerunning. |
| `aimtrainer_mp_host_departure_v1` | P10 | 1707 | `20261228_232029` | PASS | Host joined, script ready, mode started, no script fail/crash (single-client host-departure path; retry 232721 timed out on load, superseded). |
| `aimtrainer_mp_grapple_v1` | P26/P27 | 1708 | `20261228_232908` | FAIL | Gen 1708 B gravity/pull fix published; scenario released hook at tick 506 after firing tick 467 (~0.65s) before 34m target arrival (~1s+), so no attach/pull. B increasing hold delay; rerun pending. |
| `aimtrainer_mp_duel_v1` | P11 | 1706 | `20261228_223224` | FAIL (superseded) | Before 1707 input/spawn fixes: `agent.hold` gated, no tool action/samples; superseded by PASS 230342. |

| `aimtrainer_mp_npc_parity_scoped_v1` | P28 | 1708 | `20261228_233004` | PASS | NPC scoped parity scenario PASS. |
| `aimtrainer_mp_grapple_v1` | P26/P27 | 1708 | `20261228_233233` | PASS | 12/12: attach world first_contact 1, pull 21 samples speed 41.30..49.89 <= cap 50, rendered 53, released/cleanup, no arrived/speed_exceeded/orphan/crash. |
| `aimtrainer_mp_grapple_moving_anchor_v1` | P27 | 1711 | `20261228_234815` | PASS | 12/12: actor attach NP anchor 1, anchor moves distinct 2 values `[0,2,2.684]` -> `[0.4,2,2.684]`, 18 actor pull samples min 49.99997 max 50.00002 <= cap 50.01, cap field 50, death cleanup 1, rendered 56, no arrived/speed_exceeded/orphan/crash. Supersedes failed/inconclusive 233333/233753/233920/234127 on gen 1708/1709. |
| `aimtrainer_mp_join_v1` | P06 | 1708 | `20261228_233537` | PASS | Repeat on 1708; accepted join/no password leakage. |
| `aimtrainer_mp_vote_v1` | P09 | 1708 | `20261228_233434` | PASS | Basic host vote opened/resolved/request applied; multi-client majority/tie/timeout/disconnect not exercised. |
| `aimtrainer_mp_host_departure_v1` | P10 | 1708 | `20261228_233623` | PASS | Repeat PASS on 1708. |
| `aimtrainer_mp_gui_v1` | P01–P03 | 1708 | `20261228_233152` | PASS | Repeat PASS 18/18 on 1708. |
| `aimtrainer_mp_cleanup_v1` | P33 | 1709 | `20261228_233821` | PASS | 9/9 with canonical events: mode started 1, npc configured 1, `luau.session.cleaned` 1, `aim.session.cleaned` 2, `luau.tool.cleaned` 3, `luau.actor.remove` 1, `luau.world.npc_move_input_cleared` 1, no script fail/crash. Host still omits `luau.script.stopped`/`cleanup` on mapeditor return. |
| `aimtrainer_mp_creator_workflow_v1` | P31 | 1709 | `20261228_234116` | FAIL (fork gap) | Reload/rejected/script-ready pass; fork emits only 1 `aim.mode.started` + 1 `luau.script.failed` because `worldproject fork` omits `working/mode.json`; fork runs sandbox. P31 fork requirement UNPROVEN. |
| `aimtrainer_mp_load_stage_8_v1` | P32 | 1708 | `20261228_233421` | PASS (single participant only) | 17 `luau.metrics.load.window`, participants=1, hardware 12 logical CPUs Intel64 Family6 Model186, p50 16.80ms p95 29.55ms p99 34.06ms, errors 0 drops 0, bandwidth/memory 0. NOT 8-participant load proof. |
| `aimtrainer_mp_load_stage_32_v1` | P32 | 1708 | `20261228_233527` | PASS (single participant only) | participants=1, p50 16.67ms p95 20.67ms p99 22.80ms, errors/drops 0. NOT 32-participant proof. |
| `aimtrainer_mp_load_stage_100_v1` | P32 | 1708 | `20261228_233625` | PASS (single participant only) | participants=1, p50 16.75ms p95 22.02ms p99 26.43ms, errors/drops 0. NOT 100-participant proof. |

## Fixed-generation failures (infrastructure / ABI)

- Build `game-dll-20261228T215545176911Z-d4bfd9` (gen 1706) crash root cause and fix recorded in issue discussion; postmortem appended to issue.
- Gen 1705 TDM/aim runs `20261228_213943`, `20261228_214056`, `20261228_214159`, `20261228_214209` all crashed at ~tick 600 in host EXE `readPlayerSession`; client camera/session artifacts from those runs are invalid proof and not reused.
- Isolated runs under heavy concurrent load experienced 11–15 s command delivery timeouts and a 22 s client main-thread stall (`snapshot_starved`, reconnect failed) in `20261228_222113`/`222106`/`223430`/`223534`/`223539`; kept as infrastructure failures, not behavior PASSes. Proof runs are retried with low concurrency.

## Not yet proven

- P01–P03 visible GUI (pending 3 runtime fixes + human acceptance)
- P04–P06/P09/P10 multi-client host permission, password join, override vote majority/tie/timeout/disconnect, host departure (session PASS covers single-client state/role path only)
- P07/P08/P11–P16 isolation variants, NPC count/health/attack/policy, target bounds/movement, score/rifle (modes_targets PASS covers core mode+target spawn/score)
- P19–P22 scope/charge/damage/view punch (scope mostly passing, head region pending)
- P23–P27 bow/projectile/grapple
- P28 NPC tool parity
- P29–P33 smoothness/feedback/creator workflow/capacity stages through 100/cleanup
- Human visual/multiplayer acceptance (button/menu, screenshots, voting, tools)
- TDM preservation scenarios on gen 1706/1707
