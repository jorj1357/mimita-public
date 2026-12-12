# Regression: the game-DLL link loses whole translation units and the build cannot converge

Recorded 2026-11-27 by `rocket-league-input2` (session agent `rocket-league-feel`
started the investigation). Append-only record; do not edit earlier occurrences.

## Symptom

Every game-DLL request fails at link with `undefined symbol` errors, and each
attempt fails on a **different** symbol. No generation is published, so no source
change reaches the runtime.

Sequence observed in one hour, same flags identity `b10e3a31b3ae8637`:

| Attempt | Undefined symbol(s) | Home TU |
|---|---|---|
| `game-dll-20261127T005142888202Z-0200fc` | `PlayerAiController::{buildFrame,setActive,meleeWeapon,setMeleeWeapon}`, `ClientCollisionWorldView` ctor + vtable | `src/actor/player-ai.cpp`, `src/combat/client-collision-world-view.cpp` |
| `...T012317214621Z-4a732c` | `effectiveGameplayMouseButton`, `advanceScheduledTerminalMoveFixedTick` | `src/input/input-poll.cpp` |
| `...T034952585428Z-210073` | `advanceScheduledTerminalMoveFixedTick` (link only, 1.6 s) | `src/input/input-poll.cpp` |
| next | `MimitaNet::CommunityMatchClient::fighterWeaponName` | `src/network/community-match-client.cpp` |
| next | symbols referenced by `map-editor-host-bridge.cpp` | `src/mapeditor`/`src/game` |

In every case the definitions **exist in the working tree**. They are missing
from the link, not from the source.

## Evidence

- `build/game/progress.log`: `sources=644 jobs=10`, then `link failed in 1.625s`
  with `collect2.exe: error: ld returned 1 exit status`.
- Build summary `worker_metrics`: `compiled: 1`, `skipped: 644`,
  `link_input_count: 644` — the link runs without compiling anything.
- Touching a file's mtime does **not** invalidate its object (verified twice).
  Changing its **content** recompiles that one TU.
- `.dev/build-timings/game-dll-20261127T005644836418Z-43dc27.jsonl` records
  `src/vehicles/vehicle-system.cpp` with `status: skipped` although the file had
  been edited, and the published generation did not contain the change.
- `build/game/objects/b10e3a31b3ae8637` held 4594 files.

## Root cause (inferred, flagged as such)

The link input list is not reconciled against the current source list before
linking. When an object file for a live source is absent (cleaned, moved,
replaced by a rebuild under a different hash, or never produced because its
rebuild was skipped), the link simply omits that TU. Because only changed TUs are
compiled, the missing entry is never recreated — the failure just moves to the
next missing TU on the following attempt. Content edits repair exactly one TU,
which is why the loop cannot converge.

This is the same family as the earlier "changed source reported as skipped"
occurrence in this document, escalated: a *skipped* source and a *missing link
input* are the same defect seen from two sides.

## Overrides applied (human-authorized 2026-11-27 ~04:00Z)

The user explicitly authorized a clean rebuild and any override needed, and asked
that every override be recorded. What was done:

1. **Quarantined the object cache** for flags identity `b10e3a31b3ae8637`:
   `build/game/objects/b10e3a31b3ae8637` (4594 files) was **moved**, not deleted,
   to `build/game/objects/b10e3a31b3ae8637.bak-20261127-0400`, then a normal
   `dev-loop.py --request game-dll` forced a full recompile. Moving rather than
   deleting preserves the ability to compare a stale object later.
2. **Two comment-only content edits** were made purely to force a relink of TUs
   whose mtime had been ignored: `src/input/input-poll.cpp` and
   `src/network/community-match-client.cpp`. No behaviour changed in either.
3. **No compiler, build script, or second dev-loop was invoked.** Every build
   went through `dev-loop.py --request game-dll`, per gate 0.

## Prevention (so it cannot happen again)

1. Derive the link input list from the **source list**, not from a manifest
   carried between attempts.
2. Before linking, assert that every source in the list has a current object and
   fail with the **list of missing TUs** (count and names), not the first
   undefined symbol.
3. Invalidate the object on **content hash**, never on mtime alone, and record
   that hash in the attempt summary.
4. Record the object-cache identity (`flags_identity`) and its file count in
   every attempt summary so a shrink is visible.
5. Treat "link failed but `compiled == 0`" as a cache fault, not a code fault, and
   say so in the failure message.

## Self-repair (what an agent should be able to do without a human)

Proposed, not yet implemented:

1. `dev-loop.py --request game-dll --self-repair` (or automatic on a
   `compiled == 0` link failure): enumerate sources, enumerate objects, and
   recompile only the missing set.
2. If the missing set is larger than a threshold (say 8) or the same TU is
   missing twice in a row, quarantine the object cache for that flags identity to
   `objects/<id>.bak-<utc>` and do one full rebuild, then resume.
3. Emit `build.self-repair` with `reason`, `missing_count`, `quarantined_dir`,
   `recompiled`, `generation` so the action is visible in `events.jsonl` and in
   the attempt summary.
4. Never delete objects: quarantine so a later comparison is possible.
5. Serialise self-repair under the existing single-builder rule so two agents
   cannot quarantine the same directory concurrently.

Until that exists, the manual runbook that worked is: move
`build/game/objects/<flags_identity>` aside, `--request game-dll`, then verify the
generation contains the intended change by checking `changed_sources` in
`build/game/current.json` and a runtime event unique to that change.

## Status

Open. The quarantine + full rebuild was started 2026-11-27 ~04:00Z; publication
and the input fix verification were still pending when this record was written.

## Occurrence 2026-11-28 — 621 s build failed at link after a skipped TU set

Same family, new attempt. `game-dll-20261128T204054281833Z-f985d2` failed at the
link after **621.012 s** (10 min 21 s), which is the user report
`ctx-9c58655050aa` ("10 min 21 sec build fail … stronger pre build checks").

Evidence from `.dev/build-timings/game-dll-20261128T204054281833Z-f985d2.jsonl`:

- compile phase `593.412 s` with `seeded=0`, `jobs=10`; per-TU
  `queue_wait_ms` reached ~550 000 ms because the host was at
  `mean_host_cpu_percent: 99.7` (the recompile itself was the cheap part).
- link phase failed in `18.427 s` with
  `undefined symbol: shutdownAnimationFileWatch()` and
  `undefined symbol: WeaponData::shutdownWeaponFileWatch()`, both referenced by
  `src/engine/whole-game-entry.cpp` and both **defined** in the tree
  (`src/entities/player-avatar-animations.cpp:199`,
  `src/combat/weapon-json-config.cpp:689`).
- The definitions were present in the quarantined cache too, so this occurrence
  is the same "a live TU was skipped, its callers recompiled" class: the source
  snapshot/manifest carried a stale revision for those two TUs while the live
  headers moved, so the link had no definition.

Fix committed as `7cbbbbbb` (build worker, per-TU freshness): before deciding a
TU is clean, `game_build_worker.py` now stats the **live** source and rebuilds
when `source_mtime >= object_mtime`, explicitly citing `f985d2`. This rejects the
stale-snapshot class at scan time. A 593 s compile must no longer end in a link
failure for a TU whose source is newer than its object.

Pre-build signal added 2026-11-28 in `devscripts/build_preflight.py` (C4): a
persistent per-object symbol index (mtime+size keyed) plus a stored
external-symbol baseline. A warm C4 scan of the 685-object cache is **0.375 s**
(685 reused, 0 nm processes) versus 26–45 s cold, so the request path can run it
before compile. Because the baseline holds only the expected libc/libstdc++
missing symbols, a repository TU that disappears from the link turns a previously
defined symbol into a **new missing** symbol, which `--fail-on-new-missing-symbols`
reports by name and referrer instead of paying for the compile and failing at the
link. The gate still needs wiring into the request path; the tool is ready.

## Occurrence 2026-11-29 — a header layout edit shipped two `sizeof(Npc)` values in one DLL

Reported as a gameplay crash; proven to be this cache family. Generation 851
(`game-dll-20261128T235057104265Z-966337`, `compiled: 2`,
`slowest_compiles` = `src/network/server-npcs.cpp` and the identity provider)
was linked from objects built against two different `Npc` layouts:

- `build/game/generation-851/game-g851.dll`,
  `MimitaNet::serverTeamBrainTick` at `0x180754ea0`:
  `lea 0x59a0(%rbx),%rax; cmp %rax,%rbp; je ...` then the faulting
  `cmpb $0,0x120(%rax)` at `0x180754eb3`. Stride **0x59a0**.
- The one TU that build recompiled, `server-npcs.cpp`
  (`c4a85c981c6ffcbc522e.o`, 23:51:31Z), in `adoptNewServerNpcs` at
  `0x19b20`: `add $0x59a8,%rax; cmp %rax,%rdx; je`. Stride **0x59a8**.

The 8-byte difference is `src/npc/npc.h` edited at 23:24:38Z. The range-for
exit test is equality only, so a stale stride can never equal the `end` pointer
computed with the new stride: the loop walks off the allocation to a wild read
(`0x283519ffe60`, run `20261129_000956`), which is the reported ACCESS_VIOLATION.
The earlier generation-848/849 crash in `adoptNewServerNpcs` is the same
mechanism with a different stale TU. Generation 843 was stable because every
object predated the layout edit (uniform old layout).

Gap: the `7cbbbbbb` freshness fix compares the **source** mtime against the
object mtime. A header-only edit changes no source mtime, so hundreds of
dependent TUs stayed "clean" and the link mixed layouts. Freshness must also
honour the `.d` dependency mtimes (or dependency content hashes) for changed
headers, and a pre-link check should refuse a link whose objects disagree on a
changed type size. Tracked as `issue-c89d18d3b52b`; the user-visible crash is
`issue-b2e5188f5c90`.

Remediation used: the object cache `b10e3a31b3ae8637` was quarantined
(`b10e3a31b3ae8637.bak-20261128T235723Z`, preserve as evidence) and a clean
rebuild requested. No source change was required; the defensive iterator
restructure in `adoptNewServerNpcs` is harmless hygiene, not the fix.

## Occurrence 2026-12-03 — changed source skipped, then the build daemon died

- Attempt `game-dll-20261203T220707575424Z-de96d1` (request
  `build-request-b8540092d64c`) compiled `src/vehicles/vehicle-system.cpp`
  successfully (266.6 s), but the dev-loop daemon exited `0xFFFFFFFF`
  mid-attempt. No link, no publish, no postmortem.
- The next build (request `build-request-a05f76e11f9a`, generation 1009)
  skipped `vehicle-system.cpp`. `changed_paths` contained only
  `src/game/server-runtime-module.cpp`; the cached object mtime was
  `2026-12-02 23:03:50`, while the source edit was `2026-12-03 22:06:23Z`.
- Generation 1009 therefore does not contain the four-wheel rest gate, even
  though the source and the earlier compile both did.
- Remediation in progress: a comment-only content edit in
  `vehicle-system.cpp` forces a recompile; build note `9bc9d08d38f5`,
  request `build-request-7a1ce9708e00`. If the next attempt still skips the
  source, quarantine object cache `b10e3a31b3ae8637` rather than chasing the
  code.

## Occurrence 2026-12-10 — three 288-byte empty objects, link fails on PauseMenu/ScenarioRecorder/editor

- Attempt `game-dll-20261210T183852811363Z-7e59c0` failed at link after 596 s with
  `undefined symbol: PauseMenu::*`, `ScenarioRecorder::*`, and
  `registerMapEditorCommands`; the link input count was 738 == source_count 738,
  so no TU was omitted. Instead three cache objects were 288-byte empty stubs:
  `1232e760a4b99e0e0e13.o` (`src/mapeditor/map-editor-commands.cpp`),
  `660798cea9930cc29d0d.o` (`src/devtools/scenario-recorder.cpp`), and
  `8351ad2a07ef2acbdd53.o` (`src/gui/menus/pause-menu.cpp`).
- Attempt `game-dll-20261210T185030329869Z-86a20b` then failed link in 1.061 s
  on the same symbols because the attempt started before the quarantine.
- Repair: the three empty objects were preserved as `.o.corrupt-*` (two by the
  build worker, one by the agent; none deleted). The next attempt
  `game-dll-20261210T185226360708Z-d63925` recompiled them and published
  generation 1191 with 738/738 link inputs.
- Evidence: `.dev/build-timings/game-dll-20261210T183852811363Z-7e59c0.json`,
  `.dev/build-timings/game-dll-20261210T185030329869Z-86a20b.json`, and
  `build/game/objects/7c60d17ffcf193fb/*.o.corrupt-*`. The regression remains
  open; the missing-TU pre-link assertion from Prevention item 2 would have
  named the three objects before compile.
