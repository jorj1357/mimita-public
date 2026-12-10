# Resident EXE link verification for issue-79cacd8c85d9

## Task

- Task ID: issue-79cacd8c85d9
- Context: ctx-438a17198296 (acknowledged by build-observability after routing/repair)
- Agent: build-observability
- Focus: build authority / resident-game ownership split verification
- Status: complete for build-observability verification; issue recorded done/proven by owner evidence, with human visible focused-window close check still unclaimed
- Date: 2026-12-09
- Rule: `docs/specs/input/host-window-capability.md` Cursor ownership + 2026-12-09 Decision log; `docs/specs/input/input-router.md` Pointer lock section

## Requested behavior

Verbatim report (ctx-438a17198296): `C:\mimita-v9\src/renderer/renderer.cpp:292:(.text+0xfb): undefined reference to 'InputRouter::setPointerLock(bool)' collect2.exe: error: ld returned 1 exit status`

A cold EXE rebuild must link, and resident shutdown must still release the desktop cursor clip without referencing game-owned code.

## Review

- Severity: high
- Type: spec-code disagreement / build friction
- Specification: resident host owns window/GLFW/cursor state; `config/source-owners.json` assigns `src/renderer/renderer.cpp` to `resident` and `src/input/input-router.cpp` to `game`.
- Code path: `Renderer::shutdown()` formerly called game-owned `InputRouter::setPointerLock(false)` from resident `src/renderer/renderer.cpp:292`.
- Actual behavior before fix: cold EXE link failed with one undefined reference; game-DLL-only builds could still proceed.
- Evidence: `.dev/build-output.log` original failure, source-owner manifest, and later successful EXE attempt below.
- Human decision required: none; issue acceptance already required reconciling the ownership split.

# Decision record

### Change: verify the resident host clip release instead of applying a duplicate fix

- Problem and observed evidence: the resident renderer referenced the game-only pointer-lock setter. While preparing a variant patch, the leased files changed under `npc-server-perf`: renderer shutdown now calls resident `mimita::host::releaseResidentCursorClip()`, the `input-router.h` include is gone, and the specification decision is recorded. My variant patch failed `git apply --check` against that already-edited tree and was not applied.
- Options considered:
  1. Apply my duplicate renderer patch anyway: rejected because the files were leased and the owner had already landed the cleaner host-layer design.
  2. File a third build request: rejected because root and npc-server-perf requests already existed and another peer build was in progress.
  3. Independently verify the landed fix, approve root's request as a non-requester peer, delegate build observation, and acknowledge the context: chosen option.
- Why this option: it preserves single ownership of the leased files, avoids duplicate builds, and still provides independent source, link, and runtime-journal verification.
- Falsifiable check: the cold EXE attempt must compile the changed resident files and finish with `BUILD SUCCESS` and no `InputRouter::setPointerLock` undefined reference; the pinned client journal in proof `task-proof-25b90c0282b1` must show `cursor.mouse_lock_set` with `locked=false`. If either fails, reopen the issue.
- Rollback: no source rollback was performed by build-observability. Reverting the owner's fix would require restoring the resident call and would reintroduce the cold-link failure unless ownership changed.

## Exact implementation changes by this session

- No source or config files were edited by build-observability.
- Coordination only: claimed/reassigned issue ownership to the implementing owner, removed my superseded queued build note and unapplied patch drafts, approved `build-request-b2c7d5bca140` as a non-requester peer, sent issue-linked coordination messages, delegated terminal build observation, and acknowledged `ctx-438a17198296`.
- Source implementation verified in tree: `src/renderer/renderer.cpp`, `src/host/host-window-registry.h`, `src/host/host-window-registry.cpp`, and the decision log in `docs/specs/input/host-window-capability.md`.

## Validation

- Independent sweep: zero `InputRouter::` references in all 42 resident-owner sources from `build/source-manifest.json`; zero `MouseLock::` and `GamepadInput::` references in those resident sources.
- Source check: `renderer.cpp` now calls `mimita::host::releaseResidentCursorClip()` and no longer includes `input/input-router.h`; the resident implementation calls Win32 `ClipCursor(nullptr)`.
- Brain-check resource gaps reviewed: `build-resource-sampling:game-dll-20261209T061504827927Z-957c24`, `...T061038777201Z-bd385b`, and `...T060900984167Z-3c161b` are all state `completed`; no duplicate gap report was appended.
- Build approval: `build-request-b2c7d5bca140` approved by build-observability as peer before it was later superseded as stale in coordination. The covering EXE evidence came from the mode3 cold batch recorded in build identity, not from a second concurrent build started by this session.

## Build evidence

- EXE attempt `exe-build-20261209T012857-64687a91`: `.dev/build-output.log` shows `src\host\host-window-registry.cpp` and `src\renderer\renderer.cpp` compiled, `[LINK] mimita.exe`, and `BUILD SUCCESS`; no undefined-reference/InputRouter link error was found in the successful log.
- Published artifact identity: build `2026-12-09T06:29:17.078611Z:a16aa63f863fd9b6c696e159ee6f1ce5a4079edb5567cff9d51de51b90f61478`, `.dev/builds/2026-12-09T06-29-17.078611Z/build-identity.json`.
- EXE resource summary `.dev/build-timings/exe-build-20261209T012857-64687a91.resource.json`: duration 20.057s, status `captured`, errors `[]`. No EXE postmortem JSON was present, so an EXE postmortem top-cause time is unknown rather than zero.
- Separate peer game-DLL attempt `game-dll-20261209T061504827927Z-957c24` failed before link on an unrelated ambiguous overload in `src/network/server-packets.cpp:3244`; its postmortem total was 831.764s with compile 810.891s. Game generation remained 1128. This failure does not invalidate the resident EXE link result.

## Runtime evidence

- Owner proof `task-proof-25b90c0282b1` is recorded proven/runtime_proven for run `20261209_063010`, journal `logs/2026-12-09/20261209_063010/client-01/events.jsonl`.
- Direct journal check found `cursor.mouse_lock_set` with `locked=false`, `mode_applied=true` and `game.generation.first_tick`.
- Scope limit: the resident `ClipCursor(nullptr)` call emits no journal event, and the headless pinned run did not engage the same focused-window clip path. Therefore shutdown release is source-verified and link/runtime-unlocked evidence is proven, but a visible focused-window close with pointer lock engaged remains a human check and is not claimed here.

## Still unverified

- Human level-2 check: visible focused window, engage pointer lock, close window, confirm cursor is free.
- Owner cleanup: npc-server-perf's duplicate proposed request `build-request-531ed3ecb0ef` was still listed proposed at final check; build release only supports approved/queued/building requests, so this session did not alter another agent's proposed request.
