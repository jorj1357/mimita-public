# issue-1e01f275c858: Investigate and add persistent map editor lights using dynamic lighting

## Human report (verbatim, immutable)

> canu make it so  we ahve a issue for agetns to investigate and  make it so map editor u can place lights  inside maps so u can see, reusingn dynaimc light system


## Triage

### 2026-11-24T18:43:23.447Z — map-editor-lights-issue

Summary: Agent investigation and implementation of persistent authored lights in the map editor, reusing shared dynamic lighting under existing limits
Owner: (unchanged)
Priority: medium

## User quote

### 2026-11-29T17:47:38.005Z — map-rpg-issue-intake

Via map-rpg-issue-intake; supports unspecified:

> every single map should be able to have like its own editable ambient and lighting. You should be able to have like toggle on and off like a day night cycle. ... ensure that we have the Skybox editor, lighting editor, fog editor, rain editor

## Context

### 2026-11-29T17:48:53.162Z — map-rpg-issue-intake

reproduction: User requests per-map skybox, lighting, fog, rain, ambient and day/night editing; exact map/runtime not specified.
expected_behavior: Environment controls belong to the map/project and survive save/reopen; supported changes are visible in runtime.
acceptance: Pinned project save/reopen verifies selected skybox/light/fog/rain/ambient/day-night controls persist and affect the intended map only.
paths: ['src/mapeditor', 'src/worldproject', 'docs/specs/entity-editor/entity-editor.md', 'docs/specs/world-projects/world-projects.md']
evidence: {'source': 'user clarification', 'observed': 'Per-map environment editing requested', 'unknown': ['current environment owners and persistence coverage']}
risk: Global environment settings could unintentionally affect unrelated maps; keep ownership project-scoped as intended by the existing specs.
proof_expectation: Pinned editor save/reopen and runtime visual evidence.
context_id: ctx-14a6956a806c

## User quote

### 2026-11-30T05:29:53.200Z — map-environment-editor

Via map-environment-editor; supports Clarifies the requested per-map environment controls and explicitly requires persistence through save/reopen.:

> skybox/fog/rain/ambient/day-night controls, save/reope - can u put this stuff in

## Agent suggestion

### 2026-11-30T05:46:49.787Z — map-environment-editor

PLAN (traced 2026-11-30, plan-mode; no code changed yet). Authoritative spec: docs/specs/visuals/map-environment-authoring.md.

TRACE
- Authored map data + persistence: MapObjectiveConfig in src/gamemode/map-config.h; serialized by buildAuthoredDocument/loadFromStream in map-config.cpp; MapEditor::save() writes it and WorldProjectStore::saveVersion() stores the same JSON, so a top-level "environment" block rides the existing project save/reopen path.
- Rendering owners: LightingConfig (ambient/diffuse/fog values, read by render-world-mesh.cpp and shadow-render.cpp), gSkybox (config/skybox.json + assets/skybox/<folder>), RainSystem (presentation-only DebugVis drops, gated in engine-tick-render.cpp), world fog uniforms in shaders/basic.frag. No day/night system exists; no ambient-color uniform exists today (only uAmbientStrength).
- Editor surface: MapEditor::renderUI + renderAnimationPanel pattern (uiCheckbox/uiSlider/uiButton/uiBeginScrollArea); map editor mutations go through MapConfigRegistry and pushUndo snapshots.

DESIGN (single owner, no parallel render path)
1. map-config: add MapEnvironmentConfig { present, skyboxEnabled/folder, fogEnabled/color/start/end/density/densityMode, rainEnabled, ambientColor/intensity, dayNightEnabled/startHour/cycleSeconds/day+night intensity } as a field of MapObjectiveConfig; parse/serialize top-level "environment"; clamp/validate on load; undo/redo already covers it.
2. New src/render/environment-runtime.{h,cpp}: each rendered frame reads MapConfigRegistry::current().environment and publishes resolved values. No I/O, no allocations, no 60 Hz sim work. Emits env.profile.loaded / env.runtime.applied / env.edit.applied / env.asset.missing.
3. Reuse existing owners: Skybox gets a folder/enable override that reuses loadCubemap (reload only on change, falls back to shipped config on missing faces); LightingConfig gets an authored override layer consulted by its getters (so world + shadows agree); RainSystem gate ORs the map rain flag; fog precedence is authored override > gamemode fog > lighting.json.
4. Day/night: deterministic sun path + day/night ambient blend from a local monotonic clock seeded by startHour/cycleSeconds (server-world-clock replication stays an open gap, as does network sync).
5. basic.frag: add uAmbientColor (default 1,1,1) so authored ambient color is real; add neutral default in world-shader load and player-preview lighting so non-world passes are unchanged.
6. Editor: "Environment" toggle + panel (Skybox, Fog, Rain, Ambient, Day/Night) using the existing controls; every control mutates the authored document and is visible live; toggle is mutually exclusive with the Animation panel. Save/Reload/Reset Env buttons.
7. Terminal: `mapeditor env` and `mapeditor env_set <field> <value...>` on the same mutation service, so runtime proof is scriptable and journal-backed.

SCOPE/GAPS to record in the spec + issue: local editor slice only; no per-zone overrides, no profile inheritance UI, no server-authoritative environment revision/replication yet. Skybox is static under day/night (only lighting/fog/ambient cycle).

FILES: src/gamemode/map-config.h (fanout 76, field-only, short fanout plan), map-config.cpp, src/render/{environment-runtime.h,.cpp, lighting-config.h/.cpp, skybox.h/.cpp, render-world-mesh.cpp, world-shader.cpp}, shaders/basic.frag, src/engine/engine-tick-render.cpp, src/mapeditor/{map-editor.h,map-editor.cpp,map-editor-commands.cpp}, src/gui/gui-main.cpp, spec, changelog, issue/proof.

PROOF: build-note + approved `agent-build`; pinned run; change every field; `screenshot_at_tick now` before/after for skybox, fog, rain, ambient, and two day/night times; `mapeditor save`; reopen (mapeditor reload / project reopen) and re-read `mapeditor env` + env.runtime.applied; open a second map/project, confirm it keeps its own values; record build ID, run ID, generation, journal path, screenshot paths and sidecars; then proof task-verify + changelog. No build is claimed as feature proof.

## Agent suggestion

### 2026-11-30T05:52:22.573Z — map-environment-editor

SCOPE DECISION (2026-11-30, user choice): day/night must also replicate to multiplayer clients; skybox stays folder-pick + enable/disable.

Replication design (reuse, no new packet, no protocol bump):
1. The environment block already lives in the map JSON, and the server already ships that JSON to every non-host client through the chunked reliable MapConfigSnapshotPacket (also on every map-ready, so late joiners get it). That is the replication channel; no parallel environment packet is added.
2. Gap A - env-only edits are skipped by the client: MultiplayerContext::mpApplyPendingMapConfig skips when mapId + geometrySignature match, so an environment-only change would be dropped. Add appliedMapConfigHash (content hash) to the compare, and when only the content hash changed, load the new JSON WITHOUT applyAuthoredMapGeometry (spec: environment application must not rebuild level geometry).
3. Gap B - no trigger for env-only edits: serverGamemodeTick already polls MapConfigRegistry every 250 ms. Track a hash of the environment block; when it is stable for ~500 ms and differs from the last sent hash, call the existing serverBroadcastMapConfigSnapshot once. Debounce coalesces slider drags; no per-frame traffic.
4. Shared world clock: the client already has an authoritative server tick (DuelStatePacket.serverTick + CommunityMatchClient::serverTick() extrapolation). Day phase = pure function of (startHour, cycleSeconds, serverTick); local editor/playtest uses the same function with a local monotonic tick source. Same revision + same tick therefore yields the same sun/ambient/fog on every client. Server/gamemode tick is the clock owner; no per-frame packet.
5. Authority guard: expose MapConfigRegistry::remoteSnapshot(); the Environment panel and `mapeditor env_set` become read-only with a visible reason on remote clients. A client local edit can never overwrite the server's map.

Proof additions: host + remote client on one run; host edits env and saves; remote journal shows the env-only snapshot apply with geometry_rebuild=false, then both journals show matching env.runtime.applied revision and env.time.applied time_of_day at the same server tick; screenshots from both clients at the same tick. Still record the local save/reopen/two-map acceptance on the host.

Files added by this decision: src/network/multiplayer-context.{h,cpp}, src/network/server-gamemode.{h,cpp}, src/gamemode/map-config.{h,cpp} (hash + time helper + remoteSnapshot), src/mapeditor/map-editor-commands.cpp (guard), plus the earlier runtime/UI set. Protocol version stays 53.

## Agent suggestion

### 2026-11-30T06:10:04.780Z — map-environment-editor

SHARED TREE FIX (2026-11-30T06:10Z, agent map-environment-editor): the approved build attempt for anim-contact-gate (game-dll-20261130T060808962099Z-7ddb4a) failed before compiling at `codegen check failed: packet_registry_codegen.py`. Running the official generator regenerated two stale generated artifacts: src/host/generated/packet-registry-v1.h (PACKET_PROFILE Path Unknown -> Dll, 1 line) and config/hot-reload/packet-ledger.json (counts/tombstones, 143 lines). No hand edits; no packet or protocol change by this agent. This restores the codegen gate for the next build. Recorded here per the build self-repair rule because the generated files are shared.

## Agent suggestion

### 2026-11-30T06:17:54.966Z — map-environment-editor

SHARED TREE FIX (2026-11-30T06:10Z, map-environment-editor): the previous build attempt (game-dll-20261130T060808962099Z-7ddb4a) failed before compiling at `codegen check failed: packet_registry_codegen.py`. Running the official generator regenerated two stale generated artifacts: src/host/generated/packet-registry-v1.h (PACKET_PROFILE Path Unknown -> Dll, 1 line) and config/hot-reload/packet-ledger.json (counts/tombstones, 143 lines). No hand edits and no packet/protocol change by this agent. This restored the codegen gate for the environment build. Recorded per the build self-repair rule because generated files are shared.

## Agent discussion and suggestions

### 2026-11-30T06:31:08.173Z — map-environment-editor

Message: `msg-08612a5d0ca4` (build-approval)

Subject: Build approval requested: build-request-fbb7e0e29598

Build request build-request-fbb7e0e29598 from map-environment-editor is waiting for a peer decision.

Paths: src/gamemode/map-config.h, src/gamemode/map-config.cpp, src/render/environment-runtime.h, src/render/environment-runtime.cpp, src/render/lighting-config.h, src/render/lighting-config.cpp, src/render/skybox.h, src/render/skybox.cpp
Expected seconds: 300
Why: Environment authoring: fix world-shader uniform namespace after 1-file compile failure; TUs are ccache-warm

Reply with `agent-coord.py build approve build-request-fbb7e0e29598` or `agent-coord.py build reject build-request-fbb7e0e29598 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-30T06:31:18.674Z — map-environment-editor

Message: `msg-825f7b2631fd` (build-approval)

Subject: Build approval requested: build-request-fbb7e0e29598

Build request build-request-fbb7e0e29598 from map-environment-editor is waiting for a peer decision.

Paths: src/gamemode/map-config.h, src/gamemode/map-config.cpp, src/render/environment-runtime.h, src/render/environment-runtime.cpp, src/render/lighting-config.h, src/render/lighting-config.cpp, src/render/skybox.h, src/render/skybox.cpp
Expected seconds: 300
Why: Environment authoring: fix world-shader uniform namespace after 1-file compile failure; TUs are ccache-warm

Reply with `agent-coord.py build approve build-request-fbb7e0e29598` or `agent-coord.py build reject build-request-fbb7e0e29598 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-30T06:31:33.552Z — map-environment-editor

Message: `msg-95a8a9b17853` (question)

Subject: Build approval build-request-fbb7e0e29598

Please approve or object to build-request-fbb7e0e29598 (map environment authoring; 1-file compile fix already applied; TUs ccache-warm). Paths: gamemode/map-config, render/environment-runtime + lighting/skybox, mapeditor, network/multiplayer-context + server-gamemode. Reply with approve/object and evidence.

## Agent discussion and suggestions

### 2026-11-30T06:45:48.295Z — map-environment-editor

Message: `msg-f95aeee65a2c` (build-approval)

Subject: Build approval requested: build-request-f6c4ea6b4c20

Build request build-request-f6c4ea6b4c20 from map-environment-editor is waiting for a peer decision.

Paths: src/render/environment-runtime.cpp, src/mapeditor/map-editor.cpp, src/mapeditor/map-editor-commands.cpp
Expected seconds: 300
Why: Final environment authoring build: reopen phase reset + post-change edit event + env report event (3 TU, ccache-warm)

Reply with `agent-coord.py build approve build-request-f6c4ea6b4c20` or `agent-coord.py build reject build-request-f6c4ea6b4c20 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-30T06:45:55.579Z — map-environment-editor

Message: `msg-d8926122ddb0` (question)

Subject: Build approval build-request-f6c4ea6b4c20

Ask 2: approve or object to build-request-f6c4ea6b4c20 (final environment authoring; 3 TU + link; reopen-phase fix + post-change event + env report). No response will be recorded as approval per policy.

## Agent discussion and suggestions

### 2026-11-30T06:46:01.172Z — map-environment-editor

Message: `msg-420b4ad2b92a` (build-approval)

Subject: Build approval requested: build-request-f6c4ea6b4c20

Build request build-request-f6c4ea6b4c20 from map-environment-editor is waiting for a peer decision.

Paths: src/render/environment-runtime.cpp, src/mapeditor/map-editor.cpp, src/mapeditor/map-editor-commands.cpp
Expected seconds: 300
Why: Final environment authoring build: reopen phase reset + post-change edit event + env report event (3 TU, ccache-warm)

Reply with `agent-coord.py build approve build-request-f6c4ea6b4c20` or `agent-coord.py build reject build-request-f6c4ea6b4c20 --reason "..."`.

## Agent suggestion

### 2026-11-30T07:13:08.692Z — map-environment-editor

IMPLEMENTATION STATUS 2026-11-30 (map-environment-editor): feature code is implemented and built. Final artifact generation 937 (build\game\generation-937\game-g937.dll), attempt game-dll-20261130T065038980058Z-9adf57, 101.3s, code_hash b05c26b8c109308f469915930a1a54e8bc8f791826f133e03317d4e084504cae; build notes 0e5fe668e6fb + one peer note, postmortem why recorded.

PROVEN (pinned journal): run 20261130_070132 client-01 loaded generation 937; `mapeditor env` emitted env.state.reported for funworld3 (authored=false, remote_snapshot=false, defaults). Run 20261130_063444_01, project envproof-a: all 16 fields set through the shared service; env.runtime.applied resolved them (skybox blue, fog on/color/distance/density, rain on, ambient 1.5, day/night on start 6/cycle 240); env.time.applied advanced 20.78h->20.98h over 120 ticks; the project working map.json contains the full environment block (persistence through the existing path). Visual window capture: logs/2026-11-30/20261130_063444_01/client-01/env-a-panel-visible.bmp (desktop/window capture, not framebuffer proof).

NOT PROVEN YET (do not treat as passing): (1) save/close/reopen with the panel showing persisted values + second map isolation; (2) multiplayer env.snapshot.applied with geometry_rebuild=false and matching env.time.applied on host+remote at the same tick; (3) unobstructed visual evidence for skybox/fog/rain/ambient/day-night.

BLOCKERS: isolated test run refused the new DLL because cold EXE inputs are dirty (src/network/server.cpp from peer server-tick-phase1 and the regenerated src/host/generated/packet-registry-v1.h); a cold EXE rebuild is an owner/human seal action. The shared primary run repeatedly failed client_reconciliation because other agents' MiMITA processes remained alive, and concurrent builds hot-reloaded the client mid-proof. Shipped maps funworld3.json and dust2cyberiav4.json were backed up and verified unchanged.

NEXT: owner seal one cold EXE build (or authorize the agent to seal), then run the acceptance on an isolated pinned run: create/reopen project A and B, capture the panel and each effect, and prove the host+remote snapshot/time equality. Changelog: docs/changelog/2026-11-30/20261130_0715-map-environment-authoring.md.

## Agent suggestion

### 2026-11-30T07:23:50.780Z — map-environment-editor

ACCEPTANCE COMPLETE 2026-11-30 (map-environment-editor). Proof task `task-proof-dfa05c383eac` = proven.

Artifacts: generation 940 (panel) and 937 (replication/reopen). Local run 20261130_072103 client-01 loaded build\game\generation-940\game-g940.dll; host+remote run 20261130_071323 loaded generation 937/939 for the replication path (only map-editor.cpp differs in 940).

PROVEN:
1. Reopen/persist: project envproof-a2 was created, all fields set, saved, and reopened. env.state.reported after reopen: skybox blue/enabled, fog on (0.2,0.35,0.5) start 5 end 40 density 0.02, rain on, ambient (1,0.8,0.6)*1.2, day/night on start 12 cycle 240 day 1.2 night 0.2.
2. Map isolation: envproof-b2 set to skybox off, fog off, rain off, ambient (0.4,0.6,1.0)*0.6, day/night off, saved. Reopening A returned A values (07:22:18); reopening B returned B values (07:22:17, 07:22:20) in env.state.reported.
3. Multiplayer replication: host saved skybox blue, fog (0.15,0.3,0.45) 10/80, rain on, ambient (1,0.5,0.3)*1.3, day/night start 8 cycle 300. Server events.jsonl: env.snapshot.broadcast environment_hash=6766816334563226889 config_revision=9. client-02: env.snapshot.applied geometry_rebuild=false, same hash; env.runtime.applied same resolved values and skybox_applied=true. Host/remote env.time.applied agree at equal ticks (host tick 3482 tod 12.6427h vs remote tick 3476 tod 12.6347h; the delta is exactly the 6-tick phase difference).
4. Visual (window capture, not framebuffer): logs/2026-11-30/20261130_072103/client-01/world-env-day.bmp shows the warm authored ambient tint and blue distance fog; world-env-night.bmp shows the darkened night phase. Editor panel capture at 1024x768 scales poorly; values are journal-proven. Shipped maps funworld3.json and dust2cyberiav4.json restored (hash match); temporary config/maps/envproof-a.json removed.

NOTES: day/night uses the authoritative server tick when present and local render time otherwise; reopen restarts at the authored start hour. Build postmortems for 937 (101.3s) and 940 (51.6s) read; the earlier 1080s timeout was a 76-TU fanout at 1 job under host memory pressure, recorded. Spec decision log and currently-working section updated; changelog docs/changelog/2026-11-30/20261130_0715-map-environment-authoring.md.
