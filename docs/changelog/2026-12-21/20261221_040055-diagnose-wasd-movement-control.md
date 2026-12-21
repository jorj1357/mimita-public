# Diagnose WASD movement control

## Session

- Session work-a39af5caead7
- Owner movement-live-diagnosis
- Issue issue-2d5ecc26fffc
- Status partial

## Findings

Isolated run 20261221_035725 on mimita-pipes, EXE 375cfa21e5e65165ef5958f99b274793cde7c6de99260b74a886335cfb644802, DLL generation 1440 accepted four scheduled movement directions. Each produced position change. This exercised the shared simulation input path.

Live client run 20261221_035823 recorded player.control.mode=ai at 03:58:30.111Z and W and A host-key events at 03:59:06Z. Input state reported ai_active=true. The input owner replaces human gameplay frames while AI is active. The HUD shows the magnitude of player.vel to two decimals. The reported 40.00 m/s reading remains unverified.

## Next check

Run player_control human in the local console, then hold WASD and inspect input.state and position. The user's session was not controlled by this investigation. The isolated game window was not exposed to desktop automation, and physical key injection was not verified.

## Decision record

The live journal and input owner point to AI control as the leading explanation. Changing movement physics was rejected because the scheduled movement test produced displacement. Record the mode and verify human control first. The hypothesis fails if WASD still produces no displacement with ai_active=false and focused input enabled.

## Validation

No source or configuration changes. The isolated stop returned stop_partial with a Windows credential error. The journal was available during the run and was absent on subsequent read, so the issue retains the observed event counts and positions.
