# Video editor performance contract alignment

Updated `docs/specs/creator-tools/video-editor.md` so video editing and export
use the same named-workload performance gates as the integrated Creator Studio:
every client frame at most 4.167 ms, at least 99.99% of authoritative server
ticks at most 16.667 ms, and zero hard snapshot timeouts or server stalls above
100 ms. The contract records full frame/tick distributions, fails acceptance
when a gate fails, and keeps the explicit limitation that this is not a
guarantee for every low-end device. The DAW spec uses the same numeric gate.

This aligns the video editor draft with the user's Creator Studio requirement
recorded in context `ctx-5762bdd1075c` and issue `issue-5534074d9309`. The source
change described below is not yet built or runtime-proven; no configuration
changed. Runtime performance remains unproven; the edit removes conflicting
per-tick wording from the media specs.

Also added `layout_path`, `panel_element_present`, `panel_color_source`, and
`panel_rgba` to the existing once-per-open `code_editor.scratchpad.rendered`
event. It separates layout resolution from the later UI batch flush and visible
pixels. Build note `3098ad5cc2a8` was consumed by approved request
`build-request-255c7caae0c3`. Generation 1034 published successfully as build
`game-dll-20261204T195921602948Z-db67c0` (DLL SHA-256
`b129cc56e4cb540abdf8c6536ae4d0901a2c1ccfb437b306f2c801e386e3af72`). The
embedded postmortem reports 24.656 s total, 14.281 s compile, 4.391 s link,
zero queue wait, and two compiled translation units; `luau-code-editor.cpp`
was the slowest at 13.453 s. CPU averaged 40.7% and peaked at 66%; minimum
available RAM was 5370.7 MB. No errors occurred. It recommends continued
watching with no dominant phase. The event is built, but a fresh runtime
capture and visible-pixel proof are still pending.

## Scratchpad visibility and shared renderer diagnostic

Pinned generation 1034 run `20261204_200703` opened the scratchpad in client
PID 26956 and emitted the updated event with the configured layout path,
presence, RGBA value, and nonzero bounds. A same-process captured window was
still entirely black. The event therefore proves config resolution and helper
submission only; visible rendering remains unproven. Persisted frame/tick
measurements for this five-NPC TDM run report 14,141/96,459 frames above
4.167 ms (14.66%), 1,058/20,400 ticks above 16.667 ms (5.19%), six ticks above
100 ms, and a 3,086.032 ms maximum tick. This run fails the Creator Studio
performance target. Reports are in
`logs/2026-12-04/20261204_200703/creator-studio-frame-measurement.md` and
`creator-studio-server-tick-measurement.md`.

Updated `docs/specs/gui/guiv2.md` and `docs/specs/creator-tools/code-editor.md`
with the bounded shared `ui.render.batch_flush` event contract, including
failure events and the explicit limitation that GPU draw submission does not
prove presentation. Registered the names in
`docs/architecture/naming/canonical-names.md`. Added a frame-sampled, at-most-
once-per-second aggregate at `uiFlushBatch` in `src/gui/ui-system-render.cpp`;
it counts flushes/draws/vertices and reports program, VAO, VBO, and framebuffer
dimensions. Missing program/VAO/VBO handles are retained as a bounded failure
event. Build note `76a2c1e8e022` is queued for this source change. It has not
been compiled or runtime-proven yet. The next proof must use the same live
client and capture whether pixels become visible; if draw submission is
confirmed while the window remains black, inspect the active target/present
path.

## Generation 1035 runtime proof

Approved request `build-request-05c0e2c1c421` published generation 1035
(`game-dll-20261204T202308930257Z-2580f4`, DLL SHA-256
`2e1928ff108f9a78183c1d7599950832951ff367bab88349b81cb48e297d5c1c`). The
embedded postmortem was read. It reports 48.593 seconds against a 40-second
note, 26.063 seconds compile, 7.469 seconds link, zero queue wait, and
`src/gui/ui-system-render.cpp` at 24.436 seconds. Its largest cause is resource
pressure: 99.2% host CPU peak and 394.5 MB minimum available RAM. Sampling and
process evidence were appended to issue `issue-136d4553ff92`; only the owned
generation 1034 test pair was stopped before the next runtime capture.

Pinned run `20261204_202839` used generation 1035 and confirmed the scratchpad
opened/rendered events. `ui.render.batch_flush` reported nonzero program/VAO/VBO
handles, 1,200-1,800 submitted UI batches per second, and zero missing-resource
failures. The same-PID CUA screenshot remained black. Reversible `postfx_direct
1` and `world_solid_red 1` checks also remained black, and both were reset to
zero; PostFX telemetry showed valid FBO/shader/viewport state during bypass.
This narrows the next measurement to UI program link status and the required
screen uniform, then to frame swap if those are valid. The current event did not
report those statuses.

Updated the GUI and code-editor specs to require the UI program link status and
screen/CA uniform locations. Follow-on source edit adds the one-second status
query and `program_unlinked` / `screen_uniform_missing` failure reasons. Build
note `7041df5d579f` is queued; the edit is not yet built or runtime-proven.

This run missed the integrated performance target. The persisted report has
1,410 frame slices, p95 frame-p95 6.362 ms, and maximum frame 5,068.912 ms; the
server report has 292 windows, p95 total maximum 49.741 ms, maximum
3,058.597 ms, and four stall events. Reports are under
`logs/2026-12-04/20261204_202839/`. Both owned test processes were stopped after
the reports were saved. The editor is still not visually accepted and the
video/audio/sandwich-place requirements remain incomplete.

## Generation 1037 renderer follow-up

Approved request `build-request-6cb942dd7d66` published generation 1037
(`game-dll-20261204T204124958440Z-ed08a9`, DLL SHA-256
`eed18bcf0975ab4dd162d910203608544f277124d0468474602278604d0c759d`). The
postmortem reports 14.25 seconds total, 5.484 seconds compile, 1.938 seconds
link, 2.062 seconds source scan, and 0.008 seconds mean queue wait. It sampled
15 resource points (40.8% mean host CPU, 54.6% peak, 6.18 GiB minimum
available RAM); memory-aware scheduling reduced worker jobs from 10 to 1.
There was no dominant phase.

Pinned run `20261204_204401` used generation 1037. The scratchpad opened and
rendered events were present. `ui.render.batch_flush` reported linked program
status 1, screen uniform location 4, CA uniform location 0, live VAO/VBO,
zero failed calls, and 5.5-6.6 million vertices per roughly one-second
interval. This proves successful submission through the GUI batch path, but
the run's matching game window was not present in the desktop window inventory,
so visible-pixel acceptance remains unproven. Frame timing also missed the
240-FPS target: 731 frame slices had p95 frame-p95 5.354 ms and max 2,609.330
ms; 150 server windows had p95 total-max 46.409 ms and max 3,016.678 ms, with
three stall events. Persisted reports are in
`logs/2026-12-04/20261204_204401/`. The isolated client/server pair was stopped
through the root dev-loop after measurement.
