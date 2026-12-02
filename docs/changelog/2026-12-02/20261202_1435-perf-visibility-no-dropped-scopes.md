# Perf visibility: no dropped scopes, exact timed/untimed totals, on-screen summary

- Recorded: 2026-12-02T14:35Z
- Agent: `horde-perf-2`
- Issue: `issue-8bfc1ca56222`
- Handoff: `docs/handoffs/2026-12-02-horde-perf-visibility-and-240fps-continuation-handoff.md`
- Configuration: dev-loop debug build (`-Og -g1`).

## Problem

The perf tables silently dropped time, so "unaccounted" could not be seen or
trusted:

- `src/perf/perf-frame.cpp`: `WindowScopeStats scopes[128]` filled at 128 names
  while a frame has 170-178 distinct labels, so `scope_entries_dropped` was
  639-895 per 60-frame window.
- `src/perf/perf-accounting.h` kept only the top 16 self scopes per frame and
  dropped the rest with no counter.
- The window event printed only the top 24 rows, `performance.report` only the
  top 8, and `perf_report 2` drew only 5 scopes with no screen-height clamp.
- No event reported a timed-vs-untimed total, so truncation and untimed code
  were indistinguishable.

## Changed files

- `src/perf/perf-frame.cpp`: window name table 128 -> 256; `scopedSelfMs`
  accumulated over every scope before any cap; emits `scope_names_used`,
  `scopes_omitted`, `omitted_self_ms`, `scoped_self_ms`, `other_ms`.
- `src/perf/perf-accounting.h`: `kMaxScopes` 16 -> 64; adds `selfTotalMs`,
  `droppedScopes`, `droppedSelfMs`.
- `src/perf/perf.cpp`: accumulates the exact total and the dropped tail per
  frame; emits `scope_self_total_ms`, `other_ms`, `dropped_scopes`,
  `dropped_self_ms` in `performance.report`. `other_ms` is computed after the
  scope loop (a first attempt emitted it before the loop and reported the whole
  frame; fixed in gen 973).
- `src/perf/perf-overlay.cpp`: `TIMED / OTHER / DROPPED` summary line under the
  SWAP line; the list is clamped to the screen height and ends with
  `... N more lines`, so the summary can never be pushed off-screen.

## Evidence (runtime)

- gen 972, run `20261202_141851`: `scope_entries_dropped` **0** in every window
  (was 639-895), `scoped_self_ms + other_ms == frame_average_ms` exactly,
  `other_ms` 0.11-0.14 ms, `omitted_self_ms` 7.3-9.5 ms (what the 24-row cap had
  hidden), `scope_names_used` 170-178.
- gen 973, run `20261202_142407`: `scope_self_total_ms == root_accounted_ms`,
  `other_ms == unaccounted_ms == 0.069-0.092 ms`, `dropped_scopes` 14-20 with
  `dropped_self_ms` only 0.050-0.075 ms.

Builds: gens 972/973, published with `success: true`; the gen-972 attempt took
148 s under host pressure (FL Studio, Edge, GoogleDriveFS and VS Code were
running).

## Conclusion

There is no ~11 ms of untimed client code. The frame is fully accounted, and the
"unaccounted" number was the report cap. The earlier per-frame owner ranking was
built from the truncated top-24 and understates owners ranked below it, so it
must be re-derived on a quiet focused run before the next client change.

## Honest limits

- Both verification runs were unfocused and the host was loaded, so their frame
  times (30-40 ms steady, 64-93 ms in loaded windows) are **not** performance
  evidence. The accounting result is a per-frame identity and is unaffected.
- No gate was claimed or lowered; no visual check was made.
- Server lane unchanged this session (tick 19.72 ms quiet-host baseline from
  gen 970/971 still stands; ~3.05 ms + four ≥100 ms spikes).

## Next steps (in the handoff)

1. Re-rank client owners on a quiet focused horde run from the complete list.
2. Client base frame with zero actors (3.5-5.7 ms -> <=2.0 ms), then instanced
   actor rendering.
3. Server: kill the four >=100 ms ticks, attribute the ~7.7 ms/tick non-NPC
   work, collision per-solve fixed cost, pre-dash decision span.
