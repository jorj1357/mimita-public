# Mobile controls + cross-platform goal — re-wake enrichment

Date: 2026-12-04

## Task

- Session: session-d9d75c1e527c / work-b2a2df64e719
- Wake: wake-2ce09b47ee94
- Owner: jorj1357
- Context: `ctx-29bcf8b799cf` (goal) and `ctx-6990586f4d49` (mobile child)
- Focus: issue intake / planning enrichment for cross-platform interoperability and mobile touch controls
- Status: completed (planning only; no source, build, or runtime change)

## Requested behavior

User context `ctx-29bcf8b799cf`: add a mobile controls issue with as much detail as
possible and make a long-running goal so a cold agent can be handed solely
`do (issue ID)` and complete it, covering Windows/Linux/macOS/iOS/Android/browser/
console/PS4/PS5/Xbox, editor and studio on all platforms, Smart TV, VR, and other
input methods communicating with each other.

## Pre-existing state (not created by this session)

The canonical records already existed from an earlier activation:
`issue-3fa886e967d7` (touchscreen controls), `issue-7630cc571a8f` (cross-platform
goal), `issue-22e043046cd0` (canonical any-device normalized input), and
`issue-5534074d9309` (long-horizon VR/cross-platform program). Duplicate goal
`issue-03b5f73d4933` was already closed `done`. Concurrent agents had also
enriched the mobile issue with input/host/GUI recon. This session did not create
or modify those source files, configs, or the other changelog files.

## Exact changes made

- Appended an evidence-backed program plan to `issue-7630cc571a8f` via
  `agent-coord issue suggest`: dedup guardrails, architecture anchors with
  `file:line`, a platform/device/input matrix contract, the cold-agent
  "definition of ready" for `do (issue ID)`, a dependency-ordered backlog, an
  honest initial status table, and the immediate next step.
- Appended an implementation plan to `issue-3fa886e967d7` via `issue suggest`,
  then a correction that aligns it with the concurrent recon: the action layer is
  key-integer based and several controls read raw GLFW keys, so the normalized
  action/token layer (`issue-22e043046cd0`) is a hard prerequisite before touch
  can drive them.
- Acknowledged `ctx-29bcf8b799cf` and `ctx-6990586f4d49`.
- Updated coordination activity.

## Evidence (source recon, no runtime proof)

- `docs/specs/input/input-router.md:5-18,105` — single hot input owner; Touch/VR
  adapters reserved; backend-neutral `touch:`/`vr:` tokens reserved but
  unconsumed.
- `src/input/input-router.h:15` — current `Source` enum has no `Touch`.
- `src/input/input-commands.h:113-116` — actions currently map to integer keys.
- `src/input/input-poll.cpp:361-556` — interact/revive/ragdoll/grab/mouse/
  shield/hotbar still read raw GLFW keys.
- `docs/specs/code-wrapper/code-wrapper.md:66-95`, `docs/specs/gui/guiv2.md:497-498,777-793,1130`,
  `docs/specs/networking/networking.md` — cross-device creation, responsive/touch
  GUI, and shared network contract are goals, not current support.
- No platform/device/browser/console/TV/VR build, run, or journal was inspected;
  all such rows remain `unknown`/`blocked`, not supported.

## Validation

- `agent-coord issue suggest` for both issues returned exit 0.
- Both issues already pass `issue readiness` (10/10).
- No build, no test run, no runtime proof claimed.

## Next actions

A long-running agent should claim `issue-7630cc571a8f`, publish
`docs/specs/platform/<date>-cross-platform-matrix.md`, and open one
dependency-ordered, cold-ready child issue per gap. Touch work starts with the
normalized action/token layer in `issue-22e043046cd0`, then
`issue-3fa886e967d7`, and requires a pinned real-device run journal before any
behavior is claimed complete.
