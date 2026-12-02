# Daily MiMITA review — session record

- Recorded: 2026-12-02T01:42:35Z
- Agent: `daily-review-20261202`
- Prior thread snapshot/session record: `docs/changelog/2026-12-01/20261201_0140-daily-evidence-review-record.md`
- Dated review itself is in the conversation; the recurring snapshot file was not rewritten because the user requested a script-owned recurring workflow.

## Findings

### Performance goal and implementation status

- The user's 2026-12-01 reports `ctx-8f92e1aa6712` / `ctx-116bf3fc69d9` ask why 60 Hz and 240 FPS are still unmet with 100 visible Juggernaut actors and request the plan again. Both were linked to client issue `issue-549680e53b26` and related to server issue `issue-8bfc1ca56222`.
- **Built and runtime-proven, limited scope:** `docs/changelog/2026-12-01/20261201_034341-performance-spec-contracts-and-frame-gate-instrumentation.md` records gen946 instrumentation and gen948 precise client pacing. On run `20261201_021044`, the 30-FPS cap held at 33.34–33.99ms; the 144/240 targets were workload-bound at 25–70ms work.
- **Measured improvement, clean scene only:** after C1–C3 render changes, gen949 run `20261201_043754` recorded 133–140 FPS at a 144 cap, 217–219 FPS at a 240 cap (p50 4.37–4.40ms vs 4.167ms target; p99 5.7–6.1ms), and 296–386 FPS uncapped. NPC count was zero; outlines were disabled. It does not establish the requested all-visible 100-actor behavior or 99.99% frame budget.
- **Recent limited runtime sample:** run `20261201_195442` pins EXE `2026-12-01T19:54:37.684615Z:003584bfe8421bd1c630ccb69e11a723aa135661dc7410c363a2c0971e2bae18`. Its client journal reported one 378-frame window at 377.68 FPS, 3 over-budget frames, p50 2.443ms, p95 3.777ms, p99 4.131ms, max 5.760ms, with `npcs_active=0`. The run manifest does not pin a loaded DLL generation. `dev-loop --status` reported the pair online, while `evidence-watch list` and a direct PID check shortly afterward found no processes; treat the window as captured journal evidence with a brief lifecycle/identity mismatch.
- **Server target is also unmet at zero NPCs:** in the same run, server `server.tick.rate` windows at 20:36:30.817Z and 20:36:40.914Z reported 49.31Hz (50 ticks/1.014s; 9 dropped steps) and 36.13Hz (37 ticks/1.024s; 14 dropped steps). NPC count was zero. Tick-work averages were 2.218ms and 3.160ms; second-window p95 was 6.182ms, max 19.519ms, with 1/37 above 16.667ms. These are short windows, not a 100-NPC acceptance run.
- `docs/regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md` attributes a structural server-loop defect to S1/S2: a full 16.667ms sleep occurs after tick work and the default Windows sleep can overshoot. The source audit estimates only 54.9Hz even with 1.5ms tick work. It separately lists NPC cost and client work C4–C7. This is a source-based lead, not a complete causal measurement. The most useful next goal is to fix and prove server deadline pacing with a 0-NPC baseline, then run matched 99/100 visible-actor tests; continue client C4–C7 work with the 4.167ms frame-tail metric.
- Prior 99-NPC gen893 run `20261129_190101` remains the measured heavy baseline: server NPC phase mean 30.47ms, p95 71.20ms, max 259.3ms; client median 24.7 FPS and later 16.6 FPS. No matched all-visible 99/100 post-C1–C3 run was found. This is not proof that the last-24-hour source changes caused the current misses; the audit lists workload-changing commits as candidates and requests controlled before/after runs.

### Other changes and gaps

- The actor-motion diagnostics request is preserved in `issue-b2244e2c5ff3` and draft `docs/specs/debug-logging/actor-motion-diagnostics.md`. Existing interpolation/pose traces are to be reused before adding events. No implementation, build, or runtime proof exists yet; the contract is still draft and its rate/threshold budget needs review.
- The agent-wake pause switch was implemented and live-verified in `docs/changelog/2026-12-01/20261201_1718-wake-pause-kill-switch.md`: pause prevented queue/launch counts increasing and resume restored service. It does not kill already launched child sessions. Issue `issue-fda5511c9e63` tracks it.
- Build status at this review: game DLL generation 952 was published; root EXE build identity is the one above. Build history earlier on 2026-12-01 includes a 1084s timeout at 659-source fanout, a 978s link failure, then a 64.25s gen952 incremental build. The known build/resource gaps are already captured by the build-wait and resource issues; no build was requested here.
- The recurring Python review collector still was not found under `devscripts` or `docs`. `issue-75d2d3c30475` remains the tracker. The existing daily automation is configured to avoid writing a recurring snapshot file until the collector exists.
- Coordination counts were 650 open issues, 137 unproven proofs, 63 stale proofs, 46 conflicts at sync; prior snapshot showed 638/137/63/46. These are system-wide point-in-time counts.

## Issue updates in this activation

- Appended the frame pacing measurements, evidence limits, and next discriminating test to `issue-549680e53b26`.
- Appended the zero-NPC server cadence and S1/S2 source-audit cross-check to `issue-8bfc1ca56222`.
- Appended the 2026-11-30 journal size/headroom observation to the pre-existing canonical retention issue `issue-3f776ce60511`.
- Corrected the prior activation's duplicate storage issue `issue-c182417b64c2` with a discussion entry identifying `issue-3f776ce60511` as canonical. No issue or evidence was deleted; no logs were pruned.
- No code, spec, build, test run, or process control occurred in this activation.
