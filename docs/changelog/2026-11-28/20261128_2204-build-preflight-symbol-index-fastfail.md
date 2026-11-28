# Stronger pre-build check: cached C4 symbol index + new-missing gate

Date: 2026-11-28
Agent: `map-editor-intake-20261128`
Trigger: user context `ctx-9c58655050aa` (wake `wake-677f833d9d93`):
"we just had a 10 min 21 sec build fail, itshouldnot fail 10 min 21 sec in /
we need stroonger pre build checks"

## Task

Advance the linked high-priority issue `issue-1bdac0adb9cf` toward failing a
structural link error before the expensive compile. Scope kept to
`devscripts/build_preflight.py`; no other agent's leased file was touched.

## Root-cause evidence (attempt `game-dll-20261128T204054281833Z-f985d2`)

- Total `621.012 s` = compile `593.412 s` + link `18.427 s`.
- The compile was a full rebuild (`seeded=0`) that ran at
  `mean_host_cpu_percent: 99.7`; per-TU `queue_wait_ms` reached ~550 s.
- The link then failed on `undefined symbol: shutdownAnimationFileWatch()` and
  `WeaponData::shutdownWeaponFileWatch()`, both referenced by
  `src/engine/whole-game-entry.cpp` and both **defined** in the tree
  (`player-avatar-animations.cpp:199`, `weapon-json-config.cpp:689`).
- The definitions were present in the quarantined cache, so this is the
  stale-snapshot "skipped TU" class, not a missing definition. It is recorded as
  a new occurrence in
  `docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md`.
- The per-TU live-source freshness self-heal that fixes the class is already
  committed (`7cbbbbbb`) and cites this attempt.

## Change

`devscripts/build_preflight.py` (C4 symbol ownership):

- Persistent per-object symbol index `<object-cache>/.symbol-index.json`, keyed by
  object size + `mtime_ns`; only objects that changed are re-scanned with `nm`.
- Stored external baseline `<object-cache>/.symbol-baseline.json` (written by
  `--accept-baseline`) for the expected libc/libstdc++ missing symbols.
- New flags: `--baseline`, `--accept-baseline`, `--fail-on-missing-symbols`,
  `--fail-on-new-missing-symbols`. Output now reports `missing_count`,
  `new_missing_count`, and cache `reused`/`scanned`/`scan_ms`.
- A repository TU that drops out of the link turns a previously defined symbol
  into a **new missing** symbol (absent from the external baseline), so the gate
  names it and its referrer instead of paying for the compile.

## Measured (real 685-object cache `b10e3a31b3ae8637`)

| Run | Tool elapsed | nm processes | Result |
|---|---|---|---|
| cold (index absent) | 26.6 s (tool) | 685 | missing 635, index written |
| warm (index present) | **0.375 s** | 0 | 685 reused, index reused |
| gate with baseline | 0.42 s, exit 0 | 0 | no new missing |
| gate with one baseline symbol removed | exit 1 | 0 | `NEW-MISSING BCryptCloseAlgorithmProvider referenced by src/network/avatar-transfer.cpp` |

C4 warm cost is now inside the spec target (0.2–1 s) and can run on the request
path. The `.symbol-index.json` / `.symbol-baseline.json` files live under
`build/` (gitignored) and do not disturb the worker's `*.d` scan.

## Limits / next step

The gate is not yet wired into the dev-loop request path; that insertion is left
to the issue owner to avoid a two-agent edit race on `dev_loop/game_build.py`.
Baseline must be accepted after a known-good build so it contains only external
symbols. No DLL build or runtime run was needed or claimed for a dev-tool change.
