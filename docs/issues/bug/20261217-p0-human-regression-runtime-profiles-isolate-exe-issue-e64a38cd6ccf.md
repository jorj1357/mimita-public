# issue-e64a38cd6ccf: P0 human regression: runtime profiles isolate executable settings

## Human report (verbatim, immutable)

> Changing fullscreen or audio settings in one executable affects other running executables.


## Agent suggestion

### 2026-12-17T23:01:17.277Z — human-usability-wave

Implemented MimitaPaths stable profile identity (MIMITA_PROFILE or executable-path hash), profile-scoped atomic files, legacy read migration for UI scale/video/player/music settings. Gen1371 runs created %LOCALAPPDATA%/Mimita/profiles/exe-9f73faf05cf7/* and kept tracked config at 1.0. Two-simultaneous-executable isolation proof still pending.

## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Two simultaneous profiles proven on gen1381: concurrent set runs `20261218_004022_01` (wavea3) PASS 4/4 and `20261218_004022` (waveb3) PASS 3/3; concurrent restart verifies `20261218_004043_01` and `20261218_004043` PASS 5/5 each. Independent files: scale 1.5 vs 0.8, text_scale 1.25+droid-sans vs 1.0+default, popupEnabled false vs true; shared probe video/map catalog visible in both. JSON scale values normalized to two decimals.
