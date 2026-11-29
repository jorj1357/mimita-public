# RPG profile per-user storage and playtime ticks

- **Date:** 2026-11-29 19:58 UTC
- **Agent:** `rpg-data-saving-implementation`
- **Issue:** `issue-29115dfd03db` (RPG economy/persistence); vertical tracker `issue-f671d8d149fd`
- **User context:** `ctx-56c1036f116f` (RPG vertical plan), `ctx-75937ad996ba` (profile authority and paths)
- **Build:** generation 896, `build/game/generation-896/game-g896.dll`
- **Runs:** `20261129_195513` (save), `20261129_195631` (load)

## Task

Advance the RPG vertical's data-storage slice: move editable local RPG progress off the source
checkout and onto the per-user world-project root, and include playtime in the persisted profile.

## Requested behavior (verbatim excerpt)

> i want u to do rpg things like lets plan for the entire all the things relatign to rpg like data
> stroage ... data saving ... i want to full focuse this in this chat, and another agnet fixes npc
> movement

> if u are doing edits in the repo and hthen clone new repo and overwrites ur world not good

## Pre-existing changes

The profile store, command registrar, and spec were already present in the checkout from earlier
sessions. `src/rpg/*` and `src/terminal/rpg-profile-commands.cpp` were tracked at HEAD. The spec
already had uncommitted edits describing project-lineage identity and the server-owned namespace;
this session added the concrete per-user path and playtime field on top and did not revert those.

## Changes

1. `src/rpg/rpg-profile-store.cpp`
   - Profile path is now
     `%LOCALAPPDATA%/Mimita/WorldProjects/<world>/profiles/<account>.json`, resolved through
     `MimitaWorldProject::WorldProjectStore::instance().root()` so the world-project store remains
     the single owner of the per-user root. Invalid/missing world ids fall back to the `offline`
     project directory.
   - Added `playtime_ticks` to the JSON model. It is written always and read as optional/default 0
     so existing schema-1 profiles still load.
2. `src/rpg/rpg-profile-store.h` — added `playtimeTicks` and `setPlaytime()`.
3. `src/terminal/rpg-profile-commands.cpp` — `data_profile show` displays `playtime_ticks` and the
   resolved path; `data_profile playtime <ticks>` edits it.
4. `docs/specs/data-saving/rpg-world-profile-sync.md` — recorded the exact per-user path, updated
   the sample profile with `playtime_ticks`, and made the server-owned namespace proposal match the
   same root.

## Evidence

### Build

- Shared attempt `game-dll-20261129T193910864941Z-e78db5` published generation 896,
  `status=ok`, total 801 s, compile 764 s, link 13 s.
- `rpg-profile-store.cpp` compiled in 31.9 s; `rpg-profile-commands.cpp` compiled in 35.4 s.
- `build/game/current.json` at generation 896 lists both changed sources.
- Traceability note: build note `e4b98dd2302c` was consumed by superseded attempt
  `game-dll-20261129T193630346440Z-80e1f2` (manifest only, no compile), so generation 896 carries
  the code without that note. This is recorded on the issue.

### Runtime

Run `20261129_195513` (generation 896, TDM, profile `tdm-validation`):

- `data_profile gold 12345`, `xp 678`, `playtime 987654`, `item wooden_sword 2` produced
  `rpg.profile.test_edit` revisions 1-4.
- `data_profile show` reported path
  `C:\Users\guita\AppData\Local\Mimita\WorldProjects\atdm\profiles\player26576.json`.
- `rpg.profile.save.queued` op=1 rev=4, then `rpg.profile.save.complete` success=true.
- File on disk contains gold 12345, xp 678, playtime_ticks 987654, wooden_sword x2, revision 4.

Run `20261129_195631` (same profile, mode, generation, fresh processes):

- `rpg.profile.load.complete` applied=true, revision 4.
- `rpg.profile.inspect` reported gold 12345, xp 678, playtime_ticks 987654, item_types 1, same
  per-user path.
- Both test runs were stopped through the dev-loop; no other agent's run was touched.

Journals:
`logs/2026-11-29/20261129_195513/client-01/events.jsonl`,
`logs/2026-11-29/20261129_195631/client-01/events.jsonl`.

## Known limits and follow-ups

- Same-server profile snapshot/replication is not implemented; `MAX_PLAYERS` is still 32, so the
  100-client acceptance is unproven.
- Kill rewards are still not server-authoritative from the server's own damage events; manual edits
  are not yet admin-gated.
- The prototype still uses the map id as the world key (`atdm` here); authored RPG worlds need the
  stable project id/lineage already described in the spec.
- The shared build took 801 s with 4 jobs and ~195 s single-TU worst cases under resource pressure;
  build slowness is tracked separately and is not caused by this change.
- Nothing was committed in this session.
