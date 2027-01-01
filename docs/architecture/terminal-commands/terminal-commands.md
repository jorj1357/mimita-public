2026 10 21 1534
how to auto clean old unused terminal commands
and auto keep a wiki updated?
prob a big json libreary that the  website can read from 
idk 

// 09 06 2026, 00 00
/* purpose
* define terminal commands as a complete control and validation surface
* make every important game feature usable without the visual interface
* let commands drive the same actions used by GUI, input, AI, and tests
* this file DOES NOT require the terminal to replace the visual interface
* this file DOES NOT define feature behavior owned by other specifications
* this file DOES NOT permit commands to bypass server authority or security
*/

# Terminal Commands

## Core rule

The entire game should become playable and testable through terminal commands.
The terminal is an action and validation interface, not a second implementation
of gameplay.

Build the command path first or alongside the visual path. The GUI, keyboard,
controller, AI, TAS bot, and automated tests should call the same shared action
functions that terminal commands call.

This lets an agent or developer reproduce a behavior, change configuration,
run a scenario, and inspect the result without opening a graphics window or
performing a visual test for every iteration.

## Command coverage

Over time, commands should cover:

- movement: `walkforward`, `walkbackward`, strafe, jump, dash, and down-dash;
- aiming and weapons: aim, fire, reload, equip, and weapon-set selection;
- actors: spawn, remove, possess, NPC difficulty, and actor input;
- matches: create, join, leave, start, stop, mode, map, score, and timer;
- networking: host, connect, disconnect, retry, inspect state, and packet test;
- chat and accounts: send chat, open or close chat, login, logout, and profile;
- avatars and presentation: select avatar, reload JSON, inspect HUD, and set
  graphics or accessibility options;
- replay: record, stop, save, load, play, inspect events, and export;
- diagnostics: enable categories, inspect state, run self-tests, and capture
  structured results;
- lifecycle: pause, resume, quit, and controlled server shutdown.

The exact command names are implementation details. The coverage goal is that
no important feature is reachable only through a mouse click or visual menu.

Named mode quick-start commands combine a configured local server preset with
the normal host-client join path. When already connected, they request the
server to switch through its existing authoritative mode-start command. The
Fun Counter Strike command is `startfuncounterstrike`; its configurable `fcs`
alias starts preset `funcounterstrike_1` on `dust2cyberiav4`.

## Timing model

Commands should have explicit timing semantics. A command such as
`walkforward` may apply movement input for one simulation tick, while `jump`
should enqueue the next valid jump action as soon as possible. Input capture may
be responsive per frame, but authoritative gameplay and simulation remain on
their documented fixed tick.

Commands that send network input should use the same client send path as normal
input. Commands must not directly mutate server-owned state from the client.

## Command ownership

Commands belong to the subsystem they control. Prefer small registrations such
as replay, weapon, NPC, duel, network, UI, and debug command modules rather than
placing all command logic in `main.cpp`.

Each command should define a name, description, usage, category, date added,
arguments, accepted values, and a structured success or failure result.

## Deterministic validation

Commands should support noninteractive scenarios with explicit seeds, timeouts,
tick counts, and machine-readable output. A useful test should prove the input,
decision, resulting state, and rejection reason where applicable.

When a visual feature is changed, first validate its configuration load, state,
and command result. Human visual review is still required for appearance, but
it should not be the only way to discover whether the feature works.

## Server admin-command access

The server owns a session-only admin access state for each connected human.
The host (first accepted session) starts enabled. Every other player starts
disabled and can gain access only through a host grant. Grants, revokes, and
self-toggles are never saved across server restarts.

| Command | Owner | Contract |
|---|---|---|
| `admincmds 1\|0` | Server, sender | Host or granted player toggles their own access. No argument reports current state. |
| `player_list` | Server, enabled admin | Lists connected human players only, host first; numbers are live-list references. |
| `admincmds_grant N` | Server, host | Grants access to current `player_list` entry `N` and enables it immediately. NPCs cannot receive grants. |
| `admincmds_revoke N` | Server, host | Revokes entry `N` and disables access immediately. |

Every existing server host command uses the same access gate, not `isHost`
alone. A client that sends a command directly still receives `rejected: no
admin access`; the server never trusts the client’s local state. Turning access
off or revoking it clears ongoing privileged modes such as flight, but does not
undo completed actions such as teleport or health changes. A disconnected or
stale target number is rejected; renumber by running `player_list` again.

Connected host clients send host-only terminal commands through the normal
server command packet, so the same gate applies. Direct application remains
only for a headless/unconnected server console.

## Debug visibility commands

`entity_visibility 1|0` is the local viewer’s master switch, off by default.
`entity_visibility_actor_capsules`, `entity_visibility_actor_hitboxes`,
`entity_visibility_weapon_hitboxes`, `entity_visibility_npc_positions`, and
`entity_visibility_map_objects` control the individual categories. They are
local presentation commands: no packet is sent, authored map data is not
changed, and another client’s view is unaffected.

`entity_visibility_actor_capsules` shows the actor-pair solver capsule and must
render the full capsule, including both hemispherical caps. It is not the
static-world body hitbox. `entity_visibility_actor_hitboxes` shows the final
animated body-part and held-weapon collision meshes used against world geometry.
The two views must be labeled separately because a monster may have a large
actor-pair capsule while its world collision comes from individual limbs.

## Live identity command

`versioninfo` is a hot-package diagnostic command. It prints the running EXE
path, process/PID, session, process uptime, local active generation/hash,
server generation/hash/phase/tick, room/server identity, and the authoritative
`events.jsonl` path. It also writes `versioninfo.executed` to that JSONL.

The terminal dispatches hot-package commands before cold `ConsoleCommand`
entries. The command implementation can therefore change in the DLL and be
activated without restarting the EXE. The generic `runtime.info` capability
is the single cold-owned fact provider; future diagnostic commands should use
that same bridge instead of adding one cold command per report.

## AI runtime validation workflow

`player_control ai|human` is a local viewer command. It switches the existing
local player's input source between the human and the bounded player-AI owner.
AI mode uses the same `InputFrame`/`ActorIntent` boundary, collision, weapon,
and server validation as human input; it does not spawn a second actor or
mutate server-owned state. AI mode turns the real camera smoothly toward its
target, equips a legal range-appropriate weapon through the normal equip
command, and treats walkable ramps as terrain. Returning to `human` clears held
AI/terminal input and restores normal control immediately.

`player_control ai melee mace|chainsaw|swordsword` is the bounded Mode 1
validation variant. It forces one melee weapon through the normal slot/equip
path, follows routes from the existing `NpcNavGraph` owner, rejects movement
into an unsupported drop or void, and holds a stable contact range while aiming
and attacking through the normal input boundary. It requests a controlled NPC
near the player when no close hostile exists. It never teleports the player and
does not mutate authoritative health or damage. `npc_spawn_near <distance>
[count]` is the bounded test support command used by that fallback; the server
still validates and adopts the spawn through the shared safe-spawn owner.

`collision_probe x,y,z` is a local diagnostic command. It reports whether a
world point is inside static collision, the downward floor height, and bounded
ray hits in six directions, and writes `collision.probe` to the canonical
journal. Use it to distinguish a missing map-collision block from an actor
being pushed into existing geometry.

`npc_unstuck` is an admin server command. It teleports every living NPC to its
team's resolved spawn anchor (`spawnA`/`spawnB`) with a small ring offset,
clears velocity/impulse/support/target/navigation state, revalidates the spawn
pose on the next tick, and bumps the snapshot transform epoch so clients snap to
the new position. It writes `npc_unstuck.applied` with the teleported count and
both team anchors.

The dev loop exposes these through `--ai-match`, which starts a bounded TDM
match on the requested map, enables `player_control ai`, waits for the requested
duration, restores human control, and requires journal evidence that actor
contacts and accepted combat occurred. The run is live gameplay, not recorded
input playback.

An AI agent investigating or changing behavior must use the real runtime path
before creating a new test. The required loop is:

1. Read the routed specification, ownership documents, changelog, regression
   records, and existing attempts.
2. Trace the current input/configuration-to-behavior path and identify the
   first missing or incorrect state.
3. Add bounded, owner-level diagnostics through `StructuredLogger`; do not
   create a gameplay-local log file or a new synthetic test merely to make a
   claim observable.
4. Build a newly named executable with the canonical build process.
5. Run `mimita-<timestamp>.exe --versioninfo` first. Capture the prominently
   printed `EVENTS_JSONL_PATH` value and use that exact file for the rest of
   the run.
6. Launch the real executable and exercise the behavior through the normal
   game, terminal-command, or bounded runtime-scenario path. Use a deterministic
   tick schedule when timing matters.
7. Read the live `events.jsonl` while the run is active and after it ends.
   Verify that the intended path was reached, then compare expected, actual,
   difference, and first-divergence fields.
8. Iterate on the owning implementation until the runtime numbers satisfy the
   specification. Report build, runtime-log, and human visual/gameplay
   evidence separately.

Existing unit and component tests remain useful for narrow invariants, file
formats, and failure handling. They must be labeled by what they actually
exercise and must not be presented as proof of live gameplay. New behavior
should receive a runtime scenario and structured JSONL evidence before a new
synthetic self-test is considered.

## Scenario input recording commands

| Command | Purpose |
|---|---|
| scenario_startrecord [name] | Start per-tick input recording under devscripts/scenarios/user/. |
| scenario_endrecord | Stop recording and write the footer. |
| scenario_status | Show recording/playback path and frame counts. |
| scenario_play <path.jsonl> | Validate, restore the recorded start state, and play the input. |
| scenario_stop | Cancel playback. |

Schema 2 recording also arms an authoritative actor track on the local
dev-loop server and merges it into the same scenario file when recording
stops. Playback requires spawn readiness and matching map/weapon/move-set
identity, and a readiness timeout or substantial divergence invalidates the
run instead of snapping. The recording/playback contract is
[docs/specs/dev-loop/scenario-input-recording.md](../../specs/dev-loop/scenario-input-recording.md).

## Agent command adapter contract (2026-11-14)

Agent commands are a first-class input source, not a separate gameplay path.

They must normalize into the same action/context frame as keyboard, mouse,
controller, touch, replay, and network input. The normalized frame carries
source, context, action, value, tick/duration, request ID, and accepted/rejected
result.

Required agent adapter families:

- join/readiness/leave/disconnect/reconnect
- keyboard and mouse move/click/scroll
- GUI element click/focus
- terminal command
- chat
- packet test
- lag/impairment
- snapshot/assert/wait-for-event

Rules:

- Use the shared action owner and server authority.
- Do not teleport, directly mutate server-owned state, or spawn effects as a
  shortcut.
- A command accepted by the control socket is not gameplay proof. The journal
  must show dispatch, application, and assertion result.
- Scenario assertions are required for pass/fail; queued commands are not a
  pass.

The AI runtime proof contract is in
`docs/specs/dev-loop/dev-loop.md`; event names are in
`docs/specs/debug-logging/canonical-jsonl.md`.

## Command evidence argument bounds — 2027-01-01 (issue-eb1310e3795e)

`terminal.command.received` and `terminal.command.resolved` record the command
name, bounded arguments, request/correlation id and client tick so an
operator/evidence packet can correlate every queued command, including
full-source `worldproject script-save`. Arguments that would push the record
over the host log payload budget (16 KB) MUST be summarized deterministically
(for example an omitted marker with byte count and digest) while preserving the
command name and short identifiers; the command itself still executes with its
complete original argument. Raw multi-kilobyte source bodies are never required
in the journal. Good events: `terminal.command.received`,
`terminal.command.resolved`, and `terminal.command.completed` present with
matching correlation id for a 25–40 KB script-save and operator verdict
`requested`/`delivered` = present. Bad events: an oversized fields payload
collapsed to only `{"truncated": true, "original_bytes": N}`, losing
`command`/`arguments` and breaking operator correlation.
