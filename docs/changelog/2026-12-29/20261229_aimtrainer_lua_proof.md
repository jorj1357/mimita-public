# Aim Trainer Lua interaction proof

Added native GUI state events and optional per-call Lua tracing. Updated the
working Aim Trainer project with a settings menu, server validation, Precision
Wall, initial random mode selection and a personal score HUD.

# Decision record

The reported buttons did not visibly change the trainer, and the first live
click reached the server but was rejected as `stale_revision`. A rendered
button alone could not establish that the Lua action succeeded.

Always logging every API call was rejected because continuous tick callbacks produce
large journals. Logging only Lua messages was rejected because it cannot
establish native hover or press state.

The chosen approach records GUI state changes and enables per-call tracing
with `MIMITA_LUAU_TRACE_SCRIPT` for a selected script or all scripts.

Why this option: native input, Lua authorization and server application can
be correlated while normal play retains bounded aggregate logging.

Falsifiable check: clicking a mode should produce a native button click, a
Lua click event and an accepted server request for the same action. Failed
scripts must produce `luau.script.failed`.

The decision is recorded in [the Lua specification](../../specs/mods/luau-scripting.md)
and the [Aim Trainer specification](../../specs/gamemodes/aim-trainer-luau.md).

## Changed source and configuration

| Path | Change |
| --- | --- |
| `src/luau/luau-script-host.cpp` | Per-call trace |
| `src/luau/luau-app-ui.cpp` | Button state events |
| `config/hot-reload/packet-ledger.json` | Regenerated source references |

## Changed files and exact excerpts

- `src/luau/luau-script-host.cpp` at 718, 1402–1421, 11588–11594 and
  11644–11650. Previously there was no per-call proof at these insertion
  points. Added `std::uint64_t proofCallSequence = 0;`,
  `bool traceScriptProof(const Script& script)`,
  `emitEvent("luau.api.checked", "interactive-proof", {}, fields);` and
  `emitEvent("luau.handler.completed", "callback", {}, fields);`.
  Record callbacks also emit `emitEvent("luau.handler.completed", "record_callback", {}, fields);`.
- `src/luau/luau-app-ui.cpp` at 76, 1396–1404 and 1652. Previously
  `resultSlot(script, w.id) = rslot;` was followed by hover handling.
  Added `std::unordered_map<std::string, int> buttonStates;` and
  `emit("gui.button.state", scriptId, appId, w.id,` with visibility,
  viewport intersection, hover, press and click fields. Removed cached entries
  with `script.buttonStates.erase(it->first);`.
- `docs/specs/mods/luau-scripting.md` at 1413–1431. No prior text.
  Added `### 2026-12-29 — Interactive Lua proof capture` and instructions
  beginning `Set` followed by `MIMITA_LUAU_TRACE_SCRIPT`.
- `docs/specs/gamemodes/aim-trainer-luau.md` at 31, 33, 47–68 and 75.
  Before `### R-AIMTRAIN-02 — Five scenarios`; after
  `### R-AIMTRAIN-02 — Six scenarios`. Added the Precision Wall and
  settings decisions. Replaced the old claim that no client-to-server
  button action exists with `**The client settings menu and score HUD use Luau GUI and session requests.**`.
- `config/hot-reload/packet-ledger.json` at 1453, 1512 and 1538.
  Canonical regeneration updated source locations after preflight detected
  stale line references. Before `"client_line": 2036`,
  `"server_line": 5401`, `"client_line": 5819`; after
  `"client_line": 2056`, `"server_line": 5421`, `"client_line": 5839`.
  The generated packet header was unchanged.
- The external working project `scripts/main.luau` at 31–48, 942–965,
  1136–1219 and 1251–1255 gained scenario, statistics and request handling.
  Before `if tonumber(payload.revision) ~= settingsRevision then reply(false, "stale_revision") return end`;
  after `if tonumber(req.revision) ~= settingsRevision then reply(false, "stale_revision") return end`.
  Before `return (ticksValue / TICK_RATE) * 1000.0`; after
  `return (ticksValue / count / TICK_RATE) * 1000.0`.
- The external working project `scripts/settings_menu.luau` at 2, 57 and
  68–83 is new. No prior text. Added `mimita.log.event("aim.menu.clicked", { widget = id })`
  and `id = "live_stats"` with bounded server score requests.

## Evidence

The root dev-loop published game DLL generation 1713. Build request
`build-request-70acde5df6fa` produced attempt
`game-dll-20261229T173914266920Z-ae20dc`. Its postmortem is in
`.dev/build-timings/game-dll-20261229T173914266920Z-ae20dc.json`.
The build took 53.928 seconds, with 3 translation units compiled and 802 skipped.
The earlier preflight rejected a stale generated packet ledger.

Run `20261229_224835` used the pinned generation 1713 and process-local
pointer input. All 13 buttons reported visible, on-screen, hovered, pressed
and clicked. All 11 setting or weapon requests were accepted by the server.
No `luau.script.failed` or request rejection appeared in either journal.
The client rendered `live_stats` and the server applied 29 score requests.

The client journal is
`logs/2026-12-29/20261229_224835/client-01/events.jsonl` and the server
journal is `logs/2026-12-29/20261229_224835/server-01/events.jsonl`.
Input was automated. Human visual acceptance remains open.

A short opt-in trace in run `20261229_225040` recorded
`luau.api.checked` at sequence 436 and successful
`luau.handler.completed` at 454. The open button reported all five state
flags true at 73530, `gui.button.clicked` at 73534 and
`aim.menu.clicked` at 73552. See
`logs/2026-12-29/20261229_225040/client-01/events.jsonl`.
The trace was stopped promptly because per-frame logging is large.

Control coverage passed. Reference coverage reported 31 of 31 consumed.
The test runs were stopped through the dev-loop control path.

An intermediate HUD run exposed a Lua multiple-return error. The screen
width is now assigned before conversion. A replacement error coincided with the server script becoming absent during
project reconciliation. The exact deletion cause remains unconfirmed. The
script was recovered from captured source and edits while runs were stopped.
The restored source and menu were subsequently loaded by the runtime.
Follow-up issue `issue-3eb6fc359e3d` tracks preservation after replacement failure.

Public discovery and a second remote player joining still require live proof.
The current working project's weapon selector offers native rifle and sniper
options. Hanzo bow and beam tools exist in the separate multiplayer template
and have not been integrated or verified in this working project.

This changelog is new and has no prior text.
