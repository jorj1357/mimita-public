# issue-55883d1dde58: Map Editor Play Test host crashes after second client disappears and peer timeout

## Human report (verbatim, immutable)

> Observed during item two-client verification on 2026-12-31: client-01 host Play Test process 25908 crashed with ACCESS_VIOLATION (0xc0000005) at 22:13:50Z after second client 27220 stopped logging at 22:13:47.888Z; host recorded network.server.timeout.stale for player 2 at 22:13:50.486Z and process.crash at 22:13:51.133Z.


## Agent suggestion

### 2026-12-31T22:21:32.664Z — creator-authoring

Additional resource and follow-up note: after the intermittent host crash in run 20261231_221110, the clean two-client verification run 20261231_221620 opened the saved project v3 with mapeditor open, used the real GUI Play Test button (mapeditor_playtest_button), joined client-02 to 127.0.0.1:1357, passed 4/4 operator steps (report docs/evidence/item-beacon/20261231-221620-two-client-operator.json), and was stopped cleanly within ~36s of join without crash. This makes the crash timing-dependent; a long-idle + second-client termination replay is needed to isolate the server-thread std::string fault.

## Agent suggestion

### 2027-01-01T00:28:13.776Z — game-authoring

Crash investigation 2026-12-31/2027-01-01: crash report stack is ACCESS_VIOLATION in std::string::assign / _M_replace reached from the server-policy thread frames (GetMimitaGameServerV1+0x3f86/+0x4575, GetMimitaGameServerPolicyV1+0x13fe0/146a1/14863) about 0.65s after network.server.timeout.stale for player 2 (22:13:50.486Z) and before reconnect grace expiry. Source audit: stale transition is owned by MimitaNet::handleClientTimeout (src/network/server-packet-chat.cpp) which emits peer.health/timeout.stale, prints SERVER STALE with p.name.c_str(), freezes the peer, and keeps the slot; next ticks skip simulation for connectionStale but still run Luau/snapshot/gamemode phases. Replay attempt run 20270101_002626 on generation 1779 (profile rpg-grasslands, project creator_item_beacon_proof_v3 opened, host Play Test started, client-02 joined 127.0.0.1:1357, then client-02 process killed) kept host alive through an 18s observation window; no stale/crash events observed before the window ended, so not reproduced. Needed: longer idle+disconnect soak with symbolicated minidump (dmp retained at logs/2026-12-31/20261231_221110/crashes/crash-2026-12-31_17-13-50-25908.dmp) and exact reconnect/stale timing; hypothesis is a null/foreign string pointer in a post-stale server phase, not the timeout emit itself. Issue stays open.

## Agent suggestion

### 2027-01-01T00:44:21.289Z — game-authoring

Additional replay 20270101_002626 on generation 1779 (host Play Test project creator_item_beacon_proof_v3, client-02 joined 127.0.0.1:1357 then process killed) kept host alive through 18s window with no crash; crash remains timing-dependent/open, minidump retained, source audit recorded in issue discussion.

## User context

### 2027-01-01T00:53:19.134Z — opencode

<!-- user-context:ctx-ef2d68088a7c -->
Context: `ctx-ef2d68088a7c`
Source reference: `ses_d31435fe1ffekYQZNVxXZhlqUs:msg_2cebca01b001ScPOh0LSm786l5`

```text
MISSION — Continue MiMITA creator authoring and autonomous gameplay proof

Repository
C:\mimita-v9

You have zero context from the previous conversation. Use the repository's
durable specs, issues, handoffs and evidence as your starting point.

USER GOAL

MiMITA should be a fully editable game creation environment.

I want to build a complete game inside MiMITA using Parts, Models,
Actors, Tools, Scripts, constraints and reusable Luau libraries.

Game-specific behavior should be authored in Luau wherever practical.
C++ provides shared engine capabilities, physics, rendering, networking,
validated simulation, input and resource ownership.

I also want AI agents to independently operate MiMITA like a human.
They should click actual controls, type scripts, move the camera,
play the game, detect problems and fix them.

I should be able to watch the agent through dev-loop Client windows,
with synchronized events, screenshots and short recordings.

FIRST — READ AND COORDINATE

Read AGENTS.md and docs/ROUTER.md.

Read the relevant routed specifications and workflows.

Start with these handoffs:

- docs/handoffs/2026-12-30-game-authoring-implementation-plan.md
- docs/handoffs/2026-12-31-ai-game-operation-plan.md
- docs/handoffs/2026-12-31-creator-capability-audit.md
- docs/handoffs/2026-12-31-creator-authoring-map-npc-handoff.md
- docs/handoffs/2026-12-31-creator-authoring-item-handoff.md

Read the newest playable-character proof:

- docs/evidence/playable-character/20270101-playable-primitive-character-proof.md
- docs/changelog/2027-01-01/20270101_010500-game-authoring-playable-primitive-character.md

Inspect the current build, git status, coordination board, active leases,
live processes and relevant issues.

Follow the root dev-loop build authority, build notes, approval,
coordination, issue tracking, proof and changelog requirements.

Never create another checkout, worktree, branch or second dev-loop.
Never invoke compilers or build workers directly.

Preserve unrelated changes and other agents' running games.
Do not control or stop the user's live session.

CURRENT REPORTED PROGRESS

These are historical proofs. Verify their identities and relevance
against the current checkout before relying on them.

1. Autonomous game operation

- devscripts/agent-operator.py
- devscripts/agent-evidence.py
- devscripts/agent-clip.py
- Existing dev-loop Client windows viewer and evidence strip
- Real UI input, text entry, screenshots, state/event correlation
- Multi-client operator plans and bounded evidence extraction

2. TDM maps and NPC policy

Generation 1769:
- Run 20261231_204522
- Dust 2 and an authored project map loaded on two clients
- Invalid project requests preserved the previous map
- NPC spacing, navigation diversity and stuck recovery improved

Evidence:
docs/evidence/tdm-map-npc/

Remaining gaps included the actual authored-project map picker UI
and remote project-script delivery.

Check whether subsequent work has closed these gaps.

3. Inspectable Models, Tools and scripts

Generation 1778:
- Run 20261231_221110, 39/39 operator steps
- Explorer inspection of Model, Tool and client/server Scripts
- In-game script editing and save/reopen
- Live server script edit changed authoritative healing
- Two-client run 20261231_221620, 4/4 steps

Evidence:
docs/evidence/item-beacon/

4. Playable primitive-part character

Generations 1779–1780:
- AuthoredActor.player_character selects the playable character
- Local and remote players bind to the authored primitive rig
- Explorer shows Parts, scripts, Model and Tool
- Luau animation script can be opened, edited and saved
- Authored Tool callbacks produce server-authoritative effects

Single-client run 20270101_003028:
38/38 operator steps, 55 screenshots and clips.

Two-client run 20270101_004053:
11/11 steps, both clients displayed the authored character
and observed authoritative Tool effects.

Evidence:
docs/evidence/playable-character/20270101-playable-primitive-character-proof.md

Clips:
docs/evidence/playable-character/20270101-003028-character-pose.mp4
docs/evidence/playable-character/20270101-003028-tool-use.mp4

IMPORTANT OPEN GAPS

- Authored collision=false is still ignored in parts of primitive
  actor runtime collision.
- Server per-part collision parity remains unproven.
- More than six replicated parts remain open.
- NPC position drift during limb rotation was observed.
- Legacy avatar hair can remain visible after primitive binding.
- Intermittent host Play Test crash:
  issue-55883d1dde58
  Stale-peer timeout/server-policy path is suspected.
  An 18-second replay did not reproduce the crash.
- Luau GUI migration remains open.
- Full normal-menu integrated TDM acceptance remains open.
- Human visual acceptance remains separate.

OTHER RECENT REQUESTED WORK

The user also requested live Part editing and physical correctness.

Inspect the latest issue and handoff state before doing this work,
because another agent may already own it.

Relevant existing issues:
- issue-5810e023e925 — shapes and physics
- issue-0ab11baa2e13 — shared object operations
- issue-eb696e143a41 — physical constraints
- issue-e449b56a4e8b — authored actors
- issue-95ed539d592d — actor runtime parts

Requested behavior:
- Picking follows actual shape surfaces. Clicking empty space inside
  a cone's bounding box must not select the cone.
- Position, rotation and size update live through gizmos and inspector.
- Rendering, collision and picking agree.
- Unanchoring preserves the same logical object ID.
- Dynamic shapes use their correct collision geometry.
- Re-anchoring preserves the current valid pose.
- Ropes, hinges, springs, rods, motors, points and welds work together
  in a hanging assembly with physical collisions and bounded jitter.

The previous Plan-mode investigation identified:
- MapEditor::pickAtRay uses bounding-box tests for authored blocks.
- Existing shared shape geometry can supply triangle picking.
- Runtime conversion substitutes boxes/uniform spheres for other shapes.
- Existing dynamic bodies do not receive all transform and size edits.
- Unrelated registry changes can rebuild constraints unnecessarily.
- object_spawn is a separate terminal path, not the confirmed cause.

Read current code and issues to determine what is still true.
Do not repeat completed work or overlap another active owner.

NEXT IMPLEMENTATION ORDER

1. Finish playable actor correctness.

- Make collision=false work for actual runtime Parts.
- Ensure client and server use matching authoritative part collision.
- Fix NPC drift caused by limb animation if reproduced.
- Remove legacy avatar cosmetics when binding a primitive character.
- Define and implement support for more than six replicated parts
  through the existing rig/replication owners.
- Preserve working six-part characters and existing Luau scripts.

2. Investigate the Play Test crash.

Issue:
issue-55883d1dde58

- Read the retained crash report and minidump evidence.
- Trace stale-peer timeout and server-policy ownership.
- Reproduce using isolated host/client sessions and disconnects.
- Confirm the actual failure before choosing a fix.
- Verify repeated disconnect/reconnect and host survival.

3. Continue Luau GUI migration.

- Inventory remaining native/JSON screens and their action owners.
- Start with one complete Settings or TDM HUD/results screen.
- Reuse native widgets, rendering, focus and input handling.
- Luau owns screen composition and game-specific behavior.
- Verify live editing, save/reopen, keyboard navigation,
  invalid-edit retention and different resolutions.
- Continue through remaining menu/community screens.

4. Finish integrated TDM.

- Launch through the normal menu.
- Select Dust 2 or an authored map.
- Join with two clients.
- Use the playable primitive character.
- Inspect Parts, Tools and scripts in Explorer.
- Edit Luau behavior live.
- Verify NPC spacing, movement and animation.
- Verify full round flow, scoring, results and map switching.
- Verify client/server state agreement and reconnect behavior.
- Include authored project script delivery where required.

5. Continue outstanding Part/physics work based on ownership.

If exact picking, live transforms, unanchoring and connected
constraint proof remain open, follow the existing issue plans.
Coordinate with their active owners and integrate their results.

AUTONOMOUS PROOF REQUIREMENTS

Use the existing operator, evidence packets, clips and dev-loop viewer.

For every user-visible behavior, distinguish

- Input requested
- Input delivered
- Intended owner consumed input
- Authoritative state changed
- Visible result
- Persistence or replication

Use real UI interactions for claims about UI controls.
Commands may prepare fixtures, with their use clearly reported.

Use screenshots and sampled clips for visual evidence.
Use exact state and tick measurements for physics and continuity.
Capture both clients and server where relevant.

When a test fails

- Capture the relevant event window and screenshots.
- Find the first incorrect owner.
- Record the cause in the existing issue.
- Fix the confirmed problem within scope.
- Build through the approved root dev-loop.
- Repeat the real interaction.
- Compare before/after measurements.

Never weaken assertions to obtain a pass.
A successful build alone does not prove gameplay.

Keep human visual acceptance separate.

COORDINATION

Search existing issues before creating new ones.

Likely relevant:
- issue-e449b56a4e8b
- issue-95ed539d592d
- issue-55883d1dde58
- issue-c3e55bcb26e8
- issue-734b62c71cd1
- issue-001bcfd0a0e5
- issue-abf78ac324d9
- issue-551d13c0da34
- issue-82831e7535e5
- issue-d5ea6b6b7baf
- issue-e69e3db5d882

Check current ownership before editing shared files, especially
animation, networking, Map Editor and Luau script-host files.

The agent-wake queue was paused by user request.
Do not unpause it without authorization.

Continue routine work autonomously through the existing issue workflow.
Record time and update the durable handoff as work progresses.

FINAL DELIVERABLE

Explain in plain language

1. What now works.
2. What the AI actually did inside the game.
3. What failed and how it was fixed.
4. Which build and runs prove it.
5. Where screenshots, clips and journals are located.
6. What remains open and the next specific task.

Provide direct links to playable clips and evidence files.

The user wants a working creative experience they can inspect,
edit and play through, with AI handling routine verification.
```

## Agent suggestion

### 2027-01-01T01:35:06.995Z — creator-authoring

Stale-peer crash soak on latest generation 1783 (DLL build/game/generation-1783/game-g1783.dll sha256 d224a040159e942e285520c9eaeab779889d9fe435efd55304ab420e54273196, attempt game-dll-20270101T011857641495Z-83ba16; EXE artifact 2026-12-31T07-40-12.041170Z): isolated profile rpg-grasslands launch_mode 82, run 20270101_012920, project creator_item_beacon_proof_v3. Host client-01 pid 18104 opened project and clicked Play Test (map-editor.playtest.started t=20.02 port=1357); second client client-02 pid 26660 joined host listen server at t=40.12 (network.server.client-hello-accepted player_id=2; client journal network.client.join.playable connection_id=2 remote 127.0.0.1:1357 t=17.33 client clock). Both idled >=65s (idle window 01:30:45Z-01:32:01Z) with host alive and no stale events during idle. Client-02 was externally taskkill /T /F terminated at 2027-01-01T01:32:01Z; host observed network.server.peer.health and network.server.timeout.stale silence_exceeded_stale_threshold for local_player_id=2 connection_id=2 stage=stale slot_state=held at t=163.17 wall 01:32:04.873Z (3.6s after kill), then silence_exceeded_hard_timeout stage=lost slot_state=held at t=170.65 wall 01:32:12.356Z (11.3s after kill). No process.crash in any journal and no crash artifacts; host stayed alive through 50s grace and continued emitting performance.server-tick-breakdown to t=234.07 (wall ~01:33:15Z), then was stopped cleanly at 01:33:19Z. Verdict: no_crash_observed on gen 1783; issue remains open as timing-dependent since original crash was with run 20261231_221110 gen 1778 and 100MB host journal rotation happened here (logs/2027-01-01/20270101_012920/client-01/events-0011.jsonl plus events.jsonl). Artifacts: logs/2027-01-01/20270101_012920/, report %TEMP%/opencode/crash-soak-1783.json (will persist under docs/evidence/crash-soak/).

## Agent suggestion

### 2027-01-01T03:48:58.189Z — mimita-continuation

Host crash follow-up soak on latest published generation **1789** (`game-dll-20270101T034115947790Z-12e5bc`, after gen 1788) run `20270101_034542`: isolated profile rpg-grasslands launch_mode 82, project `creator_item_beacon_proof_v3`. Host client-01 pid 25764 opened project and clicked real Play Test button (`map-editor.playtest.started` port 1357); client-02 pid 17796 joined 127.0.0.1:1357 (host saw network.server.client-hello-accepted local_player_id=2 at t≈92.77s? two hello-accepted events at t 34.99 and 92.77); after settle client-02 was force-stopped at 03:48:07Z-ish; host recorded `network.server.timeout.stale` reason_code silence_exceeded_stale_threshold at t=124.765 (wall 2027-01-01T03:47:48.318Z), and `network.server.peer.health` lost/hard-timeout at t=132.261 (wall 03:47:55.814Z), then remained alive and responsive for the full 15.26s post-stale observation window; no `process.crash`, no crash artifacts. Verdict `no_crash_observed` on gen 1789. Evidence persisted: `docs/evidence/crashes/20270101_034542-host-stale-soak-gen1789.json`. Combined with prior gen 1783 soak run 20270101_012920 (killed client-02, waited grace, host alive 50s), crash remains intermittent/unreproduced; original 2026-12-31 22:13:50 crash fatal fault near stale timeout remains open without confirmed root cause (do not claim fixed).

## Agent suggestion

### 2027-01-01T06:40:44.335Z — plan-parts-live

2027-01-01 gen 1790 stale-peer crash soak run 20270101_063814 (profile rpg-grasslands launch 82, project creator_item_beacon_proof_v3 in sandbox .dev/tdm-final-worldprojects, host client-01 pid 20112, client-02 pid 2596): operator 2/2 open project + real Play Test button click (map-editor.playtest.started 06:38:39.396Z port 1357); client-02 joined/hello accepted 06:38:57.185Z; killed client-02 at 06:39:28.422Z; host recorded network.server.timeout.stale 06:39:31.201Z silence 2517ms and network.server.peer.health stage=lost 06:39:38.686Z silence 10002ms; host process remained alive and journaling >30s after kill through 06:40:12.740Z (40891 host events), zero process.crash events, crashes dir empty. Verdict no_crash_observed on gen 1790; crash remains intermittent/open (no root-cause claim). Evidence docs/evidence/crashes/20270101_063814-host-stale-soak-gen1790.json.

## Agent suggestion

### 2027-01-01T07:54:22.948Z — plan-parts-live

Crash verification on gen 1790: soak run 20270101_063814 forced client-02 kill at 06:39:28.422Z; host Play Test process stayed alive >30s through 06:40:12.740Z, stale at 2517 ms silence, lost/hard-timeout at 10002 ms silence, 40891 events, no process.crash, crashes dir empty -> verdict no_crash_observed (docs/evidence/crashes/20270101_063814-host-stale-soak-gen1790.json). Final match run 20270101_073909 (pinned gen 1790, isolated server + two clients) also had zero process.crash and empty crashes dir. Intermittent host crash issue stays open; no fix claimed.
