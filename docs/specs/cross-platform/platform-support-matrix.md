# Platform support matrix and evidence inventory

Status: living inventory, seeded 2026-12-04. Owner: unassigned (child of goal
issue `issue-7630cc571a8f`, evidence task `issue-c3c323994467`).

This file is the single evidence ledger for the cross-platform, cross-input, and
creation-studio program defined in
`docs/specs/cross-platform/cross-platform-support-program.md`. It records what is
actually observed in this checkout. It is **not** a claim that any target works.

## How to read and update this file

- A row is `observed_working` / `observed_broken` **only** with a pinned
  `build_artifact` hash, game generation, run id, and journal path. Anything less
  is `inferred`, `unknown`, or `blocked_external`.
- An emulator or simulator proves logic, not device acceptance. A successful
  build proves compile/link only. A design document proves intent only.
- A missing sample is `unknown`, never `0` and never `supported`.
- A target that needs vendor SDK/hardware/certification that we do not have is
  `blocked_external` and names the exact missing access.
- Update the row, `last_checked`, and `evidence` together. Record the change in
  the owning issue; do not silently promote a row.

Status vocabulary: `observed_working`, `observed_broken`, `inferred`, `unknown`,
`blocked_external`.

## Current program baseline (observed in this checkout, 2026-12-04)

- Build: **Windows x64 only**. MinGW-w64 `g++.exe`
  (`build_toolchain.py:35-52`), Windows runtime DLLs (`build.py:79`), `windres`
  (`build.py:1345-1375`), `-march=x86-64-v2` (`build.py:255`). No CMake/NDK/
  Emscripten/Xcode/console targets.
- Window/event loop: resident host GLFW callbacks
  (`src/host/host-runtime.cpp:2032-2036`), fallback client
  (`src/main-init.cpp:203-237`), `glfwCreateWindow`/`glfwSwapBuffers`
  (`src/renderer/renderer.cpp:68,279`).
- Render: OpenGL 3.3 core via GLFW + GLAD (`src/renderer/renderer.cpp:53-75`).
  No Vulkan/D3D/Metal/GLES runtime path.
- Input: single hot owner `InputRouter`, sources `Host`, `Win32`, `Agent`,
  `Scenario` only (`src/input/input-router.h:15`). Gamepad is a separate poller
  (`src/input/gamepad-input.cpp`). No touch/VR/TV-remote adapters; no
  `glfwSetTouch*` in `src`. Token prefixes `pad:`/`touch:`/`vr:` are reserved
  (`docs/specs/input/input-router.md:105`) but unconsumed.
- Networking: UDP + ICE, server-authoritative
  (`src/network/udp-transport.h`, `src/network/ice-transport.h`). Protocol owner
  `PROTOCOL_VERSION = 53` (`src/network/schema/packet-header.h:28`). Transport is
  WinSock-based (`src/network/net_common.h:20-24`).
- Editors: map editor `src/mapeditor/*`, world projects
  `src/worldproject/*`. Code/script editor is aspirational
  (`docs/specs/creator-tools/meta.md:18`,
  `docs/specs/code-wrapper/code-wrapper.md:67-77`); no Lua/Luau runtime
  (`docs/specs/mods/luau-scripting.md:3-4`).

## Matrix

Columns: target_id · family · arch · build_artifact · toolchain · render ·
input_methods · network_protocol · editor_workspaces · status · evidence ·
blockers / first missing fact · owner_issue · last_checked.

| target_id | family | arch | build_artifact | toolchain | render | input_methods | network_protocol | editor_workspaces | status | evidence | blockers / next check | owner | last_checked |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `windows-x64` | desktop | x86-64 | `mimita.exe` (dev-loop published artifact; hash not pinned in this row) | MinGW-w64 g++ | OpenGL 3.3 (GLFW) | keyboard, mouse, gamepad (vehicle-focused) | 53 (UDP/ICE) | map editor, world projects, replay editor | `inferred` | Source/build config verified; dev-loop isolated runs observed in coordination status (e.g. run `20261204_045715`, generation 1024); no matrix-pinned baseline run yet | Capture one pinned baseline run (exe hash + generation + journal) for gameplay and map editor | `issue-c3c323994467` | 2026-12-04 |
| `linux-x64` | desktop | x86-64 | none | none configured | (would be OpenGL 3.3/GLFW) | keyboard, mouse, gamepad | same source protocol | would need port | `unknown` | No Linux build target, CI, or run found | Cheapest T1 spike: try a native Linux build of the same sources + GLFW; record first compile/link failure | TBD (create spike issue) | 2026-12-04 |
| `macos-arm64` | desktop | arm64 | none | none configured (needs Xcode/clang) | (would be OpenGL 3.3/GLFW or Metal) | keyboard, mouse, gamepad | same source protocol | would need port | `unknown` | No macOS target; only `__APPLE__` path helpers (`src/utils/path_utils.cpp`) | Verify Xcode/clang + GLFW availability; spike a macOS build | TBD | 2026-12-04 |
| `ios-arm64` | mobile | arm64 | none | none (needs Xcode) | (GLES/Metal) | touch (absent), gamepad | same source protocol | would need port + touch UI | `unknown` | No iOS target; `config/input/gamecontrollerdb.txt` has iOS controller data (data only) | Requires Xcode + physical device; touch path blocked on mobile build | TBD | 2026-12-04 |
| `android-arm64` | mobile | arm64 | none | none (needs NDK) | (GLES) | touch (absent), gamepad | same source protocol | would need port + touch UI | `unknown` | No Android target; `gamecontrollerdb.txt` has Android controller data (data only); no touch code | NDK + physical device; recommended first touch target after a build exists | `issue-3fa886e967d7` (touch) | 2026-12-04 |
| `browser-chromium` | browser | WASM | none | none (needs Emscripten) | (WebGL2) | pointer, keyboard, gamepad, touch | same source protocol (needs WS/UDP bridge) | would need port | `unknown` | No Emscripten/WASM build or HTML shell found | Feasibility spike: minimal Emscripten boot of render+input | TBD | 2026-12-04 |
| `browser-firefox` | browser | WASM | none | none | (WebGL2) | pointer, keyboard, gamepad, touch | same | would need port | `unknown` | Same as browser-chromium | Test after a WASM build exists | TBD | 2026-12-04 |
| `browser-safari` | browser | WASM | none | none | (WebGL2) | pointer, keyboard, gamepad, touch | same | would need port | `unknown` | Same as browser-chromium | Test after a WASM build exists | TBD | 2026-12-04 |
| `ps4` | console | x86-64 | none | none (vendor PS4 SDK) | proprietary | DualShock | sealed console net | would need port | `blocked_external` | No devkit, SDK, or certification access | Licensed PS4 devkit + SDK + cert path required | TBD | 2026-12-04 |
| `ps5` | console | x86-64 | none | none (vendor PS5 SDK) | proprietary | DualSense | sealed console net | would need port | `blocked_external` | No devkit, SDK, or certification access | Licensed PS5 devkit + SDK + cert path required | TBD | 2026-12-04 |
| `xbox-series` | console | x86-64 | none | none (GDK/XDK) | proprietary | Xbox controller | sealed console net | would need port | `blocked_external` | No GDK/XDK, devkit, or certification access | Licensed Xbox devkit + GDK + cert path required | TBD | 2026-12-04 |
| `smart-tv` | tv | arm/x86 | none | none (Tizen/webOS) | (GLES/WebGL) | remote (absent) | same | would need port | `unknown` | No TV target or remote adapter; accessibility doc lists TV as long-term (`docs/architecture/accessibility/accessibility.md:13-19,149`) | Choose Tizen or webOS; spike D-pad/remote navigation | `issue-22e043046cd0` (remote) | 2026-12-04 |
| `vr-openxr` | vr | x86 (Windows PC VR) | resident EXE + game generation (first slice in progress) | MinGW-w64 + vendored OpenXR loader 1.1.65 (`external/openxr`) | OpenGL 3.3 via `XR_KHR_opengl_enable` (runtime unproven) | VR held/hand adapter absent; one shared binding owner planned (`docs/specs/vr/pc-vr-openxr.md`) | same (56) | shared desktop owners via VR UI surface; detailed rows `docs/specs/vr/pc-vr-capability-matrix.md` | `unknown` | Corrected spec/matrix 2026-12-26: Meta Oculus OpenXR runtime registered and loader vendored; no physical headset/rendering/Runtime proof; 49 CAP rows + 5 INC rows unproven | Physical Quest Link headset + paired desktop/VR evidence for every CAP row | `issue-8109043933b1` | 2026-12-26 |
| `other-input` | input | n/a | n/a | n/a | n/a | gamepad partial; touch/TV/VR absent | n/a | partial (mouse-only editors) | `unknown` | `src/input/gamepad-input.cpp` exists but is vehicle-focused; bindings are integer GLFW keys (`src/input/input-commands.h:113-116`) | Finish backend-neutral action/token layer before adding sources | `issue-22e043046cd0` | 2026-12-04 |

## Cross-play compatibility

No cross-platform pair is proven. The shared contract that a future pair must
satisfy:

- identical packet structs and `PROTOCOL_VERSION` (`src/network/schema/packet-header.h:28`);
- server-authoritative simulation only, no per-platform gameplay fork
  (`docs/specs/networking/networking.md:262-302`);
- both endpoints' run ids, generation, protocol version, session/map identity,
  and a shared gameplay event in both `events.jsonl` files.

The current matrix has no non-Windows client, so every cross-play pair is
`unknown` until a second platform build and endpoint exist.

## Code editor and studio coverage by target

| Workspace | Windows | Linux | macOS | Mobile | Browser | Console | TV | VR |
|---|---|---|---|---|---|---|---|---|
| Map editor (`src/mapeditor`) | present (mouse/keyboard) | unknown | unknown | unknown | unknown | blocked | unknown | unknown |
| World projects (`src/worldproject`) | present | unknown | unknown | unknown | unknown | blocked | unknown | unknown |
| Replay editor (`src/replay`) | present | unknown | unknown | unknown | unknown | blocked | unknown | unknown |
| Code/script editor | not implemented | not implemented | not implemented | not implemented | not implemented | not implemented | not implemented | not implemented |
| Script runtime (Luau) | design only | design only | design only | design only | design only | design only | design only | design only |

Editor rows are `present` only as desktop mouse/keyboard implementations on
Windows; none is proven touch-, controller-, or remote-navigable. The code editor
and scripting runtime do not exist on any target yet.

## Cheapest next evidence

1. Pin a Windows baseline run for gameplay and map editor (closes the first
   `inferred` row). Owner: `issue-c3c323994467`.
2. Linux x64 portable build spike (first T1 target by lowest toolchain risk).
3. Browser/WASM boot spike (largest reach if feasible).
4. Android boot + touch spike (unlocks `issue-3fa886e967d7`).
5. OpenXR/TV input adapters under `issue-22e043046cd0`.
6. Console rows stay `blocked_external` until licensed SDK/devkit/cert access.

## Related documents

- `docs/specs/cross-platform/cross-platform-support-program.md`
- `docs/architecture/accessibility/accessibility.md`
- `docs/specs/input/input-router.md`
- `docs/specs/networking/networking.md`
- `docs/specs/code-wrapper/code-wrapper.md`
- `docs/specs/creator-tools/meta.md`
- `docs/specs/gui/guiv2.md`
- `docs/specs/dev-loop/agent-issue-contract.md`
