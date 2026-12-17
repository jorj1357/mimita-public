# issue-e64a38cd6ccf: P0 human regression: runtime profiles isolate executable settings

## Human report (verbatim, immutable)

> Changing fullscreen or audio settings in one executable affects other running executables.


## Agent suggestion

### 2026-12-17T23:01:17.277Z — human-usability-wave

Implemented MimitaPaths stable profile identity (MIMITA_PROFILE or executable-path hash), profile-scoped atomic files, legacy read migration for UI scale/video/player/music settings. Gen1371 runs created %LOCALAPPDATA%/Mimita/profiles/exe-9f73faf05cf7/* and kept tracked config at 1.0. Two-simultaneous-executable isolation proof still pending.
