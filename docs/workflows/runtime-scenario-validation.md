# Runtime Scenario Validation

## Purpose

Use the real MiMITA executable and the canonical `events.jsonl` journal to
prove behavior. This workflow prevents a passing synthetic self-test from
being mistaken for working gameplay.

## Required loop

For every behavior change or investigation:

1. Read the specification, architecture owner, relevant changelog,
   regression record, and prior attempts.
2. Trace intent/configuration, action/input, fixed-tick simulation, networking
   where applicable, presentation, and logging. Find the first divergence.
3. Add bounded diagnostics at the existing owner using `StructuredLogger`.
   Records should include the scenario/action, tick, expected state, actual
   state, difference, and reason. Do not add a second file logger.
4. Use the shared checkout's root dev-loop. Agents do not create lanes, invoke
   compilers, or start a second loop. They may request an EXE or candidate
   game-DLL build and an isolated pinned test run through the root dev-loop.
   A saved compiler input still triggers the automatic build.

   ```text
   python devscripts/dev-loop.py --status --json
   python devscripts/dev-loop.py --ensure-running
   python devscripts/dev-loop.py --agent-test --profile <profile> --launch-mode <mode>
   ```

   The agent request records the agent, task/issue, permit, build ID, and run
   ID. One EXE build runs at a time; candidate DLL builds are bounded by PC
   resources. Every queue wait is recorded; an avoidable or over-budget wait
   creates a build-friction issue. Use a pinned `--build-id` /
   `--game-generation` run when you need to test an older or candidate artifact
   while another build is pending. For a whole-game DLL edit, queue its
   required `build-note.py --changes ... --files ...` note before saving. For
   module-only edits, use the documented module activation path and verify its
   generation; do not assume a DLL build includes it.

5. Before launching, verify through one dev-loop status/journal read that the
   published artifact's source generation matches the edited source
   generation and the build state is current. If stale, pending, building, or
   failed, do not use its gameplay as evidence for the edit. A failed
   generation leaves the prior artifact runnable, but that artifact is
   explicitly stale. After current publication, launch the selected mode with
   the root dev-loop, for example TDM mode 41:

   ```text
   python devscripts/dev-loop.py --launch-mode 41 --start-server
   python devscripts/dev-loop.py --list-instances
   ```

   For a second player, add a client with `--start-client --server server-01`.
   Record the immutable artifact ID/SHA-256, executable path, source
   generation, PID, run ID, mode/map, and each instance's exact
   `EVENTS_JSONL_PATH`. Never infer the journal path from an older run.
   If another session must stay open, launch an isolated pair through the
   root CLI instead of replacing the primary run:

   ```text
   python devscripts/dev-loop.py --start-test-run --test-profile tdm-validation --test-launch-mode 41
   python devscripts/dev-loop.py --list-test-runs
   ```

   Use the returned run ID for `--run-id <id> --client client-01 --command
   "..."`, and stop only that run with `--stop-test-run <id>`. These runs pin
   the same published EXE and have separate manifests and per-process
   journals; they do not build a separate executable.
6. Run the actual game or a bounded runtime scenario using the same command,
   input, simulation, network, and presentation owners as normal play. Use
   `--ai-match` for a bounded AI-controlled live TDM match, or send normal
   gameplay input to a specific client through dev-loop `--command` (for
   example `agent.move`, `agent.aim`, or `agent.hold primary <ticks>`). Record
   command delivery and gameplay-owner acceptance; command submission alone
   is not proof of action.
7. Inspect the exact client and server journals named by the run manifest,
   live when practical and after the action. Confirm the changed path was
   reached and locate the first expected/actual mismatch. For networked
   outcomes, compare both sides by run, instance, actor, and tick; a client
   prediction is not a server-confirmed hit until authoritative damage agrees.
   A journal from a different executable, build ID, or run cannot prove this
   change.
8. Adjust only the responsible owner; the root dev-loop rebuilds automatically.
   Once the matching source generation is published, launch that artifact and
   rerun the same scenario. For collision replay, preserve
   divergence evidence through the next human bookmark, then restore the full
   checkpoint and continue; divergence alone is not a stop condition.

## Scenario shape

When behavior needs deterministic timing, use an explicit seed, initial
state, and fixed-tick action schedule. For example:

```text
ticks 1-5: move forward
ticks 6-19: no movement input
ticks 20-25: move right
ticks 26-40: no movement input
```

The scenario must use the real fixed 60 Hz path and record input acceptance,
state before, state after, and final verdict. It must be bounded and exit with
an actionable process status.

## Test policy

As of **2026-11-05 16:45 EST**, per jorj1357, MiMITA prefers **not** to add
synthetic self-tests as the normal way to prove behavior. The preferred method
is **dev-loop trial/error**:

1. implement the behavior at its existing owner;
2. make it compile through the canonical dev loop;
3. publish and run the exact built executable;
4. exercise the real path;
5. inspect the live `events.jsonl` journal;
6. if the journal does not prove the expected result, change the responsible
   owner, rebuild, and repeat until the journal is unambiguous.

`events.jsonl` evidence is the primary acceptance evidence for runtime
behavior. Keep unit/component self-tests only for genuinely isolated logic such
as serialization, hashing, path construction, or a pure mathematical invariant.
Classify those tests explicitly and do not present them as proof that gameplay
or user-visible behavior works.

Every new gameplay change should state which owner event proves it and which
visual check remains. Visual acceptance is a separate claim: if it is not
observed, record an explicit residual instead of closing the work. Do not use a
desktop/window screenshot as visual proof when the game window is hidden,
covered, or headless; use the framebuffer capture contract in
`docs/specs/dev-loop/visual-proof-screenshots.md`.

Do not create a new synthetic test as the first response to a gameplay bug. For
discovering gameplay failures, begin with ordinary live play on the real game
path and inspect the raw `events.jsonl` evidence. Do not make an AI-authored
fixed route or a short scripted scenario the primary proof that general NPC or
collision behavior works. Such a run can only cover the actions and geometry it
deliberately reaches.

## Establish unfamiliar behavior by human play first

For a new feature, novel physics model, or behavior the user says is not yet
working reliably, tests must not define expected behavior by themselves.
First use the real game and let the human exercise the feature. Record the
specific input, surface/world condition, visible result, and the user's
accepted target in the owning specification. Keep bounded events and scopes
for tracing causes and measuring candidate changes, but label a passing
scenario as path/metric evidence only until the user has accepted the actual
behavior.

After the behavior is explicitly accepted in at least three separate human
play sessions across launches/builds, agents may derive narrow regression
checks from the observed cases. Each check must name what it covers; it cannot
claim unseen geometry, controls, workload, or general feel. Keep human review
as a separate acceptance claim, and return to exploratory live play whenever
an implementation change creates materially new behavior or invalidates a
previously accepted case. This maturity rule applies to physics, collision,
AI, portals, dimensional geometry, and other new or emergent behavior; it does
not block automated checks for established behavior.

```text
human discovery -> written observable target -> live adjustment -> repeated
human acceptance -> narrow automated regressions -> continued live review of
new behavior
```

Keep the human review loop focused on one user-visible behavior slice at a
time. After a pass, expose the changed behavior in the live game and record the
human's acceptance or remaining discrepancy before starting another behavior
slice. Independent measurement and diagnostic work may continue in parallel;
this sequencing rule is for behavior changes, not background evidence
collection.

Use a human-recorded route when a person has found a specific spot or action
that should be repeatable. Replay it through the real fixed-tick input and
collision owners to check whether that known failure returns. A recorded route
is a focused regression check, not broad proof: keep an unscripted live run for
behavior the recording did not exercise. A passing run that did not touch the
relevant map feature is `NOT_COVERED`, not a pass. Runtime logs prove only the
paths and events they actually capture; human visual or feel acceptance remains
a separate claim.

AI may observe and analyze ordinary gameplay and use human-recorded routes for
repeat checks. Any fixed setup, route, or assertion must be named in the result
so it is clear which parts were natural play and which were controlled.

## Recorded regressions and optional focused checks

Do not require a library of AI-authored fixed routes as the main collision
validation method. When a human finds a real failure, preserve that human
recording as a versioned route and replay it through the collision path that is
being tested. A route becomes a useful baseline only after its expected result
and relevant map feature have been reviewed.

A human-recorded route or other focused check may assert:

- a required event is present;
- a forbidden event is absent;
- an event field equals or stays within an expected range;
- a bounded journal metric such as unresolved NPC penetration, speed collapse,
  or seam oscillation stays below its accepted limit.

Known intentional exceptions, such as a real wall stop, a freeze, or a scripted
teleport, must be declared in the scenario rather than weakened globally.

Recorded-route checks run on the real executable through the dev loop. The
runner records the build, executable identity, `EVENTS_JSONL_PATH`, recording
identity, assertions, and terminal verdict. A current run fails when a
forbidden event appears, a required event disappears, or a metric leaves its
accepted range. Baseline changes are deliberate and recorded in the changelog.
The analyzer may classify events, but it must not silently excuse a failure or
replace the runtime journal.

For collision debugging, prioritize the human-recorded failure and its exact
map/features. Do not substitute random map selection or an NPC-navigation soak
for replaying the known failure. Report which actors and geometry were reached;
an event or map feature not reached is `NOT_COVERED`, not a pass. Longer
additional human-recorded cases may run in the background while short edit
checks finish; source/build checks and live gameplay evidence remain separate
results.

Complete a run as soon as its decisive runtime result or required coverage is
observed; do not wait out a fixed duration after the result. A fixed duration
does not itself prove the feature was exercised. This workflow uses
event-driven completion without a scenario-level timeout. If the expected event
never arrives, report the run as still waiting until an explicit stop or
process failure; do not convert elapsed time into a pass or a gameplay failure.

## Evidence report

Always separate:

- source/ownership evidence;
- build and executable identity;
- exact `EVENTS_JSONL_PATH`;
- runtime scenario inputs and exit status;
- JSONL records and first divergence or success condition; and
- human visual/multiplayer acceptance, if required.

Runtime evidence is valid for the edit only when the launched server and
client identities match the newly published artifact for the edited source
generation. State `NOT_TESTED` when the build failed or only a stale artifact
could be launched; never relabel an old executable's journal as a pass.

## Record and replay player input

For movement, dash, edge, and weapon-collision investigations, record the real
input once and replay it after a code change:

```text
scenario_startrecord coolplace_edge
# play the exact route normally
scenario_endrecord
scenario_play devscripts/scenarios/user/scenario-YYYYMMDD_HHMMSS-coolplace_edge.jsonl
```

The recording is local-only under `devscripts/scenarios/user/`. Schema 2 also
records client-rendered actor tracks and a merged authoritative server track.
The player auto-restores the recorded start position, aim, weapon, and start
velocity, requires client/server spawn readiness plus matching map, weapon set,
and melee move-set revisions, and runs at fixed 60 Hz.

The server creates temporary Npc-backed proxies for recorded NPCs and remote
players, drives them from the authoritative track, disables normal AI for them,
and leaves live connected humans under their own control. Inspect
`scenario.playback.server_ready`, `scenario.playback.proxy_lifecycle`,
`scenario.contact.query`, `scenario.contact.weapon`, `weapon.contact.result`,
and `server.damage.applied` together to correlate an apparent hit with the
authoritative contact and damage outcome.

In the current legacy player, playback is invalid if readiness times out or
the player diverges by more than 2 m. The runner must treat
`scenario.playback.failed` or an invalid completion as a failed scenario; it
does not snap back. This is current implementation behavior, not the target
collision replay contract above. A checked-in template is
`devscripts/scenarios/recorded_input_playback.example.json`.

Schema 1 recordings remain input-only playable scenarios. Run playback on the
same map, mode, weapon set, and local dev server; with schema 1, NPC and
remote-player state can still differ.

### Collision replay limits and requirements

Human-recorded collision routes are useful because they preserve a real input
sequence and identify the map location where a person saw a problem. They do
not replace natural live gameplay or establish that unvisited geometry works.

For collision debugging, replay must exercise the collision behavior under
investigation. The desired human-recorded trace replays actor inputs/intents
through the shared authoritative movement/collision path; a human or NPC input
source does not select a different collision solver. Replaying recorded actor
transforms as authoritative proxy state does not prove that those actors'
movement or collision solver would produce the same transforms. The report
must identify whether each actor was re-simulated, simulated by live AI, or
followed as a recorded transform. Do not describe transform-follow playback
as collision re-simulation.

The desired collision recording evidence is per fixed server tick and includes
the real inputs/intents, actor identity and lifecycle, authoritative
position/velocity before and after movement, grounded and world-support state,
collision backend, contact identities/normals/penetration, and relevant
containment or recovery results. Recorded positions and velocities are
comparison evidence; playback must not force them onto an actor whose collision
response is being tested. Compare expected and actual outcomes and continue
through the current human bookmark after divergence, retaining the full tick
evidence. Then restore the complete recorded authoritative state at that
bookmark and continue. Never snap an actor back on every tick.

Use both kinds of evidence: a natural live run to discover failures that were
not anticipated, and a human-recorded route to repeat a known failure after a
change. Do not turn one successful recorded route into a claim that all NPCs,
actors, or maps are collision-safe.

## Separate client and server journals

A scenario journal is owned by one client. The server writes its own journal.
Do not accept a live journal containing more than one server owner or more than
one client under the same identity.

Evidence must name:

- the client journal path
- the server journal path, when authority evidence is required
- `run_id`, `server_instance_id`, and `client_instance_id`
- the exact client build
- the exact server build

Server events that the client received may appear in the client journal tagged
`source:"server"`. They are not a substitute for the server journal when
investigating server-only decisions.

## Actor and weapon matrix

A melee, hitscan, projectile, or deathball change is not accepted from one
human-versus-NPC run alone. The validation matrix must cover:

- NPC vs NPC
- NPC vs player
- player vs NPC
- player vs player

and the configured weapon families under local and bad-connection profiles.
Each client records its own journal. The scenario passes only when every client
and the server agree on the authoritative outcome.

## Fast agent test path

Use a warm pinned runtime to make repeated proof practical:

1. Build the candidate EXE or game DLL once.
2. Start a per-agent server/client runtime pinned to that artifact and game
   generation; keep the mode active.
3. Run bounded scenarios and event assertions against the same runtime.
4. Activate a newer pinned candidate at the safe point when the runtime
   supports hot activation; otherwise use a fresh isolated run.
5. Stop only that run or runtime when the decisive event is observed.

The test tool records the exact artifact, game generation/path, run ID, agent,
scenario, and journal. Assertions may require or forbid an event, require a
field value, or bound a metric. A timeout means the expected event did not
arrive; it is never a pass. `--wait-event`/`--require-event` and the existing
scenario command surface should be the normal completion mechanism rather than
fixed sleeps.

Fast evidence is not weaker evidence: it still uses the real fixed-tick path,
the real network path, and the exact pinned executable's journal. A build or
unit test cannot replace it.

## Evidence classes

| Change | Required proof |
|---|---|
| Gameplay or network behavior | pinned client/server `events.jsonl` showing the expected event, fields, and absence of forbidden behavior |
| Config/hot-reload behavior | config apply event plus the owning runtime event |
| Build/test tooling | focused tooling test and one real run of the new path |
| Documentation only | diff/doc check and links; no fabricated gameplay event |

Build success is compilation and linking only. Human visual or feel acceptance
is a separate claim.

## Agent live performance loop

1. Reuse or add a dev-loop profile and isolated scenario for the reported mode, map and workload. Explain the scenario before launching it.
2. Run it through the root dev-loop against a pinned published artifact. Keep the window visible by default without stealing focus.
3. Enable the client AI with `player_control ai`. Restore human control at the end. Verify the controller actually emitted actions.
4. Read the server and client journals for the same run. Compare expected budgets with actual tick production in wall time, tick durations, frame-time percentiles, and pose changes. Report missing evidence and identity mismatches.
5. Find the first stage that deviates. Make one evidence-backed change through the owning system, then build through the approved root dev-loop path if needed.
6. Repeat the same workload on the new pinned artifact. Add or extend scenario assertions for the observed failure and retain regression coverage. Report before and after measurements and leave human visual acceptance open.

The `tdm-projectile-performance` profile and `tdm_projectile_performance_v1` scenario provide a starting point. A short run checks timing bounds; full acceptance requires the duration and budgets in the owning performance specs. Missing events mean the check is unproven.
