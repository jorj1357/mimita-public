# Luau TDM HUD, scoreboard, results and map-vote two-client acceptance

Session: `creator-authoring`
Issues: `issue-734b62c71cd1`, `issue-abf78ac324d9`
Contexts: `ctx-79ff0a020728`, `ctx-d1346ed9b04e`
Status: implementation proven on pinned generation 1788; follow-up transport/log issues filed; human visual acceptance open

# Decision record

**Problem and observed evidence.** Team Deathmatch scoring, timer, roster and
results were native C++ overlays and the native Tab player list, so creators
could not live-edit the TDM HUD and the GUI migration had no TDM slice. The
existing TDM proof run `20270101_025207` explicitly left the normal-menu entry
path and live client-script editing open. The Luau Settings slice had already
proven the shared `LuauAppUi` widget/action surfaces and live working-project
persistence pattern.

**Options considered.**

1. Keep the native TDM HUD and add another native results/scoreboard/vote panel.
   Rejected because creating another native panel duplicates presentation owners
   and cannot be live-edited by creators.
2. Add a second Luau HUD state store or hardcode match values in the client
   script. Rejected because duplicating replicated match/vote state drifts from
   the authoritative server.
3. Implement HUD, Tab-hold scoreboard, results overlay and map-vote controls in
   `scripts/modes/tdm/client.luau` through `LuauAppUi` widgets, backed by a
   read-only client `game.match_state()` over `CommunityMatchClient`/`MP_CONTEXT`
   plus the existing `game.map_vote_state()`/`game.vote_map()` owners. Suppress
   native TDM HUD/Tab only while `LuauAppUi::scriptDrawing("tdm-client","tdm-hud")`
   and `LuauScriptHost::tdmClientHudReady()` are both true so native fallback
   remains intact. Persist creator edits with `working/tdm-seed.json` baseline
   hashes and rebroadcast client-only project edits from server `pollRuntime`.
   Chosen because it reuses one widget/input owner and one authoritative state
   owner with no new capability beyond extending `game.match_state`.

**Why this option:** Reuses `LuauAppUi` widgets/input, the server-authoritative
vote owner, and the existing remote-project snapshot/persistence owners while
keeping the native fallback and one source of truth for scores, timer, roster
and votes.

**Falsifiable check:** On one pinned generation, real Tab key opens/closes the
scoreboard on both clients, results appear on both clients, a pointer vote click
after `L` is accepted by the server, valid live edits reload both clients while
an invalid edit is rejected and retains the last good hash, the edited script
survives restart, and the same flow passes from normal-menu Play -> Community ->
Competitive++ -> Team Deathmatch with screenshots, clips and journals.

The durable decisions live in
`docs/specs/gamemodes/luau-authored-teamdeathmatch.md` under
`R-TDM-LUAU-HUD-01` and its Decision log, and in `docs/specs/gui/guiv2.md`
under `R-GUI-LUAU-TDM-HUD-01` and its Decision log.

## Changed paths

| Path | Change |
| --- | --- |
| `scripts/modes/tdm/client.luau` | Luau TDM HUD top bar, Tab scoreboard, results overlay, map-vote pointer/key UI and state events; concurrent `plan-parts-live` edits in the shared working copy preserved |
| `src/luau/luau-script-host.cpp` | Client `game.match_state` from `CommunityMatchClient`/`MP_CONTEXT`; `tdmClientHudReady`; TDM seed persistence; client-only project snapshot rebuild/broadcast |
| `src/luau/luau-script-host.h` | `tdmClientHudReady` declaration |
| `src/luau/luau-app-ui.cpp` | `LuauAppUi::scriptDrawing` query over active script app widgets |
| `src/luau/luau-app-ui.h` | `scriptDrawing` declaration |
| `src/engine/engine-tick-ui-hud.cpp` | Gate native TDM leaderboard/timer while Luau TDM HUD draws |
| `src/engine/engine-tick-ui-overlays.cpp` | Gate native TDM HUD and native Tab player list while Luau TDM HUD draws |
| `config/luau/capabilities.json` | Declare client `game.match_state` capability context |
| `config/luau/mimita-api.luau` | Generated client `game.match_state` API surface |
| `docs/specs/mods/luau-api-reference.md` | Generated API reference for client `game.match_state` |
| `docs/specs/gamemodes/luau-authored-teamdeathmatch.md` | `R-TDM-LUAU-HUD-01` contract, good/bad events, Decision log |
| `docs/specs/gui/guiv2.md` | `R-GUI-LUAU-TDM-HUD-01` summary and Decision log |
| `docs/evidence/luau-tdm/20270101-042113-tdm-hud-proof.{json,md}` | Targeted two-client proof report and screenshots |
| `docs/evidence/luau-tdm/20270101_052233-normal-menu-acceptance.{json,md}` | Normal-menu operator acceptance report, clips and screenshots |
| `docs/evidence/luau-tdm/20270101_052233-operator.{json,md}` | Full 20-step operator evidence packet |
| `docs/evidence/luau-tdm/20270101_052233-*.mp4/.json` | 14 framebuffer clips and manifests (host/remote active, scoreboard, results, vote, live edit, invalid retention, menu) |

## Build and runtime evidence

- **Pinned generation 1788** DLL
  `build/game/generation-1788/game-g1788.dll`, SHA-256
  `3f3101cfb71a6547cf7ff75f0e08d6120ae5baf9770798e526895142588aa68a`.
  Published via approved request `build-request-5e7646a649b1` (attempt
  `game-dll-20270101T025726724659Z-cdd22b`), carrying build note
  `9ac20bb1149c` and the C++ changes above. Duplicate request
  `build-request-77638f7b9eeb` was rejected instead of rebuilding. Postmortem
  total 1999.4 s vs 240 s expected with disk/worker pressure; recorded on
  `issue-734b62c71cd1`.
- **Targeted two-client proof (PASS):** run `20270101_042113` and restart
  `20270101_042611` on gen 1788. Server project loaded
  `scripts/tdm.luau`/`scripts/tdm-client.luau`; real Tab key emitted
  `tdm.scoreboard.toggled open=true/false` on client-01; results
  `tdm.results.shown` appeared on both clients with server
  `luau.game.match_commit phase=results`; pointer click on `tdm_vote_1` emitted
  `tdm.vote.requested map=dust2cyberiav4 sent=true` and server
  `luau.game.map_vote_cast`; valid live edit reloaded both clients to hash
  `a8f370386e7a47e00a313b9724b66bbf07e51a61bb32628d9e1188b5f4e68e16`,
  invalid edit failed on both while retaining that active hash, working script
  survived restart and both clients loaded the edited title
  `TEAM DEATHMATCH LIVE 2`; baseline restored after proof.
- **Normal-menu autonomous-operator acceptance (PASS):** run
  `20270101_052233` on gen 1788, 20/20 operator steps evidenced including
  Play -> COMMUNITY SERVERS -> Competitive++ -> Team Deathmatch (`tdm_1`,
  mode `tdm`, map `dust2cyberiav4`); GUI-launched server
  `server-gui-44354885` on port 1357; client-01 and client-02 joined/loaded the
  remote project; both clients reached active GUI state
  (`tdm.hud.state map=dust2cyberiav4 phase=active` at
  `2027-01-01T05:24:10.247Z`/`.250Z`); HUD and Tab scoreboard screenshots/clips
  on both clients; results overlay on both clients (`STALEMATE`, RED 4 - BLUE
  4, round 1); pointer vote click accepted server-side
  (`luau.game.map_vote_cast player_id=1 map=dust2cyberiav4 total_votes=1`, no
  rejection); valid live edit reloaded both clients to hash `46408448...`,
  invalid edit rejected with retained hash, baseline restored to `b0670ca6...`.
  Evidence includes 14 clips, 28 copied final screenshots, full frame sidecars
  and journals in `logs/2027-01-01/20270101_052233/`.
- **Explicit acceptance fixture tuning:** the isolated `.dev` world project
  working `tdm-main` was seeded with `time_limit_seconds=60`, `results_seconds=40`,
  `map_vote_seconds=45` instead of repo defaults 180/5/8 to keep capture
  deterministic under shared-host load and transient client stalls; repo
  scripts/config were not modified and the GUI server reported the tuned hash
  `a86449a5...`.
- **Raw-report correction:** raw acceptance report `active_state.client02`
  matched a stale bootstrap-server `atdm` event because the wait predicate
  lacked a map filter; the evidence markdown cites the actual GUI-server events
  above and the driver predicate was corrected.
- **Follow-up defects filed from this work:** `issue-968b4a30abcf` (single-slot
  Luau snapshot assembly drops client-project snapshot on interleaved/duplicate
  chunks; late-join flake observed in run `20270101_041502`) and
  `issue-eb1310e3795e` (16KB host-log field truncation hides long
  `worldproject script-save` commands from operator packets; observed in run
  `20270101_045237`, worked around with direct queue saves + operator captures
  in the passing run).
- **Host crash issue `issue-55883d1dde58` remains open;** no crash root cause
  claim is made here.

## Coordination and ownership

- Shared checkout working tree already carried concurrent `plan-parts-live`
  edits to `scripts/modes/tdm/init.luau`, `scripts/modes/tdm/client.luau`,
  `src/luau/luau-script-host.cpp`, and `src/network/multiplayer-tick.cpp`; those
  changes were preserved. Our proof pinned gen 1788 and did not claim their map
  picker/catalog work. Newer generations published by peers (1789/1790) were not
  re-proven for this slice.
- All test runs above were isolated dev-loop runs started and stopped by this
  session; no human or peer-owned run was stopped. Other active checkout runs
  were left untouched.
- Edit leases for our source/spec/config paths were released after evidence
  capture.

## Remaining gaps

- Human visual acceptance of HUD layout/readability (especially 1024x768 menu
  overlap noted in screenshots) is not claimed.
- Late-join snapshot assembly race (`issue-968b4a30abcf`) and long-command log
  evidence truncation (`issue-eb1310e3795e`) are filed but not fixed in this
  pass.
- TDM HUD/menu proof is pinned to gen 1788; re-run acceptance after the next
  integration generation carrying snapshot/log fixes.
- Host crash issue `issue-55883d1dde58` remains open.
