# MiMITA Scientific Development Process Audit

**Window:** 2026-12-04 00:00 UTC through 2026-12-10 23:59 UTC  
**Audit context:** `ctx-e284bce1e2f3`  
**Scope:** shared coordination brain, issue/evidence ledgers, repository docs and history, build telemetry, scenario definitions, and retained runtime journals.

## Executive finding

The operation has many pieces of a scientific workflow: creator requests are copied into the shared brain, issues retain hypotheses and attempts, scenarios can launch isolated headless runs, and runtime proofs can pin build and journal identities. In this audit window, those records do not yet join into a reliable request → hypothesis → controlled run → causal result → verified correction chain. The current records support a defensible audit of some requests, attempts, builds, and one measured rear-wheel behavior, but not a complete efficiency calculation.

The first requested cross-simulator experiment is **not complete**. We have a repeatable MiMITA scenario and useful production journal observations, but no local RocketGPU full-state recordings, RocketGPU runtime, catSim module, or built RocketSim executable. Two headless capture attempts stopped before launching because the dev-loop control endpoint was unavailable. No simulated state was corrected from reference data, and no physics source was changed. The comparison therefore has no measured divergence yet.

## Creator requests and agent interpretation

The user-origin brain ledger contains **969 contexts** in the window, each with a unique `source_ref`. **264 contexts (27.2%)** are linked to a canonical issue; **705 (72.8%)** are not. Context source labels are not a clean author boundary: many `source_agent=opencode` entries contain automation or agent prompts. The raw 969 is a count of stored user-source contexts, not a verified count of distinct creator requirements.

There are **73 issues recorded with source `user`** in the window: 21 bugs, 7 build-friction, 23 capability, 3 feature, 14 improvement, 2 performance, and 3 tech-debt issues. These counts distinguish human-reported issues from the 95 dev-loop build-friction records and other automatically generated rows. They do not mean all 73 are separate underlying requests; duplicates and follow-up reports exist.

For Rocket League / vehicles, the durable creator asks visible in the brain and issue records include: rear-wheel landings should settle naturally without a bounce; investigate wheel-only grip and sticky force; improve wheel contact at wall transitions; eliminate contact/render disagreements and unexplained damage; preserve a previously good driving feel while making small controlled changes. Those were translated into issue families around vehicle handling, the `vehicle.landing` event cadence, wall contact, cart contact, ball contact, and unexplained damage. The scenario suite tests one narrow nose-down drop and final upright rest; it does not encode all of the creator's requested driving feel or establish parity with the game.

Other repeated areas in the linked creator context include RPG and payload scope, autonomous-agent/issue intake, performance targets (240 FPS / 60 Hz), networking join reliability, NPC movement, and avatar/camera presentation. Repeat counts should be treated as lower bounds by issue, not a count of every semantic mention: broad issues combine distinct asks, and many contexts remain unlinked.

## References agents had available

The tracked Rocket League parity documents point to RocketSim at commit `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`, Bullet 3.24, and Psyonix's GDC physics talk; the local parity plan also includes Wikipedia as a secondary overview. The repo's checked-in RocketSim reference is documentation, while source lives in `C:\mimita-reference\rocketsim`. The source checkout has no built executable or library. No checked-in evidence found in this audit showed a prior agent using RocketGPU or catSim.

For this audit's proposed experiment, official project pages were consulted:

- RocketGPU full-state suite: <https://github.com/thecosmicskye/RocketGPU-fullstate-suite>
- RocketGPU: <https://github.com/thecosmicskye/RocketGPU>
- catSim: <https://github.com/adventure-gpt/catsim-public>
- RocketSim: <https://github.com/ZealanL/RocketSim>

The full-state suite README describes 147 recordings and, for v3, 13,930,650 body ticks across 25,622 segments. It reports RocketGPU at 100% exactness and RocketSim v3 at 4.0048% exact body ticks / 86.514% segment pass. These are the suite authors' reported external results, not MiMITA results. It describes full-state records with per-tick controls, state, wheel contact and (for RocketGPU) collision manifolds/timers. catSim's README describes a differential replay and reports roughly half RocketSim v3's speed; this is also an author claim. RocketSim describes itself as a fast standalone simulation and says it is not perfectly accurate. These references support using aligned full states and inputs; they do not establish MiMITA's performance or parity.

The local environment check found no `RocketGPU`, `catsim`, or `rocketsim` Python modules, no RocketGPU/catSim data directories, and no compiled RocketSim executable or library. `gh release list` could not connect to `api.github.com`. The RocketGPU data packages are described upstream as large downloads. Thus the references were researched, but external reference data and simulators were not executed here.

## Hypotheses, experiments, and changes

| Work | Hypothesis / expectation | Actual observation | Causal status |
|---|---|---|---|
| Existing `rocket_landing_rear_wheels_v1` scenario | A 4 m drop with 25° nose-down setup should produce landing and settle upright on all wheels without a rebound event. | Existing run `20261210_185955`, game DLL generation 1191, produced `vehicle.landing` at server tick 952 with wheel mask 15 and up-dot 0.999962; `vehicle.rest` at tick 978 with wheel mask 15, speed 0, and up-dot 0.999954. That is 26 server ticks from this landing event to rest. No `vehicle.physics.tick` events appear in this journal. The scenario also reported a landing at tick 20 from the earlier setup/entry, which can satisfy a generic event-presence assertion before the drop. | Confirms this run reached a four-wheel upright rest. It does **not** establish no intervening bounce, tick-by-tick solver parity, or that a code change caused the behavior. The event-presence assertion is not specific to the intended drop. |
| Prior rear-wheel scenario history | Scenario passes should indicate stable behavior. | Nine retained attempts: two failures due to missing `vehicle.landing`, followed by seven passing generations 1144, 1145, 1146, 1154, 1157, 1166, and 1191. | Pass/fail shows the scenario/event path became observable across later generations. No joined evidence attributes the change to one code correction; the test is not a controlled before/after comparison. |
| New scientific headless capture (attempted twice) | Reuse the scenario and assert the intended drop's all-wheel landing and no bounce in isolated headless mode. | Both dev-loop attempts returned “no control endpoint”; watchdog recovery ran, but neither scenario launched and no new journal/result exists. A temporary logger change made for the first attempt was restored. Final process discovery showed no game process. | No experiment ran; no outcome or causal claim. |
| External first experiment | With an identical full starting state and tick inputs, run RocketGPU, catSim, RocketSim, and MiMITA independently; compare every tick and locate the first meaningful divergence. | Required full-state recordings and three external runtimes are absent locally; no comparison was executed. | Not testable in this environment. No reference state was injected or used to correct a prediction. |

No implementation change in this audit was causally justified or made. The earliest known issue around missed `vehicle.landing` detection has 18 attempt records and 6 linked build requests, but its records alone do not establish one successful correction per build or a controlled causal chain. The issue's own title attributes the symptom to 30-tick telemetry cadence; that is the issue hypothesis, not a finding made by this audit.

## Measurements

| Measure | Audit result | Interpretation / limitation |
|---|---:|---|
| Request-to-verified-result | **Not computable across issues.** One explicit example: `issue-d1f8fbc9e984` first recorded at 2026-12-10 16:00:25.433Z has a proven issue-evidence record at 16:42:16.502Z: 41m 51s. | The issue/evidence ledger contains only seven issues with proven `issue_evidence` rows during the window; only one is in the user-origin bug/performance subset. Runtime task proofs (110 records, 87 distinct tasks) are not joined to the 23 user-origin bug/performance issues through `issue_tasks`. This prevents a representative latency distribution. |
| Human interventions per issue | **Not instrumented.** | Creator messages can be counted, but records do not distinguish a clarification, acceptance, manual action, or intervention from ordinary context. |
| Repeated mentions per issue | 969 user-source contexts; 264 linked (27.2%), 705 unlinked (72.8%). | Per-issue repeats are computable only for linked contexts, and some source entries are agent-prompt contamination. For example, linked contexts report repeated RL physics and general RL backlog discussions, but broad issue grouping can merge requests. |
| Build attempts per successful correction | **Not computable.** | 258 build requests: 129 published, 82 failed, 17 rejected, 17 superseded, 13 proposed. Published is not equivalent to a successful correction; issue IDs are missing on most requests (the status rows collectively reference only 16 distinct issues), and correction IDs are not joined to a verified behavior outcome. |
| Reproducible scenarios | **No defensible percentage.** | The repo has scenario definitions, including the RL gold suite, but issue records do not consistently reference a scenario ID. A path/string search would undercount scenario coverage and misclassify broad scenario files. |
| Confirmed causal evidence | **No defensible percentage.** | 20 proven evidence records cover 11 issue IDs across integration/unit proof tables; `issue_evidence.scenario_passed` is false/zero in all rows even where `result=proven`, so the field does not reliably convey the result. Evidence presence is not causal proof. |
| Durable regression tests | **No defensible percentage.** | Scenario files and task proofs exist, but issue-to-scenario and issue-to-regression links are inconsistent. Proof records establish some runs, not necessarily a retained regression gate. |
| Headless simulation throughput | **Not measured.** | The new attempts did not launch. Existing run `20261210_185955` covered server ticks 0–1162 in 13.273 s wall time (~87.6 ticks/s) but it was not a pinned headless benchmark, includes startup and scripted waits, and the scenario requested visible mode. This is not reported as simulation throughput. |
| Time in compile / investigate / implement / verify | **Not measurable from work phases.** | In 699 work sessions, 679 are done and 21 active; the phase ledger has 700 entries, all named `received`, totaling 6,666,014,014 ms. That duration is invalid for effort allocation and likely spans session lifetime rather than a measured work phase. Build resource samples exist, but they are not a complete, reliably joined compile-time ledger. |

Build request `expected_seconds` sum to 117,095 seconds across all statuses, but these are estimates, not observed compile time. Resource telemetry JSON captures duration and host load for sampled build attempts; it does not provide a clean compile-vs-link total for the audit window. Do not use it as time spent compiling.

### Repeated reports and work focus

Creator-linked contexts repeatedly return to Rocket League vehicle physics and parity, broad RL issue backlogs, payload cart contact/pathing, AI agent intake and issue memory, performance targets, and live avatar/camera behavior. In particular, the repo records **18 attempts / 6 build requests** for missed landing-event detection and **6 attempts / 2 builds** for wheel contact loss at the floor-to-wall transition. Those counts describe recorded work, not six or two completed fixes. This is the kind of repetition the current event/issue system captures but cannot yet explain as resolved, regressed, or still open at a glance.

## Headless throughput and parallel benchmark

No controlled headless throughput or parallel-run benchmark was executed. The production scenario runner supports isolated headless scenarios, but the dev-loop control endpoint failure prevented this run. A future benchmark should pin the exact EXE and DLL generation, start 1/2/4 identical isolated instances, execute a fixed number of ticks without wall-clock scenario waits, and report simulated ticks per wall second, CPU per logical processor, memory, and outcome hashes. Current scenario actions include real-time delays, so they cannot be removed while claiming an identical experiment until the runner exposes tick-bounded waits or an equivalent deterministic step control.

## First experiment: exact next protocol

1. Acquire the RocketGPU full-state release data and exact version/recording metadata; pin file hashes and licenses. Keep a single chosen rear-wheel landing segment as the reproduction case and a second segment as a control.
2. Confirm all engines can load the same initial full state and per-tick controls. Align coordinate system, units, 120 Hz tick boundaries, map collision mesh, wheel collision, and state fields. Record unsupported fields instead of silently defaulting them.
3. Run each engine from that initial state independently. Feed only the recorded control inputs. Never overwrite the predicted position/velocity/orientation with reference state during continuous prediction. A separate tick-by-tick reset/replay can be used only as a diagnostic, clearly separated from continuous prediction.
4. Emit per-tick state and contact rows to JSONL: position, linear/angular velocity, orientation, wheel contacts and compression, support normal, collision/manifold, impulses, and solver/timer state where exposed. Hash input and output rows.
5. Compare every tick and identify the first divergence beyond documented numeric tolerance. At that tick, report per-field deltas and the earliest owner-level mechanism that differs (contact generation, suspension, friction, impulses, integration, or state update). Do not tune from final-frame error alone.
6. Benchmark serial and parallel independent replay after correctness is established. Parallelism must not alter each engine's deterministic trajectory; report throughput and resource cost separately from parity.

The existing `rocket_landing_rear_wheels_v1` is a starting input, not yet the shared cross-engine fixture: it sets pose through `va_pose`, lacks full initial velocity/angular/contact state and per-tick controls, uses real-time delays, and does not persist complete solver state. Reuse it as the scenario name/intent, then add a fixture only after the full-state source is available and the spec owners agree on field mapping. The current detailed trace is disabled; per-tick vehicle trace is high-volume and should be captured only for the bounded segment.

## Telemetry required to answer this audit next week

1. Give every creator request a stable request ID and link it to one or more issues; record linked/unlinked state, semantic match confidence, and repeat count without rewriting the verbatim request.
2. Add append-only lifecycle timestamps per issue/task: received, triaged, hypothesis recorded, scenario prepared, run started/ended, first causal evidence, implementation saved, build started/finished, runtime proof, human acceptance/rejection. Store actor and immutable IDs.
3. Tie each build request to exact change-set/correction ID, paths/hash, request issue(s), attempt outcome, compile/link durations, queue time, and later runtime proof. `published` must remain distinct from “behavior fixed.”
4. Store scenario ID/version/hash and reference data ID/hash in issue proof. Store complete scenario result including assertion name, event cursor, run ID, EXE/DLL IDs, mode, actual elapsed seconds, simulated ticks, and headless/visible mode.
5. Make causal claims explicit: predeclared hypothesis, expected signature, observed result, competing hypotheses excluded, and code path/owner. A passing scenario alone is verification, not causal attribution.
6. Record human interventions as event types (clarification, decision, acceptance, rejection, manual runtime action), so intervention counts can be measured without inferring them from messages.
7. Record work phase transitions with monotonic start/end clocks and event-triggered duration closure. The current all-`received` phase rows cannot support time accounting.
8. Add a bounded headless benchmark command with deterministic tick budget, repeat count, parallelism level, throughput, CPU/memory, output state hash, and pinned build identity.

## Audit decision and falsifiable next check

**Decision:** preserve the current rear-wheel scenario as a useful MiMITA behavior smoke scenario, but do not call its pass a cross-simulator physics result or causal correction. The next claim of parity requires the same complete initial state and per-tick controls in every engine, zero reference-state corrections during each continuous prediction, a first-divergence report, and a pinned run artifact.

**Falsifiable check:** when the dataset and runtimes are present, run a selected full-state recording through all four engines; the report must contain one row per reference tick, matching tick counts, no state injection after initial tick, a first-divergence tick (or all ticks within stated tolerances), and serial/parallel throughput. Until then, the cross-simulator parity result remains “not measured.”

## Follow-up: official recording acquisition route (2026-12-10)

### Connectivity diagnosis

- `gh release view v3 --repo thecosmicskye/RocketGPU-fullstate-suite --json assets` failed with “error connecting to api.github.com / check your internet connection.”
- `curl.exe -I` to the official v3 release asset failed with `curl: (6) Could not resolve host: github.com`.
- Python `getaddrinfo` failed with Windows error 11001 for `github.com`, `api.github.com`, `raw.githubusercontent.com`, `release-assets.githubusercontent.com`, `objects.githubusercontent.com`, and unrelated `example.com` / `www.google.com`. No HTTPS proxy is configured in the shell environment.
- The connected GitHub read service successfully returned release API metadata and repository text files. The official release page loaded in the in-app browser, but a browser download attempt returned no retrievable path within the UI tool timeout. Firefox app access timed out at its approval handoff.

**Conclusion:** evidence points to shell-environment DNS/network isolation, not a `gh`-only defect or a GitHub API-only failure. The connected GitHub service can read API metadata; the asset CDN transfer is not available from shell DNS, and the GitHub connector rejects binary downloads. The browser route was attempted but has not produced a local file. We have not verified whether the official release CDN itself is unavailable from a normally networked host.

### Smallest practical release set identified

The official v3 asset is `fullstate-suite-v3.tar` (878,388,736 bytes; SHA-256 `b9714966e50b8c5af31b943a9648e4548893bd367855f7c69e60a3db5dbbfd0e`). It contains the primary per-tick `truth` trajectories and full-start-state recording files. The v5 asset is `fullstate-suite-v5.tar` (54,786,048 bytes; SHA-256 `c28a2d59253a50eda80e8b47d4ced35dbb65bea8b22d7b671ed2f7b73f9a527d`). v5 replaces nine `.api.npz` files for `ts1_3v3_b`, `u01`, `u03`, `u05`, `u06`, `u08`, `u09`, `u11`, and `u12` with corrected game/RLBot tick alignment. Together, v3+v5 are 933,174,784 bytes (about 890 MiB). This is the smallest **candidate** core-plus-wheel-contact set found in the official release chain; it is not yet known whether those nine recordings include both landing orders. If not, v4 supplies `.api.npz` contact records for every recording (827,474,944 bytes; SHA-256 `629aeb2472705e5934679fa4af4181ba8ad741981760630216e7c64d42d58361`) and becomes necessary for wider search.

The candidate data files can be checksummed against the official repository `data.sha256`. Manifest and README text were retrieved through the connected GitHub read API; no archive bytes or per-tick recording values were retrieved. Therefore no landing was identified or measured in this follow-up.

### Transfer needed to continue

The current work environment cannot resolve any public DNS names, and its repository connector does not transfer binary release assets. To continue without waiting for network-policy changes, place these official release assets in `.dev/rocketgpu-recording-inspect/inputs/`:

1. `fullstate-suite-v3.tar`
2. `fullstate-suite-v5.tar`

The pair lets the next pass inspect the nine corrected API-contact recordings first. If neither front-then-rear nor rear-then-front examples are present, add `fullstate-suite-v4.tar` and search the full recording set. No physics engine builds are needed to perform this data inspection.
