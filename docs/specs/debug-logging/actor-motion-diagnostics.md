// 2026-12-01
/* purpose
* define bounded cross-process evidence for actor root-motion jitter and snaps
* let a cold investigator distinguish authoritative movement from replication,
  interpolation, prediction, and skeletal/procedural pose symptoms
* this file does not define movement, damage, weapon, or animation behavior
* this file does not authorize implementation or assert a current runtime cause
*/

# Actor motion diagnostics

Status: **DRAFT — for review. Diagnostics contract only; implementation is not authorized by this document.**
Owner (proposed): shared actor-motion observability, with server simulation and client presentation owners. Companion specifications: [canonical JSONL](canonical-jsonl.md), [network event contract](../networking/network-event-contract.md), [server tick budget](../performance/server-tick-budget.md), [performance](../performance/performance.md), [actor animation](../animations/animations.md), [presentation authority boundary](../networking/presentation-authority-boundary.md).
Issue: [issue-b2244e2c5ff3](../../issues/improvement/20261201-specify-bounded-actor-motion-events-to-diagnose--issue-b2244e2c5ff3.md).

## Purpose and scope

Define the evidence needed to tell whether an actor visibly jittering between positions is:

1. alternating or snapping in authoritative server root motion;
2. arriving irregularly through replication/snapshots;
3. rendered from the wrong snapshot/tick pair or interpolation history;
4. caused by local prediction/reconciliation; or
5. root motion that is smooth while the rendered animation/arms are not.

The contract covers NPCs, remote players, and the local player. It complements the existing `anim.pose.*` part-pose events; it does not replace them or change their behavior. It does not prescribe a fix such as damping, lower detail, or interpolation changes before evidence identifies the stage.

## Evidence contract

Diagnostics are observational. They must not change actor transforms, tick scheduling, authority, damage, or interpolation. Exact process identity follows canonical JSONL; cross-process evidence joins by `run_id`, `actor_id`, server/client role, ticks, and snapshot tick.

### Good events

| Event | When | Required fields | Proves |
|---|---|---|---|
| `actor.motion.window` | Once per second per process | window start/end UTC; role; actor counts; tracked counts; sample interval; root displacement/reversal/snap counts; active anomalies; dropped diagnostic samples; telemetry cost; `run_id`, `instance_id`, `pid`, `build_id`, DLL generation | Fleet-level motion health and that the diagnostic itself stayed bounded |
| `actor.motion.sampled` | At most once per second for a selected or anomalous actor; capped | `actor_id`, actor kind, local/remote/server role, transform stage (`authoritative`, `snapshot`, `interpolated`, `predicted`, `render_root`), first/last position and orientation, sample count/span, tick and snapshot-tick range, previous/current source IDs, interpolation alpha range, correction count, max step and direction-reversal count, window identity | A compact time-correlated trace for one actor without logging every transform |
| `actor.motion.jitter.detected` | Once on entry into an anomaly episode | `actor_id`, actor kind, stage, episode ID/duration, pattern (`alternating_pair`, `reversal`, `step`, `stale_pair`, `unknown`), representative A/B transforms, pair separation, repeated returns/reversals, sample span/count, related server/client/snapshot ticks, cause fields available, and rate-limit/suppression count | Which actor and motion stage showed the symptom and the bounded pattern that triggered it |
| `actor.motion.jitter.cleared` | Once when an emitted episode returns below its recovery threshold | episode ID, actor ID, duration, last pattern, clear reason, server/client/snapshot tick ranges | The anomaly ended and its episode can be closed |

Existing `server.tick.rate` / `performance.server-tick-window` and `client.frame.gate` remain the authoritative one-second rate/performance evidence. Actor-motion events reference their window IDs or aligned UTC interval; they do not create duplicate tick- or frame-timing families.

### Bad events

| Event | When | Means |
|---|---|---|
| `actor.motion.jitter.detected` | Motion history crosses a declared detector threshold | The named transform stage is alternating, reversing, snapping, or using a stale pair; it is diagnostic evidence, not by itself proof of the root cause |
| `actor.motion.history.gap` | Required samples or transform stages are missing for a window | This window cannot classify motion; include missing stage, expected/actual sample counts, and whether the reason was actor lifecycle, load shedding, or instrumentation failure |
| `actor.motion.telemetry.overrun` | Event cap, history capacity, or diagnostic CPU budget is exceeded | Diagnostics are adding unbounded or material cost; include configured/observed rate, cost, and suppressed count |
| `actor.motion.identity.mismatch` | A sample cannot be joined to the pinned actor/process/build/snapshot identity | Do not use the sample to attribute a defect across processes or generations |

No detector event alone labels the implementation cause. A cause is established only when same-episode events align across the relevant stages and the relevant server/client rate windows.

### Accuracy indicators

- Root translation and rotation are measured separately at each observable stage. Each record reports maximum step, sample interval, direction reversals, and the fraction of consecutive samples that return within tolerance of a preceding position.
- Candidate alternating-pair detector: at least three A↔B reversals in eight consecutive samples, with each cluster radius ≤ 0.03 m and A/B separation ≥ 0.05 m. These are initial diagnostic thresholds, not gameplay tolerances; tune them using a smooth control and a known alternating trace before implementation is considered agreed.
- Candidate snap indicator: a root step exceeds `max(0.5 m, declared_speed_bound × elapsed_seconds + collision_tolerance)`. The event records the measured step and the bound inputs. Teleports, spawn, respawn, map transition, and declared discontinuities are classified separately and must not be mislabeled as ordinary motion jitter.
- A reproducible injected A↔B trace meeting the detector threshold produces one anomaly episode; a smooth control and declared teleport do not. For a pinned live reproduction, every emitted episode maps to an exact actor and transform stage, and every missing stage is explicit.
- Measurement does not require a per-frame journal stream. In-memory rolling history is bounded; journal events are edge-triggered or one-second aggregates.

## Current state and reported facts

- User playtest report (2026-12-01): NPCs appear to alternate between two positions and stop after a short time; local movement/animation and procedural arms also appear choppy or jittery. The user described server rates around 15.0–17.9 Hz and a Juggernaut Horde load of about 100 total actors. No run ID, build identity, process journal, or captured reproduction was supplied with this report.
- An existing server-tick specification already defines one-second rate and timing evidence. An existing animation specification/issue records `anim.pose.*` events for rendered part poses and a prior investigation involving stale previous transforms and root/pose tick pairing. This document adds root-motion stage correlation and must not duplicate those event families.
- **Code inspection (not runtime proof):** `src/network/multiplayer-interpolation.cpp::logInterpolationState` already samples `JitterProbe` and, when debug logging is enabled, rate-limits a `[NETINTERP STATE]` trace with latest/older/newer snapshot ticks, render tick/alpha, interpolation buffer size, raw/final positions, displacement, snap, underrun, hold, and extrapolation values. It emits early for a detected render jump/alpha jump/correction. `src/entities/player-render.cpp::playerRenderPartTransform` already has a conditional pose-interpolation trace; `src/engine/engine-tick-replay.cpp` supplies animation render alpha from the simulation clock; `src/network/multiplayer-reconcile.cpp` owns local-player reconciliation events. Server tick/NPC cost evidence lives in the existing server tick and `npc.tick-cost` owners. These paths are candidates to reuse/correlate, not proof that a matching canonical event is present or enabled in the reported run.
- Cause is **unknown**. A slow authoritative tick can contribute to stale presentation or gameplay disagreement, but rate figures alone do not prove why the motion alternates.

## Terms

- **Root motion:** actor position/orientation used for locomotion and world placement, separate from limb/weapon pose.
- **Stage:** one representation in the authoritative-to-visible chain, recorded with a stable enum.
- **Jitter episode:** one threshold-crossing interval, with one start and one clear/summary boundary.
- **Motion window:** bounded rolling in-memory samples summarized into journal records; it is not a per-frame recording.

## Design

1. Reuse actor transforms and tick/snapshot metadata already produced by their owning stages. First reuse or extend `logInterpolationState`, `JitterProbe`, `actor.pose.interpolation`, local reconcile, and existing server tick/NPC cost evidence where each already proves the needed field. Promote missing values to bounded canonical JSONL events at these owners; do not add a second debug trace, extra transform query, or network message solely to collect the same values.
2. Keep a bounded rolling history per live actor for server authoritative roots and client visible roots. Client-side stages may include received snapshot, interpolated remote root, local predicted root, and final render root. Record available stages only; absence is represented by `actor.motion.history.gap`, never fabricated values.
3. Maintain the detector state in memory. Emit the fleet window once per second. Emit a detailed actor sample only for a rotating diagnostic cohort or an anomaly, with at most 8 detailed actor records per process per second. An anomaly episode emits one start and one clear/summary; repeated reports are suppressed and counted in the next window.
4. A stable `episode_id` joins start, sample, clear, and the relevant 1-second performance windows. Actor IDs are scoped to `run_id` and actor lifecycle/generation so an ID reuse cannot join two lives.
5. Store representative points and metrics, not a full per-frame coordinate trail. Coordinates must be finite and use the canonical world-space unit. Never include account secrets, packet contents, or unrelated player data.
6. Record discontinuity reason from the owning lifecycle stage when available. If unavailable, classify as `unknown`; do not suppress the evidence.

## Ordering, authority, and ownership

The server owns authoritative root samples and its tick-rate window. Each client owns its received snapshot, interpolation, prediction, and visible-root samples. Animation owns limb and arm pose diagnostics through `anim.pose.*`. Events retain their emitting process role; one process must not write records pretending to be another. Correlate evidence after collection using run/instance/build IDs, actor ID/lifetime, tick, snapshot tick, and UTC time. This document grants no authority to change transforms or infer server truth from a client-only record.

## Failure modes and limits

- If history capacity is exhausted, keep the most recent bounded samples, increment suppression/drop counters, and emit `actor.motion.telemetry.overrun`; never allocate without limit.
- If the actor spawns, despawns, teleports, respawns, or changes generation during an episode, close the old episode with that boundary reason and start a new identity.
- If the process is too overloaded to sample on schedule, report actual sample intervals and gaps. Do not claim jitter-free motion from missing samples.
- If the sample rate is too low to distinguish the reported rapid oscillation, the acceptance run fails and the spec or sampling cadence must be revised before a fix is selected.
- Event output is capped at 16 actor-motion records per second per process, including detailed samples and episode transitions. Suppressed records are summarized. The cap is subordinate to the global event-rate ceiling in `network-event-contract.md`.

| Event | Max rate per process | Max bytes/event |
|---|---:|---:|
| `actor.motion.window` | 1/s | 2 KB |
| `actor.motion.sampled` | 8/s | 1 KB |
| `actor.motion.jitter.detected` / `actor.motion.jitter.cleared` | 8/s combined | 1 KB |
| `actor.motion.history.gap` / `actor.motion.telemetry.overrun` / `actor.motion.identity.mismatch` | per occurrence, globally capped | 1 KB |

Before event implementation, add these rows (or their reviewed successors) to the shared per-event budget table in `docs/specs/networking/network-event-contract.md` in coordination with that file's active owner. If a record exceeds its byte limit, summarize the omitted actors/counts; never emit raw histories or malformed/truncated JSON.

## Performance budget and evidence

- Maintain at most 20 samples per actor per stage, with no journal write per sample. At 100 actors this is a fixed maximum of 2,000 samples per tracked stage per process; storage is bounded and reclaimed on actor lifecycle end.
- Target detector and aggregation work below 0.10 ms per one-second window on the 100-actor scenario; report measured maximum cost in `actor.motion.window`. If the instrumentation exceeds this budget or reduces measured frame/tick performance beyond run-to-run noise, it must be optimized or sampled less before it can be used to judge the game.
- Capture matching 1-second server tick and client frame windows. A 60 Hz server / 240 FPS client objective is evaluated by the existing performance specs and their own gates; this document only correlates the rate with motion evidence.
- Acceptance compares instrumentation-off and instrumentation-on runs with the same build, mode, map, actor count, and workload. It records event rate, bytes, diagnostic cost, server tick production, tick percentiles, client frame percentiles, and dropped history samples.

## Acceptance

The diagnostic contract is accepted when a pinned Juggernaut Horde scenario with approximately 100 total actors can reproduce a deliberately alternating actor trace and a smooth control, and the journals:

1. identify the exact actor, source stage, episode, representative positions, reversal count, and tick/snapshot ranges for the alternating trace;
2. emit no jitter episode for the smooth control or a declared teleport;
3. provide same-run server and client performance windows sufficient to distinguish slow server production from client-only interpolation/pose behavior;
4. explicitly show missing or unsampled data and never claim absence from an unobserved interval;
5. stay within 16 actor-motion records/s/process, the 2,000-sample/stage limit, and 0.10 ms/window instrumentation target, with no event-rate overrun.

Passing this contract proves diagnostic coverage, not that gameplay motion or 60 Hz/240 FPS performance is fixed. A later behavior fix needs its own before/after runtime proof and must meet the owning gameplay/performance spec.

## History, regressions, and open gaps

- Related issue: [Juggernaut 67-NPC server/client performance](../../issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md); the current 100-actor playtest report has no matching pinned run.
- Related issue and regression: [client/server animation pose jitter](../../issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md) and [pose-jitter regression record](../../regressions/animations/pose-jitter-REG-2026-11-30.md). That work owns `anim.pose.*` part-pose events; no root-motion event implementation or runtime proof is claimed here.
- Tried and did not work: **not established for this report**; no same-run artifact or fix attempt was supplied.
- Currently working: **not established**; no current build/run was attached to this report.
- Open gap: identify whether root alternation is present on server authority, appears only after snapshot application/interpolation, or exists only in final render/limb pose.

## Open decisions

1. Are the proposed 0.03 m/0.05 m pair thresholds and 0.5 m snap floor appropriate across small and large avatars? Validate against actual avatar scale and smooth/teleport controls.
2. Is 10 Hz history per actor/stage sufficient for the report's jitter frequency? Raise it only if the reproducer aliases between samples.
3. Should the 8 detailed actor records/s and 0.10 ms aggregation budget be lower on low-end clients? The current numbers are draft ceilings for review.
4. Which existing conditional debug fields should be promoted to canonical JSONL, and can the existing trace already be enabled in the target run without changing code?
5. How should a diagnostic-on run be paired against diagnostic-off for reliable tick/frame noise estimates?

## Review checklist

- [ ] Compare proposed motion stages with `docs/specs/networking/presentation-authority-boundary.md` and actual transform owners.
- [ ] Compare event shape/rates with `docs/specs/debug-logging/canonical-jsonl.md` and the global network event budget.
- [ ] Align root sampling with existing `server.tick.rate`, `client.frame.gate`, and `anim.pose.*` contracts; add no competing timing/pose family.
- [ ] Confirm detector thresholds, event caps, ring-buffer memory, and CPU budgets on the 100-actor acceptance scenario.
- [ ] Keep root-motion and limb-pose results separately attributable.

## Migration phases

1. **Contract review:** resolve thresholds, stages, and budgets; keep implementation unauthorized while this document is draft.
2. **Evidence-only implementation:** add bounded in-memory root histories and events in the existing server/client journals; no gameplay behavior changes.
3. **Pinned diagnosis:** run matched smooth-control and jitter reproduction scenarios near the reported 100-actor load; identify the first stage where the position diverges.
4. **Focused behavior issue:** link evidence to the owning movement, networking, animation, or performance issue. Only then choose one behavior slice, implement it under the existing build authority, and prove the correction against its owning spec.

## Single-writer implementation workflow

For this playtest investigation, one agent owns code edits and runtime execution for the active behavior slice. Other agents may read, map the codebase, compare specs, prepare bounded hypotheses, and review evidence; they do not make competing code edits while that slice is active. At handoff, the editing/testing owner records exact paths, build/run identity, evidence, result, and next discriminating check before another code owner takes over. This is a project-workflow proposal for this investigation; it does not amend shared agent/build authority documents.

## Decision log

- 2026-12-01 — Record root-motion samples at authoritative and client presentation stages with bounded history and transition/one-second events; preserve `anim.pose.*` for limbs. Rationale: the user's report asks to see whether NPC positions alternate, while current pose events address a separate render-pose layer. Context: issue-b2244e2c5ff3 (user report, 2026-12-01). Agreed by: draft author; review pending.
- 2026-12-01 — Use one active code-editing/testing owner per behavior slice, with other agents limited to specification/codebase analysis and review during that slice. Rationale: the user wants each change, regression, and result attributable before the next code change. Context: issue-b2244e2c5ff3. Agreed by: draft author; workflow review pending.
