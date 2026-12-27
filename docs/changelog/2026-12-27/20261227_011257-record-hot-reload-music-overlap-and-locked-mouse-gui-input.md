# Record hot reload music overlap and locked mouse GUI input

- Session work-da59b0d8c7a8
- Date 2026-12-27 UTC
- Scope Issue intake only

## Decision record

The user reported overlapping music after hot reload and GUI activation while the mouse is locked. The live client was found, but a bounded journal tail did not establish either scenario.

- Considered one combined bug. Rejected because audio lifecycle and GUI input have separate owners and acceptance checks.
- Considered recording the GUI migration as a new feature. Rejected because issue-abf78ac324d9 already tracks Luau GUI authoring.
- Chose two linked bug reports and a reference to the existing migration issue. This preserves the user report and allows separate investigation.
- Check Both issues retain the report and describe live acceptance. No behavior change is claimed.

## Records

- issue-d5fb78e11d06 tracks music across hot reload.
- issue-88fdff43c0f5 tracks locked mouse GUI activation.
- issue-abf78ac324d9 received a related migration note.
- User context ctx-9d970bb9049d.

## Evidence

Read-only discovery found client PID 19264, run 20261227_002702. Its journal tail included ui.mouse_edge_rearmed and audio.spatial.applied events. Neither proves the reported failure. The launch used --unlock-cursor. No process was controlled and no build was requested.
