# Universal sub-second C++ edit-to-ready target

## Change

The desired build budget now requires a validated ready DLL in under one
second from accepted request for no-op requests and every C++ edit, including
headers, arbitrary fan-out, invalidation, and cold/full builds. The warm
single-leaf `.cpp` under-10-second target is retained as an interim milestone.
No build behavior or settings changed.

## Decision

- Problem and observed evidence: the user's active goal sets sub-second
  C++ edit-to-ready as the desired end state. Natural attempt
  `game-dll-20261208T155609039717Z-8fa7ff` took 79.282 seconds from request
  acceptance to ready: scan 16.243 seconds, compile 36.592 seconds, link
  17.280 seconds, validation 1.225 seconds, and publication 1.214 seconds.
  Two project translation units rebuilt because their dependency files were
  missing or invalid, so this was not a warm single-file sample.
- Options considered: preserve the old per-class budgets as the final target
  (rejected because they conflict with the user's universal target); claim the
  target by counting queued/deferred or stale output as ready (rejected because
  it would not produce a validated DLL for the accepted revision); record the
  universal target as desired behavior while leaving implementation unchanged
  pending a correctness-preserving design (chosen).
- Chosen option: make request acceptance to exact-revision validated ready
  publication under one second the target for no-op and every C++ edit; retain
  the warm single-leaf under-10-second milestone for near-term comparison.
- Why: this captures the user's requested end state without misrepresenting
  current measurements or authorizing behavior/settings changes before a safe
  design exists.
- Falsifiable check: for each build class, compare accepted-request time to
  the ready event for the exact revision; any result at or above 1.000 seconds
  fails the universal target. The warm leaf milestone also fails at 10 seconds
  or more.
- Durable decisions: `docs/specs/dev-loop/build-performance-budget.md` and
  `docs/specs/dev-loop/change-to-evidence-latency.md`, Decision logs dated
  2026-12-08; issue `issue-136d4553ff92`.

- Problem and observed evidence: attempt 8fa7ff has an explicit empty
  `changed_headers` list and empty measured fanout map. The recent-history
  renderer displayed fanout only when that map was truthy, hiding the recorded
  no-header result.
- Options considered: continue omitting empty maps (rejected because absence
  is ambiguous); label every empty or missing value unavailable (rejected
  because it discards the explicit empty header list); show `none` only when
  `changed_headers` is explicitly empty and retain unavailable for missing
  data (chosen).
- Chosen option and why: distinguish measured no-header attempts from records
  without fanout evidence, preserving the existing estimate label when only a
  build-note estimate is available.
- Falsifiable check: for attempt 8fa7ff, history displays
  `header fanout: none (no changed headers)`; for an attempt without an
  explicit empty header list or a fanout estimate, it displays
  `header fanout: unavailable`.
- Durable decision: `docs/specs/dev-loop/dashboard.md`, Decision log,
  2026-12-08; issue `issue-136d4553ff92`.

## Evidence

- Attempt summary and embedded postmortem:
  `.dev/build-timings/game-dll-20261208T155609039717Z-8fa7ff.json`
- Per-file event stream:
  `.dev/build-timings/game-dll-20261208T155609039717Z-8fa7ff.jsonl`
- Resource sample and summary:
  `.dev/build-timings/game-dll-20261208T155609039717Z-8fa7ff.resource.jsonl`
  and `.dev/build-timings/game-dll-20261208T155609039717Z-8fa7ff.resource.json`
- Dashboard data-path inspection returned this attempt's exact persisted
  resource fields: mean CPU 91.5%, peak CPU 100%, minimum available RAM
  3,932 MB. The build has an explicit empty changed-header list and empty
  fanout map; the dashboard now labels that as no changed headers and reserves
  unavailable for records without those fields. The live GUI was not restarted
  or visually inspected.
- No build was initiated for this specification change.

## Subsequent natural build observation

- Attempt `game-dll-20261208T160726165921Z-3a2670`, request
  `build-request-cd1847097a11`, succeeded as generation 1122. Request-to-ready
  was 138.195 seconds; attempt total was 137.775 seconds.
- Changed inputs were `src/engine/whole-game-entry.cpp` and
  `src/input/input-router.cpp`; no changed headers/fanout were recorded.
  Counts: 3 compiled, 729 reused, 0 pending.
- Changed-source preflight took 110.693 seconds, object scan 0.031 seconds,
  later compile 3.919 seconds, link 12.729 seconds, coherence validation
  1.293 seconds, and publish 2.709 seconds.
- TU compiler durations were 109.802 seconds for `whole-game-entry.cpp`,
  81.220 seconds for `input-router.cpp`, and 3.480 seconds for the identity
  provider. Queue waits were 4.943 ms, 1.111 ms, and 0.982 ms respectively.
  The sum of TU durations (194.502 seconds) exceeds phase wall because the
  compilations overlap.
- Resource sampling: 99.047% mean host CPU, 100% peak, and 2,271.8 MiB minimum
  available RAM. The postmortem identifies compile as the largest phase and
  recommends inspecting the slow TUs and reducing include/PCH work or splitting
  the TU. No resource causality is inferred, and build behavior/settings were
  not changed.
- This two-source attempt is not a warm single-`.cpp` comparison. Summary,
  timeline, and resource artifacts are under `.dev/build-timings/` with the
  attempt ID above.

## Bounded per-TU detail in build history

- Problem and observed evidence: attempt `3a2670`'s exact JSONL rows contain
  per-file compile duration, queue wait, and parsed compiler timing profiles.
  The postmortem kept only slowest compile durations and aggregate queue
  statistics, while dashboard history showed no per-TU detail.
- Options considered: add another timing store (rejected because the attempt
  JSONL already owns the full typed measurements); parse full attempt streams
  during each dashboard refresh (rejected because refresh must stay bounded);
  derive one bounded top-five list while creating the postmortem and render that
  from attempt history (chosen).
- Chosen option: attach source path, compile duration, per-file queue wait, and
  up to three compiler-profile rows to each of the five slowest compiled TUs;
  render those values beneath the build row. Label compiler profile values as
  non-additive and partial when the source report was truncated.
- Why: it exposes source-level causes from the existing event stream without
  adding measurement work to the compiler or a full timeline scan to the GUI
  refresh path. The full attempt JSONL remains the record for every TU.
- Falsifiable check: replaying attempt `3a2670` through the postmortem owner
  returns `whole-game-entry.cpp` first with 109.802s compile, 4.943ms queue,
  and typed GCC profile rows for parsing (76.66s), preprocessing (31.02s), and
  template instantiation (29.36s); generation history renders that row and the
  next source rows without adding compiler/profile durations to build wall.
  These profile rows can overlap and are explicitly non-additive.
- Durable decisions: `docs/specs/dev-loop/build-time-observability.md` and
  `docs/specs/dev-loop/dashboard.md`, Decision logs dated 2026-12-08; issue
  `issue-136d4553ff92`.
