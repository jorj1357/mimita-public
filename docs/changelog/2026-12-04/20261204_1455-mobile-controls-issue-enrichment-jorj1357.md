# Enrich mobile/touch controls issue (issue-3fa886e967d7)

Date: 2026-12-04

## Task

- Session: wake-48a770f1e366 (agent jorj1357)
- Owner: jorj1357
- Focus: issue intake / planning enrichment for mobile touchscreen controls
- Status: completed (planning-only; no source, build, or runtime change)

## Requested behavior

User context `ctx-6990586f4d49`: "can you add mobile controls issue and put as much info in it as u can for". The related high context `ctx-29bcf8b799cf` frames this as a child of the cross-platform goal.

## What was done

- The mobile controls issue already existed as `issue-3fa886e967d7` (auto-intake). To avoid a duplicate, it was enriched in place instead of creating another issue.
- Updated issue fields: reproduction, expected behavior, acceptance, paths, evidence, risk, and proof expectation with concrete repo reconnaissance.
- Appended a detailed implementation plan as an issue suggestion: spec-first plan, host ABI touch event, InputRouter `Source::Touch`, on-screen control layer, bindings/layout, lifecycle safety, mobile build, and proof events.
- Acknowledged context `ctx-6990586f4d49`.
- Cross-linked conceptually to `issue-7630cc571a8f` (cross-platform goal) and `issue-22e043046cd0` (any-device normalized input, task `input-touch-mobile`).

## Evidence captured (source/spec recon, 2026-12-04)

- `src/input/input-router.h:15` Source enum = Unknown/Host/Win32/Agent/Scenario; no Touch. Ingestion API has key/mouse/cursor/text/focus/lookDelta only.
- `src/host/abi/game-host-abi.h:203` GameInputKind lacks Touch; `GameInputEventV1` has no contact id/phase/pressure.
- `src/game/game-input-module.cpp:143-183` dispatches only Key/Char/Scroll/MouseButton/Cursor/Drop.
- `docs/specs/input/input-router.md:18` lists Touch only as a future adapter; line 105 reserves `touch:` tokens with no consumer.
- `src/input/gamepad-input.h` is the closest precedent (adapter -> shared actions).
- `build_toolchain.py` + `build.py` target Windows MinGW + bundled GLFW `.WIN64`; no Android/iOS/Emscripten target.
- `config/input/binds.json` is keyboard-only.
- `docs/specs/gui/guiv2.md:497,777,793,1130` already require mobile/touch/narrow layouts long-term.

Limitation: no touch device, mobile build, run, or journal was inspected. This is source/spec recon, not runtime proof.

## Validation

- `python devscripts/agent-coord.py issue context issue-3fa886e967d7 ...` -> rc 0.
- `python devscripts/agent-coord.py issue suggest issue-3fa886e967d7 ...` -> rc 0.
- `issue show` readiness: ready, score 10, no missing fields.
- `context ack ctx-6990586f4d49` -> acknowledged 1.
- No build requested; no compiler invoked.

## Pre-existing changes

This session only authored/updated the issue doc for `issue-3fa886e967d7` and coordination state (`brain.db`). Many unrelated source/config/doc modifications were already present in the shared checkout and were not touched.

## Next exact step

Cross-platform goal owner selects the first testable touch target (device/OS) and first gameplay mode; then write `docs/specs/input/touch-controls.md` before any implementation.

## Reverse

- Issue enrichment is append-only; no source or build artifact to reverse.
- Coordination context acknowledgment can be left as-is.
