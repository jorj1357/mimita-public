# December 22 workflow audit

Context: `ctx-4c4a533777b8`, `issue-41a02f3bbd51`. The user wants workflow
measurement and improvement first, followed by the creative engine and
Luau-authored games and UI. Modeling and 2D animation remain exploratory.

## December 21 UTC baseline

Run `python devscripts/workflow-audit.py --date 2026-12-21` to reproduce.
The report reads `.dev/agent-coord/brain.db` and `.dev/build-timings/`.
It found 29 sessions with phases, 32 build requests, 95 issue attempts,
and one Level 1 milestone. Only the recorded `received` phase had a completed
interval in this sample. It cannot establish how much time was spent coding.
The summed agent intervals overlap and include time unrelated to coding.

There were 28 game-DLL timing records with a total duration, median 42.4 s,
maximum 1,562.65 s, and 3,563.1 s summed across attempts. This is a retained
UTC-day sample of attempts, not the user's total delivery time. Some attempts
failed or lack a success field.

| Attempt | Observation |
|---|---|
| `game-dll-20261221T213009699186Z-3af6f8` | Generation 1448, 1,562.65 s total, 1,519.8 s compile, 74 compiled. 31 invalidations say missing or changed header input identity, one says missing or invalid dependency file. The changed-header map is empty. The record does not establish that a specific edited header caused the whole delay. |
| `game-dll-20261221T225011843551Z-7c842d` | Generation 1455, 348.892 s total, 335.6 s compile, 66 compiled. Recorded fan-out was 57 for `src/gamemode/gamemode.h` and 5 for `src/config/gameplay-config.h`. Overlap is possible. |
| `game-dll-20261221T205947365692Z-569a2f` | Generation 1446, 234.921 s total, 210.5 s compile, 19 compiled. Recorded `src/mapeditor/map-editor.h` fan-out 17. |
| `game-dll-20261221T053920700843Z-286b23` | Generation 1443, 328.969 s total, 270.8 s compile, 13 compiled. Recorded `src/npc/npc-internal.h` fan-out 9. |

Each row is backed by its matching `.dev/build-timings/<attempt>.json`.
Header fan-out is a demonstrated cost in some attempts. The longest attempt
also needs investigation of identity invalidation and resource scheduling.
The build records do not establish why the user waited before code was saved.

## Next experiment

Use the existing dependency graph and build timings to select one narrow
header boundary in the gamemode owner. Start by separating registry JSON
implementation dependencies from the shared mode data where consumers permit.
Measure affected translation units before and after, then request one approved
root dev-loop build and compare compile, scan and total time under comparable
resource conditions. Reject the split if affected sets do not shrink or
runtime contracts change. Investigate the 1448 identity misses separately
before changing cache validity rules. No header or cache behavior was changed
in this audit.

Add lifecycle instrumentation at the existing coordination phase transitions
for planning, editing, tool waits, build waits, runtime proof, and review.
Report missing boundaries as unknown. Link build and run IDs to issue work
where recorded. The report currently consumes existing boundaries and does
not create missing historical events.

## Creative trial

An eight-second cut was rendered from
`website/public/mimita-preview-small-compressed.mp4` using FFmpeg, with cuts
at two-second beat boundaries, a generated percussion/bass track, mild color
adjustment and fades. Output is
`.dev/workflow-audit/2026-12-22/creative-cut.mp4` (640×480, 30 fps, H.264/AAC).
The source carries an on-screen debug overlay and has limited resolution.
The workflow required manually specifying ranges, audio and export settings.
This trial used FFmpeg; the in-game editor's interaction and export remain
unverified. A useful next trial is to recreate the same cut in Creator Studio
and record friction at media selection, scrubbing, beat snapping and export.

Personal choices about activities and what to put in the body remain separate
from the project queue. The user's stated preference is to make those choices
deliberately.
