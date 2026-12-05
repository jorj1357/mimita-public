# Creator Studio live-generation state contract — 2026-12-04

## Goal and branch

Continued the user-authorized in-app Creator Studio goal on
`codex/creative-studio`. The active objective still includes same-PID live
correction and preserving the user's editing/world session across game-DLL
generation changes.

## Source evidence

- `GameModuleV1` declares optional `export_state` and `import_state` callbacks
  in `src/host/abi/game-host-abi.h`.
- Search: `rg -n 'export_state|import_state|stateSchema|state_schema|StateMigration'
  src/host src/hot-reload src/main-systems.cpp` returned 14 scoped matches. They
  cover declarations and module/self-test state migration; none dispatch the
  game-generation callbacks.
- Positive control: `HostRuntime::activateReady` in
  `src/host/host-runtime.cpp` loads the candidate, calls the old generation's
  `quiesce` without checking its result, calls `shutdown`, then commits the
  candidate. It performs no state export/import.
- The general hot-reload contract already requires a rejected state migration
  to preserve the old generation and state. The creator-specific Luau runtime
  therefore cannot assume that same-process VM state transfer currently works.

## Changes and task ordering

- Expanded `docs/specs/mods/luau-scripting.md` with the VM lifetime rule: no
  Lua heap object crosses generations; persistent script data uses a bounded,
  schema-tagged transfer; candidate restore must precede old-generation
  shutdown; failed transfer keeps the old process generation active.
- Added good/bad state-transfer events and a falsifiable same-PID acceptance
  scenario.
- Created coordination task `creator-studio-live-state-handoff` under
  `issue-5534074d9309`, dependent on `creator-studio-luau-p0`.
- Appended the host source finding and task dependency to the umbrella issue.

## Limits

No resident host code, C++ input, or dependency source was changed. No build,
test, or runtime handoff was performed. The existing host does not yet dispatch
the state callbacks, so the new contract is DRAFT and same-process state
preservation remains unproven.
