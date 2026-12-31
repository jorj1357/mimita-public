// 2026-12-28 18:58 EST
/* purpose
* record Worker A's session/GUI foundation and runtime proof on gen1707/1708/1711
* preserve exact run IDs, hashes, counts, limitations and decisions
* this file does not claim unproven multi-client negatives or human acceptance
*/

# Aim Trainer multiplayer session and GUI foundation proof

# Task

- Task ID: session-20261228-aim-mp-worker-a
- Session ID: ses_d41ac2f74ffeclQywlGDDq3yef
- Owner: aim-mp-worker-a
- Focus: issue-61d8a9f0c427 (P01-P06, P09-P10, P30 session prerequisites)
- Summary: Delivered server-authorized revisioned session state/requests/votes/visibility, packet kinds/packets, client menu list controls and buffered network transport; fixed focused-run GUI input/cursor evidence and runtime menu focus/text/checkbox request behavior; proved P01-P03 GUI and join/vote/host-departure positive scenarios on gen1707/1708/1711 plus partial two-client session/authority evidence.
- Status: implemented with remaining unproven multi-client negatives listed below
- Date, time, timezone: 2026-12-28T23:58:00+00:00
- Branch: current shared checkout branch (unchanged)
- Base commit: 6cf2756ca031fc8001464703d0a2de12dcecc983
- Final commit: worktree changes uncommitted in shared checkout (no commit made by Worker A)

# Pre-existing changes

- Shared tree already contained concurrent B/C/TDM work. This session preserved all of it and edited only A-owned paths plus the coordinator-approved focus_client-only change in `devscripts/dev-loop.py`.

# Changed files (A-owned unless noted)

| File | Change |
|---|---|
| `src/luau/luau-session-state.h` | session authority/replica contract (state, requests, votes, visibility) |
| `src/luau/luau-session-state.cpp` | server/client session implementation, host departure freeze, vote policy, visibility |
| `src/luau/luau-script-host.cpp` | session/GUI/tool bindings, host tick hooks, snapshot/tool integration |
| `src/luau/luau-app-ui.cpp` | rendered/focus/keyboard/locked-cursor evidence fields and menu widget state |
| `src/luau/luau-app-ui.h` | A UI host declarations |
| `src/gui/ui-system-buttons.cpp` | locked-cursor pointer gating and button input diagnostic |
| `src/network/schema/packet-ids.h` | `PACKET_LUAU_CLIENT_REQUEST=92`, `PACKET_LUAU_SESSION_REQUEST=93`, `PACKET_LUAU_SESSION_RESULT=94` |
| `src/network/schema/packet-luau.h` | snapshot kinds 5/6/7, bounded request/result packet structs |
| `src/network/schema/packet-input.h` | secondary input bit |
| `src/network/multiplayer-tick.cpp` | snapshot apply, client request/result transport, independent every-frame request drain |
| `src/network/multiplayer-context.h` | session transport context |
| `src/network/server-gamemode.cpp/.h` | reliable session results, late join, broadcasts, host departure/vote hooks, aimtrainer spawn ownership |
| `src/network/server-packets.cpp` | request reassembly/vote interception, join/disconnect hooks, visibility filtering |
| `src/network/server-player-aux.h` | DLL-only per-player sidecar (preserves stale EXE ServerPlayer layout) |
| `src/network/physical-entity-replication.cpp` | per-player visibility filtering |
| `src/engine/engine-tick-net.cpp` | scheduled/scenario input gate for unfocused/cursor_mode!=2; physical mouse still gated |
| `src/input/input-poll.h/.cpp` | `scheduledGameplayMouseButton` aggregation |
| `src/input/input-state.h` | input state fields for secondary/scheduled input |
| `config/world-projects/templates/aimtrainer/scripts/menu.luau` | visible menu, modes/space/tool/settings/feedback/vote/host controls, safe focus/text/checkbox request behavior |
| `config/world-projects/templates/aimtrainer/scripts/multiplayer.luau` | C-owned runtime creation script used by menu proofs (preserved/adopted, not edited by A in final pass) |
| `config/luau/capabilities.json`, `config/luau/mimita-api.luau`, `docs/specs/mods/luau-api-reference.md` | generated A binding/capability records |
| `config/hot-reload/packet-ledger.json`, `src/host/generated/packet-registry-v1.h` | generated packet registry entries |
| `docs/specs/gamemodes/aim-trainer-multiplayer.md` | A spec alignment/decisions |
| `devscripts/scenarios/aimtrainer_mp_gui_v1.json` | A visible GUI proof scenario; valid text edit, locked-click negative, cursor restore, keyboard close |
| `devscripts/dev-loop.py` | coordinator-approved focus_client=true-only path: reveal checkout-owned hidden client then focus; default hidden behavior unchanged |

# Verification evidence (source, build, runtime separate)

- Build source identity: staged A source changes were included in gen1707 (`build-request-e567162e2f56`, attempt `game-dll-20261228T224635547784Z-9c88dd`), gen1708 (`build-request-f21ec16958a9`, attempt `game-dll-20261228T232611365299Z-128dd6`, B one-file tool fix) and gen1711 (`game-dll-20261228T234607665862Z-60cec2`, B tool fix). Runtime evidence below is pinned per result JSON.

| Run ID | Scenario | Generation / DLL | Verdict and counts | Preserved evidence |
|---|---|---|---|---|
| `20261228_234749` | `aimtrainer_mp_gui_v1` | gen1711, `game-g1711.dll`, sha256 `5670b19ee57cfead0eb27dfe913defb74ad2137d0acf55dd6d0226da0ec391ad` | PASS 18/18: `gui.rendered` menu_open, menu_open pointer click count=1, menu_changed=4, cursor_mode 0 released=3 and restored 2=1 (applied=true), input_context=4, locked-click rejected count=1<=1, checkbox toggled=1, slider changed=6, text_input changed=37 and exact `beam,bow`=1, settings.update received=3/applied=3/rejected=0, state received/published=9, menu_close input=keyboard count=1, no script fail/crash | `.dev/a-evidence/20261228_234749/` (journal, result, screenshots) |
| `20261228_234935` | `aimtrainer_mp_vote_v1` | gen1711 same DLL | PASS 5/5: vote.opened=1, vote.resolved=1 (eligible=0 single host, reason `no_eligible_voters`), aim.vote.requested=1, no script fail/crash | `.dev/a-evidence/20261228_234935/` |
| `20261228_233537` | `aimtrainer_mp_join_v1` | gen1708, `game-g1708.dll`, sha256 `695fd91fbedf9d35ff373754f9d899406ed5a8b350b0967fb161b87241894780` | PASS 7/7: join accepted, `luau.session.joined`, state received, aim.player.joined, no password event, no script fail/crash | `.dev/a-evidence/20261228_233537/` |
| `20261228_233623` | `aimtrainer_mp_host_departure_v1` | gen1708 same DLL | PASS 5/5: host joined, script ready, mode started, no crash/fail (positive host role/start prerequisites only) | `.dev/a-evidence/20261228_233623/` |
| `20261228_234430` | manual two-client probe (profile `.dev/aimtrainer-mp-twoclient.json`, host `AimHost` + guest `AimGuest`) | gen1708 same DLL | Host `settings.update` applied revision 5 and both client-01/client-02 received revision 5; guest `settings.update` rejected `reason=not_host` (revision unchanged 6); host `settings.propose_force` vote opened eligible=1, resolved once at deadline (15 s, yes=0/no=0, passed=false, reason=deadline), host response revision 8; simulated client-01 terminate did not emit `luau.session.role_changed host_departed` within 30 s (timeout) | `.dev/a-evidence/20261228_234430-twoclient/` (journals + probe-summary.json) |
| `20261228_232458` | `aimtrainer_mp_gui_v1` earlier clean focus proof | gen1707 | PASS 18/18 (superseded by final source hash run 234749) | `.dev/a-evidence/20261228_232458/` |

- Screenshots from final GUI run: locked/initial, menu open, controls applied, after close PNG+sidecar under `logs/2026-12-28/20261228_234749/client-01/screenshots/` and preserved evidence copy.
- GUI focus evidence: client journal records `client.window.focus` focused=1 and `cursor.mouse_lock_set` requested_mode=2 -> mode_after=2 applied=true only when host window focus is actually achieved; host-runtime coerces cursor mode 2->0 when unfocused (`cursor.clip_suppressed focused=false` earlier). The dev-loop focus guard's `GetForegroundWindow==hwnd` bookkeeping reported focused_once=False in some runs even though GLFW focus and cursor_mode 2 applied were observed; both signals are reported separately rather than conflated.
- No human visual/multiplayer acceptance was claimed.

# Decision record

- Problem: isolated agent client windows are intentionally created hidden and unfocused (R-AGENT-WINDOW-01), which makes the resident host coerce cursor mode 2 to 0, so the P02 locked-cursor negative and cursor restore 2 could not be observed; menu runtime also needed deterministic focus and text edits.
- Options considered:
  - Weaken R-AGENT-WINDOW-01 so background agent windows can capture the cursor. Rejected because weakening allows background clients to capture the desktop cursor and violates the window policy for every scenario.
  - Keep the window hidden and assert requested cursor modes only. Rejected because host-runtime coercion forces actual mode 0 and the proof requires visible/focused capture behavior plus locked-click rejection.
  - Use an explicit `launch.focus_client=true` scenario opt-in to reveal the checkout-owned isolated client (SW_SHOWNOACTIVATE then foreground) and keep the default hidden/unfocused behavior unchanged. Chosen because it follows the existing perf-gate focus path, is scoped to explicit focused acceptance scenarios, and leaves real host capture gating intact.
- Chosen: explicit focus_client-only path in `devscripts/dev-loop.py` plus runtime menu fixes (`set_focus("")` on open/close; key_down edge open for p/tab/controller_start; pendingField/pendingValue apply-on-accept; End+Backspace clear then valid `beam,bow` text in scenario; checkbox state transitions tracked to avoid retry storms).
- Why this option: it gives real focused GLFW/host cursor mode 2 evidence (mode_after=2 applied=true), proves locked clicks are rejected (menu_open click count stays 1), proves keyboard close activates menu_close, and avoids any DLL rebuild for menu/scenario fixes.
- Falsifiable check: in the visible focused run, `gui.window.cursor_mode` includes cursor_mode=2 applied=true, locked pointer clicks produce no extra `gui.button.clicked` (count<=1), keyboard Enter click has `widget_id=menu_close, input=keyboard`, and `settings.update` requests are received/applied exactly for the three controls (3/3, 0 rejected). Any failed item falsifies the chosen approach.

# Remaining unproven / limitations

- P04: two-client same-revision propagation for a host settings change is proven; a separate late-joiner-after-change run and private arena/visibility agreement are not proven here.
- P05: non-host rejection (`not_host`) is proven on two clients; stale-revision/invalid-value negatives were observed in earlier debug run 231038 (journals no longer preserved) but not in the final clean run.
- P06: public join pass is proven; protected wrong-password and password-toggle negatives were not run.
- P09: single-host `no_eligible_voters` and two-client deadline/no-vote resolution + once-only resolution are proven; non-host yes/no casting, duplicate-vote, tie policy and disconnect-after-vote edge cases were not proven (guest vote command was delayed past deadline by a menu checkbox rejection storm, since fixed in runtime menu but not rerun).
- P10: positive host role/join/mode-start prerequisites are proven; departed-host freeze/no-auto-promotion/rejection/reconnect-rights paths were not observed within a 30 s simulated host kill and need a proper disconnect harness or longer window.
- P30 metric prerequisites are owned by C; A exposes session/GUI prerequisites and host bindings only.

# Validation

- `python -m py_compile devscripts/dev-loop.py` passed after focus_client edits.
- `python devscripts/changelog.py --validate docs/changelog/2026-12-28/20261228_235800-aim-trainer-multiplayer-session-gui-proof.md` must pass.
- JSON scenario parse checked; final template menu LF sha256 `1cd7fad97d0d1cecac98dc8cade3cada0656a07623997582088cf190d7e6b559` matched `luau.script.loaded` source_hash in final GUI run 234749 and vote run 234935.
