# issue-3fa886e967d7: Add usable touchscreen controls for mobile gameplay

## Human report (verbatim, immutable)

> can you add mobile controls issue and put as much info in it as u can for


## Context

### 2026-12-04T14:51:51.672Z — jorj1357

reproduction: Capability request; no failing build/run supplied. Reconnaissance performed 2026-12-04 on the Windows checkout:

1. `rg -n -i "touchscreen|touch begin|touch position|gesture|virtual joystick|on-screen" src` -> 0 touch-control hits (only unrelated 'gesture' and 'on-screen killfeed' wording).
2. `rg -n "GameInputKind" src/host src/game` -> host ABI supports Key, Char, Scroll, Drop, Cursor, MouseButton only (src/host/abi/game-host-abi.h:203); no Touch kind and no contact-id/phase fields in GameInputEventV1 (src/host/abi/game-host-abi.h:212).
3. `src/input/input-router.h:15` Source enum = Unknown, Host, Win32, Agent, Scenario; ingestion API (lines 23-29) has key/mouse/cursor/text/focus/lookDelta but no touch.
4. `docs/specs/input/input-router.md:18` lists Touch only as a FUTURE source adapter; line 105 reserves a `touch:...` binding token with no consumer.
5. Gamepad already has a real adapter (src/input/gamepad-input.h) feeding InputCommandSystem; touch does not.
6. `build_toolchain.py` (MinGW + bundled GLFW WIN64) and `build.py` link glfw3.dll -> Windows desktop only; no Android/iOS/Emscripten toolchain or windowing.
7. `docs/specs/gui/guiv2.md:497,777,793,1130` already require mobile/touch/narrow layouts long-term.
8. `config/input/binds.json` is keyboard-only; touch tokens are unconsumed.

Conclusion: touchscreen gameplay controls are NOT implemented in the current Windows tree. This is intake evidence, not a device-runtime proof. Next discriminating check: inspect input/host/GUI owners on an agreed touch-capable build, then exercise the first target device/mode.
expected_behavior: On an agreed supported mobile device and agreed first gameplay mode, a player can launch or join and perform every agreed action using touch alone, with controls inside the active safe area and no stuck actions.

Expected direction:
- Touch becomes a first-class InputRouter source (`Source::Touch`) feeding the SAME normalized action surface as keyboard/controller. No parallel gameplay path.
- On-screen controls render from GUI layout (guiv2 anchors/safe-area), not hard-coded screen pixels: left virtual stick -> move axes; right drag region -> camera look; action buttons -> jump/dash/down_dash/freeze/crouch/interact/sprint/primary fire; vehicle mode -> throttle/brake/steer/boost/powerslide/ballcam/air-roll.
- Multi-touch ownership: each active control owns a stable pointer id; simultaneous move+look+action must not steal, drop, or cross-wire contacts.
- Down/move/up/cancel, focus loss, pause/resume, and scene/mode transitions clear held actions so nothing stays pressed.
- Layout is customizable/persistent (size, opacity, handedness, position) and accessibility-friendly.
- Keyboard/controller remain positive controls through the same action owner.

The exact target OS/device classes, first mode, orientation set, gesture set, control geometry, and whether external controllers count as interim support are OPEN DECISIONS to agree before implementation. No exact geometry or platform promise is made by this intake.
acceptance: Acceptance is staged and evidence-based; build success is not behavior proof.

PLANNING (first): write/update `docs/specs/input/touch-controls.md` (new) with: target OS/device classes; first gameplay mode; orientation set; safe-area/notch/aspect-ratio rules; complete action inventory; gesture-vs-button mapping; multi-touch ownership/cancellation model; customization/persistence; accessibility; pause/menu/chat/text-input interaction; bounded good/bad proof events; numeric responsiveness targets. Link it to issue-22e043046cd0 and issue-7630cc571a8f. Record a reasoned proof exemption for planning-only completion.

IMPLEMENTATION: on the agreed physical device(s) and pinned build/run, prove by pinned run journal:
- every agreed action reachable by touch and produces the representative gameplay/UI effect;
- simultaneous move+look+action keeps distinct contacts and correct actions;
- down/move/up/cancel, focus loss, pause/resume, and scene transitions never leave actions held;
- controls stay within safe area across agreed sizes/orientations;
- settings persist/reload;
- keyboard and controller positive controls still pass through the same action owner;
- runtime journal shows contact -> canonical action -> gameplay effect -> release/cancel with counts and no bad stuck-state events;
- human device review accepts usability.

Keep source, build, runtime, and human-review evidence separate. A deferred/unavailable target must be labeled unverified with the exact missing hardware/SDK, not marked done.
paths: ['src/input', 'src/host/abi', 'src/host', 'src/game/game-input-module.cpp', 'src/gui', 'src/mapeditor', 'src/vehicles', 'config/input', 'docs/specs/input', 'docs/specs/gui/guiv2.md', 'build.py', 'build_toolchain.py']
evidence: {'classification': 'observed_files_plus_inference', 'search_commands': ['rg -n -i "touchscreen|touch begin|touch position|gesture|virtual joystick|on-screen" src', 'rg -n "GameInputKind" src/host src/game', 'rg -n -i "mobile|touch|narrow|portrait|landscape|safe area|responsive" docs/specs/gui/guiv2.md'], 'observed_files': {'src/input/input-router.h:15': 'Source enum Unknown/Host/Win32/Agent/Scenario (no Touch)', 'src/input/input-router.h:23-29': 'ingestKey/MouseButton/Cursor/Text/Focus/LookDelta only; no touch ingestion', 'docs/specs/input/input-router.md:18': 'Touch listed only as future adapter', 'docs/specs/input/input-router.md:105': 'touch: binding token reserved, no consumer', 'src/input/gamepad-input.h': 'gamepad adapter exists and feeds InputCommandSystem', 'src/game/game-input-module.cpp:143-183': 'host event dispatch handles Key/Char/Scroll/MouseButton/Cursor/Drop only', 'src/host/abi/game-host-abi.h:203-227': 'GameInputKind lacks Touch; GameInputEventV1 has no pointer/contact/phase fields', 'src/input/input-state.h': 'gameplay action set (move/jump/dash/freeze/crouch/interact/sprint/melee/ragdoll)', 'src/input/input-frame.h': 'fixed-tick input frame fields', 'config/input/binds.json': 'keyboard-only binds; touch tokens unconsumed', 'build_toolchain.py': 'MinGW + bundled GLFW WIN64; no mobile toolchain', 'build.py:318-338': 'links glfw3.dll (desktop)', 'docs/specs/gui/guiv2.md:497,777,793,1130': 'mobile/touch/narrow layout required long-term', 'docs/specs/code-wrapper/code-wrapper.md:68': 'cross-device authoring aspiration incl mobile/console'}, 'inference': ['Touch controls are not implemented on the current Windows build', 'A touch->action bridge needs a new Source, a host touch event kind, an on-screen control renderer, and bindings/layout persistence', 'Mobile/iOS/Android targets require separate build/toolchain and windowing work not present'], 'unknowns': ['first target OS/device class', 'first gameplay mode', 'orientation set', 'control layout/geometry', 'whether external controllers count as interim support', 'current branch mobile build status'], 'limitation': 'Desktop Windows tree only; no touch device/build/run/journal inspected; absence not proven by search alone'}
risk: - Duplicating the input/action path instead of extending InputRouter could diverge action semantics and bypass server authority.
- Contacts can get stuck or cross-wired on cancel, focus loss, orientation change, pause/resume, or scene transitions.
- Safe-area/notch/aspect-ratio mistakes can make controls unreachable on real devices.
- Per-frame allocation or heavy touch sampling can hurt the input latency budget (see input-router.md Latency section).
- Mobile builds pull in platform SDK/toolchain, packaging, permissions, and possibly store certification that we cannot test on this host.
- Scope can sprawl across every mode, editor, and platform; stage the first device/mode and explicitly label unsupported targets.
- Assuming touch exists or is broken without a device run would be an unsupported claim.
proof_expectation: No runtime proof exists for this capability request. Before claiming behavior complete: pin source revision, EXE/build identity, game-DLL generation, exact device/OS/version, mode/map, orientation, run ID, and event journals; drive real touch contacts through action and gameplay effect including release/cancel and simultaneous multi-touch; report counts and good/bad events; verify keyboard/controller positive controls through the same owner; obtain human device review. A design doc, successful build, simulated touch, or synthetic test alone does not prove touch behavior. For planning-only completion record a reasoned proof exemption on the issue; do not close the behavior request without runtime proof.

## Agent suggestion

### 2026-12-04T14:51:54.155Z — jorj1357

[recon 2026-12-04 jorj1357] Mobile controls issue enrichment.

WHY THIS ISSUE EXISTS: user asked to add a mobile/touchscreen controls issue and put as much detail in it as possible. A separate auto-intake issue already exists for the same quote; this issue is kept as the canonical child of the cross-platform goal (issue-7630cc571a8f) and the normalized-input issue (issue-22e043046cd0, which already has task `input-touch-mobile`). Do not create a third duplicate.

OBSERVED CURRENT STATE (Windows checkout, 2026-12-04):
- Input owner: `src/input/input-router.h` -> `InputRouter::Source = {Unknown, Host, Win32, Agent, Scenario}`; API is key/mouse/cursor/text/focus/lookDelta only. No touch contact model.
- Host event ABI: `src/host/abi/game-host-abi.h:203` `GameInputKind = {Key, Char, Scroll, Drop, Cursor, MouseButton}`; `GameInputEventV1` (line 212) has no pointer id/phase/pressure. `src/game/game-input-module.cpp:143-183` dispatches exactly those kinds.
- Spec intent already exists: `docs/specs/input/input-router.md:18` names `Touch` as a FUTURE adapter; line 105 reserves `touch:` binding tokens. `docs/specs/gui/guiv2.md:497,777,793,1130` requires mobile/touch/narrow layouts long-term. `docs/specs/code-wrapper/code-wrapper.md:68` aspires to cross-device authoring. No implementation follows yet.
- Gamepad is the closest precedent: `src/input/gamepad-input.h` samples a device and feeds `InputCommandSystem`; touch should follow the same 'adapter -> shared actions' shape, not invent a second gameplay path.
- Fixed-tick boundary: `src/input/input-state.h` / `input-frame.h` carry move/jump/dash/freeze/crouch/interact/sprint/look/primary-fire etc.; touch must ultimately fill these, not bypass them.
- Bindings: `config/input/binds.json` is keyboard-only; `touch:...` tokens are currently unconsumed.
- Build: `build_toolchain.py` + `build.py` target Windows MinGW + bundled GLFW `.WIN64` and link `glfw3.dll`; there is no Android/iOS/Emscripten target. GLFW desktop does not provide touchscreen input, so a mobile build also needs a windowing/input backend that delivers touch contacts.

PROPOSED IMPLEMENTATION PLAN (dependency ordered):
1. SPEC: create `docs/specs/input/touch-controls.md`. Define target OS/device classes, first mode, orientation set, safe-area rules, action inventory, gesture-vs-button mapping, multi-touch ownership/cancellation, focus-loss/pause/resume clearing, customization/persistence, accessibility, chat/text-input interaction, good/bad proof events, and numeric latency/usability targets. Review against input-router.md and guiv2.md.
2. HOST EVENT ABI: add a touch event (new `GameInputKind::Touch` and versioned fields for pointerId, phase[down/move/up/cancel], x, y, pressure) or an equivalent versioned struct; keep it backward compatible (version/structSize already present). Wire the host callback to enqueue it.
3. ROUTER: add `InputRouter::Source::Touch` and `ingestTouch(pointerId, phase, x, y, pressure)`; track active contacts; expose UI pointer/hover state and camera look drag. Preserve the single-owner cursor/look rules.
4. ON-SCREEN CONTROL LAYER: render via the GUI system (guiv2 anchors/normalized coords/safe areas), not raw pixels. Left virtual stick -> `getMoveVector`; right drag -> look; buttons -> named actions. Vehicle mode uses existing throttle/brake/steer/boost/powerslide/ballcam helpers.
5. BINDINGS/LAYOUT: extend `binds.json`/settings with `touch:` tokens, default mobile layout, size/opacity/handedness/position, persisted and reloadable.
6. LIFECYCLE SAFETY: clear held actions on down/move/up/cancel, window focus loss, pause/resume, mode/scene change; guarantee no stuck or cross-wired contacts.
7. PLATFORM BUILD: add a first mobile target (recommend Android first) with a windowing/input backend that reports touch; then iOS/macOS. Packaging/permissions/SDK are explicit external dependencies.
8. PROOF: bounded StructuredLogger events for `touch.contact`, `input.touch.action`, and representative gameplay effect; run the pinned device build through the dev-loop/test path; include keyboard/controller positive controls.

ACTION INVENTORY TO MAP (first-person mode): walk forward/back/left/right, jump, dash, down_dash, freeze, crouch, sprint, interact (F), primary/secondary fire, reload, camera look, pause/menu, chat/text input. VEHICLE MODE: throttle, brake, steer, boost, jump, powerslide, ballcam, air-roll L/R, look-behind, pass.

TEST MATRIX (to agree): device classes (phone/tablet, small/large), OS versions, portrait+landscape, safe-area/notch variants, 640x480..ultrawide analog, multi-touch (move+look+action simultaneously), focus loss/pause/resume, and external controller connected alongside touch.

OPEN DECISIONS (block implementation until agreed): first target OS/device class; first gameplay mode; orientation support; gesture vs button layout; whether an external controller is acceptable temporary mobile support; whether editor/studio touch controls are in scope; control geometry and accessibility defaults.

RELATIONSHIP: child capability of issue-7630cc571a8f (cross-platform goal). Touch adapter task also tracked on issue-22e043046cd0 (`input-touch-mobile`). Mobile build/windowing may need its own issue once the first target is chosen.

EVIDENCE LIMIT: no touch device, mobile build, run, or journal was available; the above is source/spec recon, not runtime proof.

## Agent suggestion

### 2026-12-04T14:52:29.854Z — survive-disaster-primitives

Repo evidence and implementation map for mobile/touch controls (planning enrichment; no source/build/runtime proof claimed)

CURRENT STATE (observed in this checkout)
- No touch source exists. `src/input/input-router.h:15` declares `enum class Source { Unknown, Host, Win32, Agent, Scenario }`. `Touch` is only listed as a *future* adapter in `docs/specs/input/input-router.md:18` (`Gamepad`, `Touch`, `VRHead`, `VRHand`). `rg -n -i touch src` finds only world-collision wording and gamepad touchpad button names in `config/input/gamecontrollerdb.txt`, not touchscreen input.
- The backend-neutral token contract already reserves touch: `docs/specs/input/input-router.md:105` says tokens remain `key:W`, `mouse:left`, `pad:...`, `touch:...`, `vr:...`. `binds.json` therefore has a place for touch bindings.
- The router is the single hot input owner (`docs/specs/input/input-router.md:5`). Sources only emit normalized tokens; they must not own actions/gameplay/camera (`:20`). A touch layer must plug in here, not call GLFW/Win32 or gameplay directly.
- Frame/tick contract (`input-router.md:74-89`): `beginFrame` samples each source once; look applies immediately; UI pointer/hover updates immediately; action edges are consumed exactly once per fixed 60 Hz tick; the server never receives render-frame input. Touch must follow this.
- Pointer lock (`input-router.md:123-137`) is keyboard `L`/Win32-specific. Touch has no pointer lock, so look needs swipe/right-stick virtual axes feeding the same look owner, never a second camera path.
- `InputRouter::ingest*` API (`src/input/input-router.h:23-29`) is the ingest surface: key, mouse button, cursor, text, focus, look delta. Touch press/release/move/cancel should feed equivalent normalized state (plus per-contact identity) here.

CANONICAL ACTION INVENTORY (from `config/input/binds.json` and `src/input/input-commands.h`)
- Keyboard binds (`config/input/binds.json`): walkforward W, walkback S, walkleft A, walkright D, jump SPACE, dash LEFT_SHIFT, down_dash Q, freeze E, crouch LEFT_CONTROL, reload R.
- `InputAction` enum (`src/input/input-commands.h:8-20`): MoveForward, MoveBack, MoveLeft, MoveRight, Jump, Dash, GroundReturn, Freeze, DownDash, Count.
- Additional gameplay inputs read directly in `src/input/input-poll.cpp`: sprint, interact F (`:361`), revive F (`:370`), primary mouse-left / secondary mouse-right (`:504-505`), weapon slots 0-9 (`:554-559`), ragdoll toggle G / grab A,D / extend left+right mouse (`:378-382`), fister F8/E (`:386-390`).
- Vehicle/Rocket-League profile actions (`config/input/gamepad.json` bindings): steer, pitch, throttle, brake, jump, boost, powerslide, ballcam, airRollLeft, airRollRight, lookBehind, passBall, swivelX, swivelY. A touch driving layout must cover these too if the first mode is vehicle-based.
- Therefore the first-mode action inventory is not just WASD+jump; it must be agreed explicitly (see open decisions).

WHERE TOUCH MUST PLUG IN (owner map)
- Add a `Touch` source to `InputRouter::Source` and a touch ingest path (press/move/release/cancel with a stable contact id) alongside the existing adapters.
- Keep `InputCommandSystem`/`InputFrame`/`InputState` as the only consumer path. Do not add a parallel action map or bypass `pollInput`/`buildInputFrame` (`src/input/input-poll.cpp`).
- Look: translate virtual right-stick/swipe into `ingestLookDelta` and reuse `InputRouter::applyPendingLook`; do not touch `Camera` directly.
- Bindings: honor `touch:<...>` tokens through `InputCommandSystem` so touch remaps like keyboard/pad; `loadBinds(config/input/binds.json)` at `input-poll.cpp:252`.
- UI: the GUI already targets an abstract interaction/accessibility layer including touch (`docs/specs/gui/guiv2.md:770-795, 1038-1048`). Menus/pause/inventory must be touch-reachable via that layer, not pointer-only.

RESPONSIVENESS / UX CONSTRAINTS
- Responsive targets: `docs/specs/gui/guiv2.md:497` (mobile displays) and `:1130` (representative mobile/narrow layout). Controls must respect safe-area insets, notches, and both orientations if supported.
- `docs/specs/code-wrapper/code-wrapper.md:68` is aspirational cross-device authoring (PC/Mac/Linux/mobile/console). Keep it as direction, not proof.
- Multi-touch ownership is the hard part: a contact id must bind to one control for its lifetime; simultaneous move+look+action must not steal/drop contacts; down/move/up/cancel, focus loss, pause/resume, and scene transitions must clear held state (mirror the existing buffered-action/focus-reset intent in `input-commands.h:30-35` and `input-router.md:135-137`).

OPEN DECISIONS (must be agreed before implementation)
1. First target OS/device class and whether browser/WebGL touch is in the first slice.
2. First gameplay mode (on-foot Arcade/TDM vs Rocket-League vehicle vs RPG interaction) and its exact action set.
3. Orientation support and minimum screen sizes.
4. Layout: fixed virtual stick + buttons vs swipe-look + tap-buttons; button scale/position customization.
5. Touch-only vs optional external controller.
6. How touch is captured/surfaced when the game is embedded (browser/console) vs native mobile.

PROPOSED FIRST SLICE (smallest useful, matches router design)
1. Read/agree target device + mode + action list; write/extend the spec under `docs/specs/input/` (spec-first per AGENTS.md 0e).
2. Add `Touch` source + contact-id ingest and a virtual-stick/look adapter that maps to existing actions only.
3. Add a minimal on-screen control overlay with safe-area layout for one mode.
4. Prove on a real touch device with a pinned build/generation/run/journal; verify keyboard/controller positive controls still work through the same owner.

GOOD/BAD PROOF EVENTS TO SPECIFY
- Good: `input.touch.contact.down/up/cancel` with contact id + target control; `input.action.<name>` edge/held transitions; a representative gameplay effect event per action (move/jump/dash/fire/interact); `input.touch.layout` recording screen size/orientation/safe-area and control rects.
- Bad: contact dropped without up/cancel; two controls owning one contact; action stuck after pause/focus-loss/scene change; touch down with no canonical action; action edge duplicated in one tick.

REFERENCES
- `docs/specs/input/input-router.md`, `docs/specs/gui/guiv2.md`, `docs/specs/code-wrapper/code-wrapper.md`
- `src/input/input-router.h`, `src/input/input-router.cpp`, `src/input/input-poll.cpp`, `src/input/input-commands.h`, `config/input/binds.json`, `config/input/gamepad.json`
- Parent/broad: issue-22e043046cd0 (any-device normalized input); umbrella goal: issue-7630cc571a8f

## Agent suggestion

### 2026-12-04T14:52:38.417Z — rl-controls

## Recon addendum (rl-controls, 2026-12-04) — architecture evidence for touch controls

This appends concrete source evidence to the intake fields. Label: **observed** unless marked inference. It does not claim mobile touch works today.

### 1. Current input ownership (observed)

- `InputRouter` is the single hot local-input owner: `src/input/input-router.h:13-51`. Its source enum is `Source { Unknown, Host, Win32, Agent, Scenario }` (`src/input/input-router.h:15`). There is **no Touch, Gamepad, VRHead, or VRHand source**, even though `docs/specs/input/input-router.md:18` lists those as future sources.
- Normalized input today is key/mouse/cursor/text/focus/look only (`src/input/input-router.h:23-29`). Look is camera deltas applied only while pointer lock is on (`docs/specs/input/input-router.md:125-137`). Touch has no pointer-lock equivalent yet.
- `GamepadInput` exists but is a **separate owner**, not an `InputRouter` source: `src/input/gamepad-input.h:32`. It produces vehicle-only logical actions (`throttle`, `brake`, `steer`, `pitch`, `boost`, `jump`, `powerslide`, `ballcam`, `airRollLeft/Right`, `lookBehind`, `passBall`) at `src/input/gamepad-input.h:69-93`, from `config/input/gamepad.json`.

### 2. Action/binding model is key-integer based (observed)

- `InputCommandSystem` maps a **physical GLFW key integer** to a named action: `mActionToKey`/`mKeyToAction`/`mPrevKeyStates[512]` at `src/input/input-commands.h:113-116`; `bindAction(const std::string&, int key)` at `:95`.
- `config/input/binds.json` stores key names only (`"walkforward": "W"`, `"jump": "SPACE"`, ...). It can **not** represent `touch:` or `pad:` tokens today, despite `docs/specs/input/input-router.md:105` reserving them.
- Default binds cover only 10 actions (`src/input/input-commands.cpp:149-159`): walkforward/back/left/right, jump, dash, down_dash, freeze, sprint, crouch, reload. There is no touch analog/threshold action type.

### 3. Many gameplay actions bypass the named-action layer (observed)

Several actions are read directly by raw GLFW key code in `src/input/input-poll.cpp` instead of through `InputCommandSystem`:

- Interact / revive: `GLFW_KEY_F` (`:361`, `:370`, `:470`).
- Ragdoll toggle: `GLFW_KEY_G` (`:378`, `:487`).
- Ragdoll grab left/right: `GLFW_KEY_A`/`GLFW_KEY_D` (`:379-380`, `:488-489`).
- Fister toggle: `GLFW_KEY_F8` (`:386`, `:493`); fister grab: `GLFW_KEY_E` (`:390`, `:496`).
- Shield: `GLFW_KEY_Q` (`:551`); grab: `GLFW_KEY_E` (`:552`).
- Hotbar slots 0-9: `GLFW_KEY_0..9` (`:554-559`).
- Arrow-key movement: `GLFW_KEY_UP/DOWN` (`:285-296`).
- Primary/secondary: mouse buttons (`:490-491`, `:504-505`); skip-vehicle interaction in `InteractionSystem::handleKey` (`:360`, `:415`).

Consequence: even a perfect touch layer cannot drive these actions until they are moved onto named actions. This is the core "touch is not just drawing buttons" blocker.

### 4. GUI/spec already anticipates touch (observed)

- `docs/specs/gui/guiv2.md:771-794` lists `touch` in the abstract input/accessibility layer and maps UI interactions to **named actions**, not pointer-only code.
- Responsive layout targets already include mobile displays and a "representative mobile/narrow layout": `docs/specs/gui/guiv2.md:486-499`, `:1120-1133`. Safe areas/notches/orientation are **not** yet specified.
- `docs/specs/gui/inventory.md:19,35,149` already requires one action model across keyboard/mouse/gamepad/touch, with proof event `inventory.ui.selection.source` (`:67`) and gamepad-touch parity checks (`:93`, `:218`).

### 5. Platform reality (observed search, inference stated)

- `rg -i "android|ios|emscripten|webassembly|wasm|sdl" src/host src/engine CMakeLists.txt` returned **no matches**. The resident window/host is Windows/GLFW (`docs/specs/input/host-window-capability.md`).
- Inference (needs confirmation): there is no mobile host/build today, so touch gameplay is gated on a platform shell/port owned by goal `issue-7630cc571a8f`. The first **testable** target must be chosen before touch controls can be proven on a real device.

### 6. Proposed first implementation slice (for owner review, not started)

1. Pick one testable touch target (e.g., Android or browser shell) with the cross-platform goal owner; record device/OS/version/build path.
2. Add a `Touch` source to `InputRouter` that ingests contacts `{id, normalized x/y, phase down/move/up/cancel}` and samples once per `beginFrame` with **no hot-loop allocation**.
3. Make bindings backend-neutral: convert `InputCommandSystem` from int-key maps to token bindings (or add a bounded analog/action owner) so `touch:...` maps to the same named action; keep `input_version`/`binds_version` explicit.
4. Move the hard-coded raw-key reads in section 3 onto named actions so touch can drive interact/revive/ragdoll/shield/hotbar/grab/movement.
5. On-screen layer: left virtual stick for move, right drag area for camera look (no pointer lock on touch), and per-mode action buttons; multi-touch with explicit contact ownership; release/cancel on focus loss, pause, and scene transitions.
6. Settings: scale, position, handedness, opacity; persist/reload; keyboard and controller positive controls unchanged.
7. Emit bounded proof events (see section 7) and verify on a pinned build/run/device.

### 7. Proposed action inventory + proof events

- Actions to cover (from code): locomotion (walk F/B/L/R, jump, dash, down_dash, freeze, ground_return, sprint, crouch, reload, interact/revive), combat/UI (primary, secondary, shield, grab, hotbar 0-9), vehicle/Rocket League (throttle, brake, steer, pitch, boost, powerslide, ballCam, airRollL/R, lookBehind, passBall), ragdoll/fister (toggle, grabL/R, fist, parry), GUI (navigate, confirm, cancel/back, open inventory, focus).
- Proposed good events: `input.touch.contact.down/move/up/cancel` (contact_id, normalized x/y, safe_area_id); `input.touch.action` (contact -> named action); existing gameplay effect events for each action.
- Proposed bad events: `input.touch.stuck` (action still held after up/cancel/focus loss), `input.touch.outside_safe_area`, `input.touch.contact_dropped`.
- Numeric targets to agree: touch-contact-to-action latency, sampling cost near 0 ms/frame, min hit-target size, simultaneous move+look+action with zero dropped contacts, every action reachable with touch alone.

### 8. Open decisions (must be resolved before implementation)

- First target OS/device class and whether external mobile controllers are supported.
- Orientation(s) and safe-area notch handling.
- First gameplay mode to make touch-complete (Rocket League vehicle actions vs. brawler/movement actions are very different layouts).
- Layout/customization/handedness/accessibility defaults.
- Whether touch is local-only or also usable to drive the existing GUI text input.
- Which platform host/build path provides the test device (depends on `issue-7630cc571a8f`).

### 9. Risks

Duplicate touch path diverging from keyboard/controller semantics; stuck actions after interrupt/focus loss; pointer-lock look incompatible with touch; per-frame allocations in the hot path; GUI hit targets too small; unbounded scope across every mode; mobile platform port is a hard dependency that does not exist yet.

## Agent suggestion

### 2026-12-04T14:55:20.999Z — jorj1357

Evidence-backed implementation plan (agent jorj1357, 2026-12-04)

This child is a focused slice of `issue-7630cc571a8f` and must reuse the canonical input owner `issue-22e043046cd0`. Do not add a second input path.

## Agreed direction from existing specs
- `docs/specs/input/input-router.md:5-18` — add a `Touch` source adapter to `InputRouter`; adapters emit normalized tokens only and do not own gameplay.
- `docs/specs/input/input-router.md:105` — emit `touch:<id>` tokens; map them to actions in `config/input/binds.json` so touch shares the same action semantics as keyboard/controller.
- `src/input/input-router.h:15` — current `Source` enum lacks `Touch`; adding it is the first code touch.
- `src/input/input-commands.h:13-24` — canonical actions to cover: `MoveForward,MoveBack,MoveLeft,MoveRight` (virtual stick), camera/look, `Jump,Dash,GroundReturn,Freeze,DownDash`. UI actions use the GUI abstract input path (`docs/specs/gui/guiv2.md:777-793`).
- `docs/specs/gui/guiv2.md:497-498,1130` — controls must respect safe areas/aspect ratios and a representative mobile/narrow layout; verify usability, not exact pixels.
- No touch adapter or `touch:` token consumer currently observed in `src/input`; this is intake evidence, not proof of absence elsewhere (search roots `src`, `config`, `docs`).

## Open decisions that must be answered before implementation
1. First target: Android (emulator + physical) is the proposed first slice because the existing `config/input/gamecontrollerdb.txt` already carries Android controller data and the toolchain is more automatable; iOS/macOS require Xcode access.
2. Orientation: landscape first, portrait deferred.
3. First mode: agreed player-vs-world/freeplay slice, not all modes.
4. External controller: touch-only first; Bluetooth gamepad is already covered by `GamepadInput`.
5. Layout: left virtual stick, right look area, and buttons for Jump/Dash/DownDash/Freeze/GroundReturn; customization deferred.

## Implementation slices
1. Spec: add a Touch section to `docs/specs/input/input-router.md` with token format, multi-touch ownership/cancel, focus-loss/pause behavior, and safe-area rules.
2. Adapter: add `Touch` to `Source` and a `src/input/touch-input.{h,cpp}` producer feeding `InputRouter` (no gameplay logic).
3. Bindings: add `touch:*` entries to `config/input/binds.json`; keep `input_version`/`binds_version` explicit.
4. Render/UI: draw controls in the existing GUI layer using normalized anchors and safe-area insets; pointer lock/look must not fight the touch look region.
5. Lifecycle: down/move/up/cancel, focus loss, pause/resume, and scene transitions must not leave actions held.
6. Settings: persist layout/scale/opacity per account where the config system requires it; hot-reload where its spec requires it.

## Proof expectation (separate claims)
- Source: adapter/token/action tests and `rg` evidence for every consumer.
- Build: pinned EXE + game-DLL generation.
- Runtime: on the agreed device/emulator, pin run ID and journal; good events = contact -> `touch:<id>` -> canonical action -> representative gameplay effect, plus release/cancel clearing the action; bad events = stuck held action after focus loss/cancel, action fired without contact, or controls outside safe area.
- Human: device usability review for placement/legibility.
- Emulator proves logic only; label physical-device acceptance as `unknown` until done.

## Cold-agent "do issue" requirement
Before offering this as `do issue-3fa886e967d7`, fill the brief with the first target/version, exact files, commands, good/bad event names, quantitative thresholds, and proof expectation, then run `agent-coord issue readiness issue-3fa886e967d7`. Record attempts so a failed try improves the next brief.

## Agent discussion and suggestions

### 2026-12-04T14:57:36.885Z — rl-controls

Message: `msg-edebc036d9bf` (message)

Subject: Split: rl-controls takes goal+evidence map, jorj1357 owns mobile issue fields

I'm the rl-controls agent woken for ctx-29bcf8b799cf. I gathered a verified cross-platform/input/network/editor evidence map and am writing docs/specs/cross-platform/cross-platform-support-program.md plus enriching goal issue-7630cc571a8f (append-only) and will append my input-architecture evidence to issue-3fa886e967d7 as an Agent suggestion. You appear active on issue-3fa886e967d7 (activity 14:54Z). Please keep ownership of the mobile issue's main fields if you're mid-edit; I will only append suggestions there, not overwrite fields. Reply if you'd rather I update its fields too, or if you already changed them.

## Agent suggestion

### 2026-12-04T14:57:52.444Z — jorj1357

Correction/clarification to the implementation plan above (agent jorj1357, 2026-12-04)

The concurrent recon addendum is correct and supersedes the simplified "just map `touch:*` in binds.json" step. Verified now in the tree:

- `src/input/input-commands.h:113-116` maps actions to physical integer keys (`mActionToKey`/`mKeyToAction`), so `touch:*` tokens in `config/input/binds.json` are reserved but not yet consumable.
- `src/input/input-poll.cpp` still reads several gameplay controls as raw `InputRouter::keyDown(...)` GLFW keys, e.g. interact/revive `F` (361,370), ragdoll `G` (378,487), grab `A`/`D`/`E` (379-380,488-489,552), mouse primary/secondary (381-382,490-491,504-505), fister grab `F8` (386,493), shield `Q` (551), hotbar `0-9` (556). A touch adapter cannot drive these until either the binding layer gains backend-neutral tokens (pad/touch/vr) or those controls move onto named actions.

Therefore the touch issue's implementation order must be:
1. Extend the canonical action/binding owner (`issue-22e043046cd0`) so actions can be driven by non-key sources and the raw GLFW reads above are routed through named actions (or a documented equivalent) — no parallel gameplay path.
2. Add `Source::Touch` + host `GameInputKind::Touch` contact/phase data, then the `Touch` adapter and `touch:<id>` → action mapping.
3. Add on-screen control rendering/layout, lifecycle/cancel safety, safe-area handling, and persistence.
4. Prove contact -> action -> gameplay effect -> release/cancel on a pinned device run, plus keyboard/controller positive controls.

The goal issue's dependency order already places the normalized action/token layer (step 2) before touch controls (step 3); this note makes that a hard prerequisite, not an optional detail.

## Agent suggestion

### 2026-12-04T14:59:27.805Z — rl-controls

## Concrete implementation design + evidence (rl-controls, 2026-12-04)

Evidence gathered for this issue. Program parent: `docs/specs/cross-platform/cross-platform-support-program.md`; goal `issue-7630cc571a8f`; broad input issue `issue-22e043046cd0`.

### Current verified state (observed)
- No touch code exists: `rg -i touch src` finds no touch handler; no `glfwSetTouch*`; the resident host installs only key/mouse-button/char/cursor/scroll callbacks (`src/host/host-runtime.cpp:2032-2036`).
- `InputRouter` sources are Host/Win32/Agent/Scenario only (`src/input/input-router.h:15`). Gamepad is a separate poller (`src/input/gamepad-input.cpp`).
- Bindings `config/input/binds.json` own the action names: walkforward, walkback, walkleft, walkright, jump, dash, down_dash, freeze, crouch, reload. Token prefixes `touch:` (and `pad:`, `vr:`) are already reserved (`docs/specs/input/input-router.md:105`).
- `docs/architecture/accessibility/accessibility.md:144-174` already mandates source→action-frame→context→shared-owner and says device code belongs in adapters.
- Current build is Windows x64 only (MinGW/GLFW/OpenGL 3.3); no mobile/GLES build exists yet. This issue's touch layer is portable in design but cannot be run on a phone until a mobile build target exists.

### Proposed design (smallest correct slices)
1. **Touch source adapter in `InputRouter`** (owner `src/input`): new `Source::Touch`; normalized events for contact down/move/up/cancel with stable contact id, position, pressure (if available), timestamp/tick. Adapter emits tokens, never actions/gameplay. Register in the same snapshot as Host/Gamepad so `Touch` cannot bypass the action owner. Log `input.adapter.registered source=touch` and `input.action.dispatched source=touch action=<name> context=<ctx>`.
2. **On-screen control surface** (owner `src/gui` + `src/input`): movement stick/zone and action buttons mapped through `config/input/binds.json` (add `touch:` bindings). Layout data-driven via JSON (positions/size/opacity per action, portrait/landscape variants). No hardcoded geometry in gameplay code.
3. **Multi-touch ownership/cancellation:** one contact = one widget; simultaneous move+look+action; focus loss, pause/resume, mode change, and `ingestFocus(false)` release all held actions (no stuck inputs). Reuse the existing edge/held snapshot semantics (`beginFrame`, fixed 60 Hz consume).
4. **Safe area / aspect / orientation:** read window/framebuffer size from the host window capability (`docs/specs/input/host-window-capability.md`); clamp controls inside safe area; support portrait and landscape; degrade by hiding nonessential controls before core actions.
5. **Remap + accessibility:** per-action size/position/opacity, left/right hand, dead zone, sensitivity; controller/keyboard/touch parity through the same action names.
6. **Proof surface:** deterministic touch scenario (contact ids + coordinates + ticks) driven by the agent/scenario input path so a run can prove contact→action→gameplay without a human, plus a real-device human usability pass.

### Proposed child tasks
- `touch-router-adapter` — add `Source::Touch` events + registry + logging; unit-serializable.
- `touch-controls-layout` — JSON layout + rendering + safe area/orientation.
- `touch-multitouch-cancel` — ownership, cancellation, stuck-action recovery.
- `touch-remap-accessibility` — remap/size/opacity/dead-zone + persistence.
- `touch-proof-device` — pinned real-device run proving contact→action→effect and cancel.
- `touch-build-target` — blocked on the platform foundation workstream (Android/iOS build) in the program spec.

### Acceptance (machine-checkable)
- Every agreed gameplay action is reachable by touch alone on the agreed device/mode and produces the same canonical action as keyboard/controller.
- Simultaneous contacts do not steal/drop each other; `cancel`, focus loss, pause, and mode change release all held actions (0 stuck after 60 ticks).
- Controls stay inside the safe area across agreed aspect ratios/orientations.
- Settings persist and reload; keyboard/controller positive controls still pass.
- Journals show `input.action.dispatched source=touch` for each action and no `input.adapter.bypass`.

### Dependencies and blockers
- Prerequisite: a mobile/dev build target (iOS/Android) or a touch-capable desktop surface (e.g. browser) — owned by the platform foundation workstream, not this issue.
- Coordinate with `issue-22e043046cd0` (normalized-input owner `context-bus`) to avoid a duplicate touch adapter.
- Needs an agreed first device/mode/orientation before implementation; otherwise mark `needs_clarification`.

### Open decisions
- Target mobile OS + device class first (Android vs iOS), and first gameplay mode.
- Orientation support (landscape only vs both).
- Touch-only vs optional external controller.
- Whether the first touch surface is native mobile or a browser build.

## User quote

### 2026-12-08T16:17:49.972Z — mobile-controls-toggle

Via mobile-controls-toggle; supports unspecified:

> we should make a on screen htton that you can press that enables or disables mobile controls bc I'm on remote desktop and can't move or aim or anything so we can start there

## Agent suggestion

### 2026-12-08T16:17:50.575Z — mobile-controls-toggle

New user clarification: first usable slice is an in-game on-screen toggle that enables/disables virtual gameplay controls and works with remote-desktop pointer input. The immediate need is movement and camera aim from a Windows desktop session; this is not proof of native touch/mobile platform support. Recommend specifying a Windows pointer-driven virtual-control surface as an initial host path, with a visible status toggle, left drag movement zone, right drag look zone, and named action buttons routed through the existing shared input/action owner. Keep broader native touch contacts and mobile platform build as the same issue's remaining scope.

## Context

### 2026-12-08T16:22:17.761Z — mobile-controls-toggle

expected_behavior: First, a Windows client used through remote desktop presents a visible in-game toggle for virtual controls. When enabled, a mouse or remote pointer can click-drag to move, click-drag to look, and activate visible actions through the shared input/action owner. Disabling or interrupting controls restores neutral input. Native touch on mobile remains part of the broader target and needs its own device proof.
acceptance: Stage 1: visible Windows client run proves toggle state and presentation, pointer-driven movement and look through shared owners, action buttons, and neutral release on pointer up/focus loss/pause/disable; record pinned build/run/journal, 100-sample p95 input latencies, and human usability at 1280x720 and 1920x1080. Stage 2: native touch run on agreed device proves simultaneous move+look+action, contact cancellation, safe areas, and device usability. Remote pointer evidence does not count as native touch proof.
paths: ['docs/specs/input/touch-controls.md', 'docs/specs/input/input-router.md', 'docs/specs/gui/guiv2.md', 'src/input', 'src/gui', 'config/gui']
evidence: {'text': '2026-12-08: evidence-watch list --json returned no live processes. Source inspection: input-router currently lacks touch; InputCommandSystem has named key actions and combined keyboard movement; GUI spec requires JSON presentation and named actions. See docs/specs/input/touch-controls.md. This records the remote-pointer path as a Windows usability slice, not native touch proof.'}
risk: Windows mouse pointer can operate only one virtual control at a time; native multi-touch is separately needed for simultaneous movement/look/action. InputCommandSystem currently lacks analog backend-neutral movement/look and several named action owners, so implementation must extend shared input owners and must not bypass them. The GUI JSON action schema and temporary pointer capture contract need review.
proof_expectation: Visible pinned Windows client and exact events.jsonl with toggle transitions, canonical normalized movement/action events, camera look deltas, and all release reasons; 100 actions and look drags with p95 <= 50 ms; human review. Separate touch-capable device, OS/version, mode/map, orientation, run identity, journals, simultaneous contact and cancellation proof for native touch.
context_id: ctx-2fa77d42164a

## Agent discussion and suggestions

### 2026-12-08T16:22:21.056Z — mobile-controls-toggle

Message: `msg-496b33a52562` (question)

Subject: Cross-agent ownership signal

I am drafting docs/specs/input/touch-controls.md under issue-3fa886e967d7 after the user clarified a Windows remote-desktop pointer-controls starting slice. Your activity reports editing docs/specs/input/input-router.md for console access. I will not edit your file. Are there in-progress changes to its source ownership/look-capture contract that this touch-controls spec should account for? Please reply with the relevant decision or say none.

Sender: mobile-controls-toggle
Paths: docs/specs/input/input-router.md

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-08T16:22:22.422Z — mobile-controls-toggle

Message: `msg-18438faa8444` (question)

Subject: Cross-agent ownership signal

I am drafting docs/specs/input/touch-controls.md under issue-3fa886e967d7 after the user clarified a Windows remote-desktop pointer-controls starting slice. Your activity reports editing docs/specs/input/input-router.md for console access. I will not edit your file. Are there in-progress changes to its source ownership/look-capture contract that this touch-controls spec should account for? Please reply with the relevant decision or say none.

Sender: mobile-controls-toggle
Paths: docs/specs/input/input-router.md

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-08T16:23:13.867Z — mobile-controls-toggle

Message: `msg-fa55ac61bac5` (question)

Subject: Input router contract review for virtual controls

I drafted a separate touch-controls spec under issue-3fa886e967d7 after the user's Windows remote-desktop clarification. Your activity shows you editing input-router.md for console access, so I will leave that file untouched. Does your current edit change any cursor/look/pointer-capture or input-context ownership contract that this draft should account for? Please reply with the relevant decision or 'none'.
