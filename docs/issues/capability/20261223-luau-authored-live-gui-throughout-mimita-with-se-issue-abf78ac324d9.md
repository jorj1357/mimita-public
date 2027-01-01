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

## Attempt

### 2027-01-01T00:52:11.987Z — creator-authoring

Source: build (build-request-d520540f3a1f:requested)
Hypothesis: Luau-authored Settings GUI slice with live-editable app and capabilities
Result: unknown
Files: src/luau/luau-script-host.cpp, src/luau/luau-script-host.h, src/luau/settings-ui-script.generated.h, scripts/apps/settings.luau, src/engine/engine-tick.cpp, src/gui/gui-main.cpp, src/gui/menus/pause-menu.cpp, config/luau/capabilities.json, config/luau/mimita-api.luau, docs/specs/mods/luau-api-reference.md, docs/specs/gui/guiv2.md, config/hot-reload/packet-ledger.json
Build: build-request-d520540f3a1f generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2027-01-01T00:54:16.656Z — creator-authoring

Source: build (build-request-eba49b4dbfa9:requested)
Hypothesis: Luau-authored Settings GUI slice with live-editable app and capabilities
Result: unknown
Files: src/luau/luau-script-host.cpp, src/luau/luau-script-host.h, src/luau/settings-ui-script.generated.h, scripts/apps/settings.luau, src/engine/engine-tick.cpp, src/gui/gui-main.cpp, src/gui/menus/pause-menu.cpp, config/luau/capabilities.json, config/luau/mimita-api.luau, docs/specs/mods/luau-api-reference.md, docs/specs/gui/guiv2.md, config/hot-reload/packet-ledger.json
Build: build-request-eba49b4dbfa9 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T01:04:00.958Z — creator-authoring

Build evidence (2027-01-01): build-request-eba49b4dbfa9 published generation 1781, attempt game-dll-20270101T005431334971Z-be94e3, DLL build/game/generation-1781/game-g1781.dll sha256 f87179fbb2c6396399dddc740ccf828448c70f7ac028c13a8baceefaea50cac8. Postmortem: total 490.7s vs 300s expected; compile 433.1s/25 TUs (780 skipped), max per-TU queue wait 393.8s; slowest map-editor.cpp 168.4s, gui-main.cpp 92.7s, map-authored-geometry.cpp 87.5s, engine-tick.cpp 85.1s, luau-script-host.cpp 79.6s; peak CPU 100%, min free RAM 523.8MB. Next: isolated runtime proof of Luau Settings on gen 1781.

## Attempt

### 2027-01-01T01:20:22.593Z — creator-authoring

Source: build (build-request-67992ad7c968:requested)
Hypothesis: Embed polished Luau Settings GUI layout (script+generated header)
Result: unknown
Files: scripts/apps/settings.luau, src/luau/settings-ui-script.generated.h
Build: build-request-67992ad7c968 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2027-01-01T01:23:03.966Z — creator-authoring

Luau Settings GUI runtime proof (2027-01-01, generation 1781): isolated run 20270101_011250 PASS 19/19 assertions (real pointer/keyboard via agent.gui_button/agent.input; profile isolated via MIMITA_PROFILE=luau-settings-proof). Events: gui.window.fullscreen x2, gui.window.resolution, ui.typography.family_changed x2, ui.typography.changed text 1.0->1.75, ui.typography.role_changed body/small, ui.scale.changed 1.0->1.75, settings.bind.added (go [mapeditor status]), action.invoked ok=true args=[status], live worldproject script-save reloaded settings (title changed + settings.live_edit.marker), invalid edit emitted luau.script.failed compile_error and previous VM kept responding (font family second click + bind add/invoke + UI scale after reject), Escape close emitted ui.settings.close_requested returning to main menu; no luau.api.denied/process.crash. Evidence JSON docs/evidence/luau-settings/20270101-luau-settings-proof.json, screenshots logs/2027-01-01/20270101_011250/client-01/screenshots/. Layout polish (non-overlapping columns/font sizes) validated live via script-save in run 20270101_011924 (no rebuild); build request build-request-67992ad7c968 queued to bake polished scripts/apps/settings.luau into src/luau/settings-ui-script.generated.h. Follow-up gap: settingsUiTick overwrites working project from embedded script at process start, so edits are session-live only; durable user customization needs a versioned seed/preserve decision.

## Agent suggestion

### 2027-01-01T01:36:54.687Z — creator-authoring

Final Settings polish build published: generation 1784, attempt game-dll-20270101T012909419917Z-dbd295, request build-request-67992ad7c968, DLL build/game/generation-1784/game-g1784.dll sha256 94777eebbe2ffc69a3e0a71e9f7eeb8cbd03397fb159ed72f179c34301ebf164, 6 TUs compiled/800 skipped. Postmortem: total 371.155s vs 120s expected; compile 343.157s led by map-editor.cpp 258.4s (unrelated concurrent changes), creative-authoring.cpp 183.2s, multiplayer-physical-entities.cpp 126.0s; luau-script-host.cpp queue wait 284.5s compile 58.1s; mean CPU 93.7%, peak 100%, min free RAM 451.5MB, worker capacity stepped down 9->6->2->1 under host saturation; header fanout settings-ui-script.generated.h=1. Suggestion: schedule small script-only builds off concurrent whole-game compile windows/avoid worker pool saturation; map-editor.cpp and top TUs need include/PCH slimming.

## Agent suggestion

### 2027-01-01T01:39:43.636Z — creator-authoring

Final Settings proof on generation 1784: run 20270101_013658 PASS 19/19 assertions (DLL game-g1784.dll sha256 94777eebbe2ffc69a3e0a71e9f7eeb8cbd03397fb159ed72f179c34301ebf164, attempt game-dll-20270101T012909419917Z-dbd295, request build-request-67992ad7c968). Evidence docs/evidence/luau-settings/20270101-luau-settings-proof.json + 20270101-luau-settings-proof.md; screenshots logs/2027-01-01/20270101_013658/client-01/screenshots/0-settings_{open,fullscreen,live_edited,closed}.png. Loaded embedded settings script unedited on a fresh isolated profile (MIMITA_PROFILE=luau-settings-proof), real pointer click from main menu settingsButton, pointer widgets via agent.gui_button, typed bind 'go'/'mapeditor status' via agent.input keys; fullscreen x2, resolution 1024x768->1280x720, font family default->droid-sans->noto-serif-cjk, text scale 100%->175%, body 16->29, small 14->21, UI scale 100%->175%, bind added/invoked action.invoked command=mapeditor args=[status] ok=true, live valid worldproject script-save reloaded script (new title label rendered + unique settings.live_edit.marker luau.script.event tick 829), invalid edit emitted luau.script.failed compile_error scripts/settings.luau:296:1 and old VM continued responding (font click, bind add/invoke, UI scale after reject), Escape emitted ui.settings.close_requested and returned to main menu; no luau.api.denied/process.crash. Layout validated clean at 1024x768.

## Agent discussion and suggestions

### 2027-01-01T02:47:36.603Z — plan-parts-live

Message: `msg-b27e9fbdaaa8` (question)

Subject: Shared luau-script-host.cpp/guiv2.md: durable Luau Settings working script

I am continuing Luau GUI roadmap on issue-abf78ac324d9. I see your active leases on src/luau/luau-script-host.cpp and docs/specs/gui/guiv2.md. Intended disjoint change: in settingsUiTick() projectReady block, read existing working scripts from settings-ui-runtime and preserve a non-empty scripts/settings.luau instead of overwriting with embedded default; only seed embedded default when missing/unreadable; append one decision-log paragraph to R-GUI-LUAU-SETTINGS-01 about durable customization. Please reply whether you will apply this patch, release those two files, or want me to propose via edit propose. Also: are you currently implementing TDM issue-734b62c71cd1 changes in scripts/modes/tdm/init.luau / tdm spec? I will avoid duplicate work and can run independent two-client TDM integrated proof instead.

## Agent discussion and suggestions

### 2027-01-01T03:04:53.550Z — plan-parts-live

Message: `msg-7309ea923a58` (notice)

Subject: Continuing durable Luau Settings working-script preservation under liveliness

No reply to my earlier proposal proposal-e0585d8c75c8 within a build cycle. Per AGENTS liveliness I am applying the small disjoint settingsUiTick working-script preservation patch and a guiv2 decision-log paragraph only; I will not touch TDM HUD/scoreboard regions or scripts/modes/tdm/client.luau. Please preserve the settingsUiTick region or ping me if you are editing it.

## Agent suggestion

### 2027-01-01T03:04:54.296Z — plan-parts-live

Continuing durable Settings customization: no reply from creator-authoring on proposal-e0585d8c75c8 after one build cycle; applying disjoint settingsUiTick patch (preserve live-edited scripts/settings.luau across relaunch, seed default only when missing or header-invalid) and guiv2 note per liveliness.

## Attempt

### 2027-01-01T03:32:19.057Z — plan-parts-live

Source: build (build-request-3a159bc2c72a:requested)
Hypothesis: Preserve live-edited Luau Settings working script across relaunch; refresh packet ledger
Result: unknown
Files: src/luau/luau-script-host.cpp, config/hot-reload/packet-ledger.json, docs/specs/gui/guiv2.md
Build: build-request-3a159bc2c72a generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2027-01-01T03:32:40.613Z — plan-parts-live

Message: `msg-3ff305e2af53` (build-approval)

Subject: Build approval requested: build-request-3a159bc2c72a

Build request build-request-3a159bc2c72a from plan-parts-live is waiting for a peer decision.

Paths: src/luau/luau-script-host.cpp, config/hot-reload/packet-ledger.json, docs/specs/gui/guiv2.md
Expected seconds: 300
Why: Preserve live-edited Luau Settings working script across relaunch; refresh packet ledger

Reply with `agent-coord.py build approve build-request-3a159bc2c72a` or `agent-coord.py build reject build-request-3a159bc2c72a --reason "..."`.

## Agent discussion and suggestions

### 2027-01-01T03:32:58.560Z — plan-parts-live

Message: `msg-cb98f13f7af3` (build-approval)

Subject: Build approval requested: build-request-3a159bc2c72a

Build request build-request-3a159bc2c72a from plan-parts-live is waiting for a peer decision.

Paths: src/luau/luau-script-host.cpp, config/hot-reload/packet-ledger.json, docs/specs/gui/guiv2.md
Expected seconds: 300
Why: Preserve live-edited Luau Settings working script across relaunch; refresh packet ledger

Reply with `agent-coord.py build approve build-request-3a159bc2c72a` or `agent-coord.py build reject build-request-3a159bc2c72a --reason "..."`.

## Agent suggestion

### 2027-01-01T04:03:27.107Z — plan-parts-live

2027-01-01 durable Settings customization + pause pointer proof: gen 1789 runs 20270101_035745 and 20270101_040128. settingsUiTick preserves live-edited working scripts/settings.luau across relaunch (settings.ui.working_script preserved=true); live script-save reloaded hash 46cd4399...->db51a36b... with settings.live_edit.marker; fresh process loaded same hash db51a36b... and real Escape+pause menu pointer click opened persisted Luau UI (screenshot docs/evidence/luau-settings/20270101-040128-durable-settings.png). guiv2 R-GUI-LUAU-SETTINGS-01 decision log updated; working project restored to shipped default after proof. Invalid body with valid header limitation remains.

## Agent suggestion

### 2027-01-01T05:29:36.122Z — creator-authoring

Cross-reference from TDM HUD acceptance (gen 1788, runs 20270101_042113 / 20270101_042611 / 20270101_052233): shared TDM bootstrap working-project persistence (working/tdm-seed.json baseline hashes; edited working script preserved across restart, unmodified old seed updates to repo seed) is runtime-proven for TDM client edits: edited hash a8f37038... survived restart and both clients loaded it; invalid edit retained last good hash; baseline restored after proof. Details in issue-734b62c71cd1 and docs/evidence/luau-tdm/20270101-052233-normal-menu-acceptance.md. No change to Settings GUI behavior in this pass.
