# issue-abf78ac324d9: Luau-authored live GUI throughout MiMITA with Settings as the first proof

## Human report (verbatim, immutable)

> can u make an initial issue about how the gui in mimita should be remade total thru lua so we cna edit antthing gui related  live 
> 
> 
> like evr single thing 
> font, sizing, sclaing per resolution
> settings menu is the proving place, making it so esc => settings => u can bind like constnatly reused things  there
> 
> e.g. fullscreen options are in the settings not a console cmd
> or 
> 
> custom binds area where
> make a button + put  a script/console cmd for it =
> press this button to toggle on/off the map editor
> 
> the terminal still is  acceissible thru any part of th egame tho that has to be #1  but gui for quickness


## User context

### 2026-12-23T17:15:18.129Z — gui-luau-intake

<!-- user-context:ctx-1c59d8262292 -->
Context: `ctx-1c59d8262292`
Source reference: `workmode-gui-luau-intake-20261223`

```text
can u make an initial issue about how the gui in mimita should be remade total thru lua so we cna edit antthing gui related  live 


like evr single thing 
font, sizing, sclaing per resolution
settings menu is the proving place, making it so esc => settings => u can bind like constnatly reused things  there

e.g. fullscreen options are in the settings not a console cmd
or 

custom binds area where
make a button + put  a script/console cmd for it =
press this button to toggle on/off the map editor

the terminal still is  acceissible thru any part of th egame tho that has to be #1  but gui for quickness
```

## Agent suggestion

### 2026-12-23T17:15:18.521Z — gui-luau-intake

Initial design scope and suggested implementation sequence

1. Inventory every game GUI surface (menus, HUD, editors, notifications, dialogs and world UI). Track the remaining native/JSON presentation and reuse the existing Luau GUI host. Native code retains rendering, input, window management, accessibility and bounded capabilities. Game-specific presentation and interaction are Luau-authored and live-reloadable.
2. Specify live editing of font families, role sizes, colors, spacing, anchors, layout, scale and resolution/aspect-ratio rules. Preserve readable, reachable controls and matching hit tests across resolutions. Invalid revisions retain the last valid screen.
3. Use Escape > Settings as the first complete slice. Expose fullscreen/window mode through a control backed by the same command/action as the terminal. Apply and persist settings through existing owners.
4. Add a custom controls area where the user creates a button, names it and binds a script or console command, with optional keyboard binding if supported. Demonstrate a button toggling the map editor on and off. Use existing permissions and input routing.
5. Keep the terminal available in every game context with correct text focus handling. Verify equivalent action outcomes through GUI and terminal. Expand migration by surface after the Settings proof.
6. Record live revision IDs, settings changes, persistence, invocation and resulting editor state in bounded diagnostics. Prove with the running client at multiple resolutions and review visually. Link the related object-authoring issue issue-fbc3f97ac45e for shared primitives.

## Agent suggestion

### 2026-12-27T01:12:43.177Z — issue-audio-gui-intake

New locked-cursor button activation report tracked in issue-88fdff43c0f5. The Lua GUI migration should preserve shared pointer ownership and locked gameplay input behavior.

## Agent suggestion

### 2026-12-30T18:21:54.512Z — lua-gui-handoff

Cold-start implementation handoff — Community browser and game-wide Luau GUI

Goal: The player can edit game-specific GUI presentation and interaction in Luau while MiMITA runs. Start with the actual Community / Server Browser entry, then migrate the remaining game GUI in measured slices. Preserve terminal access to the same actions. Native code remains the shared rendering, input, accessibility, network and permission host.

Read first
- AGENTS.md and docs/ROUTER.md, then docs/specs/gui/guiv2.md (Luau-authored GUI behavior, layout and input rules), docs/specs/gui/community-server-presets.md, docs/specs/mods/luau-scripting.md (capability registry and live editing), docs/specs/networking/networking.md (browser discovery and join).
- docs/workflows/runtime-scenario-validation.md, docs/workflows/multi-client-dev-testing.md, docs/specs/dev-loop/visual-proof-screenshots.md and docs/specs/dev-loop/agent-proof-and-verification.md for proof.
- Existing broad GUI issue issue-abf78ac324d9 is this issue. Related object authoring issue issue-fbc3f97ac45e and locked cursor issue issue-88fdff43c0f5. Inspect current status and source before assuming old evidence still applies.

Starting source observations (2026-12-30)
- src/gui/menus/online-menu.cpp drawOnlineMenu initializes and ticks serverBrowser, loads presets and binds data, uses config/gui/community-menu.json and draws browser rows. Trace selection, refresh, join and host return paths from here.
- src/gui/gui-main.cpp dispatches drawOnlineMenu and owns launchServerPresetAndJoin; reuse it and the existing terminal action paths. Distinguish browsing discovered rooms from launching a local preset.
- src/luau/luau-app-ui.cpp and src/luau/luau-script-host.cpp provide the existing shared LuauAppUi widgets and script bindings. Inspect config/luau/capabilities.json and the actual registered APIs before adding any.
- Existing guiv2.md specifies Luau as the authored source for game screens, with validated live revisions and last-good retention. Existing JSON screens and native row drawing require an ownership audit; a Luau widget overlay alone does not migrate the browser.

Implementation sequence
1. Inventory every screen and owner, including menus, HUD, inventory, chat, settings, notifications, editors, dialogs and world UI. Record source path, action owner, Luau entry, old JSON/native presentation, and proof status. Keep Settings as the existing proof slice and add Community as the next one. Record missing capabilities and links to the inventory in this issue.
2. Specify the browser screen lifecycle and data contract in guiv2.md and community-server-presets.md before cross-owner edits. Reuse LuauAppUi, existing discovery/launch owners and command routing. Expose only missing generic read-only discovery data or validated actions. Define stable room/preset IDs, refresh/loading/empty/error states, selection and focus, join rejection and return navigation. Preserve custom server creation and the exact preset summary/launch mapping.
3. Implement the screen in a shipped, editable Luau file with reusable list, button, text and layout components. Bind actions to the same operations available from the terminal. Keep network authority and permissions in their existing owners. Route the normal Community entry to the Luau screen and remove its competing presentation once proven. Validate and atomically activate saved revisions; keep the last good screen on invalid input.
4. Exercise the normal entry with an isolated run. Capture actual framebuffer images with run/tick/build identity, source revision, action events and server/client outcomes. Verify selection, refresh, sorting, join or host preset, back, keyboard/controller navigation, pointer focus and locked cursor. Test two viewport sizes and a valid live font/size/spacing edit followed by an invalid edit. Check terminal action parity. Report any unverified path explicitly.
5. Expand by screen family using the inventory. Migrate each presentation owner and remove its obsolete native/JSON presentation only after parity. Demonstrate another screen using the same Luau components. Keep terminal available throughout gameplay with correct text focus. Close the overall issue only when every inventoried game GUI surface is migrated or has an explicit documented engine-only boundary.

Pass/fail evidence
- Normal Community entry loads a named Luau source hash and revision. Editing its font, layout and button behavior changes the rendered screen live without rebuilding C++.
- Refresh uses the real discovery owner and displays its results or an explicit empty/error state. Selecting a room and invoking join reaches the existing join owner with that room ID. For presets, the launched room matches the displayed preset map and mode. Rejection shows a reason and preserves the session.
- Both GUI and terminal invoke the same action with the same resolved arguments. Locked gameplay cursor cannot activate controls. Keyboard/controller focus and pointer hit targets match visible controls at both viewport sizes.
- Invalid Luau preserves the last valid screen and working actions. Capture the rejection and active revision. No duplicate native screen or stale callback remains.
- Collect owner events and actual framebuffer PNG plus sidecar for each tested screen. Record run ID, executable hash, DLL generation, script hash, client/server journal paths, event IDs/ticks and failed attempts. Add bounded diagnostics at the first missing owner boundary if existing events cannot establish the outcome. Build success alone is insufficient.

Runbook
- Use root dev-loop only. Before compiler input saves follow AGENTS.md build-note and approved build request gates. Do not start a second loop or compiler. Check python devscripts/dev-loop.py --status. Use the current published artifact only after verifying source identity.
- Existing documented isolated-run entry is python devscripts/dev-loop.py --start-test-run --test-profile tdm-validation --test-launch-mode 41 for TDM. For Community, resolve the actual supported profile/mode from the current dev-loop help and source; do not assume the TDM profile proves the browser.
- docs/workflows/multi-client-dev-testing.md documents --launch-mode 41 --start-server, --start-client --server server-01 --name ClientA and ClientB, --list-instances, and per-client --command. Prefer an isolated owned run where supported. Capture via screenshot_at_tick now community-browser through the client command queue. Stop only the run owned by the agent through the supported control.
- On failure identify the first missing step from input to action to owner result to rendered UI. Iterate within the approved scope and preserve failed evidence. Record proof through the existing proof ledger and leave visual taste for creator review.

Scope and risks
This is a staged capability migration. Preserve existing game behavior and unrelated shared checkout edits. A browser preset launch and a remote room join are separate actions. A script load or draw event alone cannot prove a visible, clickable screen. Existing issues and historical runs are leads; verify the current source and artifact. Report unresolved surfaces and capabilities with exact paths and next checks.

## User context

### 2026-12-30T18:22:23.899Z — lua-gui-handoff

<!-- user-context:ctx-04aa523ba4f4 -->
Context: `ctx-04aa523ba4f4`
Source reference: `codex-lua-gui-handoff-work-d44b994e693f`

```text
but how do we do it so that i mnot 
cuz refelrx i have is to wxplain how ti all works bu tthat not good i thouhgt?
nedt o be able to amke it so 
we at least have an issue for another agnet to do and then it knows and can prove from cold 0 context start  how to do the th ing we want it to do 

i want to make it so the community servr browser and the whole gui of the whole game is in lua instead of how it is right now
```
