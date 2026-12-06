# Lane D — client AI controller: teammates, aiming, and vertical movement

- Recorded: 2026-12-06 UTC
- Lane owner: `client-ai`
- Program umbrella: `docs/handoffs/2026-12-06-performance-program-master.md` (Agent 1, `client-perf`)
- Read first: `AGENTS.md`, `docs/ROUTER.md`, the program master, then this file
- Repo: `C:\mimita-v9`, branch `codex/creative-studio`, HEAD `00d731575221effe0cfd1f3b83ca7d8367f6f69f`
- Published game DLL: generation **1065**

## 0. Position in the four lanes

- Lane A — `docs/handoffs/2026-12-06-lane-a-perf-gate.md`
- Lane B — `docs/handoffs/2026-12-06-lane-b-npc-arrival.md`
- Lane C — `docs/handoffs/2026-12-06-lane-c-server-tick.md`
- **Lane D (this file)** — client AI controller

Lane D is a continuation of program Agent 1's lane. Agent 1 owns `src/actor/player-ai.*`, the camera, render, and the measurement harness. D works inside that ownership; it does not create a second client controller and does not edit NPC or server files.

## 1. Mission

The client actor is driven by the shared NPC controller (`controller = npc_brain`, actor-presets Decision log 2026-12-06), so it is a full participant and a real test driver. Make it behave correctly:

1. Teammates are allies. It must never target, chase, aim at, or shoot a teammate.
2. It knows where teammates are and keeps spacing/rally, but goes for enemies or the objective.
3. It aims at an enemy only when that enemy is valid; otherwise it aims along movement/objective.
4. It performs the movement the situation needs: hold-charge jump, dash-jump, double jump, air strafe, rocket jump, drop.
5. It keeps the objective (cart) as the movement goal while fighting.
6. It stays visible and drivable in tests, so a scenario can require a real move.

## 2. Reconciliation with the program

- Program Agent 1 (`client-perf`) owns `src/actor/player-ai.*`, `src/camera*`, `src/render/**`, `src/entities/player-render*`, `src/effects/**`, `shaders/**`, `src/engine/engine-tick-render.cpp`, `src/perf/perf-frame.cpp`.
- Announce as `client-ai` under owner `client-perf`; lease `src/actor/player-ai.cpp` and `.h` before editing.
- `client-perf` is active and edited `player-ai.cpp` on 2026-12-06 (objective-following). Preserve that work; do not revert it.
- Lane B owns the shared `NpcNavigator`/`NpcTraversalExecutor`/`NpcBrain` implementation. D calls them; if an interface change is needed, B makes it (or `edit propose` + notify).
- Lane A owns the gate and scenario assertions. D provides the action fields; A asserts them.
- Do not edit `src/npc/**`, `src/network/server-*`, or `devscripts/perf-goal-gate.py`.

## 3. What is actually wrong (read the code first)

All line references are `src/actor/player-ai.cpp` at HEAD unless noted.

### 3.1 Payload teammates are treated as enemies

`hostile()` (`:86-113`):

```cpp
const bool teamMode = mode == "tdm" || mode == "juggernaut";
if (!teamMode) return true;
```

The Payload mode id is `payload` (`config/gamemodes/payload.json`), so `teamMode` is false and every living actor is "hostile". `chooseTarget()` (`:160-212`) then picks the nearest actor — a teammate — aims at it (`:764-773`), and uses it as a pursuit goal through walls (`:199-209`). The replicated team data is already used by the teammate-spacing block (`:930-972`), so the fix is to use it for hostility too.

### 3.2 No route while fighting with line of sight

`planRoute` runs only when the objective is far and the enemy is far/invisible (`:754-758`), or melee/no-LOS. In a normal ranged fight with LOS, no route exists, so `followRoute()` never runs and the client strafes (`:792-798`). The `objectiveIsGoal` blend (`:811-820`) is a straight-line nudge, not a route, so it walks into walls.

### 3.3 Jump is the weakest jump, and geometry never triggers it

- `followRoute()` sets `outJump` only when the next route waypoint is more than 0.9 m above the actor (`:457-473`).
- The controller only sets `frame.jumpPressed` (`:1064`, `:1073`); it never sets `frame.jump` (held). `InputFrame` has both (`src/input/input-frame.h:22-23`).
- The movement owner uses `HoldScaled` jumps: it starts at `holdJumpMinMultiplier` and adds height only while `jumpHeld` is true each tick (`src/physics/movement/movement-step.cpp:48-73`, `:77-114`, `:1576-1609`). The client releases immediately, so it always gets the minimum jump. It also never does the release/re-press that arms the air jump.
- The nav graph creates jump links only up to `jumpHeight = 2.0 m` (`src/npc/npc-nav-graph.h:36`, `allowJumps`), with no dash-jump or rocket-jump capability. Anything higher is unplannable.
- `avoidWalls()` (`:502-532`) treats a non-walkable face as a wall and steers around it; a jumpable rise never becomes a jump.

### 3.4 Aim and air strafe are target-locked

`applySmoothAim` always aims at `target.pos` when valid (`:764-773`, `:977-978`). Air strafe exists only when a target is valid and is a target-relative sine (`:852-869`). There is no `enemy`/`objective`/`movement`/`rocket_jump` aim mode, no rocket jump, and jump/dash triggers are modulo timers (`:1062-1088`).

## 4. Rule trace (mandatory)

- `R-NPC-BRAIN-01` — one shared decision boundary (`docs/specs/npc-behavior/npc-brain.md:29`).
- `R-PAYLOAD-NPC-01/02` — cart home, combat local to the cart (`npc-behavior.md:197`, `:220`).
- `R-NPC-OBJECTIVE-01` — movement objective outranks focus travel (`:176`).
- `R-PERF-CLIENT-240-01` — the representative client must be measurable (`performance.md:96`).
- Actor-presets Decision log 2026-12-06 — controller is a selectable input source; any actor may use `NpcBrain`; group objective; third-person; general play (`docs/specs/actor-presets/actor-presets.md:203-207`).

If a needed behavior has no rule (for example "client aims along movement when no enemy"), amend the rule first with the machine-readable header and good/bad events. Every build note, changelog, and touched source header carries the rule id. One visible quantity has one owner: the client must not compute a second movement policy alongside `NpcNavigator`/`NpcTraversalExecutor`.

## 5. Work plan

### D1 — Team-correct targeting (small, first)

- Replace the hardcoded mode list with replicated team resolution: local team from `localTeam()` / `player.matchTeam`; actor team from `teamForActor()` / `matchTeam`; hostile only when both are known and differ. Unknown team is **not** hostile. Free-for-all modes are hostile by mode policy.
- Use one resolver shared with the server's `npcTargetingIsHostile` (B owns that file; propose the change or reuse an exported helper).
- Add `target_is_teammate`, `target_team`, and `aim_mode` to `player.ai.state`; never target an ally.
- Acceptance: a visible Payload run with teammates nearby has `target_is_teammate=false` for every window and zero `server.damage.applied` where attacker and target are the same team.

### D2 — Aim modes and non-target aiming

- `aim_mode`: `enemy` (visible, in range), `objective` (no enemy), `movement` (airborne/route turn), `rocket_jump` (self-launch).
- Camera yaw follows `aim_mode`; body yaw follows movement. No aim at a teammate or at an unseen actor through a wall.
- Air strafe direction comes from the movement goal/route; use it to extend jumps and cross gaps.
- Acceptance: `player.ai.state.aim_mode` changes with context; no `enemy` mode with `target_is_teammate=true`.

### D3 — Always-on movement goal

- Movement goal is the objective anchor (cart surface point) whenever the objective is known, even while shooting. Combat is an overlay; it must not cancel route planning.
- Plan a route whenever the movement goal is farther than a small tolerance, not only when the enemy is hidden.
- Acceptance: `player.ai.state.following_route=true` during long approaches; no period of pure strafing while the objective is far.

### D4 — Capability-aware vertical traversal

- Reuse `NpcTraversalExecutor` with a player capability profile: dash, double jump, rocket jump, bhop, down-dash.
- Geometry-driven selection: probe the rise ahead; jump at the top of the hold-charge window; dash-jump for gaps/ledges; rocket jump when rise > jump height; down-dash for drops. Commit for about 0.5 s.
- Remove modulo jump/dash triggers.
- Extend the nav graph capability where needed: jump height per actor, dash-jump reach, rocket jump (B/C own the graph; propose).
- Acceptance: a ledge scenario shows `jump`/`dash`/`rocket_jump` action events and the resulting Z change; no stuck-at-wall.

### D5 — Hold-charge and double jump

- Set `frame.jump = true` for the charge window (`holdJumpChargeTicks`), then release; re-press for the air jump when the rise needs it.
- Read the jump height from the movement config/capability, not a fixed 0.9 m.
- Acceptance: a 2 m ledge is cleared with one charged jump; a higher ledge uses dash-jump or rocket jump; evidence shows held ticks and air-jump arming.

### D6 — Share the decision path

- After D1–D5 work, route the client through `NpcBrain::decide` + `ActorIntent` (the program's contract) so the client is an input source, not a second AI. Keep `InputFrame` as the execution boundary.
- Acceptance: one decision owner; A/B behavior evidence unchanged; no duplicate movement/aim policy remains.

### D7 — Tests (with Lane A)

Visible only, client AI active, no headless. Assert the action and the result:

- **Teammate scenario**: teammate nearby; `target_is_teammate=false` for the run; zero friendly-fire damage.
- **Jump ledge**: a 2 m rise; assert `player.ai.action.jump=true` (held ticks) and +Z arrival.
- **Dash-jump gap**: assert `dash` + gap crossing.
- **Rocket jump**: assert `rocket_jump`/self-launch and +Z.
- **Air-strafe gap**: assert `air_strafe=true` and lateral displacement.
- **No-target aim**: no enemy; assert `aim_mode=objective` and forward movement, not a stare.

Scenarios fail if the action event is absent, so the controller must actually perform the move. Keep capability scenarios separate from behavior scenarios with fixed seeds and generous windows.

## 6. Evidence contract

Good: `player.ai.state` (target id/team, `target_is_teammate=false`, `aim_mode`, `following_route`, `objective_following`, `on_ground`); `player.ai.action` (`jump`, `dash`, `down_dash`, `air_strafe`, `rocket_jump`); `player.ai.objective`; position/tick evidence from the actor.

Bad: any `target_is_teammate=true`; friendly-fire damage; `aim_mode=enemy` without LOS; long `following_route=false` while the objective is far; a jump action with no Z change; a capability scenario that passes without the action event.

Numbers: aim range from the weapon; jump charge ticks and height from the movement config; commit window ~0.5 s; all config-owned.

## 7. Build / run protocol

- `agent-coord.py begin --agent client-ai --task ...` and `sync` at phase boundaries.
- Lease `src/actor/player-ai.cpp` and `.h`; coordinate with `client-perf` (same owner lane).
- `build-note.py` before compiler saves; build via the approved path; one build at a time; no second dev-loop.
- `player-ai.cpp` is a hot-DLL source; pin the generation and EXE build.
- Visible runs only; persist measurement; journals are pruned.
- Read the postmortem after each build.

## 8. Coordination

- Append to `issue-676d43d88c5a` for behavior, `issue-067bf728d818` for the client's contribution to the representative scene, and the client-perf issue for lane work.
- A adds the scenario assertions; provide the field names and event shapes.
- B provides the shared traversal/nav interfaces; do not edit `src/npc/**`.
- `client-perf`, `payload-cart-contact-probe`, and `npc-server-perf` are active; check leases and preserve their work.
- Ask once with exact evidence if blocked; then the liveness rule.

## 9. Do not

- Do not add a second client controller or a second movement/aim policy.
- Do not pick a teammate as a target, aim at a teammate, or fire at one.
- Do not add map-name branches (no `mimita-pipes` special case).
- Do not use modulo-random jumps instead of geometry/capability.
- Do not edit `src/npc/**`, server files, `devscripts/perf-goal-gate.py`, or render files.
- Do not claim completion without a visible run and the action events.

## 10. Handback

Changelog with Decision record: the observed bug, options and rejected alternatives, chosen option, falsifiable check, exact commands, run ids, generation/SHA, evidence paths, issue links. `changelog.py --validate` must pass. State what is proven and what is not.
