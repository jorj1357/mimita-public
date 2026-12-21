# Launcher channel paths

## Task

- Session: launcher-channels
- Status: Specification updated
- Context: `ctx-69e060daa1e4`

## Changes

Defined stable and unstable publication, selection, Windows installation paths,
activation, rollback and verification in
`docs/specs/distribution/distribution.md`. No launcher code changed.

## Decision record

- Problem: The launcher source resolves GitHub's latest release and uses version
  folders. The requested development channel needs its own build identity.
- Options considered
  1. Replace the stable folder on every development build. Rejected because it
     loses a known working installation and mixes channel identities.
  2. Keep immutable version and commit folders with one active pointer. Chosen
     to preserve rollback and distinguish published builds.
- Falsifiable check: Stable never selects a prerelease, and switching to an
  invalid unstable archive leaves the previous installation launchable.
- Specification decision: `docs/specs/distribution/distribution.md`, Stable and
  unstable launcher channels.

## Verification

Reviewed `launcher/main.cpp` release resolution and version folder helpers.
Documentation diff checked. Publishing, installation and channel switching
remain untested at runtime.
