2026 11 17 0917 jorj 

" look at performance issues to see what the problem is and use events.jsonl data from the performance issues to implement fixes, trial/error, like do this loop over and over until we are at 240fps 99.99% of the time and server is 60hz or like 59.9-60.1hz 99.99% of the time
look at events.jsonl for errors/logs, use that info to make a code change, make code change and get it to build/load live int he exe , no cold rebuild ideally, then repeat until goal is met"

2026 11 05 1237

1. put code into the game
2. it compiles
3. start mimita.exe into a gamemode
4. do the functiosn we are building
5. observe evidence from events.jsonl on that .exe 
if good result, consider good enough, e.g. we want to jump, we code jumping, do a jump, events.jsonl shows jumpheld = true, and velocity increse, and grounded=false, etc, a lot of evidence that its working, ogod enough
if its not working, trial/error, repeat this over and overuntil it works and events.jsonl proves it

2026 10 22 1645
"
idk can u explain simpler  how do we make it so we have totally evidence on what is making the issues happen  
like its ver unlikely or  beuond a reasonable doub tthat for example  
file A at line 532  a function is running like 999 times every frame  and thts making these issues etc i want to get that specific "

2026 10 17 1236 jorj todo make htis doc better
like
the way i did networking doc was like AI asks me like 50 questins
then it turns it into like 100 sections of stuff 
then i read it and edit like nooo i meant this with that, i meant  that with this 
then its prett much good now start implement
need to do that with this docuemnt bci think its a little messy
but 
then again im not sure it seems to be fine idk idk IDK IDK IDK 

2026 10 13 1933 jorj:
"explain  to me the 

cle problem the spec described. I’m stopping only those identified dev-loop daemons through their own control sockets, then I’ll start one fresh daemon so the scenario and journal have an unambiguous execu

explain to m e why this happens and how we coudl make it stop ahppenign  
C:\mimita-v9\docs\specs\dev-loop\dev-loop.md like u can prob just  put direct in to here like a super specific specification to ensure that the script , if its running, its just running, it doenst get closed, mimtia exe can launch but the script doenst just  disappear or close like how it does right n ow , its just open, only 1 daemon and then it just sticks to being open and it doesnt die so quickly so the dev loop is just running consatntly, so AI can use that to  send commands into the gamae. like mimtia.exe can open with no dev loop script but  if tahts not open then its not good, idk, need a way to  ensure that the sript gets auto launched so that if AI is working on teh game then it uses that script for like sending commands  and confirming we're on the right build and agree on time etc "

also this 2026 10 13 1937: "The delay field did not appear in the live journal because the already-running daemon had the old Python code loaded. This is exactly the stale-live-loop class of failure the logging spec warns about. I’m restarting the existing dev-loop through its control path, then I’ll rerun against a new journal so the queue timing and build identity are unambiguous."

from AI, so , we need a way to edit the script, rebuild it, and it does not disappear, it just relaunches itself , bc thats how we buidl faster we dont use  the build scripts every time we just let this run and it builds automatically, as well as l etting AI run commands to test the game 

2026 10 13 1945 also the dev loop "d into that actual movement owner now, then I’ll rebuild through the persistent dev loop and verify movement plus walking animation in the live journal." - i dont seee the dev loop in the windows task bar its nto there iw ant to be able to see it and watch AI running moevment commands there too 

## Open problem notes from 2026-10-13

The unresolved user problem is not “add more command names.” It is to define
one reliable path through which an AI can send a command to one already-running
MiMITA client, prove that the client received it, prove that the normal gameplay
owner applied it, and keep the dev-loop daemon available long enough to collect
the result.

The desired user-facing shape is one script, not a second gameplay controller:

```text
python devscripts/dev-loop.py --command "agent.move 1 0 120"
python devscripts/dev-loop.py --scenario-file C:\mimita-v9\devscripts\scenarios\readmewhat.md
```

Those command-line forms are target contracts for the implementation plan
below. They are not currently implemented merely because the game recognizes
`agent.move` or because a launch mode contains `--startup-command`.

<!-- Original investigation notes retained below. -->
2026 10 13 1915 jorj todo - 
how come the dev loop closes? we need to ensure that it starts and it si running like all the time when doing AI tests

also, how does teh agent.move  and agent.aim etc work?
how does AI send the inputs  to the game and then how can i verify and watchthat happen? in tests recently i watched it and i saw the cmds but it didnt run the commands so idk 

need to make it so AI has a clear path, prob thru the dev-loop.py thing, like
but not sure? bc its like kinda heavy of a script and is logging things all the time so idk 
maybe one python script for AI to use the commands with? that works with dev loop py?
id like to just keep it all in the 1 script tho , so AI can just  do like 
dev-loop.py --command "agent.move" 
stuff like that
or maybe like putting all the  moves u want to do in a .json smoewhere, so its just running that json so ai doesnt ahve to make it up as it goes

// 2026-10-13T20:00:00Z
/* purpose
* define the exact behavior of the MiMITA development orchestration loop
* give humans and AI contributors one contract for build, publish, launch,
  process lifetime, diagnostics, and runtime evidence
* make script/specification mismatches explicit and testable
* this file DOES NOT define gameplay, physics, networking, or rendering behavior
* this file DOES NOT replace the canonical build, logging, terminal-command,
  runtime-validation, or task-completion documents
* this file DOES NOT authorize killing arbitrary user-owned game/server processes
*/

# MiMITA development loop

## 1. Purpose and outcome

The development loop's **priority 1 job** is to reduce the time between a saved
change and trying that change in MiMITA. It stays available and records saved
compiler inputs into a visible pending batch. The default Mode 3 policy does
not compile on save; the root coordinator seals the ready batch with one
explicit dev-loop request, then the loop builds and reports progress. Mode 1
automatic-on-save remains an explicit fallback. The loop is an orchestration
tool, not a second game implementation.

The loop owns this sequence:

```text
observe source change
 -> record a pending source batch
 -> wait for explicit coordinator seal
 -> queue one build wave
 -> invoke the canonical build system
 -> publish an immutable, UTC-identified build artifact
 -> report build identity and result
 -> on explicit launch request, select the newest valid artifact
 -> reconcile only identifiable dev-loop processes
 -> launch the matching server/client pair
 -> capture version, process, journal, and readiness evidence
 -> expose status and controlled lifecycle actions
```

The desired developer experience is:

1. A source edit is detected without requiring manual build commands.
2. The current runtime is not interrupted merely because a file changed.
3. A failed build is visible; the last successfully published artifact remains
   available for an explicit launch, with its source age clearly shown.
4. A successful build receives a unique UTC timestamp ID and executable hash.
5. An explicit launch request immediately uses the last successfully published
   verified build, even while a newer build is pending or running.
6. A server and client never silently use different build identities.
7. Stale dev-loop servers cannot remain the authoritative server for a newer
   client.
8. The exact executable and shared `events.jsonl` path are known before runtime
   claims are made.
9. Headless operation hides windows and consoles but does not pretend to solve
   Windows network permission policy.

## 2. Authority and terminology

The canonical entry point is:

```text
python devscripts/dev-loop.py
```

The loop delegates compilation and linking to `build.py build-only`. It does
not duplicate dependency tracking, compilation, linking, gameplay, or server
authority.

Definitions:

| Term | Required meaning |
|---|---|
| source generation | Monotonically increasing loop-local count of detected input changes. |
| artifact ID | UTC ISO 8601 timestamp with microseconds, such as `2026-11-03T14:05:27.123456Z`. |
| published build | `.dev/builds/<UTC timestamp folder>/mimita.exe` plus copied runtime files and `build-identity.json`. The Windows-safe folder replaces timestamp colons with hyphens. |
| valid build | Published artifact with a real runnable PE executable and complete identity information. |
| current build | Valid build produced from the loop's latest source generation. |
| stale build | Previously published build that has not been proven against the current source generation. |
| build identity | At minimum artifact ID, combined artifact ID and SHA-256 build ID, executable path, source generation, and source snapshot metadata. |
| dev-loop server | A server launched by this loop and marked with the dev-loop process/environment identity. |
| unrelated process | A process not provably launched by this loop for this checkout and run. |
| launch request | Explicit `[1]`, control request `launch`, or an equivalent documented user action. |
| runtime evidence | Fresh output from the selected executable and its live shared `events.jsonl`; build output alone is not runtime evidence. |

The following are separate claims and must never be conflated:

- build compiled and linked;
- artifact was published;
- server/client started;
- server/client used the same build;
- the expected journal path was used;
- the scenario reached the expected state;
- a human accepted visual, gameplay, audio, or multiplayer behavior.

## 3. Does not and safety invariants

The loop must not:

- kill every process named `mimita.exe`, `mimita*.exe`, or `python.exe`;
- terminate an unrelated or user-owned server because its executable is old;
- replace a healthy external server merely because the client exited;
- launch a stale artifact after a source change;
- launch a client against a server with a different build identity;
- automatically approve, dismiss, or interact with a Windows Firewall consent dialog;
- treat a hidden console or hidden game window as proof that firewall permission exists;
- create a competing dev-loop daemon for the same checkout;
- launch a second server on a conflicting bind/port without recording the conflict;
- call a build, unit test, or `--versioninfo` result gameplay acceptance;
- create a second unmanaged diagnostic log file.

The loop may terminate a process only when all of the following are true:

1. the loop launched or explicitly adopted the process through a documented
   control action;
2. the process has a matching checkout/run ownership marker or an equivalent
   verified identity;
3. the reason is a controlled lifecycle operation, build identity replacement,
   launch-configuration replacement, or explicit server-stop request;
4. the action, target PID, executable, build identity, reason, and result are
   recorded.

If ownership cannot be proven, the loop must stop and report
`NEEDS_USER_ACTION`.

An explicit press of the dashboard's **Launch latest stable MiMITA.exe** button
is a user-authorized replacement action for client processes whose resolved
`mimita.exe` path is inside this checkout. The button closes the existing
clients and immediately starts one fresh client from the latest valid
published build, without waiting for a new build; **Build** is the separate
build action. It cancels any deferred launch-after-build request. The button
retains a healthy server that matches the selected build and launch
configuration; the normal server replacement rules apply when it does not
match. Before stopping a client, the loop verifies its PID, executable path,
process start identity, and that it is not a server; it records the target and
result, then confirms no same-checkout client remains. This authorization does
not include executables from another checkout or processes whose identity
cannot be verified. A failed scan or incomplete cleanup stops the launch and
reports the reason. **Start client** remains the control for adding clients to
a running server.

## 3.1 AI runtime reuse contract (2026-11-05)

An AI agent must first discover and reuse the dev loop and game processes that
already exist. It must not start a second daemon, a second watchdog, or a
competing client/server pair for the same checkout.

Required discovery order:

```text
python devscripts/dev-loop.py --status
python devscripts/dev-loop.py --list-instances
Get-CimInstance Win32_Process -Filter "Name='mimita.exe'"
```

Rules:

1. If a daemon/dashboard control endpoint responds, use it.
2. If a healthy server/client pair exists, reuse it.
3. If the pair is on an older artifact, report the build mismatch and use the
   loop's normal replacement path; do not kill an unrelated user-owned process.
4. Run gameplay commands through the existing loop with
   `python devscripts/dev-loop.py --command "<command>"`.
5. If the loop is building, keep the existing process alive and continue with
   available status/commands. Do not start another loop to bypass the build.
6. A user-owned `mimita.exe` that the loop did not launch is inspected for
   journal evidence only. Its process must not be stopped, replaced, or
   repurposed without explicit user approval.
7. If no control endpoint exists, start the single canonical loop; after that,
   every later action reuses it.

This contract is about runtime ownership. It does not change the requirement
that gameplay evidence comes from the exact running artifact's `events.jsonl`.

## 3.2 Human-visible dashboard and AI command transcript (2026-11-05)

The dashboard is the human's always-visible window into the loop.

- The main checkout's single coordinator dashboard is the live view for the
  main loop and registered lanes. Main-checkout entry points reuse it or start
  it if absent. Lane entry points never start a dashboard. Commands update the
  view through each daemon's status and journal data; they do not raise another
  window.
- The dashboard's existing bottom output/log pane must show every command the
  AI sends, in order, with a timestamp and result. Minimum record:
  `YYYY-MM-DDTHH:MM:SS.sssZ | AI | target instance | command | result`.
- The same command records must also be written to the loop journal and remain
  readable from the status view after the command finishes.
- The AI must not hide the dashboard, must not open a second dashboard, and must
  not move the loop to a headless-only mode while the human is watching.
- If the human minimizes the dashboard, the loop keeps running; the AI does not
  close or recreate it.

### 3.3 Launch identity confirmation (2026-11-05)

Before and after every launch, status must expose the effective launch values,
not only the artifact build ID:

- launch mode number and name,
- map id,
- community mode id (`--mode`),
- gamemode JSON id (`--gamemode`),
- weapon set id and source (explicit/profile/gamemode default),
- NPC count and enabled flag,
- server/client PIDs and journals.

`--status`, `--list-instances`, the dashboard, and the launch journal must show
these values. A launch whose effective mode/gamemode/map does not match the
requested profile is a launch-identity failure and must be reported as
`NEEDS_USER_ACTION`; the AI must not claim that it launched the requested mode.

For Vehicle Arena the expected identity is:

```text
map=arena1
mode=vehicle_arena
gamemode=vehicle_arena
weapon_set=1
npcs=0
```

The AI must run `--status` after launch and confirm those values before running
gameplay commands. A correct map id alone is not proof of the correct mode or
weapon set.

## 4. Inputs and configuration

The loop reads its profile and launch-mode configuration through the existing
dev-loop configuration path. A profile may define the map, game mode, server
bind, NPC count, client name, server name, visibility policy, and selected
launch mode.

Launch-mode configuration may add server/client arguments, but it must not
silently override the loop's identity, journal, ownership, or safety
arguments. Effective arguments must be retained in status and launch events.

Configuration changes follow the same source-generation/build rules as code
changes when they affect the executable or launch behavior. A changed launch
mode or effective server configuration invalidates an existing incompatible
server even if its executable build ID is current.

## 5. Source watching and build state machine

The loop watches the complete build-input inventory below. A saved change to a
watched build input must be noticed automatically and start the incremental
build pipeline without a separate `build_agent.py` or manual build request.
The watcher may use a short debounce so an editor's temporary write and quick
follow-up saves become one build. It must not wait for the current build to
finish before accepting changes, status requests, launch requests, or control
commands. It serializes compiler/linker work, then queues one follow-up build
for the newest source generation if inputs changed during the active build.
Every source owned by a catalog module is excluded from the EXE source list and
from this cold-build watch. The authoritative ownership set comes from
`config/modules/modules.json`, not a filename suffix: `build.py`,
`devscripts/dev-loop.py`, and `devscripts/module-build-worker.py` all consume
`devscripts/module_ownership.py`. The running `ModuleHost` watches those
sources, builds immutable DLL generations, and activates them at their safe
boundary. Shared headers and host sources remain cold-build inputs. A source
listed in a module's `shared_with_host` migration list stays in the EXE only
until its host bridge replaces it, and the audit reports it as a pending
extraction. Module builds use the module's `optimize` flag (default `-O2`) so
hot collision and movement code is not silently compiled slower than the host.
At most two independent module workers may compile at once; repeated edits to
one module coalesce into its next generation. A module worker never replaces a
loaded DLL.

Modules marked `shared: true` in the catalog publish their active and target
module-set hash to
`build/modules/agreement/<run_id>/<instance_id>.json`. A shared candidate waits
until every fresh peer target hash matches; stale peer files (older than 10s)
do not block a lone process. Activation happens only outside an executing fixed
tick. This is the same-checkout dev-loop agreement path; remote clients still
need the reserved network generation handshake before shared rules can switch
across machines.

### Build authority and agent lanes

The dev-loop is the only EXE builder. The running game's `ModuleHost` is the
only module builder for module-owned sources. Agents never invoke `build.py`,
`module-build-worker.py`, a build request, or a compiler directly; they use the
root dev-loop's status and control interface. The authoritative workflow is
[`agent-lanes-build-authority.md`](agent-lanes-build-authority.md).

Mode 3 shared-checkout batch triggering is the active default. Mode 2 lanes are
retired for normal work. Do not create or start lanes; preserve existing lane
files while their edits are reviewed. Only the root dev-loop should watch and
build the shared checkout. `MIMITA_BUILD_TRIGGER_MODE=auto` selects the Mode 1
automatic-on-save fallback for the daemon process; the default is `batch`.

The EXE scheduler lock ensures one EXE build at a time and protects shared
build outputs; it is a safety guard, not a build request. The root dev-loop
coalesces saved compiler inputs into a pending batch. The root coordinator
confirms readiness and seals it with `python devscripts/dev-loop.py --request
batch-build`; existing explicit `build` or `game-dll` requests also seal the
pending batch. A save alone never queues a native build in the default mode.

On daemon startup, an existing artifact is marked unverified but does not queue
a build by itself. A saved compiler-input change creates a pending Mode 3 batch.
An explicit batch/build request seals that work; an explicit launch request may
also queue validation when the artifact is stale. If no valid artifact exists,
the initial build is queued so the loop has something it can launch. This keeps
a stale artifact from being silently launched while avoiding a compile solely
because the daemon restarted.

Approved agent game-DLL requests submitted to the root dev-loop are persisted
as `queued` work. If CPU exceeds 90% or available RAM falls below 1024 MB, the
loop leaves them queued and automatically dispatches after two consecutive
healthy samples. Resource sampling runs off the orchestration thread; unknown
readings fail closed. Queued requests are restored from the coordination brain
after daemon restart. Status changes to `building` only when the worker starts.

### Per-agent runtimes (shared source, one build)

All agents edit the same checkout and the root dev-loop remains the only builder.
To test independent workloads without duplicating source, each agent launches its
own runtime from the same published EXE and a pinned game-DLL generation:

```powershell
python devscripts/dev-loop.py --request start-runtime --runtime <id> `
  --runtime-launch-mode 9
python devscripts/dev-loop.py --list-instances
python devscripts/dev-loop.py --request reload-runtime --runtime <id>
python devscripts/dev-loop.py --request stop-runtime --runtime <id>
```

Each runtime has its own launch mode, map, UDP port, room file, run directory,
and server/client `events.jsonl` under `logs/<date>/<run>/`. The runtime manager
never builds; it uses `.dev/current/mimita.exe` and the `build/game/ready.json`
generation recorded at launch, so a later build does not change a running test
until `reload-runtime`. Runtime state lives in `.dev/runtimes/<id>.json` and is
included in `--status`, `--list-instances`, and the dashboard `RUNTIMES` section.
`devscripts/agent-runtime.py` remains a standalone equivalent for scripts. It
accepts `--agent`, `--game-generation`, and `--dll` to pin a runtime to one
immutable game DLL generation; the selected generation/hash is recorded in
`run.json`.

### Snapshot builds and retention

The whole-game DLL build compiles a frozen per-attempt snapshot under
`.dev/build-snapshots/<attempt-id>/source`, created by hardlinking the verified
source mirror. The mirror refresh uses temp-file replacement so an existing
snapshot keeps its old inode. A source or header save during a build therefore
does not abort it; in Mode 3 it joins the next pending batch, which requires a
new explicit seal before another build starts. Compile includes resolve inside
the snapshot while the cache identity is computed from
the historical repository paths, so an unchanged tree keeps its existing object
cache and only changed translation units rebuild. `src/pch.h` and its precompiled
header remain the repository copy; all other headers come from the snapshot. A
mid-build `pch.h` save is excluded from that generation and picked up next.

### External dependency header completeness

Game-owned source files under a vendored dependency compile from the same frozen
snapshot as MiMITA sources. The source manifest therefore inventories and
hashes the explicit header roots consumed by the game build, including public
include roots and private headers beside selected external game sources. The
build-source mirror copies each inventoried header; the attempt snapshot links
those copies before the compiler starts. Compiler include paths stay relative to
the frozen snapshot and may not fall back to the live checkout.

The roots are deliberately enumerated rather than scanning every vendored tree.
When a new external game source root or include directory is added, its headers
must be added to `HEADER_ROOTS` in `devscripts/source_manifest.py` in the same
change. Current roots cover libjuice, generated Manifold headers,
Recast/Detour sources and includes, and the pinned Luau Common, Ast, Bytecode,
Compiler, and VM trees.

The existing bounded `stage.completed` event for `manifest_snapshot` and
`source_snapshot` reports `source_count`, `header_count`, and
`external_header_count`. Good evidence is a `translation_unit.completed`
record for the external TU plus `stage.completed` for `source_snapshot`; the
hash-verified external header count must match the manifest's selected headers.
Any missing or changed header is a `build.failed` edge with
`failed_phase=manifest_snapshot` or `source_snapshot`, the exact missing path,
and no publication. Acceptance requires zero missing headers, include
resolution from the frozen snapshot, and a successful compile after changing a
header invalidates every dependent TU recorded by its dependency files.

The scan cost is bounded by the declared roots. The open maintenance rule is
that every new external game dependency must declare its header roots alongside
its source ownership and compiler include roots.

The build requires `MIMITA_GAME_BUILD_MIN_FREE_MB` (default 2048) free, keeps
five newest generations plus `ready.json`/`current.json`, prunes dated logs
beyond three days, acquires the machine-wide module build slot, and kills the
worker process tree after `MIMITA_GAME_BUILD_TIMEOUT` (default 300 s). This is
a fail-fast ceiling for a stuck or unusually long worker, not a performance
target; it can also terminate a valid large rebuild under heavy resource
pressure. An intentional longer experiment can set the environment override.
The timeout begins when the game-DLL worker is launched, after manifest and
source preparation, so those earlier phases remain separately timed and are
not bounded by this worker timeout. On a compiler error, the worker immediately
terminates its already-running sibling compiler process trees and marks those
translation units cancelled; queued translation units are not launched. This
does not apply to failures that cannot be known until linking or publication.

**Historical lane implementation:** the lane manager creates worktrees only under
`.dev/agent-lanes/`, the scheduler defaults to `.dev/build-scheduler/`, the
room-code handoff uses `.dev/tmp/<lane-id>/`, and the shared cache is
`<coordinator>/.dev/ccache/`. `devscripts/path_containment.py` rejects paths,
metadata, symlinks, junctions, and configured scheduler/cache roots that escape
the repository. All lane, scheduler, cache, temp, runtime, world-project,
artifact, and journal state stays inside the repository.

The canonical build-input inventory is owned by `build.py`,
`build_game_dll.py`, and `build_toolchain.py`. The dev loop must watch every
repository file those owners use to compile, link, or publish the full game:

- C/C++ source and header files under `src/` and `include/`;
- the vendored source and header trees under `external/libjuice/` and
  `external/recastnavigation/`;
- generated Manifold headers and library under `external/manifold-prebuilt/`,
  plus `tools/build_manifold.py` which produces them;
- build inputs and build-owner scripts, including `mimita.rc`,
  `CMakeLists.txt`, `build.py`, `build_game_dll.py`, `build_lock.py`, and
  `build_toolchain.py`.

Keep the inventory aligned whenever a build owner adds or removes an input
directory, file type, generated dependency, or build script. Do not watch build
outputs, logs, caches, the dev-loop's own status files, or unrelated website
files as build inputs. Runtime JSON, maps, models, textures, and audio are data
inputs rather than compiler inputs: their owning runtime/configuration system
must reload them according to its own contract, without forcing a C++ build
unless a build owner actually consumes them.

On detecting a watched input change, the loop must:

1. increment the source generation;
2. mark the current published build stale;
3. preserve the running client/server unless an explicit launch request says
   otherwise;
4. debounce edits;
5. queue exactly one build, with another build queued if inputs change during
   the active build.

Required states:

```text
STARTING
  -> BUILD_PENDING
  -> BUILDING
  -> PUBLISHED_CURRENT
  -> BUILD_FAILED

PUBLISHED_CURRENT + launch request
  -> RECONCILING_PROCESSES
  -> LAUNCHING_SERVER
  -> SERVER_READY
  -> LAUNCHING_CLIENT
  -> RUNNING

RUNNING + source change
  -> BUILD_PENDING
  (existing runtime remains alive until explicit replacement)
```

The loop must expose enough status to distinguish at least:

- no artifact;
- stale artifact;
- build pending;
- building;
- build failed;
- published current build;
- server starting/ready/failed;
- client starting/ready/exited;
- build mismatch;
- firewall prompt detected;
- ownership or port conflict;
- stopped with persistent server retained.

### 5.1 Priority 1: shortest edit-to-test time

Reducing edit-to-test time is the loop's primary purpose, not a lower-priority
future investigation. Preserve the always-available daemon and the running
game, while removing measured avoidable delay from change detection, build
queueing, compilation, linking, and artifact publication. The question of
splitting `dev-loop.py` into smaller files is separate; do not split it just
because the file is large.

Current source has several distinct waits and costs:

- On Windows, recursive directory notifications watch compiler-input trees;
  standalone build/configuration inputs are checked every 0.50 seconds. If
  notifications are unavailable, the loop falls back to a full input snapshot
  every 0.50 seconds. A 0.20 second debounce groups editor writes before a
  build starts.
- change-detection and snapshot cost when notifications are unavailable;
- debounce time after the latest save;
- `run_build()` invokes `build.py build-only`; actual C++ compile/link time
  depends on changed files, compiler cache hits, and build state.
- `publish_build()` validates and copies the executable and runtime DLLs into
  a UTC timestamped build directory after compilation.
- process-identity/liveness helpers (`powershell Get-CimInstance`) are invoked
  from the status render path. When the server is adopted (daemon restart while
  a persistent server keeps running), this once spawned a helper process per
  render, several per second (a visible PowerShell window flood; see 10.1). A
  single `state()` must query server liveness once and reuse it, and
  `windows_process_identity()` must cache its result for a short TTL. The
  steady-state target is no helper process at all (10.1).

The dashboard and control endpoint must remain responsive throughout every
stage. Build progress must show the active source generation, current phase,
elapsed time, and recent compiler output/error. A reliable percentage must not
be invented. The last successful artifact stays launchable while the next one
builds; pressing `1` must not wait for an in-progress build when a valid prior
artifact exists. Once a newer artifact is published, it becomes the launch
choice, but the running game changes only through the documented launch or hot
reload path.

Record timestamps for save/change observed, build start, first useful compiler
output, build end, publication complete, and any follow-up generation queued.
The detailed phase, per-file, cache, persistence, and diagnosis contract is in
[`build-time-observability.md`](build-time-observability.md). Use these
measurements to find the slow stage and improve it. Compare a no-op save, a
small source edit, and a broad/header edit. Keep one compiler/linker job active
per lane because overlapping jobs there can corrupt or invalidate shared
outputs. Separate lanes have isolated outputs but contend for shared OS build
slots. Changes during a lane's job must be accepted immediately and coalesced
to the newest generation; do not start one competing compiler per file or save.
Retain source-generation identity, artifact validation, running-client
stability, and the persistent daemon while improving speed.

### 5.2 One user-facing build path and script ownership

`python devscripts/dev-loop.py` is the only supported user-facing entry point
for requesting builds, checking build state, and launching MiMITA. Humans and AI
tools must submit build/launch requests to the dev-loop daemon for that
checkout; they must not start a second build process directly while that daemon
owns the checkout. Each lane's daemon serializes its builds: at most one
compiler/linker job may be active in that worktree, and source changes observed
during that job coalesce into one subsequent build for the newest observed
source generation. Independent lane daemons use shared OS build slots and may
wait on them.

The dev loop is the coordinator, not the compiler implementation. These files
remain internal build components while they have active responsibilities:

- `build.py` performs incremental compilation/linking and reports its result;
- `build_game_dll.py` builds the hot-code DLL as part of the build pipeline;
- `build_toolchain.py` resolves compiler and toolchain locations for build
  owners.

Wrapper/legacy entry points are consolidation candidates, not build
implementation to delete blindly:

- `build_agent.py` is an alternate wrapper. Before removing it, migrate every
  caller and documented workflow to dev-loop requests, then remove its separate
  lock/status path or make it a thin forwarder to the daemon. Direct concurrent
  builds must be impossible or explicitly rejected.
- `buildv2.py` is a legacy entry point still used by `setup_developer.py`.
  Migrate that setup flow before removal; do not leave setup invoking a second
  build owner.

The removal gate for any wrapper is repository-wide caller and documentation
search, a single shared build-serialization contract, and confirmation that
setup/dependency installation still reaches the canonical build pipeline.
Until that migration is complete, retain the component and label it as a
legacy/compatibility path. Do not delete compiler, DLL, or toolchain owners just
to make the user-facing workflow look like one script.

The intended implementation boundary is one daemon-owned build worker plus a
responsive daemon control loop. The worker runs the canonical compiler/linker
pipeline and streams bounded phase/output updates into daemon state; the daemon
continues to accept `[1]`, status, and other control requests while that worker
runs. A per-checkout build lock at the canonical build boundary must reject or
route any accidental second build request in that worktree, including legacy
entry points. Other worktrees use their own locks.
The dashboard must distinguish the selected last-successful artifact from the
active build's source generation and show pending/building/failed/published
state, elapsed time, and a concise recent output/error summary. It must not
invent a percentage when the compiler provides no reliable progress measure.

"Mode 3 batch build" means the watcher detects and coalesces saved inputs into
a pending revision without starting a compiler. An explicit root-dev-loop
`batch-build` request seals that revision and starts the required incremental
build target or targets. It does not mean a separate compiler process per file
or a new build for every keystroke. The dashboard shows trigger mode, pending
targets/files, active batch, build phase, and identity. The daemon remains able
to accept launch/status/control requests while building. A root request is the
current manual readiness confirmation; per-agent ready acknowledgements and
timeout/escalation remain future coordination work.

### 5.2.1 One build process per checkout at a time

The daemon owns all build queuing. Agents and tools edit and observe; they do
not start a competing compiler or linker. In default Mode 3, a saved compiler
input only updates the pending batch; it does not submit a build request. After
every compiler-input owner is ready, the root coordinator issues one
`--request batch-build` to seal the newest source generation. Existing explicit
`--request build` and `--request game-dll` calls also seal a pending batch.
Saves made after sealing form a new pending batch and never start a follow-up
automatically. Use `MIMITA_BUILD_TRIGGER_MODE=auto` only to deliberately return
the daemon to Mode 1.

The agent workflow is:

1. confirm the single root daemon is online with `--status`, or start/verify it
   with `--ensure-running`;
2. edit and save source files; the dashboard records pending paths and targets
   but starts no build;
3. coordinate until compiler-input owners are ready, then issue one
   `python devscripts/dev-loop.py --request batch-build`;
4. use status and the journal to identify build and runtime evidence. Do not
   launch another build request while the sealed batch is active.

Only a human may explicitly request a manual compiler invocation with
`MIMITA_BUILD_OVERRIDE=1`. Multiple simultaneous builds in one checkout, build
processes launched outside that checkout's daemon, and queued duplicate
requests for the same source generation are invalid. Independent agent worktrees
have separate daemons, but shared OS build-slot limits still apply. The daemon
may coalesce a source change into at most one subsequent build per checkout, but
it must never run two compiler/linker jobs in one worktree at once. Status or
control commands must remain responsive during the active build.

A dev-loop publish can block when an older dev-loop-owned server or client is
still running from `.dev/current/mimita.exe`. When that happens, the agent may
stop or kill only the dev-loop-owned test processes that hold the artifact, then
let the build publish and continue testing. Do not kill unrelated user
processes or processes outside the current dev-loop run. After unblocking, keep
going through the runtime matrix; a publish blockage is not a reason to stop
the task.

## 5.3 Immutable build snapshots and artifact-pinned runs — desired

The canonical dev loop must build from a frozen input snapshot so edits made
while a build is running cannot change what that build compiles. The snapshot
also identifies the runtime data needed to run and inspect that build. This is
an implementation target for the canonical dev-loop and applies to each
repository-local agent lane. The lane manager now enforces the
`.dev/agent-lanes/` root and repository path containment.

### Snapshot capture

When a build generation is accepted, the daemon captures an immutable snapshot
of its complete build inputs and the runtime files needed by the selected
launch mode. The snapshot includes the user's saved tracked changes and
non-ignored untracked files that belong to those inputs, without changing the
user's index or working files. It records a unique snapshot ID and a manifest
of relative paths and content hashes. The manifest also identifies the source
generation, build mode, toolchain/configuration inputs, and runtime-data
generation.

If capture fails or a required input cannot be read, the build fails before
compilation with a specific reason. The daemon must never silently fall back to
reading a moving checkout during that build.

### Build isolation and publication

The compiler and linker read only from the captured snapshot and write to
build-owned outputs. The current checkout remains editable while that work
runs. A later save is accepted immediately and coalesced into one follow-up
build for the newest source generation, as required by section 5. A later
checkout edit cannot alter the active snapshot, its compiler inputs, or its
outputs. Any reused compiler cache must be keyed by all relevant source,
dependency, toolchain, and build-option inputs.

Every successful artifact has an immutable artifact ID and manifest that bind
it to the snapshot ID, source generation, executable and runtime-library
hashes, and runtime-data manifest. It remains publishable if the checkout
changes during compilation. If its snapshot no longer matches the checkout,
the artifact is marked `stale` relative to the checkout but remains
`runnable` by its explicit artifact ID. Only an artifact matching the latest
accepted generation may be labeled `current`. A failed build is never
presented as a runnable artifact.

### Pinned launch and evidence

A run request selects an artifact ID and launches those exact executable and
runtime files from an isolated, immutable runtime bundle or equivalent
content-addressed store. Its working directory and configuration/data lookup
must resolve to that same bundle, not to files that can change in the checkout
or a mutable `latest` directory. Publishing a newer artifact must not replace
files used by an active run. Existing process-ownership and safe-replacement
rules continue to apply.

Each run manifest and `events.jsonl` identifies the run ID, artifact ID,
snapshot ID, executable hash, selected launch mode, and hashes/generation of
runtime configuration and data. Runtime diagnostics used for acceptance identify
the same run and artifact so the journal can demonstrate which build produced
the observed behavior. An evidence check must reject or label as inconclusive
any journal whose identity does not match the requested artifact. For a camera
proximity-fade trial, for example, the run must identify the loaded fade
settings and record bounded render-owner evidence of the computed distance and
effective alpha for representative visuals; those records must come from the
same pinned run.

### Status and acceptance

Status must show the current checkout generation separately from the active
build snapshot and each published artifact. It must be possible to report
“checkout changed; artifact A is stale relative to it but can still be run”
without implying that artifact A contains newer edits. A run or evidence request
that asks for the latest generation must wait for that generation's successful
artifact; a request that names an older artifact may run it explicitly and must
display that identity.

Acceptance requires evidence that (1) editing files during a build leaves its
snapshot and result unchanged, (2) the edit creates one follow-up generation,
(3) each published artifact can be launched by its ID with matching runtime
data, and (4) its journal and feature diagnostics identify that exact artifact
and run. Build success alone does not satisfy runtime or user-visible
acceptance.

## 6. Build and publish contract

The loop invokes the canonical build-only command and captures its output and
exit code. A build is successful only when the canonical build system reports
success or an explicitly supported no-change result and the expected artifact
can be validated.

After success the loop must publish a new artifact directory named from the
UTC build timestamp. New artifact IDs use `YYYY-MM-DDTHH:MM:SS.ffffffZ` in
metadata and the colon-free form `YYYY-MM-DDTHH-MM-SS.ffffffZ` in the Windows
path. If that path already exists, advance the timestamp by one microsecond
until it is unique. The published artifact must include:

- `mimita.exe`;
- required runtime DLLs/assets according to the build procedure;
- canonical UTC artifact ID and timestamp;
- executable path;
- SHA-256 or equivalent content identity;
- source generation and source snapshot identity;
- build result and timestamp.

For Windows launches, DevLoop keeps that timestamped artifact immutable and
starts its server and client through the fixed path
`.dev/current/mimita.exe`. It stages the executable and runtime DLLs as
hardlinks from the selected artifact, then swaps the fixed directory
only after any older server using it has stopped. The fixed path is the
Windows Firewall app identity; a one-time app-specific allow rule therefore
covers future builds. The process arguments and run metadata record
the fixed launch path, while `build_identity.path`, `artifact_executable`,
artifact ID and build ID continue to identify the selected artifact. `build_id`
is `<artifact-id>:<sha256>`. The deprecated `build_number` field is null for
new artifacts and remains populated only when reading a legacy numeric folder.
Existing numeric artifact folders remain discoverable and launchable; new
builds never reuse their sequence.
Before reusing a server, DevLoop must compare its persisted build ID as well as
its launch path and effective arguments. Persist the room code and local
gameplay port with the server owner marker so a daemon restart can reconnect
without treating a same-path server from another build as current.

The last successfully published valid artifact remains selectable while a
newer build is pending, running, or has failed. An explicit `[1]` request may
launch that artifact immediately as specified in §7; the dashboard and run
metadata must identify its artifact ID and source generation and clearly mark
it stale relative to the current source generation. This does not claim that
the selected artifact contains the newer source. Automatic recovery must not
silently roll a process back to an older build. A failed build must be reported
and must leave any healthy runtime alive.

Retention cleanup must not delete files needed by a live process. Before
deleting an old published directory, the loop must prove that no owned server
or client uses that executable. If proof is unavailable, retain the artifact
and record the retention reason.

## 7. Meaning of `[1]` and launch selection

`[1]` means “launch the last successful build now.” It is not a request to wait
for an in-progress build to finish.

When at least one valid build has been successfully published, `[1]` must
immediately select the newest successful artifact by UTC ID, even if it is
stale relative to current source or a newer build is pending/running. The
selected artifact's exact ID, executable identity, and source
generation must be shown as stale/current in the dashboard, run metadata, and
launch records. A healthy matching server/client pair must be reused; a
different owned pair may be replaced only through the ownership, identity, and
readiness checks in §§8–9. Never start duplicate clients or servers for the
same requested run.

The build continues independently. The daemon must service the `[1]` request
while building, launch/reuse the selected last-successful artifact without
waiting for compilation or publication, and then resume reporting build
progress. When the newer build finishes, it is published and marked current
only if its source generation still matches. Completion alone must not replace
the game the user just launched; another explicit `[1]` request selects the
newly successful build. The only exception is an explicitly enabled
auto-restart policy; that replacement must occur only after successful
publication and must show the old and new build identities in status.

If no successful artifact exists yet, `[1]` must queue or join the one active
build and launch the first valid successful artifact as soon as publication
completes. If the build fails, report the failure and do not claim that a game
was launched.

Before reporting `RUNNING`, the selected artifact must pass validation, its
exact identity must be recorded, owned processes/configuration must be
reconciled, server/client readiness must be verified, and their identities
must match. Launching a stale artifact is an explicit user action and must be
visible as such; automatic restart/recovery must never select stale artifacts
without a new explicit launch request.

Build publication does not replace the running client or server unless an
explicit auto-restart policy is enabled and the policy is shown in status.
Mode 1 automatic watcher builds publish only; they do not apply in default
Mode 3.

## 8. Process and server lifecycle

### 8.1 Ownership discovery

At startup and before launch, the loop must inspect its own persisted state and
the Windows process table sufficiently to identify previously launched dev-loop
processes. The server ownership record is persisted at
`.dev/server-owner.json` and includes checkout root, role, PID, executable,
arguments, run ID, build ID, journal path, and readiness. PID alone is not
ownership proof because PIDs can be reused. The live process executable and
command line must still match the record before adoption or termination.

The loop may adopt a prior server only when its executable, arguments, marker,
build identity, map, mode, bind, and journal contract all match the current
requested configuration.

### 8.2 Replacing an old server

The required behavior for build `2137` is:

```text
server 2135 + client 2135
source changes
build 2137 succeeds
[1] pressed
 -> identify server 2135 as owned and stale
 -> stop server 2135 and verify exit
 -> launch server 2137
 -> verify server 2137 readiness and identity
 -> launch client 2137
 -> verify client/server identity match
```

The old server should be stopped immediately before replacement launch, not
blindly at the beginning of compilation. This prevents an unsuccessful build
from destroying a working runtime.

If an old process is not provably owned, the loop must not kill it. It must
report the PID, executable, bind/port, observed identity, and the user action
needed to resolve the conflict.

### 8.3 Client lifetime and loop shutdown

Stopping or replacing the dev-loop client must not implicitly stop a healthy
external server. An explicit `stop-server` action may stop the owned server.
The status and journal must state whether the server was retained or stopped.

When a client exits unexpectedly, the loop must check server liveness and
record the server exit code if it also died. It must not attribute the failure
to networking, build identity, or client cleanup without evidence.

## 9. Server/client identity contract

Every server and client launch must receive:

- UTC build ID and content hash;
- source generation;
- run ID;
- process role;
- shared `events.jsonl` path;
- effective launch arguments;
- selected map/mode/profile.

The server and client are compatible only when their build identities match
and their effective launch configuration is compatible. A status line such as
`match=False` must include the first mismatch field, not only a boolean.

The loop must run the exact selected executable with `--versioninfo` before
relying on it. The reported `EVENTS_JSONL_PATH` is authoritative for the run;
the loop must not infer a journal from an older similarly named file.

## 10. Headless and Windows Firewall contract

`headless` means:

- game window hidden according to the launch-visibility policy;
- child console hidden;
- process, server, client, and journal remain active;
- no focus or cursor theft is required.

`headless` does not mean:

- firewall permissions are granted;
- network traffic is disabled;
- a security dialog cannot appear;
- the runtime is validated without reading its journal.

A loopback-only bind such as `127.0.0.1` may be used only by a clearly named
isolated local test profile. It is not acceptable for `ss`, a server-preset
start, or any scenario claimed to prove an online-capable client/server path.
Those flows must start the dedicated server using the same registered room
setup as the GUI, then join by room code through the coordinator/ICE flow; the
server must use a supported non-loopback bind for the intended network scope.
A direct client `127.0.0.1` address is not an acceptable substitute.

## 10a. Scenario visibility policy (2026-12-08, superseded 2026-12-08)

**Headless is the default.** A missing `launch.visibility` means `headless`:
the game window is hidden, the run is automated, and the suite can run faster
and in parallel. `"visibility": "visible"` is an explicit inspection opt-in for
a human or agent who needs to watch one route; visible is never required for
trust because the evidence is the deterministic input, the journal events, the
assertions, and the persisted result.

A visible test is watchable without taking desktop focus: it is shown without
foreground activation, does not clip the cursor, ignores host mouse look while
unfocused, and releases any cursor clip when it loses focus or closes. The
runner title is `RL TEST: <scenario_id>`, and the dashboard shows suite
progress, verdicts, visibility, and live scenario events. Headless remains the
mass-test path; visible is for inspection and human feel review.

## 11. Structured runtime evidence

All loop diagnostics use the canonical shared `events.jsonl` path. No gameplay
local log or ad-hoc debug file is allowed.

At minimum, the loop records bounded transition events for:

- source changed;
- build started, succeeded, failed, or publish failed;
- artifact identity selected;
- process discovered, adopted, replaced, retained, or refused;
- server/client launch arguments and ownership markers;
- `versioninfo` execution and reported journal path;
- server logger readiness and room publication;
- client logger readiness;
- build identity comparison and first mismatch;
- firewall/window observation;
- process exit, stop request, stop result, and exit code;
- final run state.

Each event must include UTC time, event name, process/PID, run ID, build ID,
role, result, and reason where applicable. Events describe transitions and
bounded observations; they must not log every render frame.

### Owner-level detail for diagnosing behavior

For gameplay and collision work, the selected executable's journal should
expose enough useful owner-level detail by default that an investigator can
find the first divergence without needing the user to know a special debug
command. Correlated records should make the failure chain readable in order:
the actor and tick, the relevant input or movement request, collision backend
and query result, accepted or rejected response, and resulting position,
velocity, support, or recovery. Include the reason and the geometry/contact
identity when those facts decided the outcome.

Keep this detail bounded: retain decisive transitions and first failures, then
rate-limit or summarize repeats. A generic “NPC fell” event is not enough when
the owner can report the attempted correction, its direction, the solid or
contact, and the resulting state. See
[`docs/gold/20261107_161115-npc-collision-automatic-diagnosis.md`](../../gold/20261107_161115-npc-collision-automatic-diagnosis.md)
for a live example where existing journal records exposed a downward NPC
recovery and directly guided a promising correction.

Finding a plausible cause in the journal and implementing a plausible fix are
diagnosis and source evidence. They do not prove the fix. Report build identity,
runtime evidence from that exact executable, and human acceptance separately.
If the candidate fix is not yet exercised on the live behavior, say so plainly;
keep the first-divergence evidence and continue from it.

## 12. AI-fix-live validation procedure

For gameplay behavior, this is the only required proving loop:

1. Put the code change into the game source.
2. Compile it through the dev loop and confirm the new executable was
   published.
3. Start that executable in the target gamemode through the existing dev loop.
4. Perform the behavior being built in the live game.
5. Inspect the `events.jsonl` written by that executable for enough direct
   input and resulting-state evidence to establish whether it worked.

If the journal does not show the expected result, trace the first missing or
incorrect input-to-output step, add only the bounded owner-level
`StructuredLogger` evidence needed to observe it, and repeat the same loop.
For example, a jump is supported when the same run records jump input held,
increased vertical velocity, and `grounded=false` in the expected order. A
successful compile alone is not behavior proof. The agent gate and synthetic
test suites are optional and are not prerequisites for this loop or task
completion.

Use the dev loop's existing status/control path to build and launch; do not
start a competing loop or manually run a stale executable. Record the build
identity and the exact client/server `events.jsonl` paths used for the result.

For a performance or collision scenario, an FPS value is valid only when the
journal also identifies the exact executable/build, map/mode, avatar/config,
collision state, measurement window, and relevant runtime stage. A build or
status line alone cannot prove the target behavior.

## 13. Acceptance criteria

### Specification acceptance

- A contributor can determine what `[1]`, automatic build, headless mode,
  server replacement, and shutdown mean without guessing.
- Every destructive process action has an ownership and evidence rule.
- Build identity, runtime identity, and human acceptance are separate.
- Failure states identify the first missing boundary and next action.

### Runtime acceptance

A real run is accepted only when the fresh journal proves:

- the selected executable and build identity;
- the expected profile/launch mode/map;
- server and client identity match;
- the expected server/client readiness path;
- the firewall result;
- the requested scenario's actual result.

For mode 11 collision performance validation, the scenario-specific target is
the exact mode-11 configuration in `devscripts/dev-launch-modes.json`, with
the intended avatar equipped, real collisions active, and a fresh executable
whose bounded journal demonstrates the agreed FPS target. The target must not
be claimed from a stale status line or a different avatar/run.

### Human acceptance

Visual quality, gameplay feel, absence of intrusive prompts, and multiplayer
behavior require direct human or explicitly observed scenario acceptance. They
are not proven by compilation, artifact publication, or a unit test.

## 14. Current implementation snapshot

This section records what `devscripts/dev-loop.py` currently implements. It is
not a substitute for runtime acceptance and must be updated when the script
changes.

### Implemented in the current source

- Mode 3 is the default build trigger: saved compiler inputs accumulate in a
  pending batch; only an explicit batch/build request starts native compilation.
- `MIMITA_BUILD_TRIGGER_MODE=auto` selects the Mode 1 automatic-on-save
  fallback before the daemon starts.
- Background builds publish timestamped artifacts but do not replace the running
  client or server unless an explicit launch request is pending.
- `[1]` selects the last successfully published artifact immediately, including
  while a newer build is pending or running. If no successful artifact exists,
  the request waits for the first successful build. A missing or invalid latest
  artifact fails with a reason; the loop does not search backward for an older
  artifact in that case.
- Launch transitions are appended to the selected run's shared `events.jsonl`
  as `dev-loop.launch.stage` records. Each record identifies the request,
  selected build, mode/map, stage result/reason, and stage/total elapsed time.
  Early artifact and firewall failures therefore still have a journal entry.
- Failed launch status preserves the stage's specific reason. Client readiness
  checks the exact child process so an already-exited client does not consume
  the full logger-readiness timeout.
- The loop records `.dev/server-owner.json` after a newly launched server has
  written `logger.started`.
- On Windows startup, the loop may adopt that server only when the marker's
  checkout root and executable match the live process and the live command
  line contains `--server`. It then rechecks executable and command-line
  identity before terminating it.
- A current in-memory server is represented by the `Popen` child record. An
  adopted server is represented by its verified PID and is checked through the
  Windows process table.
- Before a new server launch, the loop compares executable path and effective
  server arguments. A mismatch requests replacement and emits
  `dev-loop.process.replace_requested`; a successful or failed stop emits
  `dev-loop.process.stop_result`.
- The loop reports `server_adopted`, `build_mismatch_reason`, and
  `firewall_result` in newly written status snapshots.
- Ordinary profiles are rejected before server launch when their bind is not
  loopback and `allow_external_bind` is not explicitly true.
- A loopback launch begins with `LOOPBACK_ONLY`; after the bounded window
  monitor sees no matching Firewall dialog it becomes `FIREWALL_CLEAR`. A
  detected dialog becomes `FIREWALL_PROMPT_DETECTED`.
- An explicit external bind is allowed only with `allow_external_bind` and is
  labeled `EXTERNAL_BIND_REQUIRES_FIREWALL_REVIEW`; it must not be reported as
  firewall-clear.
- The loop still retains a healthy external server when the client exits or
  when the daemon shuts down. Only explicit server-stop or replacement may
  terminate the owned server.

### Current limitations and proof boundaries

- The marker is written after server logger readiness, so a crash before that
  point has no persisted ownership record.
- Marker adoption is Windows-specific. On non-Windows hosts the persisted
  server cannot be adopted through this path.
- The current source verifies executable path and the `--server` command-line
  marker during adoption; full marker argument/build-ID comparison is completed
  by launch-configuration reconciliation, not by the initial adoption check.
- The loop observes Firewall dialog windows; it does not inspect or create a
  Windows Firewall rule. Therefore `FIREWALL_CLEAR` means “no dialog observed
  during the bounded monitor for this loopback launch,” not “the OS firewall
  configuration was exhaustively audited.”
- `FIREWALL_CHECK_UNAVAILABLE` is a reserved specification result and is not
  currently emitted by the script.
- The running daemon does not hot-reload changes to `dev-loop.py`. A daemon
  already started with an older script keeps its old behavior and status
  schema until it is safely restarted. Status fields written by that daemon
  may therefore omit the newer fields or show them as null.
- The current build pipeline does not yet fulfill section 5.3's immutable
  snapshot contract: builds run against the checkout's shared build inputs,
  and published executables do not include an immutable runtime-data bundle.
  Build identity and journal evidence must not be described as snapshot-pinned
  until the implementation and runtime checks establish that behavior.
- A live status snapshot is evidence only for the daemon and executable that
  produced it. It cannot prove behavior from newer source until a fresh daemon
  and fresh executable are launched.

### Current observed run boundary

The read-only status observed during the 2026-10-13 implementation session
reported profile `npc-navigation`, launch mode `10`, server build `2202`,
`builds_match=false`, and a fresh journal path. Its new fields were null,
which identifies that the active daemon was using the older script version.
This is a daemon-activation mismatch, not proof that the new source paths are
failing. It must be resolved by a controlled daemon restart before runtime
claims are made.

## 15. Remaining evidence questions to resolve by runtime

These are investigation targets, not permissions to silently weaken this
specification:

- Can the current loop identify and safely adopt or reject a server left by a
  previous loop process?
- Does it detect all owned stale servers, or only the server stored in memory?
- Can published-build retention delete an executable still used by a live
  process?
- Does the current firewall observation prove absence, or only detect a visible
  prompt after launch?
- Does `match=False` expose the first identity/configuration mismatch?
- Does a fresh mode-11 run prove the intended avatar and collision path in its
  journal?

Each answer must be supported by source inspection and, where runtime behavior
is involved, a fresh real executable and journal.

## 16. Required related documents

- `docs/ROUTER.md`
- `docs/specs/debug-logging/AI-fix-live.md`
- `docs/specs/debug-logging/debug-logging.md`
- `docs/architecture/time-and-formatting/time-and-formatting.md`
- `docs/architecture/terminal-commands/terminal-commands.md`
- `docs/operations/build-and-exe/build-and-exe.md`
- `docs/workflows/runtime-scenario-validation.md`
- `docs/operations/task-completion/task-completion.md`
- `docs/skills/spec-behavior-review-v1.md`
- `docs/skills/documentation-checker-v1.md`
- `docs/skills/logging-checker-v1.md`
- `docs/skills/terminal-command-checker-v1.md`

## 17. Deterministic in-game command scenarios

The dev loop is not itself the gameplay owner and must not invent a second
input implementation. The running client owns the command registry and the
shared action surface. The dev loop starts or reuses one client, submits a
scenario through the existing terminal command entry point, and reads the
result from the same canonical `events.jsonl` journal.

### What can be automated

Every user-visible action that already has a shared action owner must expose a
deterministic command adapter with the same semantics as the corresponding
keyboard, mouse, or GUI action:

| User behavior | Scenario command | Required result |
|---|---|---|
| walk forward/back/left/right | `agent.move <forward> <side> <duration_ticks>` | fixed-tick input is held for the requested ticks, then released |
| jump/dash | `agent.action <jump\|dash>` | the normal action edge is delivered once |
| aim at a direction | `agent.aim <x> <y> <z>` | camera/player aim target is set through the shared aim owner |
| hold primary/secondary gameplay input | `agent.hold <primary\|secondary> <duration_ticks>` | shared fixed-tick gameplay input is held for the requested ticks; secondary is RMB and drives normal aim/secondary-fire semantics |
| equip a weapon | existing `equipslot <n>` | normal inventory/equip path runs |
| shoot once | `agent.shoot` | normal weapon input path runs and records the shot result |
| inspect state | `agent.snapshot <label>` | one structured state sample is written |
| run a bounded scenario | `agent.scenario <id>` | registered steps execute in order with step IDs and assertions |

These names are the v1 command contract. The current source provides
`agent.move`, `agent.aim`, `agent.action`, `agent.hold`, `agent.shoot`, and
`agent.snapshot`. `dev-loop.py --scenario-file` also reads a repository-local
JSON (or fenced-JSON Markdown) file and queues its `setup` and `steps` commands
in the existing ready client's command queue. The command queue executes
steps, but it is not yet a complete scenario runner: assertions are not
evaluated, `scenario.finished` explicitly records
`assertions_evaluated=false`, and the control call returns a queued response
rather than a final pass/fail result. Existing commands remain valid. The
adapters must call the same action/input functions used by normal gameplay;
they must not teleport by editing `Player::pos`, fire by spawning a projectile
directly, or rotate a limb by bypassing the animation owner.

`agent.hold` accepts `primary` or `secondary` and 1–3600 fixed ticks. It emits
an acceptance event at dispatch and correlated applied/released events from
the fixed-tick gameplay input owner. Secondary hold uses the shared effective
gameplay mouse state for arm aiming, camera aim FOV, and weapon input; it does
not synthesize a desktop mouse click or invoke GUI controls. The legacy
`agent.holdprimary` command remains as a primary-input compatibility alias.

### One running executable

The supported flow is:

```text
dev-loop.py --launch-mode <mode>
  -> one visible client and its existing server
  -> startup command or terminal command dispatch
  -> agent scenario state machine on fixed simulation ticks
  -> normal movement/aim/weapon/avatar owners
  -> StructuredLogger
  -> events.jsonl
```

`--startup-command` remains useful for setup such as avatar selection and
`equipslot`. Today, `--scenario-file` requires the dev-loop daemon and a
logger-ready client; it does not launch the server/client or wait for network
join itself. It queues ordered commands with optional `delay_ms_after`; the
client emits delivery and `scenario.step`, followed by `scenario.finished`
when the last command returns. A second client or competing dev loop is not
required for a local transform test.

The complete target workflow is one scenario-file request from any supported
dev-loop state: ensure exactly one daemon, build/launch the selected run if
needed, wait for server readiness/room registration and client connection/map
readiness, then execute scenario steps and assertions. Lifecycle actions use
the existing dev-loop and game owners; the runner must not start a second
server, fake a join, or bypass normal gameplay commands.

#### End-to-end scenario file contract

The file should be versioned JSON with these top-level fields:

```json
{
  "schema_version": 1,
  "id": "weapon_respawn_identity_v1",
  "launch": {
    "profile": "networking-regression",
    "launch_mode": 1,
    "visibility": "visible",
    "reuse_matching_run": true
  },
  "setup": [],
  "steps": [],
  "assertions": [],
  "timeout_seconds": 180
}
```

`launch` asks the dev-loop to ensure one daemon and a matching client/server
run; it never authorizes stopping an unrelated or ambiguously owned process.
If a run is started, it uses the selected mode's normal server registration
and client join flow. If a healthy matching run is reused, the runner verifies
its build, mode, server, room/session, map, and journal identity before acting.
The invocation returns the scenario ID/revision, request ID, run/build
identity, client/server PIDs, and exact journal path.

Each ordered step has a stable ID and one operation: `command` routes through
the normal client terminal, `wait_for_event` waits for a correlated structured
event, `wait_for_state` waits for a named authoritative/presented state from an
existing snapshot owner, `snapshot` captures state without mutation, and
`assert` compares expected and actual values with explicit tolerance. Waits
have bounded tick/time limits and report the last event/state observed on
timeout. Wall-clock delay is optional pacing only; it must not substitute for
waiting on readiness or game state. Bounded repeats may continue a normal
action until an event/state condition (for example NPC death) or a maximum
count/deadline; unbounded loops are invalid.

The runner emits `scenario.started` before setup, `scenario.step` on each
operation, `scenario.assert` for every assertion, and exactly one terminal
`scenario.finished` with `passed`, `failure_kind`, first failed step/assertion,
last successful step, expected/actual values, and whether the run was
intervened. The CLI waits for that record by request ID and returns nonzero
unless `passed=true`. Missing logs, timeouts, stale build/run identity,
unmatched server/client identity, early client/server exit, or incomplete
assertions fail the scenario rather than producing a queued-as-success result.

#### Compact result and isolated execution contract

Every completed scenario writes one compact machine-readable result beneath
the owning run directory at
`scenario-results/<test-id>-<request-id>.json`. This is a report derived from
the existing run manifest and `events.jsonl`, not another event journal. Keep
the full journals and their rotated segments as the raw evidence. A report must
contain:

- stable test ID and scenario revision/hash;
- run ID, mode/map, client/server instance IDs, and exact client/server
  executable build IDs and SHA-256 values;
- the gameplay DLL path, generation, revision, and SHA-256 loaded by each
  participating process (or `unknown` with the identity gap named);
- the configured seed and complete initial state used by each case, including
  position, orientation, linear velocity, angular velocity, and relevant body
  shape/mass/support identity;
- expected behavior and observed behavior, in compact structured fields;
- verdict `PASS`, `FAIL`, `BLOCKED`, or `INCONCLUSIVE`;
- exact journal references for the supporting and contradicting records:
  journal path/segment, line, event ID, event name, run ID, and tick where
  applicable;
- the exact structured event record for each supporting reference, stored as a
  bounded, deduplicated `supporting_event_records` array in this result; and
- the first detected divergence, or `null` when the expected path remained
  aligned. A reference must identify the first missing or incorrect transition,
  not only repeat the final failed assertion.

For runtime load identity, use the explicit `game.host.probe.started` record
for initial DLL load and `game.generation.activated` for a live replacement.
`game.generation.first_tick` proves only that gameplay ticked; it is not a DLL
load record. Store loaded path and generation evidence separately for each
participating process, and mark the load `unknown` when an explicit event is
missing or its path does not match the pinned DLL. When a scenario configures
an initial state, populate `initial_state.observed` only from a matching
owner-specific state event; leave it `null` when no such event exists instead
of substituting an unrelated first physics tick.

When an event name represents multiple stages, an assertion MUST filter to the
stage it evaluates with `where`; the first-divergence reference must point to
that same selected record. A failed `event_field_equals` assertion reports the
observed value from its first selected record. A failed count-at-most assertion
must reference the first matching event that exceeded the declared bound, in
addition to the assertion record; an unmet count-at-least assertion with no
matching event cites its assertion record as the evidence of absence.
Every assertion mode that selects events (`event_present`, `event_absent`,
field checks, and count checks) applies the same `where` filter to both its
verdict and its supporting/divergence records. A count without matching
records is zero after filtering, not a count over unrelated processes.
An `event_absent` failure must point to the first matching unexpected event and
retain the assertion record, so the compact result identifies both the observed
violation and the failed expectation without a journal search. Scenario execution
remains explicit and opt-in. Every verdict other than `PASS`,
including `INCONCLUSIVE`, returns a nonzero process status; missing evidence
must never become a pass.

`PASS` requires all declared assertions and identity/readiness gates to pass.
`FAIL` means a valid pinned run observed a declared behavior violation.
`BLOCKED` means the requested run could not be started or prerequisites were
rejected. `INCONCLUSIVE` means a run completed but did not capture enough valid
evidence to decide the expected behavior. Stale build identity, an unknown DLL,
missing required events, or an uncovered state can never become `PASS`.

Scenario result generation and event analysis stream/filter the relevant
`events.jsonl` records through the existing `events-query.py`, `rl-events.py`,
`event-proof-scan.py`, and `invariant-watch.py` surfaces or the scenario
runner's equivalent bounded reader. An agent should receive the compact result
and exact references without loading an entire journal. The result snapshots the
complete original event objects selected by those references (excluding only
runner-private cursor metadata), so a later quota prune does not erase the
selected evidence. This bounded event excerpt is part of the scenario result,
not a second journal; the run's `events.jsonl` remains the complete raw trace
while retained. Do not redact or discard raw records needed for a later
investigation.

A scenario may declare that it needs an isolated run. The root dev-loop starts
that run with its existing `--start-test-run` lifecycle and pins the selected
published EXE and gameplay DLL. The scenario runner submits commands and reads
the run's own journals using that run ID, then releases only the test run it
started. It never replaces, adopts, or stops the shared primary run, and never
starts a second dev-loop. Scenarios without this declaration retain their
existing run-selection behavior.

### Scenario file

The current runner accepts a repository-local JSON scenario file through
`python devscripts/dev-loop.py --scenario-file <path>`; it does not require a
game-terminal `agent.scenario_file` command. The current repository scenario
document is
`C:\mimita-v9\devscripts\scenarios\readmewhat.md`. The file is
declarative:

```json
{
  "id": "avatar_transform_walk_aim_shoot_v1",
  "steps": [
    {"command": "agent.snapshot", "args": ["start"]},
    {"command": "agent.move", "args": [1, 0, 120]},
    {"command": "agent.snapshot", "args": ["after_walk"]},
    {"command": "agent.aim", "args": [1, 0, 0.2]},
    {"command": "agent.snapshot", "args": ["after_aim"]},
    {"command": "equipslot", "args": ["5"]},
    {"command": "agent.shoot", "args": [1]},
    {"command": "agent.snapshot", "args": ["after_shoot"]}
  ],
  "assertions": [
    {"type": "position_delta_nonzero", "from": "start", "to": "after_walk"},
    {"type": "camera_forward_matches", "step": "after_aim", "value": [1, 0, 0.2], "tolerance": 0.01},
    {"type": "avatar_model_ready", "step": "after_shoot"},
    {"type": "avatar_arm_pivot_stable", "step": "after_shoot", "part": "rightArm", "tolerance": 0.01}
  ]
}
```

Currently, the control-side parser queues each `setup` and `steps` command in
order, with wall-clock delays from `delay_ms_after`. It does not evaluate the
example `assertions` array, wait for state/event predicates between commands,
or return a scenario verdict. It also does not launch a server/client or join a
room. Client arguments are parsed by each command owner. The scenario file is
a bounded development input, not a gameplay configuration system loaded by
ordinary players.

> **Update 2026-11-14:** the dev-loop scenario runner now evaluates supported
> assertion types from the live journals and returns a terminal
> `scenario.finished` verdict with `assertions_evaluated=true`. The remaining
> gaps are lifecycle/join readiness and the mouse/click/GUI/terminal/chat/
> packet/lag-comp command adapters. See the append-only agent contract at the end
> of this document.

### Avatar transform scenario

The canonical avatar scenario runs the same steps for Jason/default, a
previous custom avatar with no `body_frame_policy` field, Boomer v21 as the
known working custom model, Stabber v6 as the previously failing model, a
current monster model, and one unrelated weapon or map GLB as a non-player
control.

Each run records raw and normalized node transforms, the normalized model
signature, fixed-tick movement, camera aim, right-arm world frame, weapon grip,
muzzle, and the first failed assertion. The expected result is that old
avatars remain authored/legacy-compatible, opted-in player models use the
canonical frame, and non-player GLBs produce no player-normalization records.

### Python responsibilities

Today Python can submit a command or queue a scenario into an already-running
logger-ready client and return the queue acknowledgement. The AI caller must
then inspect the exact journal; the current `scenario.finished` is execution
completion only, not a pass. The target Python entry point must be able to
ensure daemon/run readiness, wait for the matching final verdict, and return
that verdict and journal path. It must not manipulate the game window to
synthesize keyboard/mouse events, and must not declare success from process
liveness or build status alone.

### Completion evidence

A scenario is successful only when all of the following are present in the
fresh journal for the exact executable:

- `startup.command.dispatch` or scenario dispatch proves the requested action
  entered the client;
- `scenario.step` proves each step executed on the expected simulation ticks;
- movement/aim/weapon owner events prove the action was applied;
- `avatar.model.transform-source`, `avatar.model.raw-node`,
  `avatar.model.normalized-node`, and `avatar.pose.sample` prove the model
  frame and pose values;
- `avatar.command.assert` records pass with explicit tolerances;
- `scenario.finished` reports `passed=true`;
- visual/human review is still reported separately when the claim includes
  appearance, material, or camera framing.

Build success and a running window are necessary setup evidence, not feature
acceptance.

### Agent command proof before scenario automation

Do not treat command registration, queue acknowledgement, or a
`startup.command.dispatch` event as proof that an agent action worked. Prove
each adapter through its full owner path in a fresh identified run before
building a larger scenario around it:

| Adapter | Current owner path to trace | Minimum live-journal proof |
|---|---|---|
| `agent.move` | `src/main-systems.cpp` registration -> scheduled input -> `src/input/input-poll.cpp` -> fixed-tick application in `src/engine/engine-tick-net.cpp` -> movement state | request/dispatch, accepted axes and tick window, applied axes/tick, before/after position or velocity, then release after requested ticks |
| `agent.aim` | command registration -> shared aim/camera owner -> player aim state | requested world target, `requested_direction`, accepted target, resulting `camera_front`/`camera_position`/yaw/pitch and tick; invalid input emits `avatar.command.rejected` and leaves the previous aim state unchanged |
| `agent.action` | command registration -> shared action-edge/input owner -> fixed-tick action handler | action name, accepted edge, consuming owner and result/state at the corresponding tick |
| `agent.shoot` | command registration -> normal weapon input -> attack request -> authoritative server validation/result | equipped stable identity plus generation/revision, attempt, server accept/reject reason, ammo/cooldown/result; command acceptance alone is insufficient |
| `agent.snapshot` | command registration -> state sampler -> StructuredLogger | labeled sample with tick and the fields needed by the scenario; it is observation, not proof that prior actions succeeded |

The command-proof slice should first run bounded isolated checks through the
real command entry point and exact executable journal. It must show one
successful example and one deliberate invalid-argument/blocked-state example
per adapter, with request/step correlation and rate-limited owner diagnostics.
If an adapter has no owner event or cannot distinguish accepted from applied,
specify and add that diagnostic at its existing owner before writing a
high-level pass assertion. Do not add a parallel logger or bypass normal input,
movement, weapon, or server owners. Record the executable identity and exact
`EVENTS_JSONL_PATH`; distinguish source review, build, live action evidence,
and visual review.

After those proofs, implement the end-to-end scenario lifecycle and verdict
contract above. Then author the priority 1 spawn scenario and priority 2
weapon lifecycle scenario as separate files. Priority 1 should be proven first
because a valid map and in-bounds spawn are prerequisites for trustworthy
combat testing. Priority 2 can be traced in parallel, but its final integrated
scenario should run only on a known-good map/session. The broader weapon
component migration is not a prerequisite for fixing a reproduced equip or
respawn lifecycle defect; promote it into the bug fix only if the trace proves
the current identity/slot model prevents a safe, bounded correction.

### Live scenario inspection and steering

An agent must be able to inspect the matching journal while a scenario runs
and issue a normal `--command` to investigate an unexpected state. Commands
submitted during a scenario must be serialized at a declared step boundary
and tagged with the parent scenario ID, intervention ID, reason, and current
step. An intervention that changes gameplay marks the original run as
`intervened`; its original assertions cannot silently remain a clean pass.
The agent can then continue from a recorded checkpoint, or abort and submit a
revised scenario file with a new content hash/revision. Edits to a scenario
file after it was queued must not change the already-running request.

Current limitation: the dev-loop accepts new command requests and appends
them to the same client queue, but it does not provide scenario pause,
step-boundary arbitration, intervention correlation, or assertion invalidation.

## 18. What must be solved before AI commands are reliable

### 18.1 Separate the five command stages

Every AI command must have an observable record for each stage:

```text
Python request
 -> dev-loop control socket accepts request
 -> client receives request on its main/game thread
 -> Terminal resolves the command name
 -> command handler calls the normal gameplay owner
 -> fixed-tick owner applies the action
 -> events.jsonl records result and optional assertion
```

The current `startup.command.dispatch` event proves only that `main.cpp`
called `Terminal::instance().execute(command)` after connection and world-load
gates. It does not prove that the command name was registered, that its
handler ran, or that movement/aim/shoot was applied. A successful test must not
stop at that event.

### 18.2 Explain the failed `agent.move` observation

The 2026-10-13 journal showed startup command dispatch for `agent.move`,
`agent.aim`, and `agent.snapshot`, but did not show the handler events
`avatar.command.dispatch`, `avatar.pose.sample`, or `avatar.command.assert`.
That narrows the first missing stage to the client terminal/handler boundary,
unless the launched executable was stale or the command was never actually
registered in that executable.

The implementation must therefore add bounded terminal evidence:

| Event | Meaning | Required fields |
|---|---|---|
| `dev-loop.command.request` | the Python/control side accepted a request | request ID, command text, run ID, target client PID |
| `terminal.command.received` | the client received text and entered `Terminal::execute` | request ID, command text, build ID, client tick |
| `terminal.command.resolved` | command lookup found a registered handler | request ID, command name, argument list |
| `terminal.command.unknown` | lookup failed | request ID, command name, build ID |
| `terminal.command.completed` | handler returned | request ID, command name, success/failure, client tick |
| `avatar.command.dispatch` | the agent adapter accepted validated arguments | request ID, normalized arguments |
| `avatar.command.rejected` | the agent adapter rejected invalid arguments or blocked state | request ID, command, reason, raw arguments |
| `avatar.command.assert` | the requested gameplay state was checked | request ID, assertion, expected, actual, tolerance, passed |

All records must use the same request ID. The first absent event is the first
diagnostic boundary. A test must report “unknown command,” “stale executable,”
“request not delivered,” or “handler ran but gameplay owner did not apply”
instead of saying that the command simply did nothing.

### 18.3 Use one control path for direct commands and scenarios

`dev-loop.py` should remain the only AI-facing Python entry point. It should
gain two bounded control requests:

```text
python devscripts/dev-loop.py --command "agent.move 1 0 120"
python devscripts/dev-loop.py --scenario-file C:\mimita-v9\devscripts\scenarios\readmewhat.md
```

These invocations must contact the already-running daemon through its existing
loopback control socket. They must not launch a second daemon, inject keyboard
events, type into a window, or edit gameplay state directly.

The daemon must reject the request unless all of the following are true:

- exactly one matching daemon owns the checkout lock;
- the selected client is alive and its executable/build identity is known;
- the client logger is ready;
- the client is connected and the world-load gate is true;
- no earlier bounded scenario is still running, unless the request explicitly
  asks to queue behind it.

The control response must return `accepted`, `queued`, `request_id`, the
client PID, build ID, run ID, and journal path. The caller then waits for
the matching terminal/result event, not for a fixed sleep.

### 18.4 Make the command implementation use the real game owners

The handler contract remains:

- `agent.move` schedules normal input for fixed simulation ticks;
- `agent.aim` uses the normal camera/aim owner;
- `agent.action` produces the normal one-frame action edge;
- `agent.shoot` enters the normal weapon input path;
- `agent.snapshot` reads state without changing it.

No adapter may teleport by writing `Player::pos`, spawn a projectile directly,
rotate an avatar limb directly, or bypass the fixed-tick gameplay owner. The
adapter may only translate deterministic arguments into the same input/action
surface used by ordinary play.

### 18.5 Make scenario JSON deterministic

The scenario file is a development input, not a new gameplay configuration
system. It must contain a stable ID, ordered steps, explicit tick durations,
request IDs generated by the runner, and assertions with tolerances. The
runner must emit `scenario.started`, `scenario.step`, `scenario.assert`, and
`scenario.finished` in the shared journal. It must stop at the first failed
assertion and include the last successful step plus the first missing event.

For avatar rotation, the first scenario should be:

```text
snapshot start
aim at fixed world target
snapshot after_aim
move forward for 120 ticks
snapshot after_walk
shoot once
snapshot after_shoot
```

Assertions should compare camera forward, player position, each physical-body
part world frame, weapon grip/muzzle, and the model normalization source.
Vertex-level evidence is recorded by the model loader; pose-level evidence is
recorded after animation/aim application. Visual review remains a separate
acceptance claim.

## 19. Why the dev-loop sometimes closes or disappears

The loop has several different lifetimes that must not be confused:

1. The visible dashboard is a reconnectable view; closing it does not stop the
   dev-loop daemon.
2. The Python dev-loop daemon owns the source watcher, control socket, status
   file, build worker, and dev-loop-launched client.
3. `devscripts/dev-loop-watch.py` is the process watchdog that restarts a dead
   or safely replaceable daemon; it is not a second build/game controller.
4. The dedicated server has an independent lifetime and may remain after the
   client, dashboard, or Python daemon stops.

The current implementation enters its shutdown path when the daemon receives
`Q`, Ctrl-C/console termination, an unrecovered exception, or an external
process close. Its `finally` block stops daemon-owned clients, closes the
control socket, writes a stopped status, and leaves the persistent server.
`--auto-restart` can relaunch a dead client only while the daemon itself is
still alive; it cannot revive a closed Python process. `--headless` hides the
game client and consoles; it does not make the Python daemon persistent.

The required design is one self-starting user/AI entry point, not a second
supervisor application that the user must manage. The existing
`devscripts/dev-loop-watch.py` is the watchdog helper in this design. An AI call such as
`python devscripts/dev-loop.py --command "agent.move 1 0 120"` is both the
command interface and recovery entry point; opening the desktop shortcut is the
visible dashboard entry point:

- The entry point ensures the one watchdog and one healthy daemon for this
  checkout, checking PID, authenticated control socket, heartbeat, run, and
  source identity. A main-checkout entry point reuses the coordinator dashboard
  or starts it when absent; lane entry points ensure only their own daemon.
  Dashboard startup is serialized, and the coordinator reconnects to current
  status and journal activity from every registered lane.
- If the daemon is healthy, the entry point sends the request to it and exits
  with the request result.
- If the daemon is absent, stale, or has a different script identity, the
  entry point starts exactly one background instance of the same
  `dev-loop.py`, waits for it to publish ready status, then sends the request
  once. It must not start duplicate daemons or duplicate a command during
  recovery.
- The background instance stays alive between requests so its watcher,
  builder, status, and command socket remain ready. It does not exit just
  because one AI command finished or the game client closed.
- The daemon writes a heartbeat and last-exit reason to the status snapshot.
- Every uncaught exception is written to the run journal before shutdown.
- A client exit records exit code, signal/termination reason, and whether the
  daemon attempted recovery.
- Every managed game-client exit is written to the run journal as an
  `dev-loop.instance.exited` event and atomically to
  `.dev/last-game-client-exit.json`. The record includes run/instance identity,
  PID, executable, UTC time, decimal and hexadecimal exit code, classification,
  available crash artifacts, and the last bounded client-journal events. A
  zero exit code is reported as a normal process exit with an unknown caller;
  it is not claimed as proof that the user closed the window. A missing exit
  code is reported explicitly as unavailable. The dashboard surfaces this
  record as `LAST GAME CLIENT EXIT` until another client exits.
- The watchdog holds a verified process handle to each checkout-owned managed
  client while it is alive. If the Python daemon disappears before it records
  the client exit, the watchdog writes the same durable exit report from the
  retained process handle and the last client journal events before replacing
  the daemon. It also records a terminated daemon's exit code when available.
  The report distinguishes observed facts from an unknown close cause; a DLL
  swap immediately before the last client event is evidence of timing, not a
  proven crash cause.
- The status command distinguishes `daemon_alive`, `client_alive`, and
  `server_alive`.
- A control request can explicitly stop the client, server, or whole daemon;
  normal client exit must not silently stop the server.
- The entry point starts the daemon in a durable process session and ensures
  the watchdog is available. Daemon stdout/stderr go to a durable log. Closing
  the short-lived AI command window or the dashboard does not close the daemon.
- The loop refuses to start a competing daemon and reports the existing PID,
  status path, control port, journal path, and recovery instructions.

This design keeps the loop available during AI work without asking the user to
keep the dashboard open as a lifetime anchor or manage a second supervisor
application. The watchdog keeps the daemon alive during the Windows session. If
Windows, a user, or an error still closes the watchdog or daemon, the next
`--command`, `--scenario-file`, or `--ensure-running` call must restore the
watchdog/daemon before sending work. No software can promise that a process is
literally impossible to close; the guarantee is that the normal AI entry point
detects missing processes, explains the last known reason, and ensures exactly
one healthy replacement before proceeding.

### 19.1 The exact process topology

The implementation and every future investigation must distinguish the
dashboard, one-shot command entry point, watchdog, daemon, game client, and
dedicated server. The dashboard is presentation only; the watchdog owns daemon
recovery; the daemon remains the only build/game/control authority:

```text
Desktop shortcut -> dev-loop.py dashboard entry
  -> ensure dev-loop-watch.py watchdog
  -> ensure one dev-loop.py daemon
  -> attach visible terminal dashboard to daemon status

AI/task runner -> short-lived dev-loop.py command entry point
  -> ensure watchdog/daemon if absent; otherwise reuse them
  -> send one request to the same Python dev-loop daemon
       -> dev-loop-launched MiMITA client
       -> dev-loop-launched dedicated server

dev-loop-watch.py -> monitor/restart only the identified dev-loop daemon
```

The responsibilities are deliberately separated:

| Process/role | Owns | May restart | Must not silently restart or kill |
|---|---|---|---|
| dev-loop.py dashboard entry | ensure watchdog/daemon and attach one visible view | the dashboard view only | unrelated Python processes, game/server processes |
| dev-loop.py command entry | ensure one matching watchdog/daemon and forward one command/scenario | the same script in background daemon mode | unrelated Python processes, unrelated game/server processes |
| dev-loop-watch.py | watchdog lock, daemon liveness/source identity, bounded daemon recovery | the identified dev-loop daemon only | a second daemon, unverified server, or healthy client/server pair |
| Python dev-loop daemon | file watcher, build worker, control socket, status, command queue, owned client lifecycle | its owned client when `--auto-restart` is enabled; itself only through controlled replacement | an unverified server or duplicate command |
| MiMITA client | gameplay, terminal registry, fixed-tick input, animation, snapshots | only through the daemon's controlled launch/recovery path | the Python daemon or dedicated server |
| dedicated server | authoritative server state and server tick | only through explicit server replacement/stop policy | merely because the client, dashboard, watchdog, or daemon exits |

An implementation must never use “the EXE is open” as proof that the dev loop
is available. The minimum availability check is:

1. the recorded daemon PID is alive;
2. the recorded control socket accepts the current token;
3. the heartbeat is newer than the configured heartbeat timeout;
4. the status file identifies the current run and journal;
5. the client and server identities are separately reported.

If the daemon is absent, `--command`, `--scenario-file`, and
`--ensure-running` must start one daemon, wait until its authenticated control
socket and heartbeat are ready, then continue. If recovery fails, they return
`DAEMON_START_FAILED` with the exit reason and log location. `--status` stays
read-only and reports `NO_RUNNING_DAEMON`; it does not start anything.

### 19.2 Why the current Python daemon becomes stale

`dev-loop.py` is ordinary long-running Python code. It imports and executes its
functions when the process starts. The source watcher notices source changes
for the game build, but it does not reload the already-running Python module.
Consequently:

```text
edit dev-loop.py
  -> the file on disk is newer
  -> the existing Python interpreter still has old functions in memory
  -> old command/status/queue behavior continues
```

This is why a new field such as `delay_ms_after` can exist in the file and be
missing from a live journal. The journal belongs to the old daemon, not to the
new source on disk. This is a daemon-activation mismatch, not evidence that
the new source branch failed.

The status record must therefore identify both:

- the daemon source identity: script path, script hash, daemon start time,
  daemon PID, and implementation/status schema version;
- the game identity: build ID, executable path, executable hash, source
  generation, client PID, server PID, run ID, and journal path.

Before interpreting a runtime result, compare the requested source identity
with the daemon identity and compare the selected executable identity with the
live client/server identities. If either comparison fails, report
`DAEMON_SOURCE_MISMATCH` or `BUILD_IDENTITY_MISMATCH` before debugging
gameplay.

### 19.3 Required daemon self-update/restart behavior

The Python daemon is not required to hot-reload arbitrary Python functions in
place. That would leave old threads, queues, sockets, and object state mixed
with new code. The required behavior is a controlled daemon replacement:

1. The watcher detects that `devscripts/dev-loop.py` or a directly imported
   dev-loop module changed.
2. The daemon finishes or cancels only the current build operation according
   to the documented cancellation policy.
3. The daemon writes `dev-loop.daemon.restart_requested` with the old script
   hash, new script hash, PID, run ID, reason, and whether a scenario is
   active.
4. The daemon stops accepting new commands and returns
   `DAEMON_RESTARTING` to new control requests.
5. The daemon drains or explicitly marks the command queue. It must never
   duplicate a command after restart. Every queued request is marked
   `preserved`, `cancelled`, or `completed`.
6. The daemon closes its control socket and writes a final handoff record.
7. The next CLI entry point starts exactly one replacement daemon using the
   new script identity. The same script is used as the bootstrap and daemon;
   no separate supervisor application is required.
8. The replacement daemon obtains the checkout lock, creates a new control
   token, opens or adopts the documented current run, and writes a new
   heartbeat.
9. The replacement daemon reports whether the existing client/server pair was
   preserved, revalidated, or intentionally relaunched. A Python-script
   restart must not automatically replace a healthy game pair unless the
   launch policy explicitly requires it.

The CLI entry point may detect the stale script hash and perform this
controlled replacement. The important contract is that the old interpreter
cannot continue presenting itself as the current daemon after its source
identity changed.

### 19.4 Visible native dashboard, daemon, and watchdog

The intended desktop experience is: the user opens the existing shortcut to
`devscripts/dev-loop.py`, sees a native status window, and can leave it open to
watch builds and game runs. The window shows selected and active build IDs,
whether the client and server are alive, the selected mode, scenario evidence,
and the exact `events.jsonl` path. It is a separate window from the MiMITA game.

The system has three distinct roles. Keep `devscripts/dev-loop.py` as the
canonical entry point and the single owner of build/run/control state. Keep
`devscripts/dev-loop-watch.py` as the detached watchdog that ensures the
dev-loop daemon is running. The native dashboard attaches to daemon status; it
is a mode of the existing script or a small presentation helper, but it is not
a second build/game owner. Do not add a second watchdog
or competing daemon architecture.

```text
Desktop shortcut -> dev-loop.py entry point -> ensure watchdog + one daemon
                 -> open/attach one visible native dashboard

dev-loop-watch.py (background watchdog) -> restart one failed/stale daemon

AI calls dev-loop.py --command / --scenario-file
  -> connect to that same daemon; do not open another dashboard
  -> daemon runs normal build/game/scenario owners
  -> events.jsonl records correlated evidence
  -> dashboard shows build identity, runtime/scenario evidence, and recent output
```

The desktop shortcut opens a visible native window without relying on inherited
console output. The GUI attaches to the one daemon and refreshes structured
status in place. If Tkinter is unavailable or the GUI cannot start, the
terminal dashboard remains a readable fallback. Give the window a stable title
containing the checkout name and run ID.

Dashboard presence is user-controlled by
`.dev/dashboard-policy.json`. The coordinator dashboard is required by default;
the watchdog and mutating dev-loop commands ensure it exists when absent. A
temporary `X` close may be restored; `--dashboard-policy off` is the explicit
persistent opt-out, and `on` restores it. Pure `--status` remains read-only and
does not create a dashboard. Only one coordinator dashboard may exist.

Dashboard and game visibility are independent:

```text
dashboard_visibility = visible | hidden
client_visibility    = visible | headless
```

The normal desktop shortcut defaults to `dashboard_visibility=visible`.
`--headless` and the existing game visibility toggle affect only the game
window. Hiding the game must leave the dashboard visible. AI command and
scenario calls use the control socket and do not create a dashboard for each
request.

On Windows the native dashboard is its own shell application window, separate
from the daemon and any terminal used to start it. Its unowned top-level HWND
must carry `WS_EX_APPWINDOW` and clear `WS_EX_TOOLWINDOW`, and its process uses
the stable AppUserModelID `MiMITA.DevLoop.Dashboard`. Reapply the app-window
style when the window is restored so it remains available from the taskbar,
Alt+Tab, and Win+Tab. The GUI event loop stays alive until the person closes
the dashboard; closing it detaches the view without stopping the daemon or
game.

The daemon must remain available while the Windows user session and host are
running, even if the dashboard is closed or restarted. Closing the dashboard
detaches the view; it does not stop the daemon, client, or server. The existing
watchdog is responsible for detecting a dead daemon, recording its exit reason,
and restarting exactly one daemon with bounded recovery. It must preserve a
healthy identified game/server pair and must not create duplicates. A dashboard
reopen reconnects to the current daemon and fetches current state. The next
shortcut or AI invocation must be able to start the watchdog/daemon if absent
and adopt only a run whose identity is verified. Do not promise persistence
across Windows shutdown, logoff, or power loss.

Show at minimum: watchdog and daemon health/heartbeat, their role labels and
PIDs, build phase and latest-versus-running build identity, client/server
status and PIDs, game uptime, mode, game-window visibility, run ID, last
error/recovery action, and journal path. For each Python process, show its
script path as well as the PID so the user can match it to Task Manager. Use
stable human-readable role names: `MiMITA Dev Loop Watchdog`, `MiMITA Dev Loop
Daemon`, and `MiMITA Dev Loop Dashboard`.

Keep each status field stable and update it in place; never append the full
status block again just because uptime or another value changed. The native
window opens restored at 500x500 and remains resizable. Use a custom black
title bar with minimize, maximize/restore, and close controls, plus resize edges.
Keep launch/build and server/client/stop/restart controls visible in a fixed
footer while status panels scroll independently above them.
At compact sizes, show a concise build/runtime summary and the newest build or
loop activity lines that fit in the visible output pane; reveal full hashes,
scenario evidence, and journal details as the window grows. Keep launch/build
controls visible. The activity area keeps bounded scrollback so the newest
output stays visible during live refresh and older output remains reachable by
scrolling. Do not cap the visible feed to an arbitrary fixed number of lines;
status refreshes alone never enter its scrollback. Provide a dashboard-only
pause/freeze control so the user can select or copy a stable snapshot while the
watchdog, daemon, game, and scenario continue running. Resuming refreshes from
current state and marks when the view was refreshed; it must not present a
frozen `RUNNING` value as current.

The **More** menu contains a **Launch mode** picker populated from
`dev-launch-modes.json`. The picker uses a scrollable list with a vertical
scrollbar, marks the daemon's selected mode, and changes the next launch
through the authenticated `set-launch-mode` control. The launch
control and key `1` use the latest valid published artifact through the current
stable launch path. Show elapsed seconds with two decimals from the dashboard
keypress to client-process creation and to completion of launch readiness
checks. While pending, show elapsed time and the current milestone. If launch
fails before either milestone, show available timing and the failure reason.

Use a pure black background, red labels and outlines, and the local MingLiU
font at `C:\\important\\mingliu-font\\mingliu.ttf` when available. Keep the
controls plain and sharply bordered. Emphasized build/runtime values, including
mode and map values, cycle through rainbow colors over four seconds; their
labels remain red. Show the running artifact separately from the latest
published artifact. When both identify the same executable SHA-256, show both
identities in green. A completed `published_current` state reads `UP TO DATE`
with the latest build's UTC ISO 8601 ID and no elapsed timer. Show elapsed time
only for pending or active builds. At compact sizes, show a short hash prefix
and let a click copy the full timestamp and SHA-256; reveal the complete values
when expanded.

On Windows, a Python process normally remains `python.exe` in Task Manager's
Image Name column. Do not pretend that a script can rename that executable
image. Pass a stable role marker in each managed process command line (for
example, `--dev-loop-role=watchdog`, `--dev-loop-role=daemon`, or
`--dev-loop-role=dashboard`). The dashboard must show the role label, PID,
interpreter image name, role marker, and exact script path. In Task Manager, the
Image Name may still be `python.exe`, but its Command Line column must
unambiguously show the role marker and script. Keep the initial implementation
Python-first and cross-platform; do not add a compiled per-role wrapper solely
to change the Task Manager Image Name. If a distinct native process image later
becomes a hard requirement, document and review that platform-specific tradeoff
separately.

If the daemon is unavailable, show that state and retry or provide an actionable
error; never leave stale `RUNNING` status displayed as current. Keep the status
file and durable logs usable when the dashboard is hidden or disconnected.

The dashboard owns the keyboard. It captures `1`, `2`, `V`, `A`, `Q`, `X`, `P`,
and `R` and forwards each daemon action as an authenticated control request over
the local control socket; the detached daemon never reads the keyboard itself.
Keys `1`, `2`, `V`, and `A` therefore work whenever the dashboard is open,
regardless of whether any console is attached to the daemon. The `Restart GUI`
button is a local view-lifecycle action: it closes and cleans up the current UI,
releases its singleton lock, and re-executes the same dashboard command to load
updated Python code. It does not send a daemon control request. Section 22.2 is
the single canonical table of dashboard controls; it also documents the
current-setting rows, the keypress-to-daemon path, and the difference between
closing the view (`X`), reloading only the view (`Restart GUI`), and intentionally
shutting down the daemon (`Q`).

#### Implementation status (2026-10-17)

Implemented:

- `devscripts/dev-loop.py` is one entry point with roles selected by flags:
  `--daemon` runs the daemon, the default (and `--dashboard`) opens the visible
  dashboard, and `--command`/`--scenario-file`/`--request launch`/`--ensure-running`
  are one-shot control clients.
- The entry point ensures exactly one `devscripts/dev-loop-watch.py` watchdog
  (started detached with `--dev-loop-role=watchdog`) and one daemon (started by
  the watchdog with `--daemon --dev-loop-role=daemon`), waits for the
  authenticated control endpoint, and never starts duplicates (locks prevent
  them). Daemon detection must identify the daemon role or verify the daemon
  lock owner; a dashboard or one-shot command process running the same script
  is not a daemon and must never block daemon startup. `--status` remains
  read-only.
- `--command`/`--cmd` sends one command, waits for the correlated
  `dev-loop.command.delivered`/`terminal.command.completed` (or a reasoned
  rejection) from the exact live journal, prints the result, and opens no
  dashboard.
- The dashboard renders a fixed, non-scrolling status area refreshed in place,
  shows watchdog/daemon/dashboard roles, PIDs, interpreter image name, script
  paths, a `Settings` row (auto-restart, next-launch visibility, selected mode),
  build phase and latest/running build, server/client state and uptime, mode,
  run id, game-window visibility, last error/recovery message, the exact
  `EVENTS_JSONL_PATH`, and a bounded recent-activity area. The title names the
  checkout.
- The dashboard owns the keyboard: `1` build/launch, `2` launch-mode picker
  (Enter selects, Esc cancels), `V` toggle client visible/headless, `A` toggle
  auto-restart, `Q` explicit daemon shutdown, `X` close the view only, `P`
  freeze, `R` resume. Each control key is sent as an authenticated control
  request to the daemon over the control socket; the detached daemon no longer
  reads the keyboard. The dashboard must show whether each request was accepted
  or why it failed; it must not display “requested” as if a failed request had
  been sent. See section 22.2 for the canonical table.
- Dashboard status is rendered in rainbow colors when the terminal supports
  ANSI/VT, with a complete plain-text fallback otherwise; color never carries
  error or state meaning by itself.
- An explicit `Q`/`--request stop` writes a stop-intent marker that the watchdog
  honors (`dev-loop.watcher.stop-respected`) instead of immediately restarting
  the daemon. A later dashboard open or `--ensure-running` clears the marker and
  starts the loop again.
- `devscripts/dev_loop_terminal.py` owns the platform terminal work: it enables
  Windows virtual-terminal processing, sets the window title, and prefers to
  relaunch the dashboard in an opaque Windows Terminal window, falling back to
  the current Windows console when Windows Terminal is unavailable.
- Dashboard attach/detach and watchdog/daemon start/recovery are recorded as
  categorized `dev-loop.dashboard.*` / `dev-loop.watcher.*` events in the
  canonical journal; no parallel gameplay log is created.

Not yet exercised in this environment: the Windows Terminal relaunch path
(`wt.exe` was not installed on the validating machine, so the standard-console
fallback was used), and the human visual reading of the live window.

#### Acceptance

1. Opening the canonical shortcut produces one real visible terminal with live
   status; it never substitutes a blank/transparent window. Rainbow colors are
   used where supported, with complete plain-text fallback.
2. The dashboard shows labeled watchdog/daemon/dashboard process identities and
   PIDs, build-in-progress and build success/failure, running/latest build
   identity, game status and uptime, server state, mode, and journal path. The
   Task Manager Command Line column clearly distinguishes watchdog and daemon
   roles even if both have `python.exe` as their Image Name.
3. Status refresh changes fixed rows in place; it does not add repeated status
   blocks or force old text to scroll away. The user can pause/freeze the view,
   select/copy it, and resume without pausing game or scenario execution.
4. Hiding the game leaves the dashboard visible; dashboard visibility does not
   silently change game visibility.
5. Closing/reopening the dashboard leaves the watchdog and daemon available,
   reconnects to the one current daemon, and displays current rather than stale
   status.
6. Repeated shortcut launches and AI `--command`/`--scenario-file` calls reuse
   exactly one watchdog and daemon and do not duplicate builds, clients,
   servers, or scenario requests.
7. A daemon crash produces a recorded exit/recovery chain. Watchdog recovery
   restores the control endpoint or reports a clear failure. An explicit stop
   remains stopped until a later explicit start/ensure request.
8. Runtime acceptance names the exact executable/build, watchdog and daemon
   identities, client/server PIDs, and `EVENTS_JSONL_PATH`. A visible dashboard
   alone is not proof that a command reached the gameplay owner.

### 19.4a AI restart authority for the dev loop (always allowed)

An AI agent is always allowed to restart the dev-loop daemon and any
dev-loop-owned game process whenever it wants or needs to, including to pick up
edited `devscripts/dev-loop.py` code, to clear a stale daemon source identity
(`DAEMON_SOURCE_MISMATCH`), to recover a wedged control socket, or before a live
scenario. This is an explicit, standing authorization and does not require
asking first.

The two hard conditions on that authorization are:

1. **Restart it after.** The agent must start a working dev-loop daemon before
   finishing the step, and must never leave the dev loop dead or absent.
2. **Keep it running.** After the restart, verify one healthy daemon owns the
   checkout lock and reports a live control endpoint/status. If a restart
   fails, keep trying or report the failure loudly; do not silently continue
   with no loop.

Do not restart processes that are not owned by this checkout. Preserve
unrelated running processes, and preserve a healthy matching game pair unless
the change or scenario explicitly requires relaunching it.

**Always-on watcher (implemented 2026-10-17).** The supervisor is
`devscripts/dev-loop-watch.py`. It:

- detects the exit of the checkout-owned dev-loop daemon and promptly restarts
  it from the current `devscripts/dev-loop.py`;
- detects a daemon whose recorded `daemon_script_hash` (in
  `.dev/state.json`) differs from the on-disk hash and performs the
  controlled replacement in `19.3`; while a live run is present it defers the
  replacement by default (`dev-loop.watcher.source-change-deferred`) so a
  healthy game pair is not replaced, unless `--force-source-change` is set;
- keeps exactly one daemon alive per checkout (its own lock plus the daemon
  lock), never spawns a competing/duplicate loop, and clears a stale daemon
  lock only after confirming its PID is dead or confirming that a reused live
  PID does not identify this checkout's daemon;
- records `dev-loop.watcher.started` / `dev-loop.watcher.restarted` with old/new
  daemon PID and script hash in the active journal, and logs a visible error if
  it cannot keep a daemon alive.

Run it detached; it adopts the last-used profile/launch-mode/visibility from
`.dev/state.json` unless overridden, and supports `--once` for a single
check. The daemon now records `daemon_pid`, `daemon_script_hash`, and
`daemon_started_utc` in its status record so a stale daemon is
detectable (`DAEMON_SOURCE_MISMATCH`). The AI restart authority above remains the
fallback if the watcher itself is not running.

**Control health and self-recovery (2026-12-05).** Every watcher cycle checks
the lock PID and sends one authenticated `status` request to the daemon's
loopback control endpoint. A daemon is healthy only when the PID is alive, the
response is accepted, and the returned state identifies that PID. If the lock
is missing or stale but exactly one verified checkout daemon responds, the
watcher repairs the lock to that PID instead of starting a duplicate. If no
verified daemon exists, it starts one and waits up to 30 seconds for an
authenticated status response. Three consecutive failed probes trigger
recovery only when no game run or build is active and the process identity
matches this checkout's exact `dev-loop.py --daemon` command. Recovery stops
only that daemon process, starts one replacement, and verifies its endpoint.
Failed startup attempts are logged once and retried no faster than every 30
seconds; a child process or lock alone is never reported as ready.
When a run/build is active, process identity is ambiguous, or multiple daemon
processes match, the watcher preserves processes, emits a visible blocked
health result, and does not spawn another daemon. Watch state records the last
probe, failure count, PID, endpoint result, and recovery result; transitions
emit `dev-loop.watcher.health` / `dev-loop.watcher.recovery-blocked` events.
Before treating a live lock PID as the daemon, the watcher verifies that its
process command line matches this checkout. If the PID was reused by another
process and no exact daemon matches, the watcher may clear only that stale lock
and start one daemon. Watcher diagnostics are bounded: the watcher keeps a
small rotating diagnostic log, while daemon stdout is not allowed to grow that
log without limit.

Good events: one authenticated status response per healthy cycle; one lock
adoption for a unique responsive daemon; or exactly one replacement after
three failed probes with no active run/build, followed by successful status
within 30 seconds. Bad events: a duplicate daemon, a healthy endpoint reported
unhealthy, a process terminated without exact checkout identity, or a build
request sent before daemon readiness. Context `ctx-f4098cc218e3`, issue
`issue-80dfb9ab9c5c`.

### 19.4b One live stack and windowless agent commands

The checkout must have exactly one live dev-loop stack:

- one `dev-loop-watch.py` watchdog with `--dev-loop-role=watchdog`;
- one `dev-loop.py` daemon with `--dev-loop-role=daemon`;
- at most one visible dashboard with `--dev-loop-role=dashboard`.

Locks alone are not sufficient proof when old Python processes from a previous
script revision or a different Python installation are still alive. Before
starting or recovering a stack, verify the lock owner and scan the process
command lines for this checkout. If more than one watchdog, daemon, or
dashboard is live, report the role, PID, executable, and command line; stop only
verified extra dev-loop roles after the single owner is identified. Never kill
every `python.exe`, unrelated Python tooling, or an unverified game/server.

Daemon discovery must use a supported native process inventory on Windows and
must not depend on PowerShell/WMI commands being installed. If a same-runtime
Python process cannot be inspected well enough to rule out a duplicate daemon,
fail closed and report that the count is unknown. The dashboard shows the
verified root-checkout daemon count and PIDs, labels the expected count as one,
and visibly warns when duplicates are found.

The checkout daemon lock remains held until all build work owned by that daemon
has reached a terminal result. During shutdown, join the active EXE build
worker and the game-DLL worker thread (including its worker subprocess), then
drain and persist their completion records before returning from `DevLoop.run`
and releasing the lock. A worker must never outlive its daemon's lock. If
controlled cancellation is added later, terminate and verify the owned process
tree and persist a terminal `cancelled` result before releasing the lock.

Window policy:

- `--status`, `--command`, `--scenario-file`, `--request`, and
  `--ensure-running` are headless control paths. They must not open or replace
  a dashboard window.
- Only an explicit `--dashboard` invocation or the canonical dashboard shortcut
  may open a visible dashboard.
- `--relaunch-terminal` is an explicit opt-in and must never be implied by a
  one-shot agent command.
- Watchdog and daemon are detached and windowless. Every helper subprocess uses
  `CREATE_NO_WINDOW` and must not steal focus. Their roots own a hidden console
  (`CREATE_NO_WINDOW`, not `DETACHED_PROCESS`) so nested scripts inherit the
  invisible console instead of allocating new ones.
- A GUI-subsystem parent has no console to inherit. Processes such as the
  Windows launcher must pass `CREATE_NO_WINDOW` when creating console-subsystem
  children (`python.exe`, the game, or any future script). Hidden creation at
  this boundary covers the child and all of its descendants.
- `open-dev-loop-dashboard.py` is the windowless dashboard launcher
  (`pythonw.exe`); a visible Python console is a defect unless the user
  explicitly requested a terminal dashboard.

### 19.4c Dev-loop-owned script jobs (R-DEVLOOP-JOB-01)

AI and background scripts run as jobs owned by the single root dev-loop daemon
instead of as detached ad-hoc processes:

- `python devscripts/dev-loop.py --job-run ...` starts a job and streams its
  combined stdout/stderr until exit; `--job-bg` returns after start.
- `--job-list`, `--job-status ID`, `--job-log ID`, and `--job-stop ID` expose
  the persisted state and saved output. Normal human CLI invocations that do
  not use the job surface keep their existing behavior.
- Each job record carries `job_id`, owner, command/cwd, PID and
  `process_started_utc`, `started_utc`/`finished_utc`, status, exit code, and
  saved log path. Output is combined live into the log and mirrored through the
  daemon status to the dashboard.
- On Windows every job runs in a Job Object with
  `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` and a hidden console created with
  `CREATE_NO_WINDOW` plus hidden startup info. Descendants stay in the job and
  inherit the hidden console; closing the job or stopping the job terminates
  any remaining descendants. Stop validates the owned job identity and never
  touches unrelated processes. On daemon shutdown, active jobs are stopped and
  verified.
- The dashboard SCRIPT JOBS section lists recent jobs (owner, PID, start time,
  status, exit code) with a Stop action for active jobs and a live combined
  stdout/stderr tail for the selected job.

Good events: `dev-loop.job.started` records job/owner/PID/log and hidden job
state; `dev-loop.job.finished` records status/exit code; `dev-loop.job.stop_requested`
records an owned stop; the nested probe logs `ROOT`/`CHILD`/`GRANDCHILD` with
`gw=0` and all three PIDs appear in the job's `process_ids` before stop.
The visible-window watcher records zero new console windows.

Bad events: a new visible console/Windows Terminal window appears during a job
run, nested probe, or launcher proof; a descendant is outside the job or
survives stop; a job has no owner/PID/start/exit record; a job status keeps
updating without output reaching the dashboard; or a GUI launcher starts a
console child without `CREATE_NO_WINDOW`.

Numbers: zero new visible console windows per job or launcher proof; zero
nested descendants alive after stop or root exit; live dashboard status/log
refresh at least once per second while a job is active.

Current investigation and 2026-11-17 finding:

- A duplicate Python312 watchdog/daemon stack was created while a Python314
  stack was already live. The stale/missing watchdog lock let a one-shot
  `--ensure-running` path start a new interpreter stack instead of adopting the
  live daemon. `ensure_running` now scans for a live daemon first and refuses to
  create a duplicate when the control endpoint is unresponsive.
- `python devscripts/dev-loop.py --ensure-running`, `--command`, `--status`,
  and `--request` are headless. They must not open a dashboard or Python console.
- A visible dashboard is created only by an explicit `--dashboard`/shortcut.
  `--relaunch-terminal` is an explicit opt-in, not an implied behavior.
- Remaining TODO: audit every wrapper/shortcut that reaches
  `run_dashboard`, `start_dashboard_detached`, `start_watchdog_detached`, or
  `start_daemon_detached`; add `dev-loop.duplicate-stack.detected` with role,
  PID, interpreter, script path, and command line; and prove two consecutive
  `--ensure-running` calls leave exactly one watchdog and one daemon with no
  new window.

### 19.5 Why a command can be visible but have no gameplay effect

#### Approved agent-build delivery

An approved `agent-build` request is not consumed merely because the
coordinator records `approved`. The CLI must first reach one authenticated
root daemon, then the daemon must emit an accepted `dev-loop.control` event
containing the approved request ID. The coordinator request must transition
through `queued` and `building`, and the worker attempt ID must be linked back
to that request. A daemon discovery, identity, authentication, or send failure
must return a nonzero result with the request ID and actionable failure reason;
it must never print or report accepted/queued. The approved state is retained
until the daemon actually accepts it, and the caller must make the remaining
approved-but-undelivered state visible.

Regression test: `python -m unittest
devscripts.quality.test_dev_loop_request_delivery -v` verifies that when
`ensure_running` cannot authenticate a daemon, `agent-build` exits nonzero,
reports the recovery failure, and does not call the control-send path. A
successful dispatch requires a separate integration check that matches the
control event, coordinator request transition, and worker attempt ID. The
watchdog regression `test_ambiguous_daemon_identity_is_never_terminated` in
`devscripts/quality/test_dev_loop_watch.py` verifies that ambiguous process
identity blocks termination and replacement.

### 19.5 Why a command can be visible but have no gameplay effect

Every command must be diagnosed through this exact chain:

```text
1. request accepted by Python control client
2. request accepted by the daemon control socket
3. command record appended to the client queue
4. client consumes the record after readiness/world-load gates
5. Terminal receives the command
6. Terminal resolves the command name
7. handler validates and dispatches to the normal owner
8. fixed-tick owner applies movement/aim/action/shoot
9. snapshot or assertion observes the changed state
```

The meaning of each result is narrow:

| Last observed stage | What is proven | What is not proven |
|---|---|---|
| control response | daemon accepted or rejected the request | client received it |
| queue record | request was written for the client | client consumed it |
| `dev-loop.command.delivered` | client read the queue record | Terminal found a handler |
| `terminal.command.received` | Terminal entered command execution | handler changed gameplay |
| `terminal.command.resolved` | command name had a registered handler | fixed-tick state changed |
| `terminal.command.completed` | handler returned | movement/aim/shoot succeeded |
| `avatar.command.dispatch` | adapter accepted validated arguments | gameplay owner applied them |
| owner-applied event | normal gameplay owner consumed the action | visual appearance is correct |
| `agent.snapshot` / assertion | observed state at a known tick | human visual acceptance unless separately reviewed |

The first missing stage is the first useful diagnosis. A test must not report
“the command did nothing” when the evidence can say “the client was stale,”
“the command was queued behind the world-load gate,” “the name was unknown,”
or “the handler ran but the fixed-tick owner never applied the action.”

### 19.6 Required recovery and failure matrix

The following outcomes must be explicit and independently testable:

| Failure | Required result | Allowed recovery |
|---|---|---|
| daemon exits unexpectedly | heartbeat stops; status preserves last heartbeat and durable log records exit reason if possible | next command/scenario entry point starts one replacement daemon |
| client exits while daemon lives | client exit report includes PID, decimal/hex code, classification, last client events, and crash artifacts | daemon may relaunch only when `--auto-restart` policy allows |
| client or daemon exits before the daemon records it | watchdog writes a durable exit report and a conspicuous `GAME CLIENT EXIT` / `DEV-LOOP EXIT` line | watchdog keeps its existing daemon-recovery policy; it does not relaunch the game client |
| server exits while client lives | server exit event and client connection state are recorded | explicit server relaunch/replacement policy only |
| script changes while daemon lives | daemon/script identity becomes stale or controlled restart begins | next command entry point performs one daemon replacement |
| build succeeds while client lives | new artifact is published; current client remains on old verified build | explicit launch request selects new artifact |
| build fails | old artifact remains identifiable but stale for new source | no launch of the stale artifact as current |
| control socket is absent | `--status` reports `NO_RUNNING_DAEMON`; a work request waits for daemon readiness | `--command`, `--scenario-file`, or `--ensure-running` starts one daemon |
| second daemon requested | request is rejected with existing PID/status/control details | use the existing daemon |
| client and server build IDs differ | launch/rejoin is rejected or explicitly reconciled | controlled replacement of the mismatched owner |

The system must not “fix” these cases by killing every `mimita.exe`, every
`python.exe`, or every server process. Ownership must be proven from the
checkout, run ID, executable identity, command line, and recorded PID.

### 19.7 Investigation note: daemon availability and one-command room launch

The user reports that the development loop sometimes disappears while the
game executable or server remains in the background. They also report that
leaving a room can make it unavailable, and that running `ss` can report a
missing room identity or require leaving/joining more than once. These are
separate ownership failures and must be diagnosed independently.

The current source/spec comparison identifies these concrete gaps:

- `devscripts/dev-loop.py` currently runs as a foreground Python process. Its
  `finally` block closes the control socket and writes stopped status; a later
  `--command` call does not currently restart it. This is the main mismatch
  with the user's desired workflow.
- Current `state()` writes `run_alive` as `server_alive OR client_alive`. It
  does not report whether the Python daemon itself is alive. The status file
  can therefore say the run is alive because a server remains, even when the
  command/control owner is gone. This does not meet section 19.1's availability
  check, which requires a live daemon PID, authenticated control socket, and
  fresh heartbeat.
- `--auto-restart` is a client recovery option; it is not a daemon supervisor
  and it must not replace a live client after a successful build. A dead client
  may be relaunched; a live client remains on its current executable until an
  explicit launch/restart request. Closing the terminal, Ctrl-C, console
  termination, or an uncaught Python exception can end the daemon while leaving
  the separately owned server.
- `config/command-aliases.json` maps `ss` to
  `server_start_preset sandbox_1`. The desired behavior in networking
  section 67.1 is one idempotent start-or-rejoin action. The helper now
  follows the room-code start path and reuses a live matching local server;
  end-to-end behavior remains unverified.
- At the time of the original investigation, the terminal helper rejected an
  already-running server and queued a localhost direct address, so it could
  neither reuse the room nor follow the GUI registration handshake. On
  2026-10-16, `launchServerPresetAndJoin()` was changed to queue the registered
  room-code path for a newly launched, reused, or in-process preset server.
  It compares an existing external server's live process and basic preset
  settings before reuse. This source change still needs a live leave-once,
  `ss`-once acceptance run.
- The historical report “room identity not found” was not found as a literal
  in the inspected network/terminal owners. The exact user-facing text and
  journal event still need capture during a fresh reproduction before
  assigning that separate failure diagnosis.
- `src/network/multiplayer-tick.cpp` intentionally rejects a WELCOME packet
  whose run ID or build ID differs from the client's expected identity. This
  guard protects against joining the wrong server and must not be removed to
  make `ss` appear to work. The launch/rejoin owner must instead resolve the
  old connection/server and start or join the intended matching instance.
- The GUI room-code path polls the server's room-file result and sets
  `gPendingConnect.roomCode`. The terminal preset helper now uses this same
  path instead of queuing a gameplay `directAddress`. `server_leave` still
  disconnects only the client (`src/terminal/network-commands.cpp`, around
  lines 516-523); the helper now reuses a live matching preset server and its
  published room code. If the connection is still active, the command says
  the player is already in a game and leaves it unchanged.
- The current `npc-navigation` profile binds its dev-loop-launched server to
  `127.0.0.1:1357` (`devscripts/dev-profiles/npc-navigation.json`), and the
  general bind preflight treats loopback as the normal local-test policy
  (`devscripts/dev-loop.py`, `build_server_args()` and
  `validate_firewall_policy()`). This is suitable only for a local-only test;
  it does not satisfy the required `ss` online-room scenario. The dev-loop
  control socket's separate loopback address is local AI-to-script IPC and is
  not the gameplay connection.
- `src/terminal/network-commands.cpp` constructs preset settings from the JSON
  preset then delegates to the helper. The intended contract is to apply those
  same map/mode/player/NPC settings using the same registered server startup
  and room join flow as the GUI buttons. Keep the command as a shortcut for
  those setup actions, not a second local-only server implementation. Player
  gameplay actions must still originate from the client and reach the
  authoritative server over its normal packets.

Read-only evidence from 2026-10-16: `.dev/state.json` reported build 2429 as
the latest current artifact, an adopted server PID 33140 still running build
2427, `builds_match=false`, and no client PID. The control port and token were
present, but this snapshot did not contain a daemon PID, daemon heartbeat, or
daemon source hash. This establishes a stale server/build mismatch and
insufficient daemon-liveness reporting for that snapshot. It does not prove
that this exact mismatch caused the user's earlier “room identity not found”
message; that message and the leave/second-leave sequence still need a fresh
runtime journal from reproduction.

### Launch incident: build 2430 did not reach the client launch step

Evidence supplied and inspected for run `20261016_074515`:

- `--versioninfo` succeeded for `.dev/builds/2430/mimita.exe`; this proves the
  selected executable could run the bounded identity probe, not that its
  server mode started successfully.
- The dev-loop journal recorded `dev-loop.launch.args` for server PID `10820`,
  build path `.dev/builds/2430/mimita.exe`, and bind `127.0.0.1:1357`.
- The journal then recorded phase `server_logger_missing`. It contains no
  matching `logger.started` event for process role `server` and PID `10820`.
- `DevLoop.launch_latest()` waits up to 20 seconds for exactly that event. If
  it does not find it, it saves `server_logger_missing`, stops that owned
  server, and returns before constructing or launching the client.
- The saved state showed `server_ready=false`, no client PID, and
  `build_status=server_logger_missing`. A later process check found PID `10820`
  no longer running. The client was therefore never launched; `[1]` did run
  its launch path, but it stopped at server readiness.

The exact reason the server did not write `logger.started` is not proven. The
journal has no server startup error or server exit code. The launcher does not
capture the child's stdout/stderr into a durable diagnostic record, so the
first startup error may have existed only in transient console output. `--versioninfo`
working does not rule out a failure specific to `--server`, logger setup, a
port conflict, or another startup dependency; these remain possibilities, not
findings.

### Launch incident: build 2431 did not reach the client launch step

Evidence supplied by the user for run `20261016_075225`:

- The selected executable's `--versioninfo` succeeded for build 2431.
- The journal recorded `dev-loop.launch.windows` before server launch,
  `dev-loop.launch.args` for the server, and then phase
  `server_logger_missing`.
- The journal had no matching server `logger.started` event. The dev loop
  stopped that server child and returned before the client creation code.
- The console later showed `RUN: NOT RUNNING`, no server/client PIDs, and no
  events path for the run. Therefore the game window was not launched by this
  attempt: the server readiness gate prevented it.
- Source review confirms `StructuredLogger::init()` is the first operation in
  `runServer()` that should emit `logger.started`. The pasted journal does not
  contain the child's exit code or a startup error, so the cause before that
  logger call remains unknown. Do not label this a port conflict or logger
  failure without the next run's process exit result.

The readiness wait now checks whether the child exits while it waits. On
failure, the dev loop records `dev-loop.server.startup_failed` with the exact
PID, executable, exit code when available, journal path, and whether it exited
before the deadline or stayed alive without announcing readiness. This makes
the next reproduction distinguish an early process exit from a live startup
stall. No new live run has yet validated this diagnostic.

There is also a status-ordering gap: on this failure branch the loop writes
`state.json` before calling `stop_server()`. `stop_server()` then clears the
server PID/readiness in memory but does not write another state snapshot. The
saved state can consequently continue to say the server is alive after the
loop stopped it. Also, `run_alive` currently means server alive OR client
alive, so it does not by itself mean “the client launched and is playable.”
The next status update should be written after cleanup and should show daemon,
server, and client liveness separately.

For this failure class, diagnostics should preserve the first server startup
failure or exit result, the matching child PID/role, and the selected build
identity; cleanup should then be reflected in a fresh status snapshot. Do not
report `RUNNING` until the server is ready, the room code is registered, and
the client has launched and passed its readiness/identity checks.

The desired simple behavior is:

```text
AI calls dev-loop.py --command "ss"
  -> entry point makes sure one current dev-loop daemon is ready
  -> client receives the alias once
  -> old connection is either confirmed closed or safely reused
  -> one sandbox server is confirmed alive with the expected room identity
  -> client joins that server once
  -> command result says joined, or gives the first clear failure reason
```

In everyday terms:

| Word | Simple meaning |
|---|---|
| server | The running game process that owns the match. It can outlive the visible client. |
| room code | The short code or address used to find/join that server. |
| room identity | Proof that the server found is the intended server/run/build, not an older one on the same computer. |
| leave | Disconnect this player from the match. It does not necessarily shut down the server. |
| `ss` | Start or enter the sandbox preset in one action. It should not require menu steps or repeated leave/join commands. |

The original mismatch was that `leave` kept the server running while the old
`ss` implementation refused to reuse it. The helper now checks for a live
matching preset server and queues its room code. This is source-level
alignment only; the full leave-once, `ss`-once flow still needs runtime proof.
Target behavior for `ss`:

1. If connected to any game as host or client, do nothing and print
   `You're already in a game.` (or an equally clear message).
2. If disconnected, reuse the healthy, registered sandbox server left running
   from before. If none exists, start one and wait until it is ready and
   registered.
3. Start it through the same server setup and room-registration path as the
   GUI, apply the selected preset's settings, and join exactly once as a client
   using the room code, coordinator, and ICE path. Do not substitute a hard-
   coded `127.0.0.1` gameplay connection or loopback-only server bind. Localhost
   can be used for a clearly separate same-computer packet test, but that test
   does not prove another computer can join.
4. Leaving disconnects the player only; the server stays up and joinable.
5. Report success only once connected. If the previous disconnect is still
   finishing, wait or report that state; do not require another leave.

This rule is detailed in networking section 67.1. The same flow is safe to
repeat: while connected it reports “already in a game”; after leaving it
returns the player to the existing sandbox server, or starts one only if the
old one is no longer usable.

“Room identity” here means the identity the client uses to tell which server
it reached, including its run/build identity and room code. “Room identity not
found” is the user's report, not a confirmed event string from this session.
It could mean the server never published a room code, the room lookup was
stale, the client reached a different server, or the client still had old
connection state. Only a fresh journal can distinguish these.

Required follow-up evidence before implementation is accepted:

1. Make every AI work call (`--command`, `--scenario-file`) ensure the same
   background `dev-loop.py` daemon is ready, starting it only when absent;
   keep `--status` read-only. Record daemon PID, heartbeat, source hash, and
   last exit reason. Do not require a separate supervisor program.
2. Reproduce `ss` with a fresh matching build and trace alias expansion,
   connection state, preset launch decision, room-code publication, identity
   validation, and first successful gameplay state in the canonical journal.
3. Reproduce leave once, then immediately issue `ss` once. Record whether the
   disconnect completed, whether the room remained joinable, and the first
   room/identity lookup result. The operation must be idempotent: one command
   gets the player into one sandbox session without extra leave commands or
   GUI steps.
4. Preserve run/build identity rejection. Fix stale ownership or launch
   reconciliation at the owner that produced the mismatch; do not bypass the
   identity guard or kill an unverified process.

Status: investigation recorded; no runtime reproduction or lifecycle change
was made in this documentation update.

### 19.8 Control socket, in plain language

The dev-loop is a Python program that stays open to watch files, build the
executable, keep status, and send requested game-terminal commands. A later AI
call starts a short-lived copy of `dev-loop.py`; that copy needs a way to ask
the already-running copy to do work. The control socket is that private
same-computer message line:

```text
AI runs dev-loop.py --command "ss"
  -> short-lived Python command sender
  -> local control socket
  -> persistent Python dev-loop
  -> client command queue
  -> MiMITA client runs "ss"
  -> client joins or sends gameplay requests to the authoritative server
```

The socket currently binds to `127.0.0.1` on a local port and checks a secret
token. That address is only for Python-to-Python control on this computer; it
is not a player connection and is not sent to the game server. The server
connection must follow the networking spec's registered room-code/ICE path.

The control socket does not run the game command itself. The Python loop puts
the command in the client queue; the client executes it after its readiness
gates. The game client then uses its regular networking path for server-owned
actions. This separation lets AI request a command without typing into the
visible game window.

Implemented (2026-10-17): `--command`/`--cmd` and `--scenario-file` now first
ensure the watchdog and daemon exist, start them if absent, wait for the
authenticated control endpoint, then send the request exactly once and (for
`--command`) wait for the correlated client result. This is still one script and
one persistent daemon, not a second supervisor app. `--status` stays read-only
and never starts the daemon. The visible coordinator dashboard is the default
entry for the main checkout's desktop shortcut; lane commands never open a
dashboard. Main-checkout AI command calls reuse the one coordinator window or
start it if absent.

## 20. Required implementation phases

The phases below are ordered implementation gates. A later phase must not be
called complete merely because its command-line spelling exists; it is
complete only when its runtime evidence and failure behavior are verified.

1. Add terminal received/resolved/unknown/completed events and propagate a
   request ID through startup commands. First reproduce the existing failure
   with a fresh build and prove the first missing event.
2. Add `command` and `scenario-file` control requests to `dev-loop.py`, with
   readiness/build/run identity checks and a bounded response protocol.
3. Add the client-side request queue. Execute commands on the client main
   thread after the world-load gate, then emit the terminal and handler events.
4. Add heartbeat, uncaught-exception, child-exit, and explicit lifecycle
   evidence. Verify that auto-restart applies only to the client and that the
   daemon remains available after a client crash.
5. Add the scenario JSON runner and avatar assertions. Run Jason/default,
   legacy authored, Boomer canonical, Stabber canonical, and a non-player GLB
   control using fresh matching builds.
6. Add the self-starting CLI/background-daemon contract from section 19.
   Verify that repeated command calls reuse one daemon, a missing/stale daemon
   starts exactly once, script updates replace it without duplicating queued
   commands, durable logs explain exits, and a healthy game pair is preserved.

Each phase requires source evidence, build evidence, a fresh executable and
journal, and separate human visual acceptance where appearance is part of the
claim. A build or a visible command line alone is insufficient.

### 20.1 Current implementation status rule

At the time this specification was expanded, phases 1–5 had partial or
working slices in the repository: the command/control path, queue delivery,
terminal events, avatar snapshots, and the repository scenario exist. They
must still be validated per run and must not be treated as proof that phase 4
or phase 6 is complete.

The following remain distinct open requirements unless a fresh runtime record
proves them:

- the Python daemon does not hot-reload its own source (the watchdog replaces
  it only on a source-hash change, per section 19.4a);
- a visible dev-loop dashboard is not implied by client visibility; both are
  independent;
- a command response is not a gameplay assertion;
- a published build is not the same as the running client build;
- `scenario.finished` is not a pass unless assertions were actually evaluated
  and reported with expected/actual values.

Implemented and runtime-verified on 2026-10-17 (see sections 19.4, 19.8, 22.1):

- work commands (`--command`/`--cmd`) and `--scenario-file` now ensure one
  watchdog and daemon, start them if absent, wait for the authenticated control
  endpoint, and send the request exactly once;
- repeated entry-point calls reuse the same watchdog/daemon PIDs (no
  duplicates);
- a stopped daemon is recovered once by the watchdog and the next command
  returns a reasoned result instead of a stale success;
- the visible dashboard render, freeze/resume, and close-without-stopping the
  daemon were exercised. The Windows Terminal relaunch path and the human visual
  reading of the live window remain unverified in this environment.

## 21. Live behavior proving workflow

Use the five-step live behavior loop in section 12 for gameplay proof. The dev
loop is the build and launch authority and its command interface may deliver
the intended input, but a command acknowledgement is not proof that gameplay
state changed. The selected executable's `events.jsonl` must show the input
and resulting state. Agent-gate and repository scenario suites remain
optional tools for their specific use cases; they are not a required debug or
completion path.

## 22. Command reference

### Status display and launch-time feedback

The interactive status display should update in place when the terminal
supports cursor control. In plain logs or terminals without that support, it
must not append an unchanged full status block repeatedly. Emit a new status
only when a displayed field changes, or at a bounded low-frequency heartbeat;
keep the detailed status snapshot available through `--status --json`.

The display should distinguish daemon, build, server, client, and journal
identity, and it must not combine stale uptime or visibility values with a
`NOT RUNNING` state. Launch feedback should name the current stage (build,
server readiness, client launch, map readiness, join readiness) and its elapsed
time so a slow launch can be attributed to a stage. Do not promise a launch
duration until a baseline has been measured. The 2026-10-16 screenshot shows
repeated MODE/BUILD blocks followed by `RUN: NOT RUNNING` with old uptime,
empty PIDs, and no journal; this is a report of confusing output, not proof of
which state transition caused it.

This section lists the command-line and keyboard controls currently present
in `devscripts/dev-loop.py`. It does not list every command accepted by the
game's terminal; `--command` forwards one of those game commands to a running
client. The `ss` alias is a game-terminal alias defined in
`config/command-aliases.json`, not a dev-loop option.

### 22.1 Command-line options currently in the script

| Option | What it does | Current behavior / caution |
|---|---|---|
| `--help` | Shows the script's available options. | Supplied by Python's argument parser. |
| `--profile NAME` | Selects a profile from `devscripts/dev-profiles/`. | Default is `npc-navigation`; used when starting the loop. |
| `--auto-restart` | Enables recovery of the game client after it exits. | Does not restart the Python dev-loop daemon. |
| `--launch-mode NUMBER` | Selects a numbered server/client launch configuration. | Modes are in `devscripts/dev-launch-modes.json`. |
| `--headless` | Hides the game client window on its next launch. | Affects only the game window; the visible dashboard is independent (section 19.4). |
| `--visible` | Shows the game client window on its next launch. | Does not guarantee a separate daemon window or taskbar item. |
| `--status` | Prints the last saved status. | Read-only; it never starts or wakes the daemon. |
| `--json` | Prints status or control response as JSON. | Useful with `--status`, `--request`, `--command`, or `--scenario-file`. |
| `--command "GAME COMMAND"` / `--cmd "GAME COMMAND"` | Sends one game-terminal command to the daemon, waits for the correlated result, prints it, and exits. | Ensures one watchdog/daemon; main-checkout calls reuse the coordinator dashboard, lane calls do not open another. Sends the command once. `--cmd` is an alias. |
| `--scenario-file PATH` | Runs a repository-local Markdown/JSON scenario and returns its verdict. | Ensures one watchdog/daemon; only the main checkout reuses/opens the coordinator dashboard. |
| `--ensure-running` | Ensures one watchdog and daemon, then prints status and exits. | Headless: never opens or replaces a dashboard. Only an explicit `--dashboard`/shortcut opens the visible view. |
| `--no-dashboard` | Ensures/controls the dev-loop without opening a dashboard. | Used by agent lanes; does not affect any existing coordinator window. |
| `--request launch` | Requests a build if needed, then launches the selected mode. | May include `--launch-mode NUMBER`. |
| `--request stop-client` | Stops the dev-loop-owned client. | Leaves a healthy dedicated server running. |
| `--request stop-server` | Requests stop of the identified dev-loop server. | Refuses to stop an unverified process. |
| `--request stop` | Requests shutdown of the Python dev-loop daemon. | The server has its own lifetime and may remain running. |
| `--dashboard` (default with no control option) | Opens/attaches the visible dashboard view. | Main checkout opens/reuses the coordinator window; a lane only ensures its daemon and returns status. |
| `--daemon` | Runs the build/game/control daemon in this process. | Used by the watchdog and the entry point; open by the shortcut only via the dashboard. |
| `--dev-loop-role {watchdog,daemon,dashboard}` | Records a stable role marker in the process command line. | Windows Task Manager still shows `python.exe` as the image name; the Command Line column carries the role. |
| `--no-terminal-relaunch` | Renders the dashboard in the current console. | Suppresses the Windows Terminal preference. |
| `--dashboard-frames N` | Renders `N` dashboard frames then exits. | Bounded self-test aid; `0` runs until a control key closes the view (section 22.2). |
| `--command-timeout S` | Seconds to wait for a command result. | Default 15. |

Examples:

```text
python devscripts/dev-loop.py --status --json
python devscripts/dev-loop.py --request launch --launch-mode 1
python devscripts/dev-loop.py --command "agent.snapshot start"
python devscripts/dev-loop.py --cmd "agent.move 1 0 120"
python devscripts/dev-loop.py --scenario-file C:\mimita-v9\devscripts\scenarios\readmewhat.md
python devscripts/dev-loop.py --ensure-running
python devscripts/dev-loop.py --request stop-client
```

`--command`/`--cmd` and `--scenario-file` ensure the watchdog and daemon are
alive, start one if absent, wait for the authenticated control endpoint and
readiness, then forward the request exactly once. `--status` stays read-only.

### 22.2 Dashboard controls (canonical)

These are the visible-dashboard controls. The dashboard captures each keypress
and forwards one authenticated control request to the single dev-loop daemon,
which remains the only owner of build, launch, run, and control state. The
detached daemon never reads the keyboard. Sections 19.4 and 22.1 link here
rather than restating this table.

The dashboard sends a control request without blocking its render loop, so a
slow or queued daemon cannot freeze the view. It acknowledges the keypress in
the next rendered frame, records the press time, and shows the daemon's
acceptance separately from client process creation and launch readiness. The
matching request ID must appear in the dashboard and in the run's
`events.jsonl`; keypress-to-acceptance, keypress-to-client-`Popen`, and
keypress-to-readiness are reported as separate measured values.

#### One launch and automatic availability check

The user launches only the dev-loop entry point (or its desktop shortcut). On
opening the dashboard, the entry point checks the checkout-owned watchdog and
daemon using their role locks and the daemon's authenticated status endpoint.
It starts whichever required process is absent, then waits until the daemon is
ready before attaching the view. Concurrent launches must reuse the same
watchdog and daemon; their locks are the singleton guard. A dashboard process
is never mistaken for a daemon. A stale lock may be cleared only after its
recorded owner PID is confirmed dead.

If readiness is temporarily unavailable, the dashboard shows that state and
the watchdog continues recovery; it must not show a dead run as healthy or
start a duplicate daemon. Reopening the dashboard or invoking the entry point
again repeats the idempotent availability check. Opening the dashboard starts
the development infrastructure; launching the game remains an explicit `1`
action.

#### Immediate key feedback

Keyboard polling and rainbow/status animation have separate timing. The
dashboard polls for keys at least 20 times per second (50 ms interval), displays
immediate “sending” feedback as soon as a key is recognized, and redraws the
status/animation on its normal one-second cadence. A keypress-triggered status
change is redrawn immediately; it never waits for the next rainbow frame. Slow
daemon responses may update the accepted/error result later, but may not delay
the initial key feedback.

| Key | What it does | Shown by |
|---|---|---|
| `1` | Immediately launch/reuse the last successful published build, even while a newer build is pending or running. Show its source generation and stale/current status. If no successful build exists, wait for the first successful build. | `Build` and `Run` rows |
| `2` | Open the launch-mode picker; type a mode number and press Enter to select it, or Esc to cancel. | `Settings ... mode=` |
| `V` | Toggle the game client between visible and headless for the next launch. | `Settings ... next-launch=` |
| `A` | Toggle client auto-restart. This does not keep the Python daemon alive. | `Settings ... auto-restart=` |
| `Q` | Request a normal dev-loop daemon shutdown. The dedicated game server may remain alive. Records explicit-shutdown intent so the watchdog does not immediately restart the daemon. | `View` |
| `X` | Close the dashboard view only; the watchdog, daemon, client, and server keep running. | `View` |
| `P` | Pause/freeze the view so the text can be selected/copied; the watchdog, daemon, game, and scenarios keep running. | `View` |
| `R` | Resume the frozen view, refresh from current state, and mark when the view was refreshed. | `View` |
| `Restart GUI` button | Cleanly detach and re-execute the dashboard command after releasing the singleton lock, so dashboard Python updates load. Reconnect to the existing daemon and preserve window/panel preferences. Do not restart the daemon, builds, clients, servers, or test runs. | `dev-loop.dashboard.detach` with `restart_requested=true`, followed by a new `dev-loop.dashboard.attach` |

Acceptance: click `Restart GUI` on a live dashboard. The old view records its
detach and releases its lock before replacement. The updated view returns with
the same daemon PID, the same live game/server PID set, and saved window/panel
preferences; process discovery confirms exactly one dashboard. No build or game
process restart is triggered. If process replacement fails, the command exits
nonzero and does not start an uncoordinated second dashboard.

The **More → Launch mode** picker lists each configured mode by ID and name in
a scrollable list with a vertical scrollbar. It marks the daemon's selected
mode and submits a `set-launch-mode` request when a mode is selected. The
displayed selection updates from daemon status after acceptance.
The `1` launch action reports two elapsed times to two decimal places: from the
dashboard keypress to client-process creation, and from the keypress until the
configured launch readiness checks complete. A pending launch shows elapsed
time and progress; a failed launch shows completed timings when available and
the failure message. If no published build exists, the timer includes the wait
for the first successful build.

The dashboard acknowledges the keypress in its next rendered frame (target
≤50 ms) and sends the request without blocking UI refresh. Correlated launch
timing records use the request ID and distinguish keypress, request enqueue and
acceptance, daemon dispatch, artifact validation/staging, server reuse or
readiness, client process creation, and configured readiness. They are retained
in the run's `events.jsonl`. With a valid artifact selected and a healthy
matching server already running, the keypress-to-client-process target is
≤100 ms. Build wait, server startup/replacement, map readiness, and join
readiness remain separate measured stages; do not report them as zero merely
because process creation was fast. See
[`build-time-observability.md`](build-time-observability.md) for the timing
contract and DLL build objectives.

The dashboard shows this control list and the current settings (`auto-restart`,
`next-launch` visibility, selected launch mode) on fixed rows.

How a keypress reaches the daemon:

```text
dashboard keypress (1 / 2 / V / A / Q)
  -> authenticated control request on the local 127.0.0.1 control socket
  -> daemon control queue
  -> existing build / launch / run owners
  -> events.jsonl records the correlated dev-loop.control event
  -> dashboard shows the resulting state on its fixed rows
```

`1` records the dashboard press time and correlates it with the daemon launch
request. The daemon reports client-start and readiness milestones for that
request; the dashboard uses them to freeze both elapsed values. The existing
terminal picker on `2` remains available alongside the native-window picker
under **More**.

#### Deferred developer and stable executables

The user would like separate developer and stable MiMITA executables in the
future. This is deferred artifact and launch-path design work and does not
change the current behavior. Until that design is implemented, key `1` and the
window launch button use the latest valid published executable through the
existing stable launch path.

Because the keys are delivered over the control socket, they work whenever the
dashboard is open. They do not depend on the daemon owning an interactive
console, and the daemon must not consume keyboard input.

Quitting the view is not shutting down the daemon. Closing the dashboard window,
pressing `X`, or sending `Ctrl-C` detaches the view and leaves the watchdog,
daemon, client, and server running; a later dashboard open reconnects to the
current daemon. Pressing `Q` (or `--request stop`) is the explicit shutdown: it
stops exactly one daemon and records explicit-shutdown intent, so the watchdog
does not immediately undo it. A later explicit start -- reopening the dashboard
or running `python devscripts/dev-loop.py --ensure-running` -- clears that intent
and starts the loop again.

### 22.3 Where game-terminal commands and aliases live

The game-terminal command surface is registered by C++ command owners and
documented by the owning feature specs. `help` and `aliases` in the game show
the commands and aliases loaded by that executable. Alias definitions are
stored in `config/command-aliases.json`. For example, `ss` expands to
`server_start_preset sandbox_1`; the alias itself does not prove that the
server started or that the client joined. See networking section 67.1 for the
required start/rejoin behavior and this document's section 19.7 for the
AI/dev-loop issue and evidence plan.

### Startup scan follow-up: oversized logs can delay server readiness

A new dev-loop launch was attempted on 2026-10-16 using published build 2436,
run `20261016_075833`. The server child PID 33560 remained alive during the
20-second readiness wait, but the shared journal received no server
`logger.started` event. At the deadline, the loop stopped that child and did
not launch a client. The journal records the child launch, the readiness
failure window snapshot, and `dev-loop.process.stop_result`; it contains no
server startup record. The client was never attempted.

Source tracing found that `StructuredLogger::init()` holds the cross-process
log mutex while it reconciles the log-tree byte total, calls pruning (which
scans the tree again), and reconciles a second time. The server shares the
same events path and quota mapping as the preflight process. With the previously
measured multi-gigabyte log tree, these redundant full-tree walks are a credible
cause of the 20-second stall, but the run had no stack trace or stage timers,
so this remains a likely cause rather than a proven one.

The startup path now reconciles the tree once, then reuses that exact
mutex-protected total for pruning and updates it by the bytes pruned. It removes
the extra full-tree scans before and after pruning while still counting legacy
or externally-created files. The live quota-limit path still reconciles before
pruning when a write would cross the ceiling. Runtime proof that startup now
reaches `logger.started` quickly is still required.

Two dev-loop Python processes were active in the same checkout and alternated
writes to `.dev/state.json` while publishing builds. Their conflicting status
snapshots make build/run identity unreliable. Neither process was terminated
during this investigation. Before the next runtime acceptance, establish one
dev-loop owner; do not launch another loop to work around the conflict.


2026 10 18 1146 jorj todo problmes
tje dev loop
doesnt have like thet status
of
build 
going on
we need to i think remove honestl the build pthon scripts 
"C:\mimita-v9\build.py"
"C:\mimita-v9\build_agent.py"
"C:\mimita-v9\build_game_dll.py"
"C:\mimita-v9\build_toolchain.py"
"C:\mimita-v9\buildv2.py"
these, if we can
and then run it all thru the developer loop thing
also, is file size even a big deal? 
C:\mimita-v9\devscripts\dev-loop.py  ths is like 3453 lines and like 120kb ish 
is
does that even matter
cuz i was remmebering from working with AI when  code had more htan like 500 lines like months ago, matbe a uear ago
if had morethan like 500 lines it was not realy able to be reasoned about
so idk if thats even a limitation antmore
but
we 
i want to remove build_agent and im not sure what to replace it with 
other than the dev loop
becasue the dev loop is supposed to auto build all the thtings like all the time, as soon as u edit a file, it should start buildiing that file
and then so that means we do not have to wait for buidl_agent to finish
bc that is super slow and sucks
so 
im not sure what to do  to replace it but 
ueah
the ideal is that  we just use the dev-loop.py script
and also
i press 1 in teh dev loop script
and as of 2026 10 18 1148 like while its building with build_agent it wont  open the gam
iw ant it to open the game even regardless like even if its building, bc its like it shouldnt eevn nee to be building it should just be built already so we dont need to do  a build_agent script run 

## Scenario input recording and playback

Per-tick input can be recorded locally and replayed through the normal fixed-tick
client path. See [scenario-input-recording.md](scenario-input-recording.md).

```text
scenario_startrecord [name]
scenario_endrecord
scenario_status
scenario_play <path.jsonl>
scenario_stop
```

Recordings are local-only under `devscripts/scenarios/user/*.jsonl`. A scenario
may use a first-class `input_playback` step; the runner reads the recording
header, launches the recorded map/weapon set, and waits for
`scenario.playback.completed`.

## Quality gates and multi-client matrix

The standing development checks and the one-server/N-client matrix contract are
defined in `docs/specs/dev-loop/quality-gates.md`.

Repository tooling lives under `devscripts/quality/`. It is report-only until a
baseline is recorded, then becomes blocking for changed files and eventually for
the full tree. The matrix runner is a separate tool from the normal
single-client scenario runner; it keeps one journal per client and one server
journal, linked by run/session IDs.
## Dev-loop module split (2026-10-29; incremental extraction)

`devscripts/dev-loop.py` remains the stable entry point and the owner of daemon
orchestration. Responsibilities are extracted incrementally into
`devscripts/dev_loop/`; this is one implementation, not a second launcher.
Existing AI-facing flags, control verbs, status fields, scenario inputs, and
legacy Python import paths remain supported during extraction.

Current module owners:

- `cli.py`: parser and public command-line contract.
- `artifacts.py`: UTC ID creation, safe folder mapping, artifact ordering,
  legacy discovery, sidecar validation, and fallback candidate discovery.
- `build.py`: canonical build subprocess and immutable artifact publication
  request/result handoff.
- `launch.py`: verified launch-artifact choice and explicit older-build fallback.
- `state.py`: atomic JSON status and control-state persistence.
- `runtime.py`: UTC timestamps, shared journal paths, PE validation, and
  executable SHA-256 identity.
- `status.py`: status duration formatting shared by presentation views.
- `gui.py` and `terminal.py`: dashboard presentation and terminal setup.
- `dev-loop.py`: stable daemon entry/orchestrator and the still-coupled control,
  lifecycle, status aggregation, scenario, and matrix behavior. Extract these
  owners in focused steps without changing their external contracts.

The watcher hashes the stable entry point together with every Python module in
`devscripts/dev_loop/`, so edits to extracted components trigger the existing
controlled daemon replacement path. The old `dev_loop_gui.py` and
`dev_loop_terminal.py` paths remain import-compatible shims.

Build state stores the canonical UTC artifact ID separately from its
Windows-safe folder selector. Status, launch, and journal metadata report the
canonical ID; filesystem access uses the folder selector. Launch validation
checks the executable SHA-256 and sidecar identity, and selects the newest
valid older artifact with an explicit fallback result if the newest artifact
fails validation.

The N-client matrix runner is part of this package. It starts one server and N
clients, each with its own command queue, journal, scenario, assertions, and
bad-connection profile. Client journals remain separate and linked by run,
server, and client IDs.

## Collision scenario evidence (2026-10-31)

Collision recordings must let an AI inspect the first blocking step without a
server. The client recorder writes a `client_collision` track on every schema-2
tick: grounded state, contact count, duplicate/overflow counts, and up to eight
canonical contacts (kind, source, shape, subshape, point, normal, sweep
velocity, penetration, surface id, source entity id).

`devscripts/scenario-analyze.py <recording.jsonl>` reads schema 1/2/3 recordings
offline and reports:

- header/footer/track validity;
- grounded input-held-without-horizontal-progress windows;
- airborne input-held-without-horizontal-progress windows separately, so wall
  pinning is not misreported as a grounded seam stall;
- intentional freeze-input windows excluded from stall classification;
- repeated-position frames with nonzero velocity;
- the collision payload attached to the first stalled tick, when present.

The analyzer is diagnostic only. Server-backed replay still requires the normal
`scenario-file` launch/readiness path and a dev-loop-owned server; a recording
taken in an external room is not replay-authoritative.

## Unattended AI match (`--ai-match`)

The dev loop can run a bounded live match with the real local player under AI
control:

```text
python devscripts/dev-loop.py --ai-match --ai-seconds 60 --profile tdm-validation
python devscripts/dev-loop.py --ai-match --ai-seconds 60 \
    --ai-profile tdm-melee-validation --ai-weapon mace --ai-health 999999
```

It launches or reuses the configured dev-loop server/client (default TDM launch
mode 41, map `dust2cyberiav4`, weapon set 29), waits for the authoritative
active phase, sends `player_control ai`, waits for the requested duration, and
restores `player_control human`. No scenario recording is created.

The melee form forces one Mode 1 weapon, applies the self-only health override,
and requires a claimed and accepted `melee.client.contact_claim` /
`melee.contact.claim.accepted` plus a `server.damage.applied` result with
`source=physical_contact`. It fails on `player.ai.fall_detected`. The player AI
uses the existing NPC navigation graph for routing, a bounded ground/drop guard,
and a controlled `npc_spawn_near` fallback when no close natural target exists;
it does not teleport the player. A dedicated `tdm-melee-validation` profile and
`devscripts/scenarios/melee_tdm_ai_v1.json` make the run repeatable.

The runner is not allowed to pass on process liveness alone. It requires
journal evidence for the control transition, actor-pair contacts, accepted NPC
shots, NPC damage, and at least one applied damage result. Build identity,
journal evidence, and human visual review remain separate claims.

The AI-controlled player also turns the real camera smoothly toward its target,
can equip a range-appropriate weapon through the normal equip command, and
climbs walkable slopes instead of classifying them as walls. The AI-match
scenario asserts AI state, focus changes, and squad sector assignment in
addition to contact/combat evidence.

Watching the same live run from the NPC/AI perspective is a high-value review
surface. Use the AI camera/aim journal records together with squad focus and
push distance; do not infer team movement from score alone.

The journal may rotate into sealed `events-NNNN.jsonl` segments plus the active
`events.jsonl`. The runner's cursor reads them chronologically as one run.

## Agent build modes: 1, 2, and 3

These modes describe who owns source and builds, and how quickly saved code
can reach a running game. The current project workflow is Mode 3: the shared
checkout with an explicit batch-build seal. Mode 1 is the automatic-on-save
fallback. Mode 2 is retired for ordinary agent development by the current
repository policy.

### Mode 1: shared checkout, automatic-on-save fallback

This fallback uses the same shared checkout, root dev-loop, build files, and
runtime, but saved compiler-input changes automatically queue incremental
builds after a short debounce. It remains available by setting
`MIMITA_BUILD_TRIGGER_MODE=auto` for the daemon process. Default agent work uses
Mode 3 below. The published executable becomes the launch choice; a running
game is not automatically replaced by the executable build.

### Mode 2: repository-local agent lanes (historical, not active)

The following lane procedure is retained as historical reference only. Do not
use it for normal agent development. The current shared-checkout rule is in
[`agent-lanes-build-authority.md`](agent-lanes-build-authority.md). The old
procedure used separate worktrees under the coordinator checkout's ignored
`.dev/agent-lanes/<lane-id>/` directory. Do not create lane folders beside the
project or in a user-profile/temp directory. `devscripts/agent-lane.py` enforces
this root and rejects escaping paths, metadata, symlinks, and junctions. An
agent creates one lane, ensures its dev-loop is running, edits, and reads
status/journals. The lane dev-loop auto-builds host changes; the running lane
game's `ModuleHost` builds module changes. Agents never invoke a build command.

Each agent gets a worktree with its own source, incremental object files and
PCH, executable artifact, dev-loop, run state, command queue, and
`events.jsonl`. By default, a lane starts from a recorded snapshot of the
coordinator's current tracked and non-ignored untracked work. Lane state,
temporary files, and shared ccache data live under the coordinator repository's
`.dev/` tree. Builds serialize inside each lane and acquire the shared OS EXE or
module slot across lanes. One compiler job per lane is the default.

A lane's file changes are detected and incremental builds are coalesced by its
dev-loop. Agents can run their own checks and executable. A changed `.cpp` may
compile only its translation unit; a changed header may require compiling many
dependents, and updated objects still have to be linked into an executable or
module. A build proves compilation/linking, not correct runtime behavior; use
that lane's executable and journal for behavior evidence.

### Mode 3: coordinated batch build and live activation (active default)

Mode 3 keeps one shared checkout and the root dev-loop as the only build
authority. It changes the build trigger from “every saved compiler input” to
“one explicitly sealed batch is ready.” This batch trigger is active by
default. The invoking root build request acts as the current manual readiness
confirmation; the dev-loop does not yet collect per-agent ready flags. It does
not revive Mode 2 lanes or allow agents to invoke compilers, build scripts, or
separate dev-loops.

#### Batch lifecycle

1. **Collecting:** A saved compiler input records the changed path and source
   generation in the shared pending batch. In Mode 3 this signal does not
   enqueue or start native compilation. Unsaved keystrokes do
   not count as saved changes. Independently specified data/config hot reload
   may continue.
2. **Ready and sealed:** The root coordinator confirms that compiler-input
   owners are ready, then issues `--request batch-build`. The dev-loop records
   the request ID, exact source generation, changed paths, target classes, and
   seal time. This is a manual confirmation today; per-agent ready flags are
   not yet enforced by the dev-loop. A save after the seal belongs to the next
   batch and cannot mutate the sealed inputs.
3. **Build once:** The root dev-loop issues one build attempt for that sealed
   revision. It uses the dependency/object cache and builds the appropriate
   target. A game-only batch uses the existing whole-game DLL route and keeps
   the MinGW path and last-known-good DLL as fallback. Host, cold, or ABI
   changes use the root-owned EXE route. Mixed batches follow the existing
   cold-change classification and safe target sequence; no agent starts a
   second build to get around classification.
4. **Publish and activate:** The artifact is published atomically. For a
   replaceable game DLL, the already-running process activates the exact
   generation at its safe boundary and retains game state. If activation is
   unsafe or rejected, keep the prior active generation and report the reason;
   a cold executable change requires the existing EXE launch path.
5. **Drain and prove:** Before starting pinned proof runs, confirm that all
   compiler/linker children owned by this attempt have exited. The dev-loop
   itself and healthy game processes remain alive. Test the exact artifact in
   isolated, journaled runs. A task that passes its required proof leaves the
   next batch; failed or unproven work returns with its evidence. A long soak
   test may continue separately when it does not compete with the next build.

The dashboard/status exposes trigger mode, pending batch age, paths/targets,
active batch, build state, and the last batch result. The current version does
not yet enumerate unready owners or enforce a readiness timeout; the root
coordinator is responsible for confirming readiness before sealing. Any future
automated readiness gate needs a bounded wait/escalation path and a build-now
override that records who is not ready. Every phase and wait contributes to
edit-to-evidence latency; batching is not allowed to hide pre-seal time from
the metric.

#### Goals and limits

The target is one focused build wave after edits are ready, with no save-driven
build churn and no overlapping proof/build resource burst. The primary
latency target remains at most 10 seconds from the oldest included edit to
runtime evidence for a declared small one-source behavior change, measured
under the specified live workload. Batch waiting, queueing, compile, link,
publish, activation, and proof all count. Multi-source edits and header fanout
are reported as separate workload classes; they are not silently excluded.
Use safe measured resource limits and a bounded priority boost only where the
OS and current policy support it. Do not use real-time priority or starve the
desktop/game services needed to observe the result.

Batching is a scheduling policy, not a compilation or hot-reload optimization:
it cannot by itself eliminate an expensive translation-unit compile or the
monolithic game-DLL link. It does not migrate arbitrary C++ object layouts,
make every C++ source replaceable, or guarantee a 10-second result. Stable
interfaces, persistent-state ownership, dependency-aware linking, activation
checks, rollback, and runtime evidence remain required. See
[`agent-build-queue.md`](agent-build-queue.md),
[`change-to-evidence-latency.md`](change-to-evidence-latency.md),
[`build-time-observability.md`](build-time-observability.md), and
[`hotreload.md`](../hotreload/hotreload.md).

### Commands and integration

Mode 3 batch triggering is the active default. Use
`python devscripts/dev-loop.py --request batch-build` after the compiler-input
owners are ready. Existing explicit `build` and `game-dll` requests also seal a
pending batch. Set `MIMITA_BUILD_TRIGGER_MODE=auto` before starting the daemon
to use the Mode 1 automatic-on-save fallback. Mode 2 is retired for normal
work.

```text
python devscripts/dev-loop.py --status
python devscripts/dev-loop.py --ensure-running
python devscripts/dev-loop.py --request batch-build
```

Existing lane-management commands and promotion procedures below are
historical. Do not use them for normal work or delete their worktrees as a
shortcut; preserve their edits until they are reviewed and parked or integrated.

## Historical: independent agent worktree lanes (not active)

Everything in this section records the former lane workflow. It is not current
instruction to create or use lanes; follow the shared-checkout policy above.

Agents use separate Git worktrees managed from the coordinator checkout. The
target path is `<coordinator-repo>/.dev/agent-lanes/<lane-id>/`; this path is
not supported by the current lane-manager implementation yet.

```text
python devscripts/agent-lane.py create <lane-id> [--base <ref>]
python devscripts/agent-lane.py status <lane-id>
python devscripts/agent-lane.py run <lane-id> --launch-mode <id> [--profile <id>]
python devscripts/agent-lane.py check <lane-id> [--base <ref>]
python devscripts/agent-lane.py cleanup <lane-id>
python devscripts/agent-lane.py promote <integration-id> --base <ref> --commit <sha> [--commit <sha> ...] [--build]
```

Each host lane is a separate build and runtime owner under
`<coordinator-repo>/.dev/agent-lanes/<lane-id>/`. A module-only lane is a
sparse worktree that consumes one stable shared host EXE and a shared module
store; it does not build an EXE. Its config overlay, validation module
generations, dev-loop daemon, process cap, run IDs, command queues, and
`logs/` remain within the project directory. Lane creation copies or
initializes the exact required submodule revisions and copies the local
Manifold prebuilt library when available. Its `build/`, `src/pch.h.gch`, `.dev/`
artifacts and locks remain within the project directory. Temporary files must specify a
lane-local `.dev/tmp/` directory. Builds serialize within one worktree and
acquire shared OS build slots across lanes. The single active EXE build uses
one compiler job per logical processor. Installed
toolchains may be invoked by the dev-loop, but agents must not inspect or
write to their installation paths.

Build artifact metadata records the source revision and a SHA-256 fingerprint
of its source tree and submodule revisions at build start and publication,
plus whether it changed during the build. Runtime status and `--versioninfo` continue to identify the
artifact and the exact per-process journal. `check` runs focused syntax checks
for changed Python files, JSONC parsing for changed config files, JSON parsing
for changed scenario files, and an incremental dev-loop build for changed C/C++
source. Runtime behavior still requires a
separate real run and inspection of that run's journal; these checks do not
claim gameplay acceptance.

Promotion takes explicit reviewed commit IDs, creates an integration worktree
under `.dev/agent-lanes/<integration-id>/`, and cherry-picks them onto the
current main base in the supplied order. The approved 2026-11-11 flow is
`submit` -> `promote` -> `validate` -> `land`. `validate` runs the shared host
plus integration overlay and asserts the real `events.jsonl`. `land` merges to
main, publishes one host artifact only if host/ABI files changed, publishes
module generations otherwise, and updates all pointers atomically. Module-only
green lanes may auto-land; host/ABI/packet/gameplay-sensitive lanes require
human approval. Keep the previous main commit, host artifact, and module
pointers for rollback. Post-land shared-host smoke with automatic rollback is
required policy but not implemented yet. `promote --build` remains deprecated
and must not be used.

Module-only lanes use `agent-lane.py run --shared-host` when implemented: the
lane selects the stable coordinator host artifact and launches it with the lane
as CWD/overlay. The lane still owns its validation modules, config overlay,
journals, and run identity, but no lane EXE artifact is created.

`cleanup` stops only the selected lane's dev-loop-owned processes and preserves
the worktree, build artifacts, journals, and metadata. It does not delete a
lane. To avoid assigning two agents to the same source tree, create one lane per
agent task. Available machine resources still bound useful parallel build count.

## Scenario explanation and launch preflight (2026-11-01)

Scenario files are self-describing and must not inherit a sandbox weapon set by
accident. Every scenario declares its launch map, mode, and weapon set.

Use:

```text
python devscripts/dev-loop.py --scenario-file <path> --scenario-explain
```

This prints the scenario purpose, launch config, ordered setup/steps, and
assertions without launching. A normal run prints the same plan before
execution and records `scenario.started` with the effective map, launch mode,
and weapon set. Scenarios should assert those fields so a profile-default
weapon set cannot silently replace the intended loadout.

`scenario.step` records the matched `wait_for_event` fields under `observed`,
not `null`, so a timed wait can be diagnosed from the journal alone.

## Native dashboard and contributor activity feed — desired

### Human UI and build-status preference (2026-11-18)

The user wants to return to the older rainbow terminal UI as the primary
visible dev-loop interface. The UI should make it easy to see whether a build
is currently happening. A build is an event-driven operation when source
changes or an explicit build action requires one; the interface should not
suggest that the project needs to rebuild continuously while idle. Keep the
build status readable without making an active build the normal resting state.
This records the requested direction; restoring the older presentation still
needs implementation and visual review.

The default desktop entry point opens one standalone native Python coordinator
window with MiMITA build/run status, recent activity, and clear build/launch
controls. It reads the main checkout and registered agent lanes and sends
actions to each checkout's existing dev-loop daemon. Agent-lane ensure/run
commands never open another window. The terminal dashboard remains an explicit
fallback. Each dev-loop remains the source of truth for its own build/run state;
the coordinator window is a presentation/control client, not a competing
build/run loop. See `dashboard.md` for process discovery and presentation.

The activity feed continuously follows live build-output and recent
loop/runtime events, with build and loop sources labeled separately. Retain a
bounded local history of distinct status messages observed across refreshes;
the pane must show as many newest lines as fit and allow scrolling to older
retained output. Include source-generation changes and hot-reload events when
they are recorded. Show task/session identity and changed files only when an existing event provides
them; do not infer an author or claim a file edit from a generation change.
Keep build output and runtime events distinct so “a file was edited” cannot be
mistaken for “the game behavior passed.” Do not present private reasoning or
unverified inferred activity as observed status.

For scenario work, show recording/replay identity, current frame and tick,
active map, checkpoint progress, canonical journal path, capture completeness,
and effective log usage/quota. A failed journal write or checkpoint restore
must be visible as an incomplete/invalid run, not hidden behind a green build
status. The dashboard presents configured limits and status; limits remain
owned by `config/debuglogger.json`.

Keep the Python entry point focused on orchestration and move independently
owned UI, activity collection, and status components into separate modules
when that split is implemented. A GUI library may be selected during that
implementation if it is available locally and supports the native window and
responsive status updates without adding an unjustified dependency.

## Multi-instance process presentation — desired (2026-11-04)

The single `server_status · client_status` line and the single shared journal
are not sufficient when a run owns more than one server or client.

Required behavior:

- One run manifest lists every instance: `instance_id`, role, label, PID,
  executable, build ID, launch ID, bind/port, room code, map, mode, journal
  path, heartbeat, roster, snapshot age, exit code, and state.
- Each executable writes its own `events.jsonl` under the run folder. Two
  servers never share a journal. See
  `docs/specs/debug-logging/canonical-jsonl.md`.
- The native dashboard shows a process table with the required columns and a
  selected-instance detail pane. The terminal dashboard shows the same rows.
- States are `starting`, `online`, `stale`, `frozen`, `offline`, `stopped`,
  `failed`, and `mismatch`. Process liveness alone is not `online`.
- A client is not healthy merely because its process is alive or its session
  state says `Connected`; it requires recent authoritative snapshots.
- A server is not proof of client health. A `hz=60` line from any server may
  not be presented as client acceptance.
- A client row names the server instance it is connected to. A mismatch between
  the configured server instance, connected address/port, and manifest is
  `mismatch`.
- The dev loop must be able to start N servers and N clients, stop/restart one
  instance without stopping unrelated instances, and reject duplicate
  `instance_id` or bind/port reuse.
- The target command surface is:
  `--start-server`, `--start-client --server <instance_id>`,
  `--stop-instance`, `--restart-instance`, and `--list-instances [--json]`.
- The journal records `dev-loop.instance.*`, `dev-loop.client.frozen`,
  `network.snapshot.timeout`, and every `network.session.health` transition.

The full contract is `docs/specs/dev-loop/multi-instance.md`. Where this
document's older one-server/one-client or one-shared-journal wording conflicts,
the multi-instance contract wins for new runs.

## Agent runtime proof addendum (2026-11-14, authoritative)

This section appends the AI-driven runtime proof contract. It does not replace
the existing scenario recorder; it extends the same command queue and journal.

### Required loop

```text
edit C++ -> dev-loop build -> candidate activation in the same process
-> agent scenario -> exact events.jsonl -> assertions -> pass/fail
-> edit or accept
```

The runner must ensure one daemon, the correct build/run identity, and readiness
of the daemon, server, client, room, and map before steps begin.

### Required command families

- movement/aim/action/hold/shoot
- join, leave, disconnect, reconnect, wait-for-ready
- keyboard key/action
- mouse move/click/scroll
- GUI element click/focus
- terminal command
- chat message
- packet send in a bounded test envelope
- lag compensation / network impairment
- snapshot
- wait-for-event
- assert

Commands must use the same shared action/input/terminal/network owner as real
play. They must not teleport, bypass server authority, or invoke a private
behavior implementation.

### Assertions and verdict

Scenario assertions are mandatory. A queued command is not a pass.

The runner must:

1. evaluate every assertion with an explicit tolerance;
2. stop at the first failed assertion;
3. report the last successful step and the first missing event;
4. emit exactly one terminal `scenario.finished`;
5. include `passed`, `failure_kind`, `assertions_evaluated`, build ID,
   generation, server/client journal paths, map/mode/weapon set, and PID;
6. fail the scenario if a command was rejected, a required event never arrived,
   or the run identity changed unexpectedly.

### Required journal events

- `agent.command.request`
- `agent.command.accepted`
- `agent.command.dispatched`
- `agent.command.applied`
- `agent.command.failed`
- `input.normalized`
- `scenario.started`
- `scenario.step`
- `scenario.assert`
- `scenario.finished`

The event envelope and correlation fields are defined in
`docs/specs/debug-logging/canonical-jsonl.md`.

### Implementation status

The current dev-loop now evaluates the supported assertion types from the live
journals and emits `scenario.assert`/`scenario.finished` with
`assertions_evaluated=true`.

Implemented adapter subset: `agent.join`, `agent.leave`, `agent.terminal`,
`agent.mouse_move`, `agent.mouse_down`, `agent.mouse_up`, and
`agent.mouse_click`.

Remaining gaps for full AI proof:

- readiness lifecycle waits and browser/room join coverage;
- GUI click, keyboard, chat, packet, and lag-comp adapters;
- broader assertion vocabulary for gameplay/network outcomes;
- server/client journal correlation in the final report;
- browser/mobile/controller adapter coverage.

## Build completion and command delivery events (2026-11-17)

Builds are event-driven. The daemon emits `dev-loop.build.completed` or `dev-loop.build.failed` with build ID, source generation, artifact, duration, and reason. Whole-game builds emit `dev-loop.game-generation.ready` or `dev-loop.game-build.failed` with attempt ID, source generation, revision, success, generation/DLL/hash when available, duration, request IDs, every attached change note, changed paths, and the per-attempt timing/summary paths. Agents queue `build-note.py --changes ...` before the first DLL compiler-input edit; if edits from multiple agents coalesce into one attempt, all their notes remain attached. Clients emit `game.generation.activated` on same-PID activation. Agents read these events later; they do not poll or wait for a build.

Command delivery uses the client queue plus a journaled lifecycle: `dev-loop.command.request` (queued), `dev-loop.command.host-read`, `dev-loop.command.delivered`, and `dev-loop.command.completed`. A queued command with no host-read within the control timeout must produce `dev-loop.command.timed-out` with the queue path, client PID, last known frame time, and a bounded retry attempt. A missing host-read means the client frame/host loop did not return, not that the client accepted as gameplay.

### Scheduled host-owned commands

Every command queue reader, including the host-owned DLL path, MUST honor the
request's `not_before_ms` epoch-millisecond value before emitting
`dev-loop.command.host-read` or dispatching to the active game generation. A
future-dated request stays queued until a client host frame observes that it is
due. The reader MUST retain FIFO order within a scenario, defer later commands
from that scenario behind an earlier future command, and allow unrelated
scenarios to proceed. A deferred record is emitted at most once per request so
the journal remains bounded.

When due, the reader records the requested due time, actual host-read time,
client host-frame tick, run/client identity, scenario/step IDs, and the lateness
in the existing `events.jsonl`, then passes the original request exactly once
to the existing command handler. In a host-owned loop, the tick is a
monotonically increasing frame counter advanced once per `driveFrame`; it must
never be populated from a DLL generation or other identity value. Delivery,
terminal completion, and gameplay application remain distinct events; an
assertion or a queued file alone does not prove the command ran. A request that
never reaches host-read or completion within its bounded timeout stays nonzero
and `INCONCLUSIVE`, with the last observed lifecycle stage, queue path, process
identity, and exact journal references in the scenario result.

Good events: every command is host-read at or after `not_before_ms`, completed
once, and applied through the normal action path; commands scheduled at least
250 ms apart do not collapse into one client tick. Bad events: host-read or
dispatch before the due time, duplicate completion/application, a later
same-scenario step overtaking a deferred step, or a timeout without the
last-stage evidence. The acceptance replay uses one isolated, source-matched
EXE and DLL, two commands separated by at least 250 ms, and the exact run
journals. Keep the run's full raw journals for deeper diagnosis; do not create
a second queue, runner, or event log.

## Live hot-reload testing is the default (2026-12-03)

The preferred way to test a gameplay/perf change is a **live pair**, not a fresh
launch per edit:

1. An agent ensures at least one visible client + server pair is running from
   the root dev-loop, pinned to the current published build.
2. The agent edits, builds a new game generation, and the running pair activates
   it through the existing hot-module path (`game.generation.activated`) without
   restarting the processes.
3. The agent compares the before/after windows in the same run journal, using
   the wall-time and generation fields of `performance.*` and the feature's own
   events.
4. Only when a change touches the resident EXE does the pair need a restart;
   record that explicitly.

Rules: one pair per task is enough; do not kill another agent's pair; keep the
pair visible and focused for client measurements; stop only the pair the agent
started, at the end of the task. A hot-reload comparison is not valid if the
client loses focus or the host is saturated; label it contended.

Acceptance: one run journal contains a baseline window and a post-reload window
with different `generation` values for the same client/server PIDs, and the
metric delta is recorded in the issue.

## Decision log

- 2026-12-20 — Dev-loop-owned script jobs (`R-DEVLOOP-JOB-01`) run through the
  root daemon in a Job Object with `CREATE_NO_WINDOW` plus hidden startup info,
  stream combined stdout/stderr to persisted logs and the dashboard SCRIPT JOBS
  panel, track owner/PID/start time/status/exit code, and stop only the owned
  process tree. Rationale: ad-hoc detached Python scripts, GUI-launcher
  `CreateProcessA(..., 0, ...)`, and `DETACHED_PROCESS` roots allocated visible
  Python 3.12 consoles; hidden-console inheritance plus job ownership covers
  nested plain subprocesses while explicit GUI boundaries pass
  `CREATE_NO_WINDOW`. Rejected: global `python`→`pythonw.exe` aliasing (breaks
  CLI stdio), per-script proof-only patches (does not cover nested scripts),
  and registry/console-hider hacks (fragile, admin-only, break debugging).
  Falsifiable check: visible-window watcher records zero new console windows
  through nested Python and `prove_launcher_local.py` jobs, all nested PIDs are
  in the job before stop and dead after stop, and normal direct Python CLI
  output/exit codes are unchanged. Context `ctx-73f37cef7bad` (user request),
  issue `issue-f0b932e4c206`.

- 2026-12-08 — Scenario tests are **headless by default**; `"visibility":
  "visible"` is an explicit inspection opt-in. Rationale: the creator first
  asked for visible-by-default trust, then measured that visible runs are much
  slower and reversed it — headless is faster, fully automated, parallelizable,
  and equally accurate because trust comes from deterministic inputs, pinned
  artifact identity, journal events, assertions, and persisted verdicts.
  Visible stays available for inspection, titles the window `RL TEST: <id>`,
  and never steals desktop focus or clips the cursor. Supersedes the earlier
  visible-default section in this spec.

- 2026-12-06 — The low-disk auto-prune clears Windows `ReadOnly` attributes
  before deleting and also removes object-cache identities that
  `ready.json`/`current.json` do not name, while `.bak-*` quarantines stay.
  Rationale: 73 snapshot cleanup failures (`WinError 5`) left snapshot trash,
  old generations, and old log dates in place, so the build failed at the 2 GB
  disk gate despite prunable data; attribute clearing was the only manual step
  that worked, and obsolete flags identities held 4.1 GB. If deletion still
  fails, `build.failed` names the blocked path, its attributes, and the
  PowerShell remedy. Context `ctx-3fcfc20e19ac`, issue `issue-1198a47be544`.

- 2026-12-05 — Make the simple watchdog check authenticated daemon health and
  reconcile the lock with the exact checkout process before starting or
  replacing a daemon. Rationale: PID-only checks can leave a live but
  unreachable daemon wedged, while lock/process disagreement caused repeated
  startup refusals. Recovery is bounded and preserves an active game/build.
  Context `ctx-f4098cc218e3`, issue `issue-80dfb9ab9c5c`.

- 2026-12-04 — Treat declared external dependency headers as first-class frozen
  build inputs, mirroring and hashing them before compile. Rationale: the Luau
  P0 attempt included its `.cpp` source but omitted
  `Ast/include/Luau/Allocator.h` from the build snapshot, producing a
  deterministic compile failure; an existing regression also requires
  external headers such as Recast to take part in freshness checks. Context
  `ctx-5762bdd1075c`, issue `issue-136d4553ff92`; evidence attempt
  `game-dll-20261204T165150140002Z-0448e7`.

- 2026-12-06 — Give each automated scenario an identity-pinned compact result
  and an opt-in isolated root-dev-loop run. Rationale: agents need the verdict,
  complete setup, first divergence, and exact journal references without
  reading a whole journal; an isolated scenario must not replace a live
  primary run. Preserve the existing `events.jsonl` as raw evidence and use
  the existing scenario runner, query tools, and test-run lifecycle. Falsifiable
  check: a scenario report contains the required EXE/DLL/run/seed/state fields,
  verdict, event references, and first divergence, while a separately active
  primary run retains its PID and run ID. Evidence/context: user goal
  (2026-12-06); `issue-dad84e4e7c50`; `issue-82719c273086`.

- 2026-12-06 — Point count-at-most divergences at the first matching event
  that broke the bound, alongside the assertion record. Rationale: two seed-7
  `rocket_settle_fuzz_v1` replays both failed on `vehicle.fuzz.timeout` (17 and
  19 occurrences), but the result's first-divergence references named only
  `scenario.assert`; readers had to search the raw journals to find the first
  timeout. Falsifiable check: a fresh run returns nonzero/`FAIL` and its first
  divergence includes the earliest violating timeout event ID, byte range,
  tick, and journal path, while the assertion record remains linked. Evidence:
  runs `20261206_195314` and `20261206_195528`; issue
  `issue-dad84e4e7c50`; user runtime-verification goal.

- 2026-12-06 — Point `event_absent` divergences at the first unexpected event,
  alongside the assertion record. Rationale: gen1082 `rocket_goal_curve_v1`
  failed because `vehicle.out_of_world` occurred, but `first_detected_divergence`
  referenced only `scenario.assert`, although the event was in the broader
  supporting references. Falsifiable check: the next same failure includes the
  first unexpected event's journal path, event ID, byte range, and tick directly
  in `first_detected_divergence`. Evidence: run `20261206_210209`; issue
  `issue-f8446e81cf00`; user runtime-verification goal.

- 2026-12-06 — Preserve selected raw event records in each compact scenario
  result alongside their exact journal references. Rationale: an audit of 34
  Rocket League sidecars found 561 referenced records; 156 still resolved at
  their exact byte ranges, while 405 references belonged to 25 runs whose
  journal directories were gone. The log tree was 12.92 GB against its 7.0 GB
  quota. Pin every scenario run indefinitely was rejected because pins are
  excluded from rolling quota accounting; a second event journal was rejected
  by the single-journal contract; reference-only results were rejected because
  pruning can make them unusable. Chosen: copy only the bounded, deduplicated
  original event objects already selected for support and divergence into the
  existing result JSON, retaining the full journals as the complete trace
  while they remain available. Falsifiable check: the deliberate
  `event_absent` diagnostic run returns its expected `FAIL`, and its
  `supporting_event_records` contains the exact first unexpected event body
  that matches `first_detected_divergence` and the live journal reference.
  Verified: isolated diagnostic run `20261206_213626` returned the expected
  `FAIL`; snapshot `PHYSICS_9` equals the referenced server journal record at
  tick 0, bytes 53245–53976. All five supporting references have matching raw
  event records in the 23,823-byte sidecar. The exact EXE and DLL1087 were
  pinned; this validates result generation, not gameplay behavior. Evidence:
  issue `issue-dad84e4e7c50`; user runtime-verification goal.

- 2026-12-06 — Apply `not_before_ms` consistently in the normal and
  host-owned command readers and preserve a timed-out command's last observed
  lifecycle stage, and use a real host-frame counter in host-owned timing
  events. Rationale: 12 Rocket League scenario sidecars on a stale EXE ended
  `INCONCLUSIVE` at command delivery, while the DLL-owned reader forwarded the
  due-time field without checking it and passed active DLL generation as its
  event tick; these are separate delivery and scheduling findings. Falsifiable
  check: a fresh source-matched isolated run proves two separated commands are
  not read before their due times, do not collapse into one host-frame tick,
  and each reaches terminal/application events exactly once; a missing stage
  returns nonzero with exact journal references. Evidence/issues:
  `issue-f8446e81cf00`,
  `issue-414c48081a1c`, and the user's runtime-verification goal.

- 2026-12-06 — Keep full-suite scenario execution opt-in and make every
  non-`PASS` verdict return nonzero. A scenario that cannot prove its expected
  behavior must retain `INCONCLUSIVE` in its result; it must not look green to
  automation. For event names with multiple stages, filter assertions to the
  expected stage and report the observed field value on failure. Rationale:
  the suite has not yet demonstrated a measured runtime/resource cost that
  supports automatic execution, and the current Rocket League sidecars include
  both genuine physics failures and command-delivery gaps. Falsifiable check:
  a command-delivery timeout produces an `INCONCLUSIVE` sidecar and nonzero
  exit; a failed staged event assertion reports the terminal event reference
  and observed value. Context `ctx-cf662e722261`; issues
  `issue-dad84e4e7c50`, `issue-a4958b2df5e5`.

- 2026-12-06 — Accept settled vehicle poses only on all four wheels or on the roof; any settled side, edge, or corner pose fails. Keep the behavior on the normal physics and vehicle paths with minimal probe-specific special cases. Rationale: the user clarified that corner/side settling is the failure being targeted, while roof and four-wheel rests are acceptable. Falsifiable check: for each controlled seed and initial state, the runtime evidence records a supported settled pose, wheel mask, orientation/up alignment, speed, and angular speed; any stable side/edge/corner rest yields `FAIL` with the first offending event reference. This is an acceptance rule for automated diagnosis; it does not claim human gameplay acceptance or a fix. User context: `issue-dad84e4e7c50`.

- 2026-12-06 — Bind each scenario's observed initial state to the actor or body named by its configured case. Rationale: sidecar `rocket_rigidbody_settle_v1` run `20261206_214215` labeled a `vehicle.physics.tick` for the unrelated player car as the rigid-body probe's observed initial state, although `physics.rigidbody.settle` stage `started` recorded the actual two test bodies. Falsifiable check: the next wheel-less result's configured and observed body arrays match `physics.rigidbody.settle` stage `started` byte-for-byte, and the unrelated player tick is not reported as the probe state. Evidence: run `20261206_214215`, DLL1087, `PHYSICS_20`; issue `issue-dad84e4e7c50`; this run is stale-EXE path evidence only.

- 2026-12-06 — Verify rigid-body scenario state reporting against the actual solver start event. Run `20261206_220337` exposed that the first patch attempt returned `initial_state.observed=null` because `_field_path` already starts at `record.fields` and was given an extra `fields.` prefix. Correct the lookup, then rerun: `20261206_220438` returns `PASS`; its two `initial_state.observed.bodies` exactly equal the `initial_state` in `physics.rigidbody.settle` stage `started`, `PHYSICS_20`. The result contains eight exact references and eight embedded raw events in a 30,818-byte sidecar. EXE source generation 5 is stale; this proves the result writer only, not gameplay. Evidence: run `20261206_220438`; issue `issue-dad84e4e7c50`.

- 2026-12-06 — Define settling seeds as deterministic control-sequence selectors, while treating full physics trajectory determinism as a separate property that must be measured. Evidence: same-seed runs `20261206_221213` and `20261206_221400` shared boost and jump/dodge offsets by kick index through their common prefix; client kick ticks shifted by 60 after kick 3 and timeout states differed. Falsifiable check: equal seed and initial state reproduce the per-kick action tuple (boost, jump offset, dodge offset) for every common kick index; tick-exact trajectory is claimed only if positions, velocities, contacts, and divergence ticks also match under identical pinned build identities. User context: `issue-dad84e4e7c50`.

- 2026-12-06 — A seeded settling probe attempt begins at its first controlled `vehicle.drop.fuzz`, not at process startup or the pre-existing spawned car. It must use an independent monotonically increasing attempt index; pre-attempt state cannot count as a settle or timeout. A settled result records pose, position, linear/angular speed, support and wheel mask at classification; timeout records the active attempt index and state at its deadline. A scenario that targets a particular kick waits for that index instead of a wall-clock delay. Rationale: runs `20261206_221213` and `20261206_221400` show server pre-probe classification at tick 269, and client timeout at tick 480 immediately before first controlled drop; actual side-rest classification is separately recorded later. Falsifiable check: both process journals show first drop as attempt 1 before any report or timeout, no pre-attempt result is asserted, and the first violating settled report references the exact state that crosses the strict rest rule. User context: `issue-dad84e4e7c50`.

- 2026-12-06 — Scenario results must prove each process's loaded DLL with an explicit host load/activation event and must not label `game.generation.first_tick` as a DLL-load event. A configured initial state without a matching owner event has `observed: null`; a generic physics snapshot is not a substitute. For the seeded fuzz probe, emit one bounded `vehicle.fuzz.gate` record per process with enabled/seed/state/profile/tick fields, and wait for that gate and attempt 1 before the long attempt target. Rationale: run `20261206_225247` pinned DLL1090 and carried both expected environment variables, yet produced no fuzz drop in 180 s; the result used an ordinary spawn physics tick as observed initial state. `game.host.probe.started` named the pinned DLL, while the writer pointed at `game.generation.first_tick` as the load event. Falsifiable check: result `loaded_by_process` points at each process's exact `game.host.probe.started` or `game.generation.activated` event; absent initial-state events serialize as null; missing first-drop behavior terminates within 15 s with a bounded sidecar and the first gate/drop divergence. Issue: `issue-dad84e4e7c50`.

- 2026-12-06 — Equal seed and identical configured vehicle state are insufficient evidence for a repeatable settling outcome: DLL1092 run `20261206_232117` failed on timeouts and a side rest, while run `20261206_232346` passed. Keep the exact seeded state visible in results. An exploratory move to `[20,20,3]` in run `20261206_232902` blocked before client seating because the freeplay runner requires local-driver input; the scenario is restored to `[0,0,3]`. Do not move this car away from its driver spawn to isolate possible center-ball contact. Falsifiable check: any future environmental isolation keeps the local driver seated and compares two isolated replays with identical DLL, EXE, seed, vehicle state, and per-kick controls; report repeatability as inconclusive if verdicts diverge. Issue: `issue-dad84e4e7c50`.
- 2026-12-07 — Apply scenario `where` filters uniformly to presence, absence, field, and count assertions. Rationale: seeded settling needs to scope the verdict to server-authoritative events, but `event_present`, `event_absent`, `event_count_at_least`, and `event_count_at_most` did not all use their declared filter, so a client event could prove or fail an unrelated server assertion. Rejected keeping count/presence semantics unfiltered because that contradicts the assertion record's selected process and its first-divergence evidence. Chosen: use the same event predicate for each verdict and its evidence references. Falsifiable check: an isolated assertion fixture with a matching client event and no matching server event fails a server-filtered presence/count assertion, while the equivalent client-filtered assertion passes. User runtime-verification goal; issue `issue-dad84e4e7c50`.

## R-BUILD-STOP-01 — Human build stop request

The dashboard provides **Request stop build** for the active EXE or game DLL
attempt. The request carries the displayed attempt token so a delayed click
cannot stop a newer build. The daemon records the human requester, reason
`human_request_stop`, and an ISO 8601 UTC timestamp in the control journal.
Only the owned build subprocess tree is stopped. The daemon, game sessions,
other queued requests and previous published artifacts remain available.
Duplicate requests are idempotent. A stale or missing token is rejected.
An accepted request prevents further publication where publication has not
already completed. A completed publication is never rolled back. The attempt
ends as cancelled and is not automatically retried.

Evidence includes a request event with the token and timestamp, a terminal
cancelled outcome, and no subsequent publication for the cancelled attempt.
Tests cover stale tokens, repeated requests and process-tree isolation.

Decision 2026-12-20, context ctx-c7ff2f78dcce, human GUI stop request. Stopping the daemon was rejected because it also
controls unrelated sessions. A scoped attempt request preserves the running
dashboard and its evidence.

### R-BUILD-EVIDENCE-STOP-01 — Attempt journals and stop context

Each admitted EXE or game DLL build exposes a per-attempt `events.jsonl` under
`.dev/build-events/`. Record the build identity and supplied request context,
phase changes, periodic progress snapshots, and the stop request with the
latest matching progress and available output. Preserve the journal after
cancellation. Never attribute a previous attempt's progress to the current one.
The dashboard exposes the journal path alongside the existing scoped stop
control. Stale stop tokens must never stop a different attempt.

A long unchanged phase is a diagnostic signal. It is not proof that the linker
is dead. Record the phase duration and age of the last progress observation.
Do not terminate automatically on a phase-duration warning. The existing build
deadline and explicit human stop remain separate controls.

Good events: `build.started`, `build.progress`, `build.stop-requested`, and
`build.ended` share the attempt identity. The stop event includes the request
time, progress snapshot, and available request context. Bad events include
stale progress attributed to a new attempt or a stop that affects another run.
A terminal event records that the controller released the attempt; the existing
build result remains authoritative for success or failure.

Decision 2026-12-23, context ctx-04da3e31e768, issue-a1ae485b0002. A reported
link phase lasted over 40 minutes, with an existing sample showing zero linker
CPU and I/O. Reuse the scoped stop control and capture evidence before signalling
it. Killing the daemon would affect unrelated sessions. Phase duration alone
cannot establish a deadlock. Check the journal for matching identity, progress,
stop context, and rejection of stale tokens.

### Control messages and recoverable failures

Rules R-DEVLOOP-STATUS-01 and R-DEVLOOP-UNRESPONSIVE-01 apply.

The local control endpoint exchanges one newline-terminated UTF-8 JSON object
in each direction. Both endpoints read through the newline across TCP packet
boundaries, with a bounded maximum message size and socket timeout. A truncated
or oversized message is rejected with a transport diagnostic. A queued mutation
must never be blindly retried after transmission because it may have executed.
Read-only health probes remain independent of large status responses.

Decision 2026-12-29, context ctx-6cec230a0707. Single recv calls can truncate valid replies, including
large command acknowledgements. Use shared framing in the existing control
transport. Reject retrying every failed command because a mutation may already
have been queued. Verify fragmented and greater-than-64-KiB messages, incomplete
frames, and a live client snapshot when the daemon is available. A process can
still be stopped by the OS. The watchdog and explicit recovery remain responsible
for restoring the single daemon while preserving healthy game processes.

## Decision log — agent.aim direction proof (2027-01-01)

Decision: `agent.aim` is the shared camera/player aim adapter; validate finite
arguments and reject a target at the camera position with
`avatar.command.rejected` without mutating previous aim state, and record
`requested_direction` plus camera position/front on its accepted events. Keep
the existing `computeAim` owner as the single firing solution; CamForward uses
normalized camera forward from the muzzle, and server attack events record the
requested aim origin/direction on the existing `weapon.attack.received` and
`weapon.attack.result` records so AI requested direction, client trace and
server-authoritative result correlate by request ID. Rationale: the bug
observed in run `20270101_052613` was uninitialized `AimSolution.direction` in
the existing owner, not a missing AI aim path; a second aim owner would create
divergent direction sources. Evidence/context: `issue-eb474eb43715`, context
`ctx-ce23b4975590`. Agreed by: mimita-continuation (owner). Falsifiable check:
rotated-camera, moving, and invalid-input operator runs show requested direction
matches `weapon.attack.command.fired_direction`, local request `aim_dir`, and
server received/result `aim_dir`, with server accepted/hit verdict agreeing
with the client trace.
