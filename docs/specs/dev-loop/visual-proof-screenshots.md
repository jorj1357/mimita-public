// 2026-11-20
/* purpose
* let an agent request a screenshot at an exact client tick as visual proof
* pair the image with build, run, generation, camera, actor, and event identity
* prevent a screenshot from being presented as server or gameplay proof alone
* this file DOES NOT change fixed-tick simulation or rendering authority
* this file DOES NOT require screenshot capture in every test
*/

# Visual proof screenshots at a tick

## Command surface

Supported forms:

```text
screenshot_at_tick <tick> [name]
screenshot_at_tick now [name]
```

The command may be delivered through the existing agent command queue or a
scenario step. It captures the client framebuffer after the render/UI pass at
the requested client simulation tick.

The output is written under:

```text
logs/<date>/<run-id>/client-01/screenshots/<tick>-<name>.png
logs/<date>/<run-id>/client-01/screenshots/<tick>-<name>.json
```

The sidecar JSON contains:

- run ID, instance ID, PID, build ID, game generation/code hash;
- requested tick, captured client tick, nearest server tick;
- executable and DLL identity;
- camera position/yaw/pitch/FOV;
- local actor position, velocity, grounded state, health, and equipped weapon;
- visible actor/effect counts;
- UI-visible flag;
- screenshot SHA-256 and dimensions;
- `result: captured | missed | failed`;
- the exact journal path and the next expected event.

## Timing and correctness

- Wait for the exact tick or the nearest safe render boundary after it.
- Never fabricate a tick; if the tick is missed, write `result=missed` with the
  actual nearest tick and do not label it as an exact capture.
- Capture after the UI pass when the intent is to prove what the human sees.
- Headless/offscreen capture must use the same simulation and render path and
  record that it is headless.
- GPU readback may stall; record capture duration and do not use a screenshot
  run as the 240 FPS frame-consistency benchmark.
- Paths must be inside the run directory; no arbitrary filesystem path.

## Framebuffer capture, not desktop capture

The proof image must be read from the client's rendered framebuffer after the
UI pass. It must not be a copy of the desktop rectangle at the window position.

- Capture must work when the game window is hidden, minimized, covered by
  another window, unfocused, or running under a headless/offscreen surface.
  Focus and visibility are not prerequisites for proof capture.
- The sidecar names the capture backend (`framebuffer`, not `desktop`),
  `headless`, and the observed window visibility/focus/occlusion state when
  known.
- If the framebuffer is unavailable, write `result=failed` or
  `result=missed` with the reason. Never write an unrelated desktop image and
  report success.
- `agent.screenshot <path.png|bmp>` is framebuffer-backed as of 2026-12-22:
  it validates a relative path under `logs/`, queues the same
  `capturePendingScreenshotAtRender` readback, writes PNG or BMP plus the
  sidecar, and emits `agent.screenshot.queued` followed by
  `agent.screenshot.captured|missed|failed` with `backend=framebuffer`. The old
  GDI desktop BitBlt path was removed; it captured whatever desktop window was
  on top (for example a REAPER window) instead of the game.
- A capture is rejected as visual proof when it contains another application,
  a desktop composite, or content that cannot be tied to the exact run, build,
  process, and tick.

## Evidence rules

A screenshot proves only what is visibly present in the image at the recorded
tick and identity. It does not prove server authority, accepted damage, network
delivery, or a gameplay rule. Pair it with the relevant `events.jsonl` event and
sidecar. The proof record links image, sidecar, journal, build, generation, and
run.

## Implementation outline

- Add the terminal/agent command and scenario step.
- Reuse the existing render framebuffer readback path; do not create a second
  renderer and do not use a desktop/window BitBlt fallback.
- Add bounded capture queue and a single in-flight screenshot.
- Write UTF-8 JSON sidecar and PNG atomically; preserve the last image on
  failure.
- Add `screenshot_at_tick` to the proof ledger as visual evidence.
- Test exact tick, missed tick, invalid path, headless, hidden/covered window,
  and UI-visible modes. A hidden-window capture must match the visible capture
  of the same scene apart from normal frame variation.

## Acceptance

- An agent can request a screenshot at tick N and gets an identity-matched
  image or a truthful `missed` result.
- The sidecar and journal prove the tick/build/run identity and the capture
  backend.
- A hidden, covered, minimized, unfocused, or headless client captures the
  same MiMITA framebuffer content without requiring the window to be visible.
- A desktop/window capture or unrelated application image is rejected as
  visual evidence, not accepted with a warning.
- A screenshot is never accepted as the sole proof of server or gameplay
  behavior.

## Implementation status (2026-12-10)

`screenshot_at_tick <tick|now> [name]` is implemented in
`src/engine/engine-tick.cpp` and registered from `src/main-systems.cpp`. It reads
the presented client framebuffer with `r::readPixels` after the UI pass and
before swap, writes a PNG plus the identity sidecar under
`logs/<date>/<run>/<instance>/screenshots/`, and emits
`agent.screenshot.captured|missed|failed`. The `now` form captures the next
rendered frame; a requested tick that is already more than two ticks past is
written with `result=missed` at the nearest safe tick and is never labeled an
exact capture. `rocket_screenshot_visual_v1` proves the captured and missed
paths, and the sidecar records the actual camera pitch/fov/position and the
seated player pose so the capture can be tied to R-RL-CAMERA-LIVE-TUNING-01.

