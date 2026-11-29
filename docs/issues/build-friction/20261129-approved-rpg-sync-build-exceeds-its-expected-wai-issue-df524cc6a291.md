# issue-df524cc6a291: Approved RPG sync build exceeds its expected wait under saturated host load

## Human report (verbatim, immutable)

> The profile sync work is waiting on approved build-request-a686fd78e3fe; it has remained building beyond its 300-second estimate.


## Agent suggestion

### 2026-11-29T20:37:53.990Z — rpg-profile-sync

Correction to the initial live-game field: dev-loop.py --status showed the primary run offline, but vidence-watch.py list --json found an active separate run 20261129_201814. It is a server/client pair (server PID 192, client PID 22444), map atdm, mode 	dm npc elite, EXE build 2026-11-29T19:17:11.153767Z:927ff3f426316d4bf805fa98fc3732b97f90cb1647df5e1378b3c46668b19a81, DLL generation 898, journals logs/2026-11-29/20261129_201814/server-01/events.jsonl and .../client-01/events.jsonl. The server command requests 5 NPCs; connected player count/tick/FPS were not established. The run remains active and belongs to another agent; preserve it. This corrects the earlier statement that no game was live, which only described the primary dev-loop run.

## Agent suggestion

### 2026-11-29T20:40:34.253Z — rpg-profile-sync

Build completed and postmortem read: game-dll-20261129T202557193471Z-13c139 published generation 900 successfully at 2026-11-29T20:37:45.035Z. Exact measurements from .dev/build-timings/game-dll-20261129T202557193471Z-13c139.json: total 707.848s vs build-note budget 240s (overrun 467.848s, >2x); coordination request expected 300s; compile 678.66s, link 9.786s, object scan 2.687s, publish 0.511s; max/mean per-TU queue wait 586.322/219.104s; 26 TUs compiled, 631 skipped; peak host CPU 100%, minimum free memory 13.6 MB; 656 source files, 2 changed .cpp paths, no changed headers. Slowest TUs: src/mapeditor/map-editor.cpp 530.554s, src/main-systems.cpp 457.047s, src/network/server-gamemode.cpp 405.158s. Largest measured cause is compile/queue pressure, not link or object scan. The RPG change should avoid broad headers and be saved as one complete source batch before the next approved build; this agent will not modify the unrelated editor TU without accepting that issue.
