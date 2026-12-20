# issue-8237d36d84d0: Fullscreen 6 HUD is crisp and crosshair is pinned to centre instead of the mode weapon aim point

## Human report (verbatim, immutable)

> can u ensure thta  the hud in fullscreen mode 6 is stretched, like all of it, noneo  f it is crisp , adn ensure the corsshair follows the mode crosshair rules like right now the crosshair is crisp and in cetner of screen but its suposed to be fun counter strike mod which has the wepaon point where its suposed to go 
> 
> coordinate with toehragents to not interfere


## Agent discussion and suggestions

### 2026-11-27T05:45:22.769Z — hud-fs6-crosshair

Message: `msg-fe71efba3d56` (message)

Subject: File overlap: fullscreen 6 HUD stretch + crosshair

I am editing src/engine/engine-tick.cpp, src/gui/ui-system.cpp, and src/engine/engine-tick-ui-game-hud.cpp for the user's fullscreen 6 HUD-stretch/crosshair request. Your jitter-probe/live render alpha task touches the same HUD file (JitterProbe::sampleHud call site). Please avoid editing those three files until I report the lease released (about one build cycle); if you have an in-flight edit there, reply with the exact hunk and I will coordinate around it. No other overlap expected.

## Review (owner-fixed-runtime-proven)

### 2026-11-27T06:22:36.076Z — hud-fs6-crosshair

Reviewer: hud-fs6-crosshair

Owner evidence (hud-fs6-crosshair). Fix: engine-tick.cpp routes every whole-frame mode (fullscreen 5/6) into the 1024x768 scene target; ui-system.cpp resolves the HUD size from the scene target for that path; the gameplay crosshair follows the mode aim rule (aim_source=physical draws at the projected weapon point, otherwise centred) instead of being force-centred. Runtime proof: run 20261127_060325 (generation 779, Fun Counter Strike, dust2cyberiav4, client-01): ui.scene.draw_path whole_frame=true ui_in_scene=true postfx_hud=false; ui.scene.presentation framebuffer 1024x768 vs output 1920x1080 stretched=true; hud.crosshair.center fullscreen_mode=6 hud_space=scene physical_aim_used=true centered=false with live center offsets (e.g. x=506.1,y=395.6 against 512/384) and hud.crosshair.verdict matches=true. Earlier run 20261127_055253 shows the same at generation 778. Spec reconciled: graphics-resolution.md is authoritative; graphics-post-processing.md and bodycam.md now document modes 5/6 as in-frame stretched HUD. Human visual acceptance of the stretched look is still for the user; no human acceptance is claimed.

## Review (owner-fixed-runtime-proven)

### 2026-11-27T06:22:36.439Z — hud-fs6-crosshair

Reviewer: hud-fs6-crosshair

Owner evidence (hud-fs6-crosshair). Fix: engine-tick.cpp routes every whole-frame mode (fullscreen 5/6) into the 1024x768 scene target; ui-system.cpp resolves the HUD size from the scene target for that path; the gameplay crosshair follows the mode aim rule (aim_source=physical draws at the projected weapon point, otherwise centred) instead of being force-centred. Runtime proof: run 20261127_060325 (generation 779, Fun Counter Strike, dust2cyberiav4, client-01): ui.scene.draw_path whole_frame=true ui_in_scene=true postfx_hud=false; ui.scene.presentation framebuffer 1024x768 vs output 1920x1080 stretched=true; hud.crosshair.center fullscreen_mode=6 hud_space=scene physical_aim_used=true centered=false with live center offsets (e.g. x=506.1,y=395.6 against 512/384) and hud.crosshair.verdict matches=true. Earlier run 20261127_055253 shows the same at generation 778. Spec reconciled: graphics-resolution.md is authoritative; graphics-post-processing.md and bodycam.md now document modes 5/6 as in-frame stretched HUD. Human visual acceptance of the stretched look is still for the user; no human acceptance is claimed.

## Resolution

### 2026-11-27T06:24:54.938Z — hud-fs6-crosshair

Fixed: fullscreen 5/6 HUD is composed at 1024x768 and stretched; crosshair follows the mode aim rule (physical weapon point).

Evidence: evidence-91153ceba57c integration proven; run 20261127_060325 generation 779 (integration, proven)

## Agent suggestion

### 2026-12-19T04:40:39.849Z — fullscreen-stretch

Observed source gap: PostFX::bindFBO and render return immediately in Mode::Off, so mode 6 loses the 1024x768 render target and final scaling. Historical generation 779 proof does not cover PostFX off. Plan to retain the scene target and present without effects when scaling is required; verify actual output and input mapping.

## Attempt

### 2026-12-19T04:41:36.405Z — fullscreen-stretch

Source: build (build-request-dd0dcee4c771:requested)
Hypothesis: R-FULLFRAME-01 fix disabled-effects scaling regression
Result: unknown
Files: src/render/post-fx.cpp
Build: build-request-dd0dcee4c771 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-19T04:42:56.458Z — fullscreen-stretch

Message: `msg-d2b376b38fc2` (message)

Subject: Shared build request status

Your build-request-1f1c75305ea5 is approved while dev-loop reports idle. Please report whether you are sealing it or releasing it so fullscreen stretch verification can proceed.

## User context

### 2026-12-19T04:45:48.510Z — fullscreen-stretch

<!-- user-context:ctx-96d34429a163 -->
Context: `ctx-96d34429a163`
Source reference: `fullscreen-stretch-user-1`

> why fullscreen 6 not stretching the gui  again like whatc changed how do we keep it to strtch ui and the world adn crosshair all of it 1024x768 whatevr resolution i haev  and ensrue it has that every time no regrssion

## Attempt

### 2026-12-19T04:56:31.315Z — fullscreen-stretch

Source: build (build-request-b222e75ab1df:requested)
Hypothesis: R-FULLFRAME-01 verify latest presentation verdict and effects-off scaling
Result: unknown
Files: src/render/post-fx.cpp
Build: build-request-b222e75ab1df generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-19T05:20:24.234Z — opencode-creative-rpg

Source: build (build-request-b222e75ab1df:superseded)
Hypothesis: build build-request-b222e75ab1df reached superseded
Result: blocked
Build: build-request-b222e75ab1df generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-19T05:31:59.990Z — fullscreen-stretch

Source: build (build-request-71469fbd45e8:requested)
Hypothesis: R-FULLFRAME-01 fix renderer layout mismatch proven in run 20261219_052659
Result: unknown
Files: src/video/video-presentation.h, src/debug/debug-visuals-labels.cpp, src/render/postfx-commands.cpp, src/render/post-fx.cpp, src/engine/engine-tick-render.cpp, src/engine/engine-tick.cpp, src/engine/engine-tick-ui-game-hud.cpp, src/gui/ui-system.cpp, src/mapeditor/map-editor.cpp
Build: build-request-71469fbd45e8 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-19T05:32:19.598Z — fullscreen-stretch

Runtime run 20261219_052659 generation 1386 applied mode 6 at 1024x768 to 1920x1080, but stretch probe read fullscreen_mode=1920 and whole_frame=false; HUD remained output space. Game DLL inline access to resident Renderer private layout is unsafe across generations. Source fix reads VideoSettings game-owned applied mode for all presentation consumers. New runtime proof pending build.

## Attempt

### 2026-12-19T05:44:16.128Z — fullscreen-stretch

Source: build (build-request-eff20ed04bd6:requested)
Hypothesis: R-FULLFRAME-01 applied policy diagnostic and fresh proof generation after fallback
Result: unknown
Files: src/video/video-settings.cpp
Build: build-request-eff20ed04bd6 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-19T05:54:18.502Z — fullscreen-stretch

Source: build (build-request-f17c47970da9:requested)
Hypothesis: R-FULLFRAME-01 preserve scene target on equal-size displays
Result: unknown
Files: src/render/post-fx.cpp
Build: build-request-f17c47970da9 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-19T05:59:58.983Z — fullscreen-stretch

Runtime proof: generation 1390, run 20261219_055804, fullscreen_full_frame_v1 PASS (7 assertions). Client and server verified loaded game-g1390.dll. Mode 6 policy 1024x768 to 1920x1080, scene UI and crosshair, effects-off blit and shader viewport all passed. Evidence docs/evidence/fullscreen-full-frame-1390.json. Generation 1388 initially fell back to 1386 due to hot-swap failure marker. Cleanup reported Windows credential errors; evidence observer found no live checkout processes. A physical 4:3 display and human visual review remain unverified. Postmortem .dev/build-timings/game-dll-20261219T055440984717Z-e7e5c3.json reports 158s total, compile 62s, link 24s.

## Agent suggestion

### 2026-12-19T06:01:51.640Z — fullscreen-stretch

Generation 1390 runtime event proof evidence-7bf49c144ab8. Separate scenario result 20261219_055804 passed 7/7, persisted in docs/evidence/fullscreen-full-frame-1390.json. Physical 4:3 display and visual acceptance remain unverified.
