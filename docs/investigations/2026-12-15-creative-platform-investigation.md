# Creative platform and replay-aware video editor — repository investigation and implementation specification

**Investigation date:** 2026-12-15 (UTC)
**Investigated commit:** `53c5b2fbfb4019b790f942aeec583992dc4e3b4e` on branch `codex/creative-studio`
**Assignment source:** `C:\Users\guita\OneDrive\Desktop\porm.txt` (2052 lines), user contexts `ctx-e14f81b46c34` ("can u do this prompt…") and `ctx-d3f5386f8677` ("Proceed with Stages 1–2…").
**Auditor:** `opencode-creative-platform-audit` (Stages 1–2 only; see status below).
**Machine-readable ledger:** [`2026-12-15-creative-platform-capability-matrix.json`](2026-12-15-creative-platform-capability-matrix.json) (schema v1, 102 capabilities, 36 requirements; see §24 for counts).
**Stage 3 independent review findings:** [`2026-12-15-creative-platform-stage3-review-findings.md`](2026-12-15-creative-platform-stage3-review-findings.md) — completed by `opencode-creative-platform-stage3-review`; corrections applied 2026-12-15.
**Proposed architecture DRAFT:** [`../../specs/creator-tools/creative-platform-architecture.md`](../../specs/creator-tools/creative-platform-architecture.md)
**Stage 3 review prompt:** [`2026-12-15-creative-platform-stage3-review-prompt.md`](2026-12-15-creative-platform-stage3-review-prompt.md) — executed by the separate reviewer identity `opencode-creative-platform-stage3-review`; see findings document for verdict/corrections.

> **Status / honesty statement.** Stage 1–2 delivered the investigation and
> implementation specification; **Stage 3 independent review is now complete**
> by the separate reviewer identity `opencode-creative-platform-stage3-review`
> (see findings document) and its corrections have been applied to these docs,
> ledger, DRAFT spec and tracker issues. Neither activation implemented product
> features, modified product source/config, requested/ran a build, launched the
> game, ran product tests/scenarios, or claimed Gate 1, Gate 2, or human
> acceptance. All "VERIFIED" rows rely on pre-existing evidence found in the
> repository (and say what is missing, e.g. a pruned raw journal). Stages 4–6
> remain future work; implementation readiness is reported in the findings doc.

**Evidence hygiene.** Every capability entry separates source evidence, existing
tests/events, runtime evidence, missing behavior and unresolved questions. No
configuration value, GUI button, declaration, or documentation claim is treated
as proof of working behavior. Exact line ranges are from the working tree at the
investigated commit (including pre-existing uncommitted edits, which were read
and preserved).

---

## 0. Required issue contents — map to this document

| Prompt §46 required content | Location |
|---|---|
| 1 Complete product vision | §1 |
| 2 Confirmed requirements | §2 (`R-*` table), §25 traceability |
| 3 Existing specification references | §3 |
| 4 Existing implementation inventory | §4 + ledger entries |
| 5 Missing capability inventory | §5 |
| 6 Repository evidence | §4, §6, Appendix B, ledger `source_locations` |
| 7 Current architecture | §7 |
| 8 Proposed architecture | §8 + architecture DRAFT spec |
| 9 Architectural alternatives | §9 |
| 10 External reuse investigation | §10 + ledger `external_reuse` |
| 11 Licensing constraints | §10 |
| 12 Dependency graph | §11 |
| 13 Leverage-based implementation order | §11 |
| 14 Implementation milestones | §13 |
| 15 Agent ownership boundaries | §12 |
| 16 Native build requirements | §12 |
| 17 Event contracts | §14 |
| 18 Positive assertions | §15 |
| 19 Negative assertions | §16 |
| 20 Regression tests | §17 |
| 21 Mutation tests | §18 |
| 22 Network fault-injection tests | §19 |
| 23 Performance verification | §20 |
| 24 Visible runtime scenarios | §21 |
| 25 Gate 1 requirements | §21 |
| 26 Gate 2 requirements | §21 |
| 27 Unresolved decisions | §22 |
| 28 Risks and mitigations | §22 |

**Master parent issue:** `issue-7fa82d2dcce5` —
`docs/issues/capability/20261215-creative-platform-generalized-lua-authored-local-issue-7fa82d2dcce5.md`
**Dependency-linked child issues:** 15 (see §11/§13 and ledger `workstreams`).
All new issues record source `file`, prompt reference
`prompt:C:\Users\guita\OneDrive\Desktop\porm.txt`, context `ctx-e14f81b46c34`,
and are left unowned for future agents to claim through `agent-coord next --claim`.

---

## 1. Complete product vision

MiMITA should become a **generalized, Lua/Luau-authored, local-first,
live-collaborative creative platform** where the video editor is the first major
creative application. The owner's acceptance goal is to replace CapCut, DaVinci
Resolve, After Effects and other conventional video editors with MiMITA, and to
add what conventional editors cannot provide:

- **Direct editing of recorded 3D worlds** (gameplay replays remain immutable;
  presentation overrides, inserted objects/lights/effects/cameras/keyframes are
  non-destructive project data).
- **Programmable creative operations**: every meaningful editing action is a
  discoverable, validated operation available to GUI, console, Lua/Luau, AI
  agents and authorized remote clients; new effects and workspace apps can be
  defined in Lua over safe native primitives.
- **Live multiplayer collaboration**: one server-authoritative canon per
  project/branch, durable local mirrors, independent local views, forks,
  per-project history and notes, per-operation conflict strategies, ownership
  and approval requests, author-scoped undo/redo, presence/following, and
  content-addressed resumable asset sync with transparent transfer/queue
  dashboard.
- **Complete project ownership**: offline creation works without internet,
  services or registration; projects, assets, history and forks are portable,
  validated, versioned and recoverable; destructive actions are controlled and
  usually recoverable.
- **Shared creative infrastructure** across video, audio/DAW, image/2D,
  3D/world, animation and code editors: one property/keyframe/time/timeline
  system, one operation/history/replication/asset/permission kernel. The video
  editor must not become an isolated implementation.

Reference experience: the owner records ~60–120 s of Dust2 gameplay with NPCs,
navigates Main Menu → Create → Video, accepts defaults (ISO-8601-based name,
1920×1080, 60 fps, one-click OK), imports the recording, scrubs/plays/edits on
a multi-track timeline, imports a song with waveform/fades/BPM/beats/lyric
timing, creates sync edits, cameras, keyframed effects, saves/reopens and
exports an actual playable video, and can reopen a portable editable project.

Non-goals/constraints: do not implement product code in this assignment; do not
promise universal media format support without a decoder/importer inventory; do
not claim build = feature or test = human acceptance; VSync remains forced off;
gameplay collision/damage/physics stays fixed at 60 Hz; never copy GPL/license-
incompatible code into the MIT codebase without approved obligations.

---

## 2. Confirmed requirements and provenance

Requirements `R-*` below are extracted from the prompt (§ numbers) and reconciled
with existing specs. The ledger records each requirement's capability mapping;
no requirement is orphaned (see ledger `traceability`).

| ID | Prompt § | Confirmed requirement (summary) | Existing specification basis / conflict notes |
|---|---|---|---|
| R-VIS-01 | 0–2, 44 | Generalized local-first live-collaborative creative platform; video editor first; replace conventional editors; replay-world editing, programmability, multiplayer, ownership; Gate 2 is human acceptance. | `creative-everything.md`, `creative-suite.md`, `creator-studio.md`; no implementation status/rule proof in creative-everything. |
| R-AUDIT-01 | 3–4, 45 | Exhaustive existing spec/source/dependency/test/runtime audit; classifications; stable ledger fields; no declaration as proof. | Precedent `docs/investigations/2026-12-12-*`. |
| R-OPS-01 | 5 | One operation mechanism for GUI/console/Lua/AI/remote; validate/authorize/apply/record/replicate/observe; interface parity; durable vs queries/view state; minimal schema; idempotency/duplicate/order/transactions/preconditions/errors/undo/redo/persistence/replay/migration. | `creative-everything.md:937-1018`, `live-revision-protocol.md`; implementation paths absent. |
| R-DISC-01 | 6 | Discoverable capability registry/commands/Lua metadata (name/source/namespace/description/args/returns/defaults/permissions/side effects/examples/events/reversible/persistent); remote-safe filtering. | `config/luau/capabilities.json` exists statically; no functions/describe. |
| R-LUA-01 | 7 | Lua-native app layer: windows/text/drawing/input/cursor/hover/focus/drag-drop/scroll/layout/clipping/render targets/textures/shaders/audio/video/file access/dialogs/clipboard/notifications/jobs/serialization/networking/scene/objects/cameras/animation/lights/particles; hot reload/state/lifetime/permissions; no rebuild for Lua GUI fixes. | `mods/luau-scripting.md`, `code-editor.md`; Lua has only 69 gameplay capabilities. |
| R-SHARED-01 | 8 | Shared timelines/tracks/layers/clips/markers/keyframes/curves/inspectors/selection/gizmos/assets/tools/shortcuts/drag-drop/undo/history/serialization/autosave/recovery/collab/render/export; no isolated video editor. | `video-editor.md`, `animations/*`, `entity-editor.md`; fragmented native editors. |
| R-NET-01 | 9 | Same client-server architecture; offline local authority (no internet/registration), private authorized remote, public policy-scoped discovery; reuse existing server/auth/transport; NAT/relay/direct analysis. | `networking.md`, `creative-everything.md:479-566`; game rooms exist, creative session model missing. |
| R-CANON-01 | 10 | Server canon, durable local mirror, local view, fork (IDs/branches/revisions/parents/provenance/snapshots/sync/compare/optional merge); fork never silently changes canon. Stage 3 added explicit longer-term optional branch compare/merge capability `CAP-CANON-BRANCH-COMPARE-MERGE-OPTIONAL` (initial gate remains canon/mirror/view/fork; merge needs owner decision). | `world-projects.md`, `live-collaboration.md`; contradictions below. |
| R-HIST-01 | 11 | Durable per-project history (ops/authors/revisions/time/ticks/notes/comments/decisions/requests/rejections/forks/asset provenance/comms refs); separate server activity; snapshot/index/compaction/archival. | `creative-everything.md:1020-1250`; none implemented. |
| R-ORDER-01 | 12 | Server authoritative order (not client wall clock); property last-accepted history; conflict strategies by operation consequences; optimistic feedback/preconditions/optional temporary locks/concerns/disputes. Stage 3 added `CAP-ORDER-CONCERNS-LOCKS-MISSING` with events/assertions/tests/mutations. | `live-revision-protocol.md`, `creative-everything.md:1164-1250`; local-only model. |
| R-AUTH-01 | 13 | Ownership/authorization; ordinary edits no repeated approval; destructive requests with full fields/responses; delegation/host/admin; avoid abandonment deadlock; recoverable tombstones; restrict irreversible deletion. | `creative-everything.md:1562-1639`; host/room grants local only. |
| R-UNDO-01 | 14 | Ctrl+Z undoes requester's most recent eligible operation (4-op example undoes 1 and 3 only); never destroys others' work; dependency-aware inverse/preconditions/conflicts/approval; observable history-preserving undo/redo; disconnect/reconnect/autosave/reopen/fork semantics. | `creative-everything.md:1039-1074`, `world-projects.md:94-100`; model conflicts unresolved. |
| R-REQ-01 | 15 | Generalized request/approval queue/aggregated notifications; required fields; configurable policies/auto-approval; durable IDs, schema/timestamps/expiry; revalidate stale accepted requests. | `creative-everything.md:568-610`; none implemented. |
| R-ASSET-01 | 16 | Content-addressed SHA-256 assets/manifests/lifecycle; dedupe/every version/chunk/resume/partial/cache/corruption/quota/bandwidth/background/provenance/permissions/GC/peer distribution; hash ≠ safety. Stage 3 added explicit GC/retention, transfer controls and download confirmation assertions/events/tests/mutations. | `world-projects.md:40-60`, `creative-everything.md:1336-1400`; avatar-only generic gap. |
| R-DL-01 | 17 | Configurable auto-download policy (10 MB initial threshold not sole criterion); context factors; confirmation fields; partial sync/placeholders/proxy; full vs partial distinction. | `creative-everything.md:1252-1354`; unimplemented. |
| R-DASH-01 | 18 | GUI + discoverable console dashboard with server/client/project/sync/op/history/request/transfer/bandwidth/latency/queue fields; full transfer fields; local vs server controls (pause/resume/cancel/prioritize/deprioritize/inspect/retry + permission requests); permission checks; large transfers don't block editing; scheduling/channels. | `creative-suite-dashboard.md`, `creative-everything.md:132,1807-1882`; in-game dashboard missing. |
| R-PRES-01 | 19 | Opt-in presence/activity (editor/project/branch/camera/viewport/cursor/selection/timeline/playback/active op/transfers); reversible follow view without canon mutation; privacy. | `live-collaboration.md:28-60`; spec-only. |
| R-DUR-01 | 20 | Durable local mirrors, autosave/journal/crash recovery/interrupted writes/reconnect/missing ops/snapshots/caches/host shutdown-crash/migration/offline/fork/merge; successor/authority/permissions/epoch/durability/missing assets/stale host/partitions/rejoin; timestamp not authority; honest guarantees. | `creative-everything.md:1430-1504,1922-1963`; none implemented. |
| R-PERM-01 | 21 | Granular capabilities; every remote operation authenticated+authorized; AI explicit permissions; script transfer/inspect/edit/authorize/execute-local/server-op/replicate separation; sandbox/quotas/malformed/path traversal/file access/encryption/identity/untrusted loading; no raw OS/FS. Stage 3 added `CAP-NET-TRANSPORT-ENCRYPTION` (MISSING: packet auth/encryption above transport is spec TODO, source search finds none) and A-PERM-05/A-NET-06. | `creative-everything.md:1562-1639,2018-2080`, `luau-scripting.md:505-537`; sandbox gaps found. |
| R-VID-01 | 22–23 | Responsive CapCut-simple editor, CapCut/DaVinci/AE replacement target; extensible importer/decoder inventory; full reference workflow Create→Video→defaults→import→timeline editing/markers/overlays/text/transitions/adjustment/effects/camera/world/audio tracks→music waveform/fades/BPM/beats/lyrics reusable→camera/effects→save/export/reopen portable. | `video-editor.md` (+ uncommitted slice), `creator-studio.md`; specification only. |
| R-REC-01 | 24 | Replay/scenario recording completeness for presentation-quality playback across actors/transforms/velocities/cameras/weapons/projectiles/tracers/damage/particles/decals/lights/materials/animations/skeletal/audio/GUI/creation-destruction/maps/RNG/order/ticks; editable where meaningful; shared test/creative capture. | `replay.md` partial; `replay-scene.h` schema gaps. |
| R-RWE-01 | 25 | Non-destructive project overrides/additional objects/effects/cameras/timing using stable IDs for position/rotation/scale/visibility/material/animation/camera/light/particle/projectile/weapon/tracer/damage/HUD; insert objects/lights/images; reuse map-editor selection/gizmos/inspector/keyframes. | raw notes `video-editor.md:708-758`; no formal owner rule. |
| R-KF-01 | 26 | Generalized keyframes for scalar/vector/color/position/rotation/scale/bool/enum/etc.; constant/linear/Bézier/quaternion/custom Lua; curve editor/insert/delete/move/select/copy/paste/undo/redo/serialize/replicate; per-type capability matrix; smallest model. | `animations.md`, replay editor; duplicated easing, no generic model. |
| R-TIME-01 | 27 | Separate real/server/sim/source/timeline/presentation/audio-sample/output-frame/animation time; 60 Hz→24/60/120/240+ rational drift-free; sample continuous vs discrete; ramps/freeze/reverse/remap/ripple/catch-up/anchoring; reference 100%→0% over 4.0–4.5 s advancing 0.25 s source; source-time curves vs speed integration; preserve source footage vs output frames. | `video-editor.md:202-261`, `mimita-daw.md:572-593`; unimplemented shared model. |
| R-CAM-01 | 28 | Independent cameras (create/select/position/orientation/roll/FOV/keyframes/fly/track/offset/interpolate/auto-track) without modifying recorded camera; reuse game/map cameras; rocket-jump example; singularity-safe orientation; tracking coexists position animation. | `video-editor.md`, `camera.md`; partial separate owners. |
| R-FX-01 | 29 | Lua-controlled generalized effects list (monochrome/invert/saturation/contrast/brightness/gamma/CA/motion blur/DOF/fisheye/FOV/resolution/stretch/crop/scale/transitions/image+text+GIF overlays/masks/adjustment layers/dynamic lighting/custom procedural); adjustment affects below; new effects without dedicated C++ feature; safe shader/Lua execution. | `video-editor.md`, `effects.md`, `post-fx.h`; global PostFX only. |
| R-AUD-01 | 30 | Audio import/decode/waveform/playback/seek/mixing/volume automation/fades/resampling/BPM/beats/lyrics/audio-video sync/effects/export; shared video-editor components; reusable versioned annotations independent of original audio. | `mimita-daw.md` (+ raw notes), `video-editor.md`; playback/decode only. |
| R-EXP-01 | 31 | MP4/MKV/MOV/AVI/justified formats + settings/output location/previous/custom; background render/responsive; notification progress/completion + click open file/folder; three export categories; portable project preserves assets/state/effects/versions and reconstructs editable project. | `video-editor.md:287-332,393-456`, `creative-everything.md:1884-1920`; replay-only partial export. |
| R-EXT-01 | 32 | Investigate Blender/OTIO/FFmpeg/MLT/Kdenlive/OpenShot/Olive/Godot/ImGui/miniaudio/aubio/OpenFX/Git/Syncthing/Yjs/Automerge/local deps; record full evidence/licenses/reuse classes; no GPL copy; prefer compatible proven reuse. | External research completed (see §10); no decision yet. |
| R-PERF-01 | 33 | Responsiveness functional requirement; initial targets (60/144/240 FPS, input<=1 frame, scrub/marker/keyframe<=16.7 ms, Lua reload<=1 s, background render/transfer, non-interrupting autosave, low idle/stable memory); reproducible workloads/hardware/percentiles; listed techniques; measure bottlenecks first. | `performance.md`, `video-editor.md:298-332`; no creative workload measurements yet. |
| R-PLAN-01 | 34–35 | Dependency graph/leverage ordering/vertical slice/critical path/parallel work/ownership/shared contracts/build coordination/milestones; shared headers/registries/packets coordination; Lua-only cycles preferred; capability discovery. | `AGENTS.md`, dev-loop specs, ledger graph. |
| R-EVT-01 | 36 | Every significant operation emits structured lifecycle evidence using existing `events.jsonl`; exact event contracts (name/emitter/required/optional/correlation/order/causal/multiplicity/bounds/must/must-not); existing naming. | `canonical-jsonl.md`, StructuredLogger. |
| R-ASSERT-01 | 37–38 | Positive state assertions (camera keyframe example full list) with observed/expected/comparison/tolerance+justification/time window/failure behavior; independently observable prohibited events (13 examples). | Scenario evaluator has operators; creative contracts missing. |
| R-TEST-01 | 39–42 | Regression coverage fields/areas incl persistence/undo/hot reload/local/multiplayer/assets/permissions/network failure/render/perf; mutation tests with expected reject/actual/evidence/restore (no crash-only); fault modes and expected outcomes; convergence equations/canonical serialization/partial-sync distinction. | Existing runner/perf/contract tools partial; suite/mutation/fault/convergence gaps. |
| R-GATE-01 | 43–44, 47–49 | Gate 1 visible single/multiplayer scenarios correlated with events/assertions; Gate 2 owner creates real videos, scientific metrics, no auto-pass; cold-agent test; adversarial Stage 3 prompt; completion report exact fields/no invented counts/no implementation claim. | Defined in this doc §21/§23/§24; not executed. |
| R-LEDGER-01 | 45–46 | Machine-readable ledger with stable IDs/full fields; requirement↔capability↔implementation↔verification mapping; orphan/unverified detection; implementation issue(s) in tracker with durable 28-content docs; parent+children traceability. | Ledger + issues `issue-7fa82d2dcce5` family; Stage 3 prepared only. |

**Provenance distinction.** Requirements from this prompt are authoritative for
scope; existing specs remain the owners for details they already define validly
(see §3). Where the prompt and an existing spec conflict, §3/§22 records the
conflict for owner resolution instead of silently dropping either requirement.

---

## 3. Existing specification audit

### 3.1 Relevant specifications inspected

- **`docs/specs/creator-tools/creative-everything.md`** (2521 lines, created
  2026-12-14): universal target architecture — primitives, creative dashboard,
  `.mproj`/mixed projects, local/remote servers, requests/events/streams,
  prediction, universal object/Lua API, transactions/generations, permanent
  history/undo, branches/object-realities/history navigation, conflicts,
  replication/content-addressed storage, saving/crash recovery, decentralized
  identity, ownership/permissions, presence/cursors/spectating, work queue,
  export, authority migration, Lua/security/AI agents, editors, VR,
  verification standard and architectural rules. **No status line, rule IDs,
  evidence contract, acceptance runs or implementation map; target-only.**
- **`docs/specs/creator-tools/video-editor.md`** (~853 lines; DRAFT; uncommitted
  +110 lines): first playable replay-to-music slice (`R-VIDEO-SLICE-01`,
  lines 12–120) plus full product contract (layers on one project clock,
  keyframes/easing/effects, project contents/import, replay capture,
  beat-synced timeline, rational time, versioned JSON revisions/SHA-256,
  editing UX, rendering/responsiveness budgets, ClipForge ideas, accessibility,
  acceptance, evidence contract, 11 acceptance scenarios, raw user notes
  lines 590–853 including per-tick replay-world editing at 708–758). Status:
  implementation/export/human interaction acceptance pending; source inspection
  confirms only `video_project` create/add-replays/open, no dashboard-to-export
  runtime proof.
- **`docs/specs/creator-tools/mimita-daw.md`** (~759 lines; DRAFT; uncommitted
  +538 lines of raw user flow notes at 1–537 inserted before the spec): FL
  Studio-like workflow (playlist/channel rack/piano roll/effects rack mutes,
  samples/resampling/automation clips/keyframes/templates/dashboard, "all in
  lua", 240 FPS/60 Hz performance, samples with hashes/provenance), product
  contract (import/edit/beat grid/piano roll/mixer/generators/exports/WAV+MP3
  128 kbps/Luau automation/perf), evidence contract/acceptance/decision log/
  collaboration/content-addressed samples. **No DAW implementation/listening
  proof; raw notes contain unresolved "idk" choices and `.mproj` question.**
- **`docs/specs/creator-tools/creator-studio.md`** (497 lines; DRAFT; uncommitted
  +31): one in-game app/workspaces, project/media handoff, live editing,
  authority/ownership, failures, budgets, acceptance, migration phases,
  decision log. Current-state facts at 129–156 are **stale** (say no code
  editor/project script store/capability registry despite prior slices; new
  first-playable workspace/decision at 46–62, 432–443 references
  `ctx-fa261d0ec43f` and video-first direction).
- **`docs/specs/creator-tools/code-editor.md`** (DRAFT; 516 lines): reusable
  code surface embedded by editors; project-backed hashed script documents in
  WorldProjectStore; many-to-many bindings; editor automation transactions;
  diagnostics/reload; acceptance; open decisions (voting/merging/offline sync).
- **Smaller/raw creator specs:** `creative-suite.md` (end-goal raw notes),
  `creative-suite-dashboard.md` (dashboard mockup/notes), `3d-models.md`,
  `meta.md`, `weapon-authoring.md` (desired behavior; Map Editor does not yet
  create reusable weapon assets).
- **`docs/specs/creators/*`:** `image-editor.md` (DRAFT, uncommitted +13 note),
  `model-and-texture-editor.md` (DRAFT, says no implementation authorized),
  `materials-and-surface-sounds.md`, `monster-authoring.md` (owned by
  `issue-f671d8d149fd`), `npc-dialogue-and-shop.md`.
- **`docs/specs/live-collaboration/live-collaboration.md`** (status "v2.1.0
  implementation foundation") + `live-revision-protocol.md`,
  `live-jsonl-probes.md`: resource/revision/operation/server decision model,
  presence/cursors/conflicts, scale open decision. **Names implementation
  `src/live-code/resource-revision.*`, `live-operation.*`,
  `live-operation-queue.*`, `src/network/server-live-collaboration.*` that are
  absent from the current tree** (see §4 and ledger CAP-LIVE-REVISION-SPEC-STALE).
- **`docs/specs/replay/replay.md`**: active desired behavior; implementation
  partial/runtime acceptance incomplete; recording/project data, editing,
  fidelity/TAS target, export/performance, reported problems to verify,
  acceptance, tick-authored TAS/voice capture notes.
- **`docs/specs/world-projects/world-projects.md`**: desired architecture for
  creator-owned/versioned/forked/portable world projects, content-addressed
  blobs, host-authoritative live session, permissions, self-undo inverse ops,
  conflicts/fork/recovery; **local map project CLI is initial offline
  foundation; in-game integration/multiplayer unimplemented**; public default
  visibility/license defaults MIT/CC-BY.
- **`docs/specs/mods/luau-scripting.md`** (DRAFT; 82 KB): Luau world scripting
  target + v1 contract, slices/runtime evidence, R-LUAU rules (edit/items/
  weapons/grab/prompts/remote projects), NPC policy ownership, decision log.
  **`config/luau/mimita-api.luau`/API reference generated from 69 capabilities.**
- **Other supporting specs:** `hotreload/live-editing-and-hot-reload-architecture.md`
  (R-LIVE-EDIT-01..07; DRAFT), `hotreload/hotness-matrix.md` (records absent
  video composition/DAW/Luau editor proof), `animations/*` (clip/editor/
  presenter/Blender authoring), `effects/effects.md` (gameplay/replay effect
  fidelity, not video compositing), `gui/guiv2.md`, `networking/*` (large
  networking spec incl room/host/admin/session-lifecycle), `music/*`,
  `camera/*` (gameplay camera), `data-saving/*`, `debug-logging/canonical-jsonl.md`,
  `dev-loop/*`, `performance/*`, `distribution/*`, `entity-editor/entity-editor.md`.

### 3.2 Contradictions, outdated requirements, duplicated specs

1. **Project format conflict:** `creative-everything.md:362` says MiMITA
   supports a universal `.mproj`; `creator-studio.md:8-10` says it does **not**
   define one universal project format for every media type. Existing stores
   are separate (`VideoProjectStore` JSON under `replays/video-projects/`,
   `WorldProjectStore` versions/map/scripts, replay `.rple.json`). Also
   `creative-everything.md:12` claims there are no per-editor networking/
   history/saving/replication/versioning implementations while separate stores
   exist. Needs owner decision (C01/C07/C11).
2. **Lua vs Luau + authority:** `creative-everything.md` says "Lua" defines
   editors/networking/objects (`885-935,1965-2271`); `mimita-daw.md` raw notes
   say all in Lua (windows/audio/networking hot reload). Actual runtime is
   Luau 0.748; `code-editor.md`/`luau-scripting.md` prohibit arbitrary OS/FS/
   network access and require reviewed C++ bindings. The uncommitted raw DAW
   notes are user intent, not an approved reviewed-binding exception. Needs
   reconciliation and decision log (C03).
3. **Undo models overlap:** inverse transactions in permanent history
   (`creative-everything.md:1039-1074`), own-op inverse/owner override
   (`world-projects.md:94-100`), pointer rollback preserving revisions
   (`live-revision-protocol.md:16-24`), local ~100 stack not undoing others
   (`creative-suite.md:31-35`), plain project undo in video/DAW/animation. The
   prompt requires author-scoped collaborative undo; unify around inverse
   operations with preconditions while preserving rollback pointer semantics.
4. **Visibility default:** `creative-everything.md:1254-1256` says private by
   default; `world-projects.md:49-52` says public default and forkable. Prompt
   requires projects remain private unless intentionally shared (private mode)
   and public only per published policy. Resolve in C11/C12.
5. **Event/revision identity gap:** `creative-everything.md` mandates
   server ascension/event sequence IDs (`619-661`) and every event carries
   server tick; existing canonical JSONL has `seq/event_id/tick/wall_time` +
   run/instance identity; `live-collaboration` invents `ResourceRevisionV1`/
   `LiveOperationV1`; world projects use session sequence/operation IDs;
   video projects use content hashes/revisions. Must map onto one kernel and
   one journal envelope, not parallel event systems.
6. **Stale/misleading spec status:** `live-collaboration.md` claims v2.1
   implementation foundation but its source files do not exist in this tree;
   `creator-studio.md` current-state facts are outdated; `hotness-matrix.md`
   records absence of video composition/DAW/proof; raw unresolved notes sit
   inside `mimita-daw.md`, `video-editor.md`, `guiv2.md`, `3d-models.md`,
   `meta.md`, `music-midi.md`, `terminal.md`, `mods.md`; `music-midi.md` points
   at obsolete `docs/specs/non-game-specs/DAW/mimita-daw.md`; `README.md` links
   missing `docs/third-party-licenses.md`.
7. **Duplicated/overlapping specs:** `creative-suite.md` and
   `creative-suite-dashboard.md` duplicate creative-everything §3–4 without
   status/rules/acceptance; `creative-everything` dashboard command
   `creativedashboard 1|0` vs `creator-studio` "Create dashboard" vs raw
   `videoeditor/audioeditor 0|1` commands — canonical names only define event
   domains (`video_editor`, `audio_editor`, `creator`, `code_editor`), not the
   command names.
8. **Replay-world editing underspecified:** only raw notes demand per-tick
   actor/projectile/pose divergence; formal video contract covers cameras/
   effects, replay spec says preserve recorded state; no stable recorded-entity
   override owner/rule/events yet.
9. **Scale/topology:** `live-collaboration.md:62-71` leaves 1,000,000
   participants as an open architecture decision; current single-host topology
   is not evidence. No partition/host migration guarantee statement yet.
10. **Missing standard spec elements:** `creative-everything.md` lacks rule IDs
    and evidence contract required by `docs/specs/README.md`; several rules in
    the new proposed architecture spec are DRAFT until owner activation.
11. **Network encryption/authentication gap (Stage 3):** `docs/specs/networking/networking.md`
    explicitly lists `Add packet authentication and encryption` (line 4011),
    `Authenticate and encrypt gameplay packets` (line 4261) and AEAD-encrypted
    gameplay datagrams (line 4268) as future work; source search finds no
    AES/DTLS/TLS/AEAD/HMAC/sign per-packet implementation, and an ICE comment at
    `src/network/multiplayer-packets.cpp:1103` says “encrypted (or direct) P2P
    path” without DTLS/TLS code. `networking.md:3160` (“only forwards
    authenticated encrypted packets”) must be read in its own context/not as
    proof for gameplay/creative datagrams. Added as missing capability
    `CAP-NET-TRANSPORT-ENCRYPTION`.
12. **Stage 3 independent-evidence corrections:** current scenario runner
    already persists `assertion_id` (caller id or flagged generated fallback),
    tolerance, experiment boundary, matched event refs and ordered/causal/
    approximate assertions (`dev-loop.py:7908-7930,8535-8585`); suite execution
    already exists via `devscripts/rl-regression.py` + 4 manifests under
    `devscripts/scenarios/suites/`; network impairment simulation already exists
    via `badconn` latency/loss/reorder/blackout presets plus trace tests. The
    Stage 1 account understated/omitted these; corrected in §4, §14–§19,
    ledger and issues. Remaining real gaps are creative scenarios/suites,
    proof-grade/fixture/mutation coverage, duplication/bandwidth/crash/
    partition/migration orchestration, and creative performance/convergence.

**Preserved valid decisions:** local-first/no mandatory account for local work
(`creator-studio`, `video-editor`, `mimita-daw`); video-first first-playable
direction (uncommitted decision 2026-12-15 `ctx-fa261d0ec43f`); non-destructive
replay editing and source immutability; rational project time and SHA-256 source
verification; fixed 60 Hz gameplay + 240 FPS client target; 1,000,000-scale
target as open/not claimed; Luau reviewed capability bindings; world-project
lineage/fork/license defaults; canonical JSONL/observability and two-gate
issue workflow.

---

## 4. Existing implementation inventory (condensed; full detail in ledger)

Classification definitions (ledger `classification_definitions`): **VERIFIED**
(reproducible runtime evidence), **IMPLEMENTED** (source without sufficient
runtime evidence), **PARTIAL**, **NATIVE_ONLY** (native but not Lua-exposed),
**DUPLICATED**, **MISSING**, **UNKNOWN**. Stage 3 corrected counts at
2026-12-15: **102 capabilities** — Stage 3 counts were MISSING 39, PARTIAL 33,
IMPLEMENTED 26, DUPLICATED 1, NATIVE_ONLY 1, VERIFIED 2, UNKNOWN 0. **Stage 4
Agent 1 progress (see §26):** `CAP-VERIFY-CONVERGENCE-CHECK` (former
CAP-VERIFY-CONVERGENCE-MISSING) promoted to IMPLEMENTED, `CAP-EXT-BASELINE`
promoted to IMPLEMENTED; current ledger status counts are **MISSING 38, PARTIAL
32, IMPLEMENTED 28, DUPLICATED 1, NATIVE_ONLY 1, VERIFIED 2, UNKNOWN 0**.
(Stage 3 added six previously omitted capabilities and reclassified the
existing suite runner and network fault simulator from MISSING to PARTIAL; see
findings S3-007/S3-003.)

| Area | What exists (source evidence) | Status / gaps |
|---|---|---|
| **Issue/process tooling** | `devscripts/agent-issue.py`, `agent_coord.py` issue/docs/forum/proof, changelog/spec lint, scenario/perf tools, dev-loop multi-instance; capability-audit precedent `docs/investigations/2026-12-12-*`. | Working; Stage 2 issues created. |
| **Native GUI/editor shell** | JSON GUI layouts/widgets/floating windows/focus/drag/resize/snap (`src/gui/gui-layout.*`, `gui-window.cpp:462,505`); GUI layout editor with selection/handles/snap/property/color/autosave (`gui-editor*.cpp`); notifications/tips (`src/notifications/*`); Create menu/3D starter flow (`gui-main.cpp:1470,1491,1528,1669`). | Video/Audio/2D creator buttons explicitly "not implemented"; no file dialogs (negative search); bitmap font ASCII only (`font-loader.cpp`, `ui-text-input.cpp:176`); one cursor; avatar-only DnD; system/internal clipboard split; native-only (no Lua). |
| **Map editor / animation editor / code editor / avatar** | Map editor outliner/inspector/selection/gizmos/undo(60)+redo/playtest/authored content (`src/mapeditor/map-editor.cpp:1058,1140,1302,1693,3722,6775,8979`); animation/attack editor keyframes/gizmo/6 interp/undo64 (`map-editor.cpp:4694-6008`, `animation-overrides.h`, `attack-definition.*`); LuauCodeEditor (`src/luau/luau-code-editor.cpp:98-581`); avatar editor (`src/avatar/avatar-editor*.cpp`). | Implemented but native-only and per-feature undo/autosave; code editor single-buffer, no API docs/tabs/tree; no general image/model/texture editor; animation no curve graph. |
| **Rendering/PostFX/shaders** | PostFX FBO global pass with large effect set (`src/render/post-fx.h:8-140`, `.cpp:170-479`); GLSL330 basic/post/shadow/skybox hot reload (`shader-program.cpp:115,134`); render-target ABI (`render-command.h:118,130`); lighting/shadows/skybox/light pool (`src/render`, `src/shadow`); effect pool/particles/decals/rain (`src/effects`); capture paths duplicated; gameplay/replay/map cameras (`src/camera`, `replay-editor.h`, `map-editor.cpp:390`). | No per-layer compositor/adjustment layers/Lua or user shader compile; no general render-to-texture/Lua handles; no skeletal/skinning/GLB animation import; no generic scene/component query; capture duplicated; cameras partial (no independent tracking). |
| **Audio/DAW** | miniaudio 0.11.23 spatial/music engine (`src/audio/audio.cpp`, `music-manager.cpp`, `miniaudio-impl.cpp`); PCM decode/resample + FFmpeg predecode cache for non mp3/wav/flac; replay export mixes events+music; Lua `sound.play/broadcast`. | No waveform UI, BPM/beat/tempo detection, mic/voice, DAW arrangement/piano roll/mixer/automation/effects/export; no reusable lyrics/beat annotations. |
| **Animation/keyframes/time** | Animation clips/sampling/overrides at 60 ticks/s (`src/entities/player-animation-config.cpp`, `animation-clip-sampling.cpp`, `animation-overrides.cpp`); replay editor camera/time keyframes (`src/replay/replay-editor.h:98-190`, `.cpp:22,287`); controller/audio curves specific. | Duplicated easing; replay Bezier=smoothstep/exponential≈t^4, speed keys hold; no generic property/keyframe/curve editor/capability matrix/rational timebases/speed remapping; existing clip scenarios definitions only. |
| **Replay/recording/export** | ReplayRecorder/RingBuffer/replay-scene structs (`replay.h:47-78,229-235`, `replay-scene.h`), capture loop (`engine-tick-replay.cpp:424-599`), replay IO/player/editor/commands; scenario recorder/server/player; offscreen replay export target + FFmpeg/MF/subprocess/outro (`replay-export*.cpp`, `video/outro*.cpp`). | Missing full capture categories/stability/incremental I/O; no replay-world override layer; no composed video project export/validation event/portable package; historical export exit-code-3 failure unresolved; scenario recorder debug-only. |
| **Video project store / creators** | `VideoProjectStore` schema/revisions/SHA-256 sources/queued host jobs/create/add-replays/open/events (`src/replay/video-project-store.*`, `replay-editor-commands.cpp:60-135`); `ReplayFactory`/`ReplayBrowser` highlight clips `.mclip.json` metadata/event timeline/swipe browser/background worker (`src/replay/replay-factory.h:30-137`, `replay-factory-*.cpp`); `My Creations` and world-project browser/commands (`src/gui/gui-main.cpp:185,1441`, `config/gui/my-creations-menu.json`, `src/mapeditor/map-editor-projects.cpp:304-926`); video display settings fullscreen modes/forced-off VSync/fps cap/frame pacer (`src/video/video-mode.h`, `video-settings.*`, `frame-pacer.cpp`, `video-commands.cpp:19-142`, `renderer.cpp:111,425`). | Only 3 video-project ops; camera_keyframes empty; no consumer/UI/render/export. **VERIFIED historical slice** gen1043 run 20261204_230651 (durable report; raw journal pruned; not re-executed) — editor/export/UI unproven. Replay factory/browser, My Creations and display settings exist but are native-only, world/replay-oriented, no creative `.mproj`/video editor reuse or scenario proof yet. |
| **Lua/Luau host** | Luau 0.748 (verified `external/luau` submodule commit `3d91c9d5c280c95bfc4be63aac46012cf861d394`, message `Sync to upstream/release/748`); persistent per-script sandbox host, 69 capabilities/20 namespaces, server/client contexts, callbacks/wait, polling reload/external file reconciliation, limits 16 MiB/250k safepoints/4 ms phase, script caps 64/256 KiB/4 MiB (`src/luau/luau-script-host.cpp:80-84,226-362,576-646,3594-3812,4084-4664,5319-5384,5509-5605`); `config/luau/capabilities.json` + generated docs/stub; `LuauRuntime::execute` scratchpad/eval. | No editor context/app bindings (GUI/render/file/dialog/job/network/audio/video etc.); static registry not runtime-loaded/validated; empty capability list allows all; editor context leaks to server; scratchpad/eval opens os/debug without strip; whole-batch reload rejection/state not migrated; declared proof events absent; shared globals thread-safety; script cannot restart after return. Existing Lua gameplay scenarios/evidence (~docs/evidence/20261213-survive-luau-loop.md live reload 12 ms). |
| **Networking/session/identity** | 60 Hz authoritative server/fixed step/packets/chunked snapshots/reliable events/prediction-reconcile/interpolation/health reconnect (`src/network/server.cpp:1384-1484`, `packets.h`, `schema/packet-snapshot.h`, `snapshot-chunks.h`, `multiplayer-reconcile.cpp`); room codes/coordinator HTTP/browser/ICE STUN-TURN/libjuice (`coordinator-client.cpp`, `server-ice.cpp`, `ice-agent.cpp`, `server-browser.h`, online menu); AuthSystem/login/tokens/accountId/VIP verify (`src/auth/*`, server-packets); session host/admin grants (`server-packets.cpp:373-387`, `server-packet-chat.cpp:113-191,829-982`); badconn latency/loss/reorder/blackout impairment presets (`src/network/badconn/*`, `badconn` commands). | Gameplay-only networking; **no authenticated packet encryption above transport found** — networking spec lists packet authentication/encryption/AEAD datagrams as future work (`docs/specs/networking/networking.md:4011,4261-4268`) and source search finds no per-packet crypto (ICE comment mentions encrypted/direct path without DTLS/TLS implementation); isolated auth/roles not wired to project/asset permissions; guests accountId=0; no creative protocol channel, revision/presence/cursor/conflict packets; `live-collaboration` implementation paths absent; external coordinator/TURN dependency; no Steam relay; no scale/topology/host migration. |
| **Assets/persistence/drafts** | SHA-256 helpers (`worldproject/world-project-sha256.*`, `network/avatar-transfer.cpp:24-62`); WorldProjectStore manifests/versions/blobs/fork/drafts/package/migrate (`src/worldproject/*`); avatar chunk transfer/cache/verify (`avatar-network-client.cpp`, `server-avatar-network.cpp`); atomic map save/backups/autosave/undo; replay/avatar autosaves; crash handler/minidump/process.crash (`src/debug/crash-handler.cpp:350-621`); PersistenceQueue/RPG profiles. | No generic content-address registry/transfer resume/partial/peer/quota/dashboard/policy; no creative durable mirror/op journal; fragmented undo/autosave; no host migration/authority epoch/fault harness; docs/third-party-licenses missing. |
| **Console/registry** | `Terminal` registry ~800+ commands with name/description/usage/category/date/aliases, history/autocomplete/search/aliases (`src/devtools/terminal.h:47-75`, terminal.cpp); `help/commands/command_stats/cmd` (`terminal-help-commands.cpp`). | No structured metadata/permissions/events/examples, no `functions list/describe`, no Lua/remote discovery. |
| **Verification/events** | StructuredLogger canonical JSONL envelope/rotation/quota (`structured-log.cpp:1687-1727`, `canonical-jsonl.md`); scenario runner supports `event_sequence`/`event_fields_equal`/`event_causal_link`/`event_field_approx_equals`/where/scoped experiment and already persists caller `assertion_id` or flagged generated fallback, `tolerance`, `experiment_boundary`, `matched_event_refs` in `scenario.assert`, terminal verdict/`assertions_evaluated` in `scenario.finished` (`dev-loop.py:7077-7091,7631-7930,7908-7930,8535-8585`); **120 scenario JSONs + 4 suite manifests** under `devscripts/scenarios/suites/`; **existing suite runner** `devscripts/rl-regression.py` loads arbitrary `--suite` manifests, runs through root dev-loop per scenario, records verdict/status and compares baselines (`--record/--compare`, `PASS/FAIL/INCONCLUSIVE/UNSTABLE/REGRESSION`; non-RL network/animation suites already exist; unit test `test_rl_regression_suite.py`); **existing per-client network impairment simulator badconn** (latency/loss/burst/reorder/blackout presets from config/networkingconfig.json, `src/network/badconn/*`, `badconn` console commands) plus `network_trace.py`/tests; perf-goal-gate 26 mutations; check-json-contracts runtimeTests; physics-oracle faults; measure-events/report tooling; 42 `devscripts/quality/test_*.py` scripts. | **Corrections from Stage 3:** no new suite runner or fault simulator should be built; reuse/extend existing suite runner + badconn. Remaining gaps: no creative workflow scenarios/suite/baselines; proof-grade/fixture coverage for every assertion operator and mutation-of-assertion tests; no duplicate/bandwidth-cap/crash/partition/host-migration orchestration wired into scenarios (tool smoke flags warn not wired); no convergence verifier/creative performance workload; replay export canonical event family absent/category off; older capability report predates current evaluator (do not cite it as current limitation). |

---

## 5. Missing capability inventory (highest priority gaps; all in ledger)

1. **Creative kernel:** unified operation/transaction/order/revision/project/
   history/persistence/migration/undo model (CAP-KERNEL-*, CAP-UNDO-AUTHOR,
   CAP-HISTORY-NOTES, CAP-CONFLICT-LOCAL-PARTIAL).
2. **Capability registry/discovery:** authoritative runtime-validated metadata,
   `functions list/describe`, safe remote discovery, missing proof events
   (CAP-REG-*).
3. **Lua application layer:** editor runtime/context, GUI/window/input/render/
   shader/audio/video/file dialogs/project FS/clipboard/jobs/network/scene
   bindings, sandbox default-deny/per-script reload/state migration
   (CAP-LUA-*, CAP-GUI-FILE-DIALOG-MISSING, CAP-JOB-BRIDGE gap).
4. **Generalized creative model:** property types/keyframes/curves/editor/
   rational time/speed mapping/timeline/tool/shortcut shared infrastructure
   (CAP-KEYFRAME-GENERIC-MISSING, CAP-TIME-RATIONAL-MISSING, CAP-ANIM-*).
5. **Replay completeness + replay-world editing:** stable recorded entity IDs,
   full presentation capture, overrides/inserted world objects, independent
   camera tracking, incremental recording, canonical replay lifecycle events
   (CAP-REPLAY-COMPLETENESS-MISSING, CAP-REPLAY-WORLD-OVERRIDE-MISSING,
   CAP-REPLAY-EVENTS-MISSING, CAP-RENDER-SKELETAL-MISSING, CAP-CAMERA gap).
6. **Video editor product:** complete Create→Video→edit→music sync→save/
   reopen→export flow/compositor/timeline UI/import decoders/export settings/
   portable projects (CAP-VIDEO-EDITOR-UI-MISSING, CAP-IMPORT-DECODE-MISSING,
   CAP-EXPORT-COMPOSITION-MISSING, CAP-FX-COMPOSITOR-MISSING).
7. **Audio/DAW/shared annotations:** waveform/BPM/beat/lyrics/automation/DAW/
   validated exports (CAP-AUDIO-ANALYSIS-MISSING, CAP-MUSIC-ANNOTATION-MISSING,
   CAP-AUDIO-DAW-MISSING).
8. **Local-first server modes/assets/collab/governance/durability:** offline/
   private/public creative authority, content-addressed resumable/peer asset
   registry/auto-download, dashboard/presence/following, canon/mirror/view/fork/
   ordering/conflicts/history, unified requests/approvals, author undo, granular
   permissions/security, durable mirror/host-migration/fault tests
   (CAP-COLLAB-PROTOCOL-MISSING, CAP-ASSET-TRANSFER-PARTIAL, CAP-DOWNLOAD-POLICY-
   MISSING, CAP-REQUEST-QUEUE-MISSING, CAP-PERMISSIONS-*, CAP-DURABILITY-*).
9. **Verification infrastructure:** generic suite/mutation/fault/convergence/
   creative performance/visible Gate scenarios (CAP-VERIFY-*-MISSING/PARTIAL).
10. **External/licensing record:** missing third-party notices file and pending
    library/process decisions (CAP-EXT-BASELINE/CANDIDATES, C15).
11. **Security/network:** no authenticated packet encryption/identity verification
    above transport (CAP-NET-TRANSPORT-ENCRYPTION, R-PERM-01/R-NET-01).
12. **Ordering/governance:** no concerns/disputes on operations/objects or
    optional temporary advisory locks (CAP-ORDER-CONCERNS-LOCKS-MISSING).
13. **Longer-term canon:** no branch compare/merge/reconciliation mechanism
    (CAP-CANON-BRANCH-COMPARE-MERGE-OPTIONAL, explicitly staged after fork/sync).
14. **Download/asset/dashboard depth:** no download confirmation decision policy
    with required display fields/context criteria, no transfer control/GC events,
    no asset GC retention proof (A-ASSET-06/07, A-NET-05/06, T-ASSET-03/04,
    T-NET-03).
15. **Verification contracts:** effect roster matrix (A-FX-05/T-REND-03/M-REND-03),
    custom Lua interpolation sandbox/eval (A-KF-07/T-KF-03/M-KF-03), request
    schema version/aging fields, and explicit reuse of existing suite runner/
    badconn simulator were added by Stage 3.

---

## 6. Repository evidence, scope and limitations

- **Roots searched:** `src/`, `config/`, `shaders/`, `devscripts/` (scenarios,
  quality, dev_loop), `docs/` (specs, issues, handoffs, investigations,
  evidence, changelog), `include/`, `external/`, `tools/`, `replays/`
  (existing files), `logs/` (current journals/manifests), `tests/`,
  `userdata/`, `website/`, `coordinator-server/` where relevant.
- **Methods:** recursive `rg`/grep (not non-recursive `Select-String -Directory`
  as absence proof), direct file reads around citations, directory/file listings,
  search of existing scenario definitions and event strings in journals,
  read-only coordination inspection, and web research for upstream repos.
- **Commit/baseline:** HEAD `53c5b2fbf…` (`codex/creative-studio`). The tree
  was already dirty with 69 modified/untracked entries (e.g. creative-tools
  spec additions, `docs/specs/creators/image-editor.md`, RL/vehicle/audio/sim
  source/config, issue docs, build-friction files, untracked changelogs/
  handoffs/evidence). This audit preserved all of it and added only new
  investigation/spec/tracker/changelog artifacts plus automatic context appends
  described in the final changelog. No build or runtime execution was performed.
- **Read-only subagent investigations** covered specs, native C++, Lua/console,
  network/assets/replay/events, and external reuse/licenses. Their findings are
  consolidated here and in the ledger; every cited path is repository-relative.
- **Limitations / inaccessible evidence:** no new runtime/browser/video/UI
  execution; no product build; raw historical journals referenced in old
  reports may be pruned (e.g. video-project run 20261204_230651 docs/changelog
  exists, raw journal not found in current `logs/2026-12-04`); some external
  upstream details are explicitly unknown (see §10); line ranges shift if other
  agents edit concurrently; uncommitted dirty specs may change after this audit;
  network/editor runtime behavior is never proven by static inspection.
- **Search and reference coverage note:** for missing claims, positive controls
  were checked (e.g. existing `registerCommand` hits confirm terminal registry
  exists while `functions` command absent; existing avatar transfer confirms
  SHA-256/chunk precedent while generic asset transfer absent; existing
  `event_sequence` confirms runner extension since the older capability report).
  `check-control-coverage.py`/`check-reference-coverage.py` were not run because
  no new binding/control/config domain was introduced by this audit.

---

## 7. Current architecture (as-is)

MiMITA is a Windows MinGW-w64 C++17 game (GLFW 3.4 + OpenGL, D3D11/DXGI + Media
Foundation in build config) with a replaceable whole-game DLL generation loaded
in a resident EXE (hot reload/build authority via root dev-loop). Gameplay
simulation is fixed 60 Hz; client targets high frame rate; VSync is forced off.
Subsystems are C++ singletons/services under `src/<domain>`: GUI layout and
map/animation/avatar/code editors, renderer/PostFX/shaders/lighting/effects,
miniaudio audio, replay recorder/player/editor/exporter, world-project store,
Luau host/runtime, authoritative network server/client/snapshot/prediction,
auth/accounts, persistence queues, notifications, terminal console, StructuredLogger
events.jsonl, scenario runner/quality/perf tooling.

**Architecture strengths to reuse:** existing mature native owners; immutable
content-hash/revision patterns in WorldProjectStore/VideoProjectStore; canonical
journal and dev-loop isolated runs; scenario evaluator with ordered/causal/
tolerance/where/scoped experiment support; existing Luau host/sandbox/limits;
existing GUI/widget/layout editor/host window/job bridges; PostFX/offscreen
replay export; network transport/auth/room infrastructure; notification/tips;
map-editor selection/gizmos/inspector; animation sampling; hot-reload/dev-loop
build coordination.

**Architecture gaps:** creative mutations are per-owner commands/stores; no
generic operation/revision/history/collab/asset/permission kernel; Lua cannot
build editor apps; metadata/events/tests are fragmented or missing; video/audio/
image/code workspaces are spec-only; collaboration spec references absent source;
security defaults are inconsistent; logging categories hide some proof events;
long recording/export/recovery/host migration paths are unproven.

---

## 8. Proposed architecture (details in DRAFT spec)

The DRAFT spec
`docs/specs/creator-tools/creative-platform-architecture.md` records the full
target and draft rules `R-CREATIVE-*`. Summary:

1. **One creative kernel** (`CreativeProject`/`Branch`/`Revision`/`Object`/
   `Property`/`AssetRef`/`CreativeOperation`/`OperationService`) wrapping
   existing owners via registered handlers. Envelope fields (adapt/server
   authority ordering): schema_version, operation_id (stable/idempotency key),
   project_id, branch_id, author_user_id/principal, client_id, session_id,
   target_object_id, target_property/op_type, arguments, base_revision,
   causal_dependencies, requested_at_utc/client_tick, server_seq, acceptance
   tick_utc, validation/authorization/application results, before/after hashes.
   Durable mutations only; queries/view state excluded. Idempotency/duplicate
   rejection, preconditions/conflict policy, transactions/atomic rollback,
   canonical serialization/hash, append-only journal+snapshots, schema
   migration, undo/redo inverse ops, replay/replication hooks, stable reasons.
2. **One capability registry**: extend existing `config/luau/capabilities.json`
   + `ConsoleCommand` metadata; runtime/test validation against bindings;
   `functions list/describe`; metadata and remote-safe classification; one
   generated API reference/stub; permission/context checks; default-deny
   semantics for capabilities (explicit reviewed unrestricted flag if legacy
   requires it), emit declared events or remove them.
3. **Lua-native application layer**: real editor context and reviewed bindings
   routed through existing native owners (GuiLayoutManager/ui-system, host
   window/clipboard, NotificationSystem, HostWorker/job bridge, audio/music,
   replay/video-project/export, PostFX/render targets/shaders, scene queries,
   project-scoped files/dialogs, creative operation/query APIs, safe network).
   Per-script off-tick validation, last-good rollback, state preservation/
   migration, generation-leased jobs, sandbox/quotas, no C++ rebuild for GUI/
   app edits where primitives exist.
4. **Shared creative model**: typed properties, generalized keyframe/
   interpolation/curve model, rational time domains/conversions/remapping with
   the prompt reference case, timeline/track/clip/marker/selection/tool/
   shortcut/inspector/gizmo/asset-browser shared infrastructure. Reuse existing
   animation/replay/map-editor owners through adapters/one owner per quantity.
5. **Replay and replay-world editing**: complete compact stable-ID capture
   manifest/tick/event schema + incremental I/O + compatibility/hash checks;
   shared test/creative capture where practical; immutable source replay;
   non-destructive override/insert objects evaluated through common keyframe/
   camera compositor; independent cameras with tracking and singularity-safe
   interpolation; reuse map-editor gizmos/selection/inspector.
6. **Compositor/effects/export/import**: per-layer effect stack/adjustment
   layers/transition/mask/overlay over existing PostFX/shader/FBO/offscreen
   export primitives; validated Lua/shader effect registration with budgets;
   explicit decoder/importer inventory (FFmpeg subprocess LGPL/GPL decisions,
   Media Foundation, miniaudio, stb/tinygltf); one preview/export path;
   background host jobs with generation leases; full-decode validation events;
   MP4/MKV/MOV/AVI settings, notifications click-to-open, portable project
   packages (embedding editable data only where container proven, else sidecar).
7. **Audio**: shared import/decode/waveform/playback/seek/mixer/automation/
   speed/pitch/resample/BPM/beat/lyric/audio-video sync/effects/export; reusable
   versioned annotation assets; DAW per mimita-daw.md reconciled with raw user
   flow; off-thread analysis/render; no GPL-incompatible library linking.
8. **Local-first server/assets/collaboration/governance/durability**: offline
   local authority, private/public modes using existing transport/auth with
   explicit NAT/relay policy; content-addressed asset registry/transfer state
   machine (fields/events/chunking/resume/partial/cache/dedupe/corruption/quota/
   bandwidth/peer/GC/auto-download confirmation/placeholders/proxy/partial-vs-
   full); dashboard/console/presence/following/privacy/work queue; canon/mirror/
   view/fork, authoritative ordering/conflict strategies, project history/notes/
   compaction, unified requests/approvals/notifications/revalidation/tombstones,
   author-scoped undo, granular permissions/security/sandbox; durable mirror/
   crash recovery/reconnect/host migration with authority epoch/fencing,
   stale-host rejection and explicit partition guarantees (no two canon
   authorities). Reuse existing snapshots/ICE/auth/SHA-256/notifications/jobs.
9. **Verification as product requirement**: one canonical journal envelope,
   event contracts incl prohibited events, positive assertions with tolerance/
   windows/failure behavior, regression suite, mutation harness, fault-injection
   shim, convergence verifier, performance harness with named workloads/
   percentiles, visible Gate 1 scenario pack correlated with events/assertions,
   separate Gate 2 owner protocol. Reuse/extend existing `dev-loop.py` scenario
   runner, `perf-goal-gate.py`, `check-json-contracts.py`, `measure-events.py`,
   network trace tests, dev-loop isolated multi-instance runs.

**Stage 3 architectural additions/corrections:** (a) require an owner security
decision + implementation or explicit documentation of scope for authenticated
packet encryption/identity verification (`CAP-NET-TRANSPORT-ENCRYPTION`;
networking spec TODO lines 4011/4261-4268; no per-packet crypto found);
(b) add concerns/disputes linked to operations/objects and optional TTL-bounded
advisory temporary locks with events/assertions (`CAP-ORDER-CONCERNS-LOCKS-MISSING`);
(c) track branch compare/merge/reconciliation as explicit longer-term optional
capability (`CAP-CANON-BRANCH-COMPARE-MERGE-OPTIONAL`) while initial gate stays
canon/mirror/view/fork; (d) add download confirmation decision fields/context
policy, transfer controls (pause/resume/cancel/prioritize/deprioritize/inspect/
retry with local-vs-server authority) and GC/retention events/assertions;
(e) require effect roster coverage matrix including motion blur/DOF/fisheye
and depth/velocity/multi-frame inputs in C09; (f) reuse existing scenario
runner, `rl-regression.py` suite runner and `badconn` fault presets rather than
building parallel verification/fault systems; (g) no new parallel store/event/
network channels beyond the single kernel and canonical journal.

**Design philosophy enforcement:** minimize independent rules/mechanisms; every
general capability listed has concrete beneficiary editors/requirements in §2
and ledger; no abstraction solely for elegance; operations are the single
mutation path; one owner per visible quantity/event/domain (canonical names
spec is authoritative for naming).

---

## 9. Architectural alternatives and decisions

| Alternative | Why rejected / chosen |
|---|---|
| Per-editor stacks (video/audio/code each own network, undo, history, assets) | Rejected: duplicates owners, violates prompt and `creative-everything`; impossible to satisfy cross-editor verification/convergence/unified operations. Chosen: one kernel wrapping existing owners. |
| Full generalized engine rewrite before any vertical slice | Rejected: delays owner-visible video workflow, high risk unproven abstractions/regressions. Chosen: incremental kernel + first playable video vertical slice while preserving long-term target. |
| CRDT as sole canonical authority (Yjs/Automerge) | Rejected for initial canon: offers MIT libraries but needs JS/Rust bridge and conflicts with server-authoritative ordering, approval policy and deterministic tick/audit. Chosen: server-ordered op log + conflict strategies + explicit fork/merge; CRDT optional later for merge/scale with license review. |
| Embed/external editor (Blender/MLT/Kdenlive/Olive/libopenshot) as product core | Rejected: GPL source/license incompatible with MIT/closed linking; heavy toolchain/Qt; prompt requires in-engine Lua-authored platform and integration. Chosen: native in-game editor over existing engine primitives; external tools only as import/export/interchange or optional approved LGPL renderer/subprocess. |
| New Lua-only store/GUI toolkit replacing existing infrastructure | Rejected: existing GUI layout/widgets/window/clipboard/jobs/notifications/terminal/Luau host are reusable; parallel owners violate one-owner rule. Chosen: extend owners with reviewed bindings/APIs. |
| Immediate distributed consensus/automatic host migration | Deferred, not rejected: first local-first durable mirror/journal/fenced authority/manual migration; automated migration/partition policy after C10/C11 with fault tests and honest guarantees. |
| Direct FFmpeg GPL build linked into binary | Rejected: GPL obligations incompatible; keep bundled `tools/ffmpeg.exe` as external subprocess (existing) with compliant distribution decision, or approved LGPL-only shared libraries; do not link local GPL build. |
| Copy aubio/Blender/Git source | Rejected: GPL/GPL-3/GPL-2-only incompatible; independent algorithms or permissive libraries (Godot MIT concepts, OTIO Apache-2.0, miniaudio/OpenFX) only after C15. |
| Single universal `.mproj` file vs per-kind project directories | Open decision: prompt/creative-everything prefer one ownership/project concept; existing stores are per-kind. Chosen default in DRAFT: one kernel project ID/envelope with registered per-kind schema handlers (documented in C01); resolve final file extension/packaging in Stage 3/decision log without discarding existing stores. |

**Stage 3 alternatives checked:** (1) building a new multi-scenario suite runner
was rejected because `devscripts/rl-regression.py` + `scenarios/suites/` already
run arbitrary suite manifests through root dev-loop with verdicts/baselines —
extend/generalize and add creative suites instead; (2) building a new network
fault simulator was rejected because `badconn` already provides per-client
latency/loss/reorder/blackout presets and commands — reuse it and add only
missing duplication/bandwidth/crash/partition orchestration; (3) assuming
transport encryption exists was rejected — spec TODO/source search show no
per-packet authenticated encryption, so it is recorded as a missing security
capability/decision rather than silently assumed; (4) adding branch merge to the
initial gate was rejected because prompt §10 asks initial vs longer-term
separation and fork/sync deliver user value first — merge remains explicit
optional longer-term tracked capability.

**Durable decision log** for the proposed architecture is in the DRAFT spec
(`docs/specs/creator-tools/creative-platform-architecture.md#decision-log`) with
user context references; existing valid decisions in existing specs remain.

---

## 10. External reuse investigation and licensing constraints

**Local baseline.** MiMITA is MIT (`LICENSE`); `README.md:13-21` links
`docs/third-party-licenses.md`, which **does not exist** (compliance gap).
Toolchain: Windows MinGW-w64 `g++`, C++17, GLFW 3.4 + OpenGL, D3D11/DXGI + Media
Foundation, WinHTTP/Winsock/BCrypt. Vendored `external/`: flecs MIT, Luau MIT,
manifold Apache-2.0, libjuice MPL-2.0, recastnavigation zlib, miniz MIT, rvo2
Apache-2.0, blink BSD-3-style, cr MIT. Headers in `include/`: miniaudio
**0.11.23** (Unlicense OR MIT-0; single TU `src/audio/miniaudio-impl.cpp`), stb
public domain/MIT, nlohmann/json 3.12.0 MIT, tinygltf MIT, nanosvg, glad, GLFW/
glm/etc. **Dear ImGui is not integrated** (only a copy under
`external/recastnavigation/RecastDemo/Contrib/imgui`); no Bullet source found in
the project build. Luau `0.748` is verified by submodule commit
`3d91c9d5c280c95bfc4be63aac46012cf861d394` (`Sync to upstream/release/748`). `tools/ffmpeg.exe` is **n9.0 GPL build**
(`--enable-gpl --enable-libx264 --enable-static`, GCC 16.2.0/MSYS2, no
`--enable-version3`/`--enable-nonfree`) used only via `CreateProcessW` in
`src/video/outro-ffmpeg.cpp` / `src/replay/replay-export-ffmpeg.cpp`; Media
Foundation fallback in `replay-export-mf.cpp`.

Pinned upstream matrix (full details in ledger `external_reuse`; fetched
2026-12-15; unknown items explicitly listed there):

| Candidate (pinned) | License | Reuse class | Key notes |
|---|---|---|---|
| Blender `v5.3.1 @ 6dba84d9…` | GPL-2.0-or-later (COPYING GPLv2; header wording unknown) | architectural reference only | VSE retiming, fcurve/BezTriple, depsgraph, undo, asset library; not linkable/copyable into MIT/closed. |
| OpenTimelineIO `v0.18.1 @ 44236713…` | Apache-2.0 (CMake says "Modified Apache 2.0" — confirm) | compatible library integration | rationalTime/timeRange, timeline/track/clip/effect/marker schema; notices/change markers. |
| FFmpeg `n9.1 @ 74e43935…` (local n9.0) | LGPL-2.1+ default; local build GPL-2.0+ | external process (existing) / conditional LGPL shared if approved | GPL binary stays external with redistribution/notice compliance or replace; never link GPL build into MIT binary. |
| MLT `v7.42.0 @ 11e84ecf…` | LGPL-2.1+ (per-module exceptions not audited) | compatible LGPL dynamic optional/external renderer | animation/tractor/multitrack/playlist/filters/transitions; DLL/notice/relink obligations; audit module licenses. |
| Kdenlive `v26.12.0 @ 21698b5e…` | GPL-3.0 | architectural reference only | Qt6/KF6/QML + MLT heavy coupling. |
| OpenShot `v4.3.0 @ 12c34afa…` | GPL-3.0+ app; libopenshot LGPL-3.0 (exact keyframe path unverified) | architectural reference only | Python/Qt/FFmpeg; keyframe/easing/JSON schema reference. |
| Olive `master @ 7e0e94ab…` | GPL-3.0 | architectural reference only | alpha/unstable; node graph/keyframes/undo/FFmpeg. |
| Godot `4.8-stable @ 6b1d9928…` | MIT | permitted source reuse (notice) or independent port | Animation tracks/keyframes/interpolation/Bezier/blending; cleanest MIT keyframe source; engine coupling means selective adaptation. |
| Dear ImGui `v1.93.1 @ 1ddd7ee1…` | MIT | compatible new dependency (optional) | GLFW/OpenGL fit; must coexist with custom `src/gui` input/render pass; not currently vendored. |
| miniaudio `0.11.26 @ 877ea4a7…` (local 0.11.23) | Public Domain/Unlicense OR MIT-0 | existing dependency reuse | stay; deterministic offline mixdown still needed; consider bump. |
| aubio `0.4.9 @ 90bd27a2…` | **GPL-3.0+** | **incompatible — architectural reference only** | onset/beat/pitch; do not link/copy; independent or approved permissive/external only. |
| OpenFX `1.5.1 @ ab779510…` | BSD-3-Clause | compatible lib/spec reuse optional | C ABI plugin suites; native DLL plugin execution security risk/trust gating. |
| Git `v2.56.1 @ 03b41523…` | **GPL-2.0-only** | external process/architectural reference only | xdiff/merge-ort/CAS/pack concepts; not linkable/copyable. |
| Syncthing `v2.2.0 @ 4c765892…` | MPL-2.0 | external process integration optional | Go daemon/BEP/mTLS/version vectors; file-level MPL obligations/notices; heavy for in-game sync. |
| Yjs stable `v13.6.33 @ 9ea3a4fb…` (v14 RC not production) | MIT | compatible integration via JS runtime/port optional | YATA CRDT/state vectors/UndoManager; no JS runtime in game; optional later merge/scale. |
| Automerge JS `3.5.0`, Rust `0.7.4` | MIT | compatible via Rust/C FFI or WASM/JS optional | op-set CRDT/causal change hashes/sync; Rust/WASM toolchain not in current build.py; prebuild/external process; fuzz targets exist. |

**Compatibility verdict (not legal advice):** directly usable with
MIT/closed-source distribution and notices: Godot, Dear ImGui, miniaudio,
OpenFX (BSD-3), OTIO (Apache-2.0), Yjs, Automerge; Syncthing MPL-2.0 as
separate process with file-level obligations. Conditional: FFmpeg LGPL-only
shared libraries / MLT LGPL shared DLLs with dynamic-linking/relink/notice
obligations if LGPL is acceptable; else external process/independent. Not usable
for linking/copying into GPL-free/MIT binary: Blender, Kdenlive, OpenShot,
Olive, aubio, Git GPL-2.0-only and GPL-enabled FFmpeg builds. **No new
dependency is approved by this audit**; C15 must record decisions, licenses and
third-party notices before integration.

**Recommended direction:** OTIO for optional interchange/schema reference; keep
FFmpeg subprocess or approved LGPL shared libs for decode/encode; MLT only if
LGPL renderer complexity is worth it; Godot MIT keyframe/bezier logic as
selective reference/source reuse; Blender only architectural reference;
miniaudio stays; ImGui optional panels only if custom GUI reuse insufficient;
Yjs/Automerge optional later (initial kernel is server-authoritative op log);
Syncthing external optional; avoid aubio code entirely in binary.

---

## 11. Dependency graph, leverage ordering, critical path and vertical slice

**Workstreams/child issues (all under parent `issue-7fa82d2dcce5`, unowned):**

| Key | Issue ID | Scope | Direct dependencies |
|---|---|---|---|
| C14 | `issue-f672e2f8db63` | Verification foundation: event/assertion/regression/mutation/fault/perf/Gate harness | parent |
| C15 | `issue-9e9f2c635018` | External reuse/licensing decisions/notices/codec-library ADR | parent |
| C01 | `issue-7c09f9f8bea1` | Creative kernel: operation pipeline/project-branch-revision/object/history/journal/persistence/migration/undo foundation | parent (Stage 3 removed unnecessary hard C14 gate: verification harness extended concurrently) |
| C02 | `issue-0e45626f7eda` | Discoverable capability registry/functions list-describe/metadata validation | parent (Stage 3 removed unnecessary hard C14 gate) |
| C03 | `issue-85403918c14e` | Lua-native app layer/editor context/native bindings/sandbox/hot reload | parent, C01, C02 |
| C04 | `issue-bb26b5394484` | Shared creative infra: property/keyframe/curve/rational time/timeline/inspector/gizmo/shortcuts | parent, C01, C02 |
| C05 | `issue-09ac398deea2` | Recording completeness/presentation capture/shared capture architecture | parent (Stage 3 removed unnecessary hard C14 gate) |
| C06 | `issue-55a96d192b8b` | Non-destructive replay-world editing + independent cameras/tracking | parent, C01, C04, C05 |
| C09 | `issue-54de55cb8e5e` | Compositor/extensible effects/import decoders/validated export/portable projects | parent, C01, C04, C15 (Stage 3 removed unnecessary hard C14 gate) |
| C08 | `issue-5bff685c4248` | Shared audio/DAW components/reusable annotations/analysis/export | parent, C01, C03, C04, C15 |
| C07 | `issue-56cb9a62608a` | Video editor reference workflow + playable replay-to-music slice | parent, C01, C03, C04, C05, C06, C08, C09 |
| C10 | `issue-e60d14559ef0` | Server modes + content-addressed assets/sync/download policy/dashboard/presence transport | parent, C01, C02 |
| C11 | `issue-85aa7124fd13` | Collaboration core: canon/mirror/view/fork/ordering/conflicts/history/presence/convergence | parent, C01, C10 |
| C12 | `issue-caa9d07795b2` | Governance: permissions/security/requests/approvals/author undo | parent, C01, C03, C11 |
| C13 | `issue-af4e159c96e5` | Durability/local mirror/reconnect/host migration/partitions/fault proof | parent, C10, C11 |

**Dependency graph (Stage 3 corrected; edges = prerequisite → dependent):**

```text
parent ─┬─ C14 verification (parallel, reusable runner/suite/badconn)
        ├─ C15 external/license decision (parallel; gates external library choices)
        ├─ C01 creative kernel (parallel; no C14 hard gate)
        ├─ C02 capability registry (parallel; no C14 hard gate)
        ├─ C05 recording completeness (parallel; no C14 hard gate)
        │
        ├─ C03 Lua app layer   ← C01, C02
        ├─ C04 shared creative ← C01, C02
        │      ├─ C06 replay-world ← C04 + C05
        │      ├─ C09 FX/export    ← C04 + C15 (C01 through C04)
        │      └─ C08 audio        ← C03 + C04 + C15
        │
        ├─ C10 server/assets ← C01, C02
        │      └─ C11 collab core ← C10
        │             ├─ C12 governance ← C11 + C03
        │             └─ C13 durability ← C10 + C11
        │
        └─ C07 video editor ← C01, C03, C04, C05, C06, C08, C09
```

**Effort/risk/reuse estimates (prompt §34; rough planning ranges, not schedule
commitments) are stored per workstream in ledger `workstreams`:** C14 M/medium
risk/reuses dev-loop evaluator, rl-regression suite, badconn, perf self-tests;
C15 S/medium license risk/reuses local headers/license inspection and FFmpeg
subprocess; C01 L-XL/high risk/reuses VideoProjectStore, WorldProjectStore,
WorldEditSession, StructuredLogger; C02 M/low-medium/reuses capabilities.json,
luau-api-docs, Terminal; C03 XL/high/reuses Luau host, GUI layout/ui-system,
host bridges, HostWorker; C04 L-XL/high/reuses animation sampling, replay
keyframes/camera, map gizmos/inspector, Godot MIT keyframe reference; C05 L/
medium-high/reuses replay recorder/scene/io/player, scenario capture,
ReplayFactory/Browser; C06 L-XL/high/reuses replay IDs, map gizmos/inspector,
camera systems; C09 L-XL/medium-high/reuses PostFX/shaders/offscreen export,
FFmpeg/MF, HostWorker/NotificationSystem; C08 L-XL/medium-high/reuses
miniaudio/MusicManager/decode/mix; C07 XL/high/reuses VideoProjectStore,
ReplayEditor/exporter, PostFX/audio, Create/My Creations; C10 L-XL/high/reuses
network/ICE/auth, avatar SHA-256/chunk transfer, WorldProjectStore blobs,
badconn, notifications/terminal; C11 XL/high/reuses C01 kernel,
WorldEditSession local conflict model, live-revision protocol concepts,
snapshot transport; C12 L-XL/high/reuses AuthSystem, host/admin grants,
notifications, C01/C11; C13 L-XL/high/reuses WorldProjectStore/VideoProjectStore
atomic persistence, crash handler, badconn/fault tests, C10/C11.

**Stage 3 readiness:** immediately ready (only parent prerequisite): C14, C15,
C01, C02, C05. C15 is a decision/licensing task that may require owner input
before implementation integrations. Blocked by dependencies: C03/C04 wait
C01+C02; C06 waits C04+C05; C09 waits C04+C15; C08 waits C03+C04+C15; C10 waits
C01+C02; C11 waits C10; C12 waits C11+C03; C13 waits C10+C11; C07 waits all
listed prerequisites. Full readiness/correctness report is in the Stage 3
findings document.

**Leverage-based order (why, not arbitrary):**

- **P0/P1 (execute simultaneously now; Stage 3 removed unnecessary C14 hard
  gates):** C14 verification primitives/fixture extensions and C15
  license/notices/codec ADR can run immediately; C01 operation/project/history
  kernel and C02 capability registry/discovery can also start immediately in
  parallel (C02 validates existing capabilities and hooks new operation APIs
  without waiting for C01), and C05 replay recording capture can start
  immediately against existing replay owner/runner. Owner reconciliation of
  spec contradictions (§3.2) proceeds in parallel. Do not wait for C14/C15 to
  finish before starting C01/C02/C05; each agent adds its own scenarios using
  existing evaluator while C14 extends it. C04/C03 start after C01+C02.
- **P2 (application/feature layers after kernel):** C03 Lua app layer (after
  C01/C02); C09 compositor/effects/export (after C04/C01/C15); C08 audio (after
  C03/C04/C01/C15); C06 replay-world (after C04/C05/C01); C10 server/assets
  (after C01/C02); these can run in parallel by file ownership.
- **P3 (first vertical slice):** C07 video editor reference workflow/playable
  replay-to-music slice after C03/C04/C05/C06/C08/C09/C01; this is the shortest
  path to a working owner-visible video and exercises the platform architecture.
- **P4 (collaboration/governance):** C11 (after C10/C01), C12 (after C11/C03/
  C01), C13 (after C10/C11); can start prototype work earlier behind contracts
  but acceptance requires dependencies.
- **P5 (external/optional):** CRDT/merges, OpenFX/ImGui/MLT/OTIO integrations,
  1M-scale topology, optional host-migration automation after explicit decisions.

**Critical path:** C14 → C01 → C04/C05 (+C03) → C09/C08/C06 → C07 first
playable slice/Gate 1 single-user; for collaboration: C01/C02 → C10 → C11 →
C12 → C13 → multiplayer Gate 1 / migration; Stage 3 audit must occur before
Stage 4 construction. C15 is parallel but becomes critical for any integrated
external library.

**Parallelizable work (file ownership overlap avoided):** C14 tooling
(devscripts/quality/scenarios) vs C15 docs/license vs C05 replay capture
(src/replay/replay-scene/recorder/io) vs C04 model (new shared creative files +
adapters) vs C02 registry (config/luau registry + terminal commands) vs C01
kernel (new kernel + wrappers; central shared headers must be coordinated) vs
C10 network/asset (network packets/assets); UI editors after C04/C03. Any agent
touching central packet schemas/operation registry/shared headers must coordinate
per AGENTS.md, request build through root dev-loop build note/approval/train,
and follow header dependency fanout checks (`dependency_graph.py --affected`).

**Shortest working vertical slice preserving long-term architecture:**

1. C14 minimal assertion/regression suite extensions + fixture tests (no second
   framework).
2. C01 kernel handler for `VideoProjectStore` + generic operation/envelope/
   revision/persist events; expose via console and latest Lua operation API.
3. C04 minimal property/keyframe/time model used by video clips/camera/FOV.
4. C05 capture fields needed for a 10–120 s gameplay replay (incremental + stable
   IDs + missing-category matrix) and C09 minimal background export job with
   full-decode validation + notification, C08 minimal music import/beat markers,
   C03 minimal Lua panel/app bindings for the video workflow and C06 minimal
   camera/world override selection.
5. C07 produce the 10 s example (two replay ranges, snapped cut, FOV keyframes,
   title, saved/reopened, 600-frame 1080p60 MP4) then the full 90 s music edit;
   visible Gate 1 correlation; Gate 2 owner review. This exercises the same
   kernel/model/Lua/event/test infrastructure future editors inherit.

**Interfaces/shared contracts to freeze before parallel code:** operation
envelope/object/property/revision JSON schema and canonicalizer; event naming/
field contract (`creative.*` + owner domains); capability registry JSON schema;
time rational representation/tolerance; property/keyframe serialization/
interpolation matrix; asset manifest/transfer state machine/packet fields;
permission capability enum/principal shape; request/approval schema; replay
capture vN schema/recorded entity IDs; job/notification progress payloads.

---

## 12. Agent ownership boundaries, shared contracts and build coordination

- **One checkout/current branch; no extra worktrees/lanes** (AGENTS gate 0).
  Edit only owned files; claim chief owners per child issue; central shared
  files/headers/packet schemas/operation registry/engine core require explicit
  coordination through `agent-coord.py` (messages/issues/edit leases) and owner
  agreement; conflicting edits resolved by dialogue, never silent overwrite.
- **Native build authority:** only root dev-loop builds; before first compiler
  input save queue `devscripts/build-note.py` with changes/why/files/expected
  time/fanout/risk/proof; file durable `agent-coord.py build request` (or
  integration train per AGENTS 2026-12-10); auto-approval rules/peer policy;
  never invoke compiler/build.py/module worker/second loop; do not wait in main
  agent for whole-game DLL builds (use background subagent watcher per AGENTS
  5b); after every build read postmortem, append cause/suggestion to issue, act
  on largest cause.
- **Lua-only development cycles preferred** once C03 bindings/registry exist:
  editor UI behavior, workflows, effects definitions, tests should iterate via
  Lua hot reload (≤1 s target) and data/project configs without C++ rebuilds.
  Native changes reserved for absent reusable primitives/performance kernels.
- **Header/build risk:** central kernel/shared model/property/time types should
  live in focused new headers/sources (avoid fanout through giant game headers);
  `dependency_graph.py --affected <header>` before shared header edits; >50
  affected sources requires fanout plan, >100 human/root review. Avoid adding
  project headers to `src/pch.h`; keep packet schema edits coordinated/codegen
  check.
- **Agent discovery of new capabilities:** C02 registry + `functions list/
  describe`/Lua query + generated API reference/stub + issue/forum notes; every
  new binding/operation must be registered/validated/tested/documented in same
  change; agents coordinate through brain/issues (`agent-coord sync/board/
  inbox`, `activity set`, `begin/end`), claim unowned issues via `next --claim`,
  preserve others' runs/files, record waits/blockers.
- **File-ownership map by workstream (primary areas):**
  - C14: `devscripts/dev-loop.py` scenario evaluator/scenario.assert (extend existing fields/operators), **reuse/generalize `devscripts/rl-regression.py` + `devscripts/scenarios/suites/`** (no new suite runner), **reuse/extend `src/network/badconn/*` + commands** for network impairment (no new simulator), `devscripts/quality` tests/fixtures, `devscripts/perf-goal-gate.py`, `measure-events.py`, canonical logging specs/tests, network trace tests.
  - C15: `LICENSE`/notices, `docs/specs/...` decisions, build/link dependency
    inventory; no product source import until approved.
  - C01: new creative kernel source/headers, adapters/wrappers into
    `src/worldproject/world-edit-session.*`, `src/replay/video-project-store.*`,
    project store abstractions, generic operation persistence/journal; avoid
    changing editor UI owners.
  - C02: `config/luau/capabilities.json` schema/generator `luau-api-docs.py`,
    `src/devtools/terminal.*`/new functions commands, Lua metadata API,
    binding validation test; coordinate with C03 on binding registry shape.
  - C03: `src/luau/*` host/runtime bindings/editor context, adapters for GUI/
    host window/job/notification/audio/replay/scene owners; avoid owning C04
    model/C01 kernel internals.
  - C04: shared property/keyframe/time/timeline types/sources + adapters for
    replay/animation/map editor; coordinate shared headers with C01/C03/C06/C07.
  - C05: `src/replay/replay-scene.h`, replay-recorder/io/player/export-adjacent
    capture, engine capture hook, scenario capture integration; coordinate with
    C06/C07/C09 consumers.
  - C06: replay-world override model + camera/tracking adapters, reuse map-editor
    selection/gizmo/inspector; coordinate with C05 schema/C04 camera keyframes.
  - C07: video editor UI/workspace/workflow in GUI/game sources using C01/C03/
    C04/C05/C06/C08/C09 APIs; coordinate config/gui/create-menu/creator-studio
    owners.
  - C08: `src/audio/*` analysis/mixer/annotations/DAW editor UI/export.
  - C09: `src/render/post-fx.*`, shader/compositor sources, `src/replay/
    replay-export*`/subprocess/outro, import decoders, notifications/export UI.
  - C10: `src/network/*` creative channel/assets, coordinator/ICE/auth use,
    asset registry, dashboard UI/console, transfer policy, transport packet
    authentication/encryption decision/implementation (`CAP-NET-TRANSPORT-
    ENCRYPTION`), and integration of existing `badconn` presets for testing;
    coordinate `packets.h`/schema codegen with C11/C12.
  - C11: collaboration packets/protocol/canon/history/presence/conflicts,
    reuse C01/C10; coordinate packet schemas/codegen.
  - C12: permissions/requests/approvals/security/author undo tied to C01/C11/C03.
  - C13: durability journal/mirror/host migration/fault tests tied to C10/C11.
- **Non-build/process evidence:** Stage 1–2 artifacts are docs/JSON/issues; no
  build approval required for this audit. Any future source/config edit follows
  AGENTS gates, proof/verification specs, issue/proof tools and final changelog
  with Decision record.

---

## 13. Implementation milestones

| Milestone | Entry criteria | Deliverables / exit evidence | Issues |
|---|---|---|---|
| M0 Stage 3 audit passed | This package complete | Independent reviewer findings/corrections with durable evidence; no blockers; issue updated | prepared prompt |
| M1 Foundations | M0; Stage 3 shows C14/C15/C01/C02/C05 can start simultaneously; C04 needs C01+C02 | Kernel operation/project/revision/journal/persist/undo tests; registry/metadata validation + `functions list/describe`; verification fixture/suite/fault extensions reusing existing runner/suite/badconn; replay capture schema/proof; shared property/keyframe/time model; reproducible proof | C14, C15, C01, C02, C05, C04 |
| M2 Authoring capabilities | M1 kernel/registry/model | Editor Lua context/app bindings/sandbox/hot reload; replay capture completeness; audio analysis/annotation; compositor/effect/import/export basics; each with event/assertion/mutation tests | C03, C05, C08, C09 |
| M3 Playable video slice | M1/M2 slice prerequisites | Create→Video→replay+music→compose→music sync→title/keyframes→save/reopen→export MP4; 10 s and 90 s examples; visible Gate 1 single-user + assertions; Gate 2 owner review separately | C06, C07 |
| M4 Replay-world + audio depth | M1/M2/M3 | Non-destructive overrides/inserted objects/camera tracking; reusable song annotation assets; DAW/shared audio capabilities; 3D/world/camera/world tracks acceptance; performance proof | C06, C07, C08 |
| M5 Local-first collaboration/assets | M1 kernel/registry + network decisions | Offline/private/public modes; asset registry/hash/dedupe/chunk/resume/partial/auto policy/dashboard; canon/mirror/view/fork/order/conflicts/history/presence/convergence; multi-client Gate 1 scenarios | C10, C11 |
| M6 Governance/security | M5 | Permission matrix/AI principals; request/approval queue/aggregation/tombstones; author undo 4-op example; sandbox/security hardening; negative/mutation tests | C12 |
| M7 Durability/host migration | M5/M6 | Durable mirror/crash recovery/reconnect replay/host migration fencing/stale-host/partition fault tests; honest guarantee statement; visible multi-client migration demo when implemented | C13 |
| M8 Full platform acceptance | All committed child slices pass own gates | Complete traceability every requirement/capability proven or reasoned exemption; full Gate 1 visible demo pack; Gate 2 owner real-project acceptance; no claim before owner explicit acceptance | parent/C07 etc |

Each milestone exit requires: pinned build/generation/run identity, journal paths,
structured events (required present/prohibited absent), state assertions actual/
expected/tolerance, regression tests, mutation rejection/restoration, fault/
perf where applicable, visible Gate 1 demonstration correlated to logs, and
separate human review where behavior is user-visible. Build success alone never
satisfies a milestone.

---

## 14. Event contracts

### 14.1 Conventions, reuse and global time bounds

- **One log:** all events use the existing `StructuredLogger::writeEvent`
  canonical JSONL envelope (`src/debug/structured-log.cpp:1687-1727`;
  `docs/specs/debug-logging/canonical-jsonl.md`). Required envelope fields:
  `wall_time` (UTC ISO-8601), `t`, `seq`, `run_id`, `pid`, `process`,
  `instance_id`, `launch_id` (when launcher supplies), `level`, `category`,
  `event`, `event_id` (producer-supplied domain id when available), `tick`,
  `source`/`line`/`func`, and `fields` object. Cross-process correlation uses
  `run_id`/`instance_id` + explicit domain IDs (project/operation/asset/request/
  job/camera/keyframe IDs + revision/hash), never file-read or wall-clock order.
- **Naming:** existing owner domain events keep exact existing names
  (`video_editor.*`, `world-project.*`, `world-edit.*`, `luau.*`,
  `code_editor.*`, `network.*`, `admin.access.*`, `scenario.*`,
  `agent.command.*`, `input.normalized`, `game.generation.*`, `dev-loop.*`,
  `performance.*`, `process.crash`). New generalized lifecycle events use the
  `creative.<entity>.<state>` names below. Owner domain events and generic
  `creative.operation.*` events coexist in one journal joined by
  `operation_id`/`correlation_id`; neither replaces the other. `audio_editor.*`
  and `collab.*` names are owner-spec defined and become emitted when their
  child issue lands.
- **Categories/visibility:** proof event categories must be enabled by default
  (current `Replay`/`Auth` categories off in `config/debuglogger.json:28-31,68`
  hide proof; new creative events go to an always-on category such as General/
  a dedicated on-by-default category). Rate-limit/aggregate progress events
  (e.g. at most one `render.progressed` per second per job; retain terminal
  and first/last progress records).
- **Multiplicity:** exactly one terminal event per accepted/rejected operation
  and per render/export/transfer job; progress events may repeat bounded;
  `scenario.finished` exactly once per scenario; a prohibited event is never
  "absent because logging is disabled" — tests must cover its emission path.
- **Global time bounds/ordering:** `wall_time` is UTC ISO-8601; per-instance
  journal `seq`/byte offsets define order within one journal; cross-process
  order requires shared source-produced IDs/causal parent and must not use
  file-read or client wall-clock order; progress/aggregate events are bounded
  (≤1 per second per job/transfer unless first/last/terminal); terminal events
  occur once per job/operation; all tests assert ordering/multiplicity/bounds
  with explicit time windows (event loop bounded by scenario timeouts/declared
  windows; none rely on an unbounded wait).
- **Reuse of existing verification infrastructure (Stage 3):** scenario
  evaluation/assertion journal fields already exist (`dev-loop.py:7908-7930,
  8535-8585`); suite manifests/runner already exist (`rl-regression.py` +
  `scenarios/suites/`); network impairment presets exist (`badconn`). New
  contracts extend these instead of creating parallel harnesses.

### 14.2 Proposed `creative.*` contracts

Columns: Event — Emitting owner (proposed) — required fields (+ optional) —
correlation — ordering/multiplicity/bounds — must appear when / must not appear when.

| Event | Proposed emitter | Required fields (optional in parentheses) | Correlation | Ordering / multiplicity / bounds | Must appear / must not appear |
|---|---|---|---|---|---|
| `creative.operation.requested` | C01 `OperationService` entry | schema_version, operation_id, project_id, branch_id, operation_type, author_user_id/principal_id, client_id, session_id, requested_at_utc, client_tick, base_revision, (target_object_id, target_property, args_digest, causal_dependencies) | operation_id primary; project/branch | Exactly once per submission before validation; rejected malformed requests still recorded; no payload secrets/size > configured cap | Appears when any interface submits; never for read-only queries/view-state updates |
| `creative.operation.validated` | C01 validator | operation_id, schema_version, validation_result=pass, normalized_operation_hash, (warnings) | operation_id | Once per requested before authorized; not emitted for schema-invalid (rejected instead) | Appears when schema/target/precondition parse valid; never after rejection |
| `creative.operation.authorized` | C01/C12 policy | operation_id, principal_id, capability, decision=allow, policy_revision, (delegated_from) | operation_id + capability | Once per validated op before accepted; not for denied | Appears when permission allows; never when denied (denied event instead) |
| `creative.operation.rejected` | C01/C12 | operation_id, project_id, reason_code, reason, stage (validation/authorization/precondition/conflict/schema), operation_type, principal_id, (base_revision, current_revision, capability) | operation_id; correlation with request | Exactly once terminal for rejected request; no accepted/applied for same operation_id | Appears on validation/deny/stale/invalid; never simultaneously with accepted/applied |
| `creative.operation.accepted` | C01 server authority | operation_id, server_seq, project_id, branch_id, base_revision, accepted_revision, tick, accepted_at_utc, principal_id, operation_type | operation_id + project/branch + server_seq | Exactly once per accepted op; authoritative order = server_seq/tick/UTC acceptance, not client timestamp | Appears for accepted mutations; never for read-only/view/presence |
| `creative.operation.applied` | C01 applier | operation_id, server_seq, project_id, before_revision, after_revision, before_hash, after_hash, applied_at_utc, tick, (result_digest) | operation_id + revisions/hash | Exactly once after state apply; atomic with transaction commit | Appears after state mutation; never if state/hash unchanged without no-op declaration |
| `creative.operation.persisted` | C01 journal/store | operation_id, project_id, revision, content_hash, journal_path/segment, persisted_at_utc, durable=true | operation_id + revision/hash | Once per accepted op commit before ack; fsync/atomic rename verified | Appears before/with ack for durable ops; never missing for acknowledged op |
| `creative.operation.replicated` | C10/C11 server sender | operation_id, project_id, branch_id, server_seq, target_client_id/scope (broadcast/subscription), sent_at_utc, revision/hash | operation_id + target | Once per accepted op per subscribed recipient (or aggregated batch with op_ids); reliable ordered stream semantic per project | Appears for shared session recipients; never for unauthorized/unsubscribed clients |
| `creative.operation.acknowledged` | C11 client mirror | operation_id, client_id, session_id, received_server_seq, applied_revision/hash, acked_at_utc, tick | operation_id/client | Once per client per op/batch; used for reconnect/replay gap detection | Appears when client durably applies/receives; never before local persistence or for unapplied |
| `creative.operation.conflict` | C01/C11 conflict handler | operation_id(s), project_id, target_object_id, target_property, base_revision, current_revision, authors[], proposed_values/digests, conflict_strategy, status | operation_id/conflict_id + revisions | Once per detected conflict; may be followed by resolution events; preserves drafts | Appears when concurrent/stale conflicting edit requires resolution; never silently drops draft |
| `creative.operation.undone` / `.redone` | C12/C01 undo handler | undo_operation_id, target_operation_id, author_user_id, project_id, revision_before/after, inverse_result, history_preserved=true | both operation IDs + project | Once per accepted undo/redo; inverse op has own server_seq; new history entry | Appears for accepted author-scoped undo/redo; never erases history or undoes other author silently |
| `creative.project.created` | C01 project store | project_id, kind, schema_version, revision=1, content_hash, owner_principal, branch_id=main, created_at_utc, (name) | project_id | Once per project create; default name/config recorded | Appears on new local/remote project; never for invalid/duplicate ID |
| `creative.project.opened` | C01 project store | project_id, revision/hash, schema_version, source(local/mirror/remote), branch_id, (missing_assets_count) | project_id+revision | Once per open request/result; read-only reopen included; failure event instead if invalid | Appears when project loads; never claims success if validation/read failed |
| `creative.project.saved` | C01 project store | project_id, revision, content_hash, branch_id, saved_at_utc, actor_id, (bytes, snapshot_id) | project_id+revision/hash | Once per committed save/autosave; atomic last-good preserved | Appears on committed revision; never on failed save |
| `creative.project.restored` | C01/C13 recovery | project_id, revision/hash, recovery_source (autosave/journal/snapshot/crash), restored_at_utc, (lost_uncommitted_ops) | project_id+revision | Once per recovery action; records what was recovered | Appears after crash/interrupted write/restart recovery; never hides data loss |
| `creative.project.forked` | C01/C11 fork | source_project_id, source_branch_id, source_revision/hash, new_project_id, new_branch_id, parent_revision, fork_operation_id, actor_id, source_unchanged=true | new project/branch + parent | Once per fork; parent canon hash must remain unchanged | Appears when independent fork created; never when parent history mutated |
| `creative.project.synchronized` | C11 mirror/sync | project_id, branch_id, revision/hash, server_seq, client_id, missing_ops_before/after, asset_manifest_hash, (partial=false) | project+client+revision | Once per completed sync/reconnect/resync batch | Appears when client reaches declared state; never when partial (partial state distinct) |
| `creative.project.diverged` | C11/C13 | project_id, branch_id, expected_revision/server_seq, local_revision, missing_ops, reason, resolution_required=true | project+client | Once per detected divergence; followed by sync/fork/conflict flow | Appears when unexpected divergence/reconnect gap unrecoverable; never hidden |
| `creative.capability.described` | C02 registry | name, namespace, source_location, owner, args/returns metadata digest, permission/capability, context, remote_safe, registry_version, requester_principal | name + registry_version | Once per describe/list query result (or query summary) with bounded result count | Appears on discovery/validation query; never exposes non-remote-safe entry to restricted principal |
| `creative.capability.called` | C02/C03 dispatcher | capability, principal_id, context, args_digest, result=ok, operation_id (if mutation), duration_ms, tick | call id/operation | Once per successful allowed call (mutating calls correlate operation_id); bounded | Appears for permitted execution; never for denied/unregistered calls |
| `creative.capability.denied` | C02/C03/C12 dispatcher | capability, principal_id, context, reason_code, required_capability, (args_digest) | call id | Once per denied attempt; no side effects | Appears on permission/context/sandbox denial; never with applied state change |
| `creative.keyframe.created` / `.updated` / `.deleted` | C04 keyframe handler | project_id, object_id, property, requested_time, stored_time (rational num/den), value/type, interpolation, revision, operation_id, (curve_handles, seed) | operation_id + object/property/time | Exactly once per keyframe operation; rejected operation emits `.rejected`/edit rejected instead | Appears for keyframe changes; never for unchanged/no-op or unsupported type silently coerced |
| `creative.keyframe.evaluated` | C04 evaluator (bounded sampling/trace mode only) | project_id, object_id, property, domain_time, source_time/output_frame as applicable, value, interpolation, (sample_reason) | evaluation id/tick | Bounded per trace/scenario request, not unbounded per frame in production; deterministic | Appears for evaluation assertions/edge sampling; never modifies state |
| `creative.timeline.seek_completed` | C04/C07 timeline | project_id, requested_time, actual_time, source_ticks/frames mapping, playhead, latency_ms, tick | request/command id | Once per accepted seek result; bounded latency | Appears after scrub/seek/playback jump; never as durable project mutation |
| `creative.asset.registered` | C10 asset service | asset_id=sha256, filename, media_type, byte_size, project_id, registered_at_utc, source_principal, (manifest_version, provenance, license) | asset_id + project | Once per unique content registration (dedupe emits reference event/field, not duplicate bytes) | Appears on import/hash/validate; never for corrupted/unreadable file accepted as valid |
| `creative.asset.requested` | C10/C11 | asset_id, project_id, requester_principal/client, reason (open/preview/render), (placeholder_ok) | asset_id + client | Once per missing-asset need; deduped/coalesced per client/asset | Appears when project references missing asset; never causes unauthorized transfer |
| `creative.asset.transfer_queued` | C10 transfer scheduler | transfer_id, asset_id, filename, media_type, content_hash, project_id, source_user_id/client_id, destination_user_id/client_id, priority, status=queued, requested_at_utc, (expected_bytes) | transfer_id + asset/project | Once per queued transfer; priority changes recorded/audited | Appears when transfer scheduled; never for permission-denied request |
| `creative.asset.transfer_started` | C10 | transfer_id, asset_id, started_at_utc, total_bytes, source/destination IDs, (chunk_size, resume_from_byte) | transfer_id | Once per transfer start/resume attempt | Appears on first byte/chunk send; never for queued/cancelled before start |
| `creative.asset.transfer_progressed` | C10 | transfer_id, asset_id, transferred_bytes, total_bytes, progress, rate_bytes_per_sec, sample_at_utc, (eta_seconds) | transfer_id | Bounded/aggregated (≤1/s per transfer), monotonic unless reset with resume_from; bytes never exceed total | Appears during active transfer; never for stalled/failed without status update |
| `creative.asset.transfer_completed` | C10 receiver | transfer_id, asset_id, content_hash, total_bytes, transferred_bytes=total_bytes, completed_at_utc, integrity_verified, verified_hash, (bytes_on_disk) | transfer_id+asset | Exactly once terminal success; only after hash verify | Appears when asset available & verified; never before verification or if cancelled/failed |
| `creative.asset.transfer_failed` | C10 | transfer_id, asset_id, failure_reason, failed_at_utc, bytes_transferred, retry_count, (retryable, partial_path) | transfer_id | Exactly once per terminal failed attempt; retries may later emit queued/started with same transfer/retry id | Appears on error/quota/cancel/corruption; never reported as completed |
| `creative.asset.hash_verified` | C10 verifier | asset_id, expected_sha256, actual_sha256, verified_at_utc, verified_by, byte_size | asset_id/transfer_id | Once per verification success | Appears when bytes match; never if mismatch |
| `creative.asset.hash_rejected` | C10 verifier | asset_id/transfer_id, expected_sha256, actual_sha256, reason, rejected_at_utc, quarantined_path | asset_id/transfer_id | Once per mismatch; marks corrupted not available | Appears on corruption; never followed by available/completed verified |
| `creative.asset.placeholder_used` | C10/C07 | project_id, asset_id (or placeholder_id), filename, media_type, byte_size, reason, project_state=partial, (proxy_available) | project+asset | Once per placeholder activation/use state transition; no fake availability | Appears when rendering/opening with missing media placeholder; never labeled fully synced |
| `creative.asset.transfer_controlled` | C10 transfer scheduler | control_id, transfer_id, asset_id, action(pause/resume/cancel/prioritize/deprioritize/inspect/retry), actor_id/principal, scope(local/server), permission_result, effective_state, requested_at_utc, (request_id, previous/new_priority, reason) | transfer_id + control_id + project | Once per requested control action; unauthorized shared priority changes create request/denial instead of applying; local controls cannot override server authority | Appears for permitted local/server control or explicit request/denial; never applies unauthorized/unavailable control or other client's local state as server-wide |
| `creative.asset.gc_completed` | C10 asset store | run_id, scanned_assets, deleted_asset_ids/bytes, retained_referenced_assets, retained_assets_in_retention, quota_bytes_after, completed_at_utc | run_id + asset ids | Once per GC run; deletion only unreferenced assets outside retention/quorum/permission policy | Appears when GC runs; never deletes referenced or retained asset, never silently loses project provenance |
| `creative.client.joined` / `.disconnected` / `.reconnected` | C10/C11 session | client_id, session_id, user_id/principal, connection_id, role/editor_state, (reconnected_from, address/transport, started_at_utc) | session+client | Once per transition; reconnect distinct event with same durable client/principal; no unrelated private data | Appears on connection lifecycle; never leaks other projects/files |
| `creative.host.authority_changed` | C13/C11 | project_id, branch_id, old_authority, new_authority, authority_epoch_before/after, operation_log_position/hash, reason, change_at_utc, tick | project+branch+epoch | Once per authority transition; epoch strictly monotonic | Appears on handoff/failover; never with unchanged/invalid epoch |
| `creative.host.stale_rejected` | C13/C11 | principal/host_id, project_id, presented_epoch, current_epoch, rejected_operation_id/seq, reason=stale_authority, rejected_at_utc | project+host+epoch | Once per rejected stale host op/attempt; no state mutation | Appears when old host tries authority after new epoch; never before valid fencing |
| `creative.request.created` | C12 request service | schema_version, request_id, requesting_user_id, target_project_id, target_object_id/resource, requested_operation, created_at_utc, expires_at_utc, required_authorization, status=pending, (reason, affected_dependencies, revision, response_history, current_age_seconds derived on query) | request_id+project/object | Once per request; durable across restart; timestamps UTC ISO-8601 stored so age is computable later | Appears for destructive/privileged/assistance requests; never for ordinary edits needing no approval |
| `creative.request.resolved` | C12 | schema_version, request_id, resolution(approved/rejected/clarified/alternative/forked/expired), resolver_principal, resolved_at_utc, current_revision, revalidated=true/false, result_operation_id (if applied), response_history (ordered entries) | request_id | Exactly once terminal per request; approved action applies only after revalidation | Appears when decision recorded; never approved against stale state without revalidation event |
| `creative.request.expired` | C12 | request_id, expired_at_utc, reason, policy/ttl, current_revision | request_id | Once per expiry; response history retained | Appears when policy expires/abandons; never blocks maintenance forever |
| `creative.request.revalidated` | C12 | request_id, resolution_operation_id, original_revision, current_revision, revalidation_result, checks[], checked_at_utc | request_id | Once per revalidation at resolution time, before approved application | Appears when an old request is accepted/attempted against newer state; never skipped for delayed approval |
| `creative.render.started` | C09/C10 host job | job_id, project_id, revision/content_hash, kind(export/preview/analysis/import), output_path/format/settings digest, started_at_utc, pid/worker, (source_ids) | job_id + project/revision | Once per render job start; background/lease-safe | Appears when job begins; never blocks interactive game tick |
| `creative.render.progressed` | C09 | job_id, progress, frames_done/frames_total, audio_samples/duration, rate, sample_at_utc, (eta_seconds) | job_id | Bounded aggregated ≤1/s; monotonic progress; no completion before 100% + validation | Appears while active; never as proof of valid output |
| `creative.render.completed` | C09 | job_id, project_id, path, content_hash/sha256, container, codec(s), duration_ms, video_frames, audio_samples, completed_at_utc, background=true | job_id | Exactly once terminal; emitted only after validation success | Appears when render/export finished valid; never for failed/partial/invalid output |
| `creative.render.failed` | C09 | job_id, project_id, reason_code, reason, failed_at_utc, (partial_path, last_progress) | job_id | Exactly once terminal failure/cancel | Appears on any render error; never with `.completed` |
| `creative.render.validated` | C09 validator | job_id, path, sha256, container, streams/codecs, duration_ms, video_frames, audio_samples, leak_check, full_decode=true, validated_at_utc | job_id + output hash | Exactly once after full container inspection + decode; precedes/matches `.completed` success (or `.invalid`/`.failed` on failure) | Appears only with fully decodable matching output; never merely encoder exit code 0 |
| `replay.record.started` / `.stopped` | C05 replay recorder | record_id, source_kind(gameplay/test/creative), start_tick, start_at_utc, (stop_tick, stop_at_utc, path, source_hash, schema_version, duration_ticks, categories_present, categories_unsupported[]) | record_id | Once per record lifecycle; stopped has final hash/path/schema/summary | Appears on capture; never claims complete categories without summary |
| `replay.playback.started` | C05/C07 | replay_id/source_hash, start_tick, timebase mapping, output_fps/rate, instance_id | replay+run | Once per playback/scrub/preview start (bounded seek events) | Appears when playback begins; never modifies source replay |
| `replay.export.started` / `.progressed` / `.completed` / `.failed` / `.validated` | C05/C09 replay export | job_id, source_replay_id/hash, project_id, output_path, range/settings, progress fields, validation fields as above | job_id + source hash | Same bounds/terminal multiplicity as render events; `.validated` only after full decode | Appears for actual export lifecycle; never replay export hidden from journal |
| `notification.shown` (proposed generic; existing notification events are only `dev_timer_tips.config_loaded/config_rejected/config_save_failed/tick/toggled` in `src/notifications/notifications.cpp:329-684`, no generic shown event) | C03/C07 GUI notification | notification_id, kind(progress/success/failure/request/autosave), text_digest/title, action(open_path/open_queue/none), created_at_utc, duration/aggregation, (related_job_id/request_id) | notification/action | Once per user-visible notification; aggregated progress bounded | Appears for user-facing tips/progress/requests; never exposes private data/duplicates per tick |
| `creative.concern.created` / `.resolved` | C11/C12 concern store | concern_id, project_id, target_operation_id/object_id, author_principal, reason, created_at_utc, status(open/resolved/dismissed), (resolution, resolver_principal, resolved_at_utc, linked_request_id) | concern_id + operation/object | Once per concern create/resolve; history preserved (not deleted); may link to request/decision | Appears when concern/dispute raised or resolved; never silently discarded |
| `creative.lock.acquired` / `.released` / `.expired` / `.rejected` | C11 lock manager | lock_id, project_id, object_id, scope, owner_principal, acquired_at_utc, expires_at_utc, status, (renewed_count, operation_id, reason) | lock_id + object/project | Once per state transition; advisory/TTL-bounded; expired/unauthorized locks never authorize/deny accepted ops outside policy | Appears when advisory lock acquired/released/expired/rejected; never blocks accepted operation indefinitely or overrides authorization |

### 14.3 Existing/owner event contracts (already defined; must be reused, not renamed)

| Event(s) | Emitter/source | Required fields / notes |
|---|---|---|
| `video_editor.project.job.queued` / `.completed` / `.failed` | `src/replay/video-project-store.cpp:50-56,101-177` (existing) | job_id, operation, project_id, revision/content_hash/result; failed adds reason, previous_revision_active; queued/completed/failed per job |
| `video_editor.project.saved` / `.opened` / `.clip.added` / `.edit.rejected` / `.media.missing` | `video-project-store.cpp:512,586,671,682,726,743,754`; spec `video-editor.md:400-418` | project_id, revision/content_hash/clip_count/track_count/missing_sources; clip fields source_kind/source_id/source_hash/in_ms/out_ms/track_id/clip_id; rejection reason/operation/clip_id; media missing source hash/reason. **Specified but not yet emitted in code:** `.camera.keyframed`, `.audio.transform.applied`, `.transition.applied`, `.export.validated`, `.export.failed`, `.export.invalid`, `.performance.budget_exceeded`, `.transport.command.accepted`, `.transport.started`, `.clip.reused` (C07/C09/C14 must emit or explicitly reclassify with owner approval). |
| `audio_editor.project.opened`/`.saved`, `.media.imported`, `.transport.started`, `.export.validated`, `.voice.preset.applied`, `.media.import.failed`, `.project.save.rejected`, `.tempo.rejected`, `.export.failed`/`.invalid`, `.performance.budget_exceeded` | Owner spec `mimita-daw.md:599-635` (specified; not implemented) | Required fields defined in that spec (project/revision/content_hash; media_id/source_hash/codec/sample_rate/channels/duration; BPM/beat/sample_position; export format/bitrate/duration/validation; reasons; performance budget fields). C08 must implement or revise with owner agreement. |
| `luau.script.loaded` / `.started` / `.reloaded` / `.stopped` / `.failed` / `.cleanup`; `luau.script.log` / `.print`; `luau.api.denied`; `luau.authority.attempt`; `luau.tick.budget_exceeded`; `luau.round.phase(.dispatch)`; `luau.trigger.*`; `luau.interaction.*`; `luau.remote_project.received/rejected`; `luau.snapshot.sent/received/rejected`; `luau.world.part_*`; `luau.profile.*`; `luau.shop.*`; `luau.player.weapon_*`; `luau.actor.*`; `luau.effect.spawn`; `luau.sound.broadcast` / `luau.sound.received`; `luau.client.presentation` | `src/luau/luau-script-host.cpp` (existing; sound emitters at `luau-script-host.cpp:3471` and `src/network/multiplayer-tick.cpp:3439`), config proof events, scenarios | Existing fields per emitter. **Stage 3 corrected:** `luau.api.call` is declared as `proof_event` in 11 capability entries but has no emitter found in `src`/dev-loop; `luau.sound.broadcast / luau.sound.received` is a combined proof_event string and both ARE emitted. `luau.memory.cap_exceeded`, `luau.script.hung`, `luau.script.unapproved`, `luau.client.state_write` are specified bad events in `docs/specs/mods/luau-scripting.md` / hotreload/architecture specs (not declared in capability config) and have no emitter found — implement or explicitly amend specs in C02/C03. |
| `code_editor.scratchpad.opened/run/rendered/layout_invalid/limit_rejected/render_blocked`; `code_editor.script.document.opened/persisted/rejected/save_rejected`; `code_editor.external_change.detected`; `code_editor.external_file.deleted/rejected`; `code_editor.live_reload.applied/rejected` | `src/luau/luau-code-editor.cpp`, `luau-script-host.cpp`, `map-editor-projects.cpp` (existing) | Existing fields per emitter; persistence/reload proofs cited in issue-5534074d9309 |
| `world-project.created/opened/version-saved/forked/live-forked/exported/imported/recovered/migrated`; `world-edit.begin/accepted/conflict/rejected/applied/snapshot` | `src/worldproject/*` (existing) | Existing fields per emitter; local only; C01 generalizes into kernel where appropriate |
| `collab.presence.changed`, `collab.cursor.sampled`, `collab.cursor.expired`, `collab.conflict.opened`, `collab.conflict.resolved` | Specified `live-collaboration.md:28-60` (not implemented) | session/client/resource/revision/sequence IDs, cursor coordinate/visibility, conflict authors/revisions; C11 must implement or amend spec. |
| `network.room.registered`, `network.connect.stage`, `network.connection-state.changed`, `network.client.snapshot.received/gap/applied`, `network.ice.path`, `network.session.health`, `network.server.local-gameplay-ready`, `admin.access.granted/rejected/changed`, `server.tick.rate` | `src/network/*` (existing) | Existing network event fields (`src/network/network-events.h:1-143`, server/packet handlers); reused by C10/C11/C12/C13 |
| `scenario.started`, `scenario.step`, `scenario.assert`, `scenario.finished`, `agent.command.request/accepted/dispatched/applied/failed`, `input.normalized` | `devscripts/dev-loop.py`, runtime command owners; contract `canonical-jsonl.md:88-105` | **Already implemented in current dev-loop.py:7908-7930,8535-8585:** scenario.assert persists scenario_id/assertion_index/assertion_id (+assertion_id_generated)/type/scope/passed/expected/actual/tolerance/experiment_boundary/matched_event_refs; scenario.finished persists passed/verdict/assertions_evaluated/failure_kind/first_failed_assertion(+id)/assertion_count/events_path/journal_paths. Remaining C14 gaps are creative scenarios/fixtures, proof_grade enforcement, assertion-operator mutation coverage, and suite/badconn reuse — extend without renaming. |
| `performance.fps`, `performance.benchmark.summary`, `performance.frame-slice`, `server.tick.rate`, `game.generation.activated`, `game.hotness.summary`, `dev-loop.game-generation.ready/failed`, `process.crash` | `src/perf/perf.cpp`, server, host-runtime, dev-loop, crash-handler (existing) | Existing fields; C14 creative perf harness consumes/extends; proof must include workload/hardware/percentiles |

---

## 15. Positive assertions (A-*)

Every assertion below persists `assertion_id`, observed data, expected data,
comparison, tolerance (null = exact) and tolerance justification, time window,
and failure behavior into `scenario.assert` (and `scenario.finished` terminal
verdict), with `matched_event_refs` pointing to canonical journal records.
"State" assertions must independently read resulting state (file/journal/
query/decoded output), not just the success event. Numeric tolerances are
provisional until owner config in C04/C14; rationale is stated.

| ID | Observed → expected (comparison) | Tolerance / justification | Time window | Failure behavior |
|---|---|---|---|---|
| A-OP-01 | Same operation submitted via console, Lua and remote/GUI → identical canonical state hash, revision and owner-domain events; state read independently | exact hash/revision equality | until op ack + one journal flush | scenario fail; mismatch operation_id list; block slice |
| A-OP-02 | Duplicate operation_id/idempotency key submitted twice → second rejected, state/revision/hash unchanged, exactly one applied | exact count/state | after first ack through duplicate response | fail; report duplicate_applied prohibited event |
| A-OP-03 | Stale base_revision submission → rejected/conflict preserving draft, current revision unchanged | exact | at validation response | fail; stale silent apply is blocker |
| A-OP-04 | Transaction/batch containing one invalid op → atomic rollback, before hash/revision intact, no partial domain events/state | exact | transaction boundary | fail; record partial state |
| A-OP-05 | After acknowledged durable op + process restart/reopen → revision/hash/state restored, journal+snapshot consistent, no lost op | exact | restart/reopen + journal flush window | fail; blocker data-loss |
| A-OP-06 | Undo then redo of requester's op → after-undo state equals inverse, after-redo equals pre-undo, history contains both, no prior history erased | exact state/hash/history ids | immediate after each ack + reopen | fail; report history/state |
| A-REG-01 | `functions list [filter]` / `functions describe <name>` → exact metadata fields (name/namespace/source/description/args/types/defaults/permissions/side effects/reversibility/events/examples/context/remote-safe) for known entries | exact strings/sets | query window | fail; missing/extra field list |
| A-REG-02 | Startup/CI registry validator over all entries/bindings → zero undocumented bindings, zero stale entries, zero missing declared events, duplicate names fail | exact counts | validation run | fail; validator must itself be mutation-tested |
| A-REG-03 | Remote discovery query under low-permission principal → exact allowed set only; non-remote-safe/private entries absent | exact set | query response | fail; security blocker |
| A-REG-04 | Denied capability call → `creative.capability.denied`/`luau.api.denied` with principal/capability/context/reason; no state side effect | exact event+state | call attempt | fail; unauthorized side effect blocker |
| A-LUA-01 | Lua-authored editor panel/app edits real project object via UI events → persistent state change, operation/domain/event + rendered panel visible; reopen retains | exact hash/id | one session + reopen | fail; UI/event evidence required |
| A-LUA-02 | Simulated pointer/keyboard/controller/drag-drop events hit intended widget/focus/scroll/clip region → exact action target; no neighboring widget change | exact target IDs; pixel hit tolerance 1 px (integer UI coordinates) | one displayed frame per input | fail; wrong-target diff |
| A-LUA-03 | Scripts in world/editor/client/scratchpad contexts attempt io/os/debug/require/dofile/loadfile/filesystem/network escapes → denied events, no output/side effect/crash | exact, every path | per attempt | security blocker |
| A-LUA-04 | Invalid script edit in multi-script batch → only that candidate rejected with file/line error, peers/active last-good remain, activation latency measured | latency target ≤1 s where practical (timer ms); exact hashes | from save/detect to reject/activate | fail if whole batch rejected or last-good lost |
| A-LUA-05 | Hot reload with declared preserved/migrated state + pending host job → state per declaration, job completes or is rejected before generation unload, no post-unload callback | exact state/job IDs; zero callbacks after unload | generation swap + job completion | fail; blocker |
| A-LUA-06 | Defined Lua panel/effect/workflow change saved and reloaded → build_id unchanged, script hash changed, new visible result within target latency | exact build id/hash; latency ≤1 s where practical | save→first effect | fail if C++ rebuild required |
| A-GUI-01 | Window/widget layout/focus/drag/resize/snap/selection edits → stored geometry/state matches expected; selection matches receiving control | geometry exact integer or ≤1 px rounding; state exact | after each input + reopen | fail; record actual/expected rects/ids |
| A-GUI-02 | File dialog/drop import (valid/cancel/corrupt) → preview/placement only for valid, selected project-scoped copy/reference recorded, cancel/failure preserves prior state, no arbitrary path access | exact path/scope/state | interaction | fail; security if out-of-scope read |
| A-GUI-03 | UTF-8 input/clipboard/notification roundtrip (e.g. Russian/Japanese/emoji ranges as supported) → exact codepoints/rendered glyph presence/notification event; no truncation | exact string equality | input→render/notification | fail; list codepoint diffs |
| A-REND-01 | PostFX/effect layer stack renders reference scene → decoded/preview pixels match expected effect result within tolerance | per-channel ≤2/255 at 8-bit for deterministic shader route; justify quantization/AA; stronger exact for integer masks | rendered frame(s) | fail with pixel diff stats |
| A-REND-02 | Same project frame rendered in preview and export → pixel/image match within export codec tolerance | lossless route ≤2/255; lossy codec tolerance per codec/bitrate declared and justified | matched project timestamps | fail; mismatched frame list |
| A-REND-03 | Render-target/lighting/shadow/readback state → expected texture/depth/light contributed; no GL error; resource freed on close | exact dimensions/IDs; numeric lighting tolerance declared | frame + close | fail; GPU error log |
| A-REND-04 | Scene/object/component query after mutation → exact matching entity IDs/properties from authoritative state; stale IDs absent | exact sets/values | query after commit | fail; stale/missing diff |
| A-KF-01 | Create keyframe on camera at requested time/value/interp → stored project/camera/property/time/value/mode/revision and `creative.keyframe.created` all match | time exact rational; value exact or 1e-6 relative for floats (single-precision/JSON roundtrip) | operation ack | fail; expected vs actual field |
| A-KF-02 | Evaluate property at key times and between keys → exact at key times, interpolation result matches named curve/easing | value exact at keys; relative 1e-6 for linear/Bezier evaluation tolerance (float math) | sampled times across intervals | fail; list times/deltas |
| A-KF-03 | Attempt unsupported type/interpolation pair → rejected with reason, no coercion/state change | exact | edit attempt | fail; capability matrix mismatch |
| A-KF-04 | Curve edit/move/delete/copy/paste changes control points/time/value/evaluation and emits operations; undo restores | time rational exact; value 1e-6 relative | edit sequence | fail |
| A-KF-05 | Undo/redo keyframe operation → exact keyframe set/value/interp/revision history restored; author scoping respected | exact | after each undo/redo | fail |
| A-KF-06 | Save/reopen and replicate keyframe project → identical canonical hash and evaluation samples; ordering/id unaffected | exact hash; eval 1e-6 relative | reopen + remote apply | fail |
| A-TIME-01 | Rational conversions across source tick/timeline/presentation/audio sample/output frame/animation → exact rational identities and ordering, no accumulated drift | exact integer/rational equality | conversion suite | fail on any drift |
| A-TIME-02 | 60 Hz source sampled for 24/60/120/240/custom fps outputs → exact source-time/frame mapping and frame counts per rational rate; no duplicate/skipped time mapping | exact rational / exact frame count | full synthetic range | fail |
| A-TIME-03 | Reference case: 100% until 4.0 s, linear to 0% at 4.5 s → source advance exactly 0.25 s over interval; evaluation at boundaries matches | exact rational 0.25; float integration tolerance 1e-6 s if numerically integrated (justify) | 0–4.5 s reference segment | fail; report actual advance/curve |
| A-TIME-04 | Speed ramp/wait/freeze/reverse/remap/ripple then configured catch-up/instant catch-up → matches target timeline/source alignment and anchored event times, source footage preserved | event/source positions exact rational; stated catch-up tolerance per mode (config) | segment + post-catch-up | fail |
| A-TIME-05 | Discrete recorded events under fractional output sampling → each fires exactly once at exact recorded time/boundary, correct order; continuous properties interpolate | exact count/order/time | full replay render | fail |
| A-CAM-01 | Create/select independent camera → new camera ID/state exists, recorded player camera unchanged; operation/event | exact IDs | edit + reopen | fail |
| A-CAM-02 | Keyframe camera position/orientation/roll/FOV; evaluate across full range → matches keys/interpolation, no axis singularity/spin artifacts, quaternion continuity | pos 1e-4 world units; rotation 1e-4 rad; FOV 0.01 deg (float/interp rationale; configurable) | keyed range | fail |
| A-CAM-03 | Fly-camera control + object tracking with offsets over specified range → camera pose follows target+offset within tolerance; auto-track covers range; tracked target identity correct | tracking positional error threshold per spec/config; declared tolerance e.g. ≤0.05 m after smoothing (justify) | tracking interval samples | fail |
| A-CAM-04 | Tracking + animated camera position coexist → composed pose matches expected and recorded camera/source replay hash unchanged | pose tolerance as A-CAM-02; source hash exact | session + export | fail |
| A-REC-01 | 60–120 s recording capture summary/events → every prompt §24 category either present with counts/IDs or explicitly listed unsupported with reason; no silent missing | exact category set vs matrix | whole recording | fail; missing category list |
| A-REC-02 | Actor/object/effect/projectile/particle/HUD stable identities across spawn/lifetime/despawn/respawn → IDs consistent in captured frames/events | exact IDs | recorded session | fail |
| A-REC-03 | Playback reconstruction at sampled ticks → sampled state (transforms/poses/effects/audio event times/camera/HUD) matches recorded values | positions ≤1e-4 units; rotations ≤1e-4 rad; times exact tick; justify float/compression; audio event tick exact | sampled ticks + event boundaries | fail |
| A-REC-04 | Long recording > ring duration via incremental write/read index → bounded memory (configured cap), complete ticks/events, no dropped frames, measurable throughput | memory cap configured; tick continuity exact | full long recording | fail; resource exceedance |
| A-REC-05 | Mutate/remove source replay/asset/config after reference → load/playback/export emits missing/hash rejection, does not silently substitute, project stays recoverable | exact hash/state | open/export attempt | fail; silent substitution blocker |
| A-RWE-01 | After override/insert/keyframe/edit/export operations, source replay file bytes/SHA-256 unchanged; creative project revision changes instead | exact SHA-256 | session + reopen | fail; blocker |
| A-RWE-02 | Override one recorded actor transform, one effect/projectile/tracer/damage number/HUD visibility/position, material/light/particle where supported → evaluated preview/export state matches override target/time/value; events identify stable entity ID | exact IDs/times; transform≤1e-4; color/material exact/numeric per channel ≤1/255 | sampled ticks + reopen | fail |
| A-RWE-03 | Insert new object/light/image into recorded world project → exists in preview/export at transform/time with asset ref, persisted/reopened/replicated | exact ID/asset hash; transform tolerance as A-RWE-02 | edit→export→reopen | fail |
| A-RWE-04 | Save/reopen/export overridden project → canonical state hash identical and decoded frame at sampled time matches preview within A-REND-02 tolerance; base replay still unchanged | hash exact; pixel tolerance per A-REND-02 | reopen/export | fail |
| A-VID-01 | Create→Video→New project (default + custom name/ISO-8601/resolution/fps, one-click OK) → project ID/schema/revision/hash/settings/name match, stored locally, visible opened workspace/events | exact name pattern (ISO-8601 UTC prefix + editable label), resolution/fps defaults 1920×1080/60 | creation flow | fail; missing default/extra wizard |
| A-VID-02 | Import recorded replay + music/media (valid, missing, corrupt) → hash/duration/source verified, imported/placed or actionable error, source untouched | exact SHA-256/duration ms within decoder tolerance 1 frame/1 sample; error reason nonempty | import flow | fail; silent substitution/accept corrupt |
| A-VID-03 | Timeline interactions: zoom/scrub/play, M marker, trim/split/move, multi-track, overlays/text/transitions/adjustment/effects/camera/world/audio tracks → state/events/timestamps/history match selection; wrong-selection/rejected edit changes no neighbor | times exact rational/project ms; visual state exact IDs; marker at visible playhead exact frame/tick | each interaction + reopen | fail |
| A-VID-04 | Music import waveform/BPM/manual+auto beat grid/lyric markers/snap → annotations/timestamps shared project clock; snapped cut/beat/keyframe identical project timestamp within audio sample/frame tolerance | beat placement ≤1 output sample per DAW spec; timeline time exact rational; audio alignment ≤1 frame + 1 buffer quantum over export | analysis/edit/export | fail |
| A-VID-05 | Save/reopen project with edits → identical revision/hash/clips/tracks/markers/keyframes/text/effects/annotations; missing source identified/relinked without losing edit | exact hash for state; missing-event exact | reopen/relink | fail |
| A-VID-06 | Example 10 s 1080p60 export: two replay ranges in sequence, beat-snapped cut, FOV keyframes, title over second range, music; decode output → exactly 600 frames at 60 fps, duration 10 s within 1 output frame, audio aligned within 1 output frame and 1 audio buffer quantum, visible cuts/title/FOV/music match preview | frame count exact; duration/audio tolerance stated (container/encoder padding documented separately); pixel tolerance A-REND-02 | full export + full decode | fail; never mark valid |
| A-AUD-01 | Import valid/corrupt samples across supported format inventory → probed codec/rate/channels/duration/source hash preserved; unsupported/corrupt explicit error, no silent wrong decode | sample rate/channels exact; duration ≤2 samples/format padding; hash exact | import | fail |
| A-AUD-02 | Waveform/BPM/beat grid on generated click track + real song → waveform peaks match PCM within peak quantization; BPM/phase/confidence/refinement match expected; click-track beat error ≤1 output sample | peak ≤1 LSB; beat ≤1 sample on synthetic click track per DAW spec; real-song tolerance/confidence reported | full song analysis | fail |
| A-AUD-03 | Reuse a saved annotation asset in another project referencing same audio hash → identical tempo segments/beat/lyric times map to same sample positions; version/id/provenance retained | exact rational/annotation positions; audio hash exact | save/reopen/cross-project | fail |
| A-AUD-04 | Export WAV and approved MP3 (e.g. 128 kbps CBR) → full decode validates format/rate/channels/duration; decoded duration differs from arrangement only by documented encoder padding; output hash logged | WAV duration exact sample count; MP3 padding per encoder spec; bitrate exact | export+decode | fail |
| A-AUD-05 | Volume/fade/automation/speed/pitch/resample/effect edit → decoded PCM matches expected gain/curve/time-stretch result within numerical/DSP tolerance (e.g. ≤0.001 relative or -60 dB where justified) | tolerance per processor documented; timing sample-exact for non-time-stretch | processed segment | fail |
| A-FX-01 | Effect stack on multiple layers with adjustment layer → evaluated pixels match per-layer order/multiplicity; adjustment affects layers below only, above unaffected | pixel tolerance A-REND-01 | rendered frames | fail |
| A-FX-02 | Add simple new effect definition via registry/Lua (no C++ build) → build_id unchanged, effect renders expected pixels, metadata discoverable | build id exact; pixel tolerance A-REND-01 | save→render | fail if C++ rebuild required |
| A-FX-03 | Same effect stack/keyframes preview vs export → pixels match within codec tolerance; parameters/revision hash equal | A-REND-02 tolerance | matched frame sample | fail |
| A-FX-04 | Malformed/untrusted shader or Lua effect attempts hang/escape/oversize → rejected/bounded error event, no crash/state corruption, prior output preserved | timeout/memory cap configured; exact denial | attempt | security blocker |
| A-EXP-01 | Export settings/output (resolution/fps/codec/bitrate/scaling/output location default/previous/custom) → resulting container/stream metadata/frame count/duration/SHA-256 matches requested | frame count exact; metadata exact; duration ≤1 output frame plus documented encoder padding | full export | fail |
| A-EXP-02 | Full decode of every exported audio/video stream → zero decode errors; completion/validated emitted only after decode | exact zero errors; exit-code-only never sufficient | validation step | fail; invalid marked valid blocker |
| A-EXP-03 | Long export in background while editing/playing → render progress bounded/interactive input remains responsive; events progress/complete/fail and UI notification | input visible feedback ≤1 displayed frame; integrated perf budgets §20 | export concurrent workload | fail; emit/assert perf budget |
| A-EXP-04 | Success notification clicked/action invoked → opens containing folder with output file selected (or documented file open), path equals actual validated output; failed/partial does not offer success action | exact path; action result boolean/event | completion interaction | fail |
| A-EXP-05 | Portable project export/package (and embedded/accompanying editable data where supported) reimported on clean project/version context → project state/edits/effects/assets/schema versions reconstruct; hash/eval equal; missing/unsupported version/asset explicit | canonical project hash exact; assets verified SHA-256; pixel/time tolerance where re-render | export→clean reimport | fail |
| A-NET-01 | Network disabled/offline mode: create/edit/save/reopen project + autosave/history/export local → success with zero external registration/outbound dependency; no coordinator/auth network needed | exact events/no external calls (negative) | offline session | fail; blocker local-first |
| A-NET-02 | Private mode: authorized join/room code/password/approval/permissions, unauthorized/wrong code/revoked principal attempts → allowed operations succeed, unauthorized denied/no project/history leak | exact permission matrix/events | join/edit attempts | security fail |
| A-NET-03 | Public mode discovery/join policy → only published/permitted projects/history/assets visible; unrelated local projects/private files absent; permission boundary holds | exact visibility set | discovery/join attempts | security fail |
| A-NET-04 | Dashboard/console query during activity/transfers/queue → fields (clients/projects/authority/revisions/sync/ops/history/requests/transfers/bytes/progress/rate/priority/status/retry/integrity/failure/bandwidth/latency/queue backlog/Hz) match authoritative journals/state; controls respect local vs server permission | exact IDs/values; progress/rate sampled tolerance defined; counts exact | live snapshot window | fail; stale incorrect dashboard |
| A-ASSET-01 | Import same content twice + reference/register/missing detection → one SHA-256 asset record, dedupe/cache reuse, project refs/manifest exact, provenance/license recorded; identical bytes transferred once | hash/size exact; duplicate transfer count 0 | import sequence | fail |
| A-ASSET-02 | Interrupt chunked transfer mid-way, resume after reconnect/restart → resumes from verified offset, completes exact bytes/hash, no corruption/duplicate chunks; progress monotonic | byte counts exact; final hash exact | interruption/resume lifecycle | fail |
| A-ASSET-03 | Corrupt transferred bytes/hash mismatch → hash_rejected, asset quarantined/not available, no project/export silently consumes it; retry/source fallback possible | exact hash mismatch/event | transfer verify | security/data fail |
| A-ASSET-04 | Apply quota/bandwidth/priority controls/requests within permissions → measured rate/size limits respected; unauthorized priority change denied/request created; local vs server control distinguished | rate/bytes measured with declared sampling tolerance e.g. ±10% over steady window (network scheduling); quota exact cumulative | transfer window | fail |
| A-ASSET-05 | Partial sync with placeholder/proxy media → timeline/project opens/edits with explicit partial state, placeholder events, proxy preview marked; full sync only after verified assets; no project claims complete | exact state/event flags; manifest comparison | open/edit/sync progression | fail; partial-as-full blocker |
| A-CANON-01 | Fully synced clients at same project revision → `canonical_revision_A==B`, `canonical_project_hash_A==B`, `required_asset_manifest_A==B`, missing required ops A/B=0, unverified required assets A/B=0, duplicate_applied_ops=0 | exact equality/zero counts | after sync settled window | fail; divergence blocker |
| A-CANON-02 | Disconnect/application restart then reconnect → durable local mirror retains accepted ops/snapshot/assets; missing ops replayed/snapshot applied; convergence equations hold | exact hashes/counts; durability survival exact | disconnect/restart/reconnect cycle | fail data-loss |
| A-CANON-03 | Change local view (camera/playhead/selection/zoom/playback/layout/cursor) → canonical project hash/revision unchanged; view not in journal as durable ops/canon | exact canonical hash; absence of durable op events | view interactions | fail if view enters canon |
| A-CANON-04 | Fork project/branch → new project/branch ID/history parent provenance created; parent canon revision/hash unchanged; both forks independent edits | exact IDs/hashes | fork then edit both | fail if parent mutated |
| A-CANON-05 | Create history notes/comments/decisions/request links/fork/asset provenance, query/index/compact/reopen → exact records retained/searchable; server activity stream separate from project history | exact fields/IDs; retained counts after compaction | create→reopen→compact | fail missing/lost |
| A-ORDER-01 | Two clients edit independent properties and same property concurrently → independent edits merge; both same-property ops accepted in server order, canonical value = last accepted, both remain in history; all mirrors converge | exact server_seq/order/final value/hashes | concurrent burst settle | fail |
| A-ORDER-02 | Same-property conflict requiring resolution → conflict event/UI identifies both authors/base/proposed/revision; reapply/discard/fork options preserve both drafts; host/admin permission enforced | exact IDs/revisions; no draft lost | conflict resolution flow | fail |
| A-ORDER-03 | Replayed/duplicate operation IDs, duplicate packets, delayed old ops → rejected/no double apply; one canonical state | exact applied count | fault/replay window | fail |
| A-ORDER-04 | Operation with stale base/revision precondition failure → rejected/conflict preserves submitted draft/revision, no overwrite of newer work | exact revision/draft presence | attempt | fail |
| A-PRES-01 | Opt-in presence transitions (editor/project/branch/selection/camera/timeline/playback) → presence events expose only permitted fields, accurate/current, cleared on leave/hide; private/unrelated data absent | exact fields set; state timestamp freshness bound (e.g. one event-driven transition, no stale > configured TTL) | transitions + TTL | fail privacy/staleness |
| A-PRES-02 | Cursor updates at 60 Hz/1 Hz configured, dropped reordered packets → interpolation bounded, stale cursor expires at TTL, hide disables fields; cursor never mutates durable project | configured rate tolerance; expiry TTL exact per timer; canonical hash unchanged | cursor streaming window | fail |
| A-PRES-03 | Follow another participant's view then stop → followed view tracks permitted presence/state, stop returns control, canon/revision/hash unchanged; no unrelated desktop/files exposed | view state match; canon hash exact; privacy negative | follow session | fail |
| A-AUTH-01 | Permission matrix across host/admin/editor/observer/AI/guest/unauthorized principals and operations/assets/requests → allowed succeeds with principal+capability recorded, forbidden rejected with denial event and no state change | exact decision matrix | each attempt | security blocker |
| A-AUTH-02 | User B requests deletion of A's clip → durable request with all required fields/owner notification aggregate; A approve/reject/clarify/alternative/fork actions produce corresponding events/state; deletion only on approval/tombstone | exact fields/IDs/state | request lifecycle | fail missing field/early apply |
| A-AUTH-03 | Request accepted after project revision changed/stale/expired → revalidated against current revision; stale/expired rejected or refreshed per policy, no blind apply; no permanent deadlock from absent creator (escalation/admin policy) | exact revision/revalidation events | delayed resolution window | fail |
| A-AUTH-04 | Deletion approval creates tombstone and permissioned restore recovers; delegation/revocation changes take effect at accepted-operation boundary; irreversible shared deletion disallowed/needs explicit decision | exact state/policy boundary | admin/delegation flow | fail |
| A-UNDO-01 | Prompt 4-op sequence Admin camera, Friend music, Admin FOV, Friend marker; Admin Ctrl+Z twice → ops 3 and 1 undone (state/history events), ops 2 and 4 still present; Friend undo affects only Friend's latest | exact op IDs/state/history | sequence + each undo | fail; blocker if wrong author/lost work |
| A-UNDO-02 | Undo whose inverse precondition/dependency conflicts or needs approval → conflict/request event, no silent destruction of subsequent participant work, draft/history preserved | exact conflict/request/state | conflict undo sequence | fail |
| A-UNDO-03 | Undo eligibility after disconnect/reconnect/autosave/reopen/fork → documented semantics exact (eligible own latest eligible op per branch/session rules), observable undo/redo, history unbroken | exact op IDs/state | cycle tests | fail |
| A-REQ-01 | Create multiple request types (deletion/permission/server access/transfer priority/asset/destructive/script/conflict/admin) → durable schema_version/IDs/timestamps (UTC ISO-8601, age computable)/all fields/status/response history survive restart; queue exposes all fields including required authorization/dependencies/current age/response history | exact fields/IDs/count/schema_version; age computed from timestamp within declared clock tolerance | create/resolve/restart/delayed query | fail missing field/lost request |
| A-REQ-02 | 3 new requests → aggregated notification "3 new requests"/equivalent opens queue; no intrusive individual dialogs per action; reading/expiring updates aggregate | exact notification count/action | notification window | fail |
| A-REQ-03 | Policy engine auto-approval for pre-authorized classes → allowed class approved with auto policy record; non-authorized destructive/privileged class not auto-approved | exact policy decisions | policy matrix | fail |
| A-REQ-04 | Request TTL expiry/stale revalidation/abandoned creator → expired event/cleanup, admin escalation prevents permanent maintenance block, accepted delayed request revalidated first | exact states/events | expiry + delayed resolution | fail |
| A-PERM-01 | Untrusted script/project/effect attempts OS/file/network/API escape in every context → default-deny denial events/no side effect/crash; explicit capabilities only permitted | exact denial/no-effect | each attack | security blocker |
| A-PERM-02 | Path traversal/symlink/zip-archive bomb/malformed project asset/manifest inputs → rejected with reason, no out-of-project read/write/unbounded expansion/crash | exact out-of-scope access zero; memory/file caps configured | adversarial fixtures | security blocker |
| A-PERM-03 | Receive Lua script/asset/project → transfer event only, no execution; explicit inspect/edit/authorize-local/execute/server-op/replicate steps each observable; unauthorized execution denied | exact stage events/no auto-run | receive→attempt execute→authorize→execute | security blocker |
| A-PERM-04 | Quota/rate limits/malformed input across script/operation/asset/shader → bounded rejection/degradation with denial/limit events, process alive and degradation documented | configured limit exact; no unbounded CPU/memory/time | stress window | fail hang/leak |
| A-DUR-01 | Kill process/crash during save/op journal/asset write or simulate interrupted write → on restart last valid revision/state recovered (`creative.project.restored`), no corruption, acknowledged durable op present | exact hash/ack set | kill + restart | data-loss blocker |
| A-DUR-02 | Disconnect/edit/follow policy/reconnect → missing ops detected and replayed or validated snapshot applied; canonical convergence equations hold; no silent lost edit | exact hashes/counts | disconnect/reconnect | fail |
| A-DUR-03 | Host clean shutdown/crash with durable mirror + eligible successor → authority transfer with monotonic epoch, accepted-op durability, missing asset recovery/placeholders; successor canonical state verified | exact epoch/op log/hash | shutdown/crash→migration | fail |
| A-DUR-04 | Old/stale host reconnects or attempts authoritative op after migration → `creative.host.stale_rejected`, no canon mutation, old host relinquishes/syncs as mirror | exact epoch/hash/no apply | rejoin window | fail split-brain |
| A-DUR-05 | Network partition between hosts/participants → no two conflicting canonical authorities accept ops; writes restricted or explicit fork per documented guarantee; events explain state; after heal chosen authority/fork reconciles | exact authority count ≤1; op sets/hashes match declared outcomes | partition + heal | fail if two authorities/lost acknowledged op |
| A-EVT-01 | Sample canonical events in journals → required envelope fields present, per-instance identity correct, in-journal order by seq/byte offsets, matched_event_refs resolve to actual records | exact schema/offset validity | all recorded run | fail invalid record |
| A-EVT-02 | Deliberately break a prohibited behavior (e.g. hash check) → dedicated prohibited detection event/assertion fires; absence of generic error is not the detector; restore passes | exact expected prohibited event present | mutation window | fail if undetected |
| A-EVT-03 | Each scenario/event contract field/emitter/order/multiplicity/bounds verified against schema/actual events → matches required/optional/conditions (required present, prohibited absent, bounded counts) | exact field set/types; numeric bounds exact/declared | scenario run | fail contract mismatch |
| A-TEST-01 | Extend existing paired positive/negative fixture suite for every assertion operator including current event_sequence/event_fields_equal/event_causal_link/event_field_approx_equals/where/scope=experiment and caller assertion_id/proof_grade behavior → correct pass/fail, expected/actual/assertion_id(+generated flag)/tolerance/experiment_boundary/matched_event_refs persisted (already implemented fields verified, not re-invented) | exact verdict/tolerance; fixture values exact | fixture suite | fail any operator gap |
| A-TEST-02 | Reuse existing `devscripts/rl-regression.py --suite <manifest> --run/--compare/--record` with new creative suite manifests under `devscripts/scenarios/suites/` (existing runner already reports per-scenario verdict PASS/FAIL/INCONCLUSIVE/UNSTABLE/REGRESSION/status JSON) → pinned build/run/journals, no false PASS on missing/unevaluated assertions; extend docs/naming only if needed | exact verdicts | suite run | fail missing/ambiguous verdict or parallel second suite runner |
| A-TEST-03 | Intentional mutation per critical behavior → specific expected assertion fails for intended reason, actual result/evidence recorded, implementation restored and test passes | exact rejecting assertion ID/expected-vs-actual reason | mutation cycle | fail unrelated crash-only or still pass |
| A-TEST-04 | Reuse existing `badconn` presets/commands for latency/jitter/loss/reorder/blackout plus minimal added test hooks/orchestration for duplicate/bandwidth cap/host crash/partition/migration; fault suite across listed modes → each produces documented expected outcome (success/deny/retry/fork/convergence/no impossible guarantee), deterministic repeat | exact expected classification/counts | fault run | fail mismatch or parallel unintegrated simulator |
| A-PERF-01 | Named workload/hardware input→visible feedback samples → p50/p95/p99/max within ≤1 displayed frame target | 1 frame at configured refresh; sample distribution reported | measured interactive session | fail; record distribution/hardware |
| A-PERF-02 | Timeline cached scrub/marker/keyframe ordinary ops → latency distribution target ≤16.7 ms where practical; report workload/layers/effects/hardware | p50/p95/p99/max ms, failures counted | named workload | fail if budget exceeded without documented reason |
| A-PERF-03 | External save/edit→detect→validate→activate/reject Lua app/script → latency distribution target ≤1 s where practical; build id unchanged | ms percentiles; target threshold | reload cycles | fail |
| A-PERF-04 | Concurrent export/transfer/autosave workload → GUI stays responsive, background work non-blocking, idle CPU/memory low/stable, integrated studio budgets (every client frame ≤4.167 ms, ≥99.99% server ticks ≤16.667 ms, zero hard snapshot timeouts or stalls >100 ms) | per-sample budgets; percentile 99.99; zero hard timeouts; hardware/workload named | declared acceptance workload | fail; emit owner budget_exceeded |
| A-GATE-01 | Gate 1 single-user visible demo steps (open app, start local/offline server, **record gameplay via record_start/stop or recent clip**, navigate Creative dashboard/My Creations → Create, run functions discovery, create video project, import recording, scrub, play, markers M, import music, edit keyframes, create cameras, add effects, modify recorded objects, undo, redo, save, reopen, render, open exported video) → each visible step correlated with required structured events/assertions/state checks (incl `replay.record.started/stopped`) | exact step coverage; events/assertions referenced | full recorded demo run | fail missing visible/internal correlation |
| A-GATE-02 | Gate 1 multiplayer visible demo steps (join private/public server, shared projects, asset acquisition/transfer queue, independent navigation, follow, simultaneous edits, shared history, destructive request approve/reject, author undo, disconnect/reconnect, interrupted transfer recovery, fork, host migration when implemented) → each visible step correlated with events/assertions | exact step coverage/negative checks | multi-client run | fail |
| A-GATE-03 | Gate 2 owner personal real video projects protocol → creation time/wait/failures/unexpected behaviors/external software operations/repetitive actions/unautomatable repetitions/C++ rebuilds/Lua reloads/lost edits/collab/export failures/missing capabilities recorded; explicit owner acceptance verdict, automated evidence cannot pass Gate 2 | exact metrics no invention; verdict owner-only | real projects over time | fail/self-claim = process violation |
| A-NET-05 | Dashboard/transfer-control actions pause/resume/cancel/prioritize/deprioritize/inspect/retry within permissions → local controls affect only local client view/transfer, server-wide controls affect shared transfer/scheduler with `creative.asset.transfer_controlled`/state change; unauthorized shared priority/action denied or creates durable request; controls match authoritative dashboard fields | exact action scope/permission/state; event IDs exact | control action + next progress/status window | fail if local overrides server/shared without authority or unauthorized control applied |
| A-NET-06 | Transport authentication/encryption policy: tampered, replayed, duplicated or unauthenticated packets/peer joins are rejected with denial/audit events and zero authoritative state change; any encrypted transport policy that is enabled is verified (key exchange/identity/rotation) or the gap is explicitly recorded owner decision/blocker | exact zero accepted tampered/replayed packets; crypto verification per chosen policy | tamper/replay/join attempts across session | security blocker if accepted or if "encrypted" claimed without implementation/decision |
| A-ASSET-06 | Auto-download policy for small/large assets under varied storage/connection/preferences/project importance/data-limit/cache/security contexts → auto-downloads only allowed policy cases; otherwise confirmation shows file identity, size, destination storage, source, expected storage consumption, project, alternatives and records decision; user preference overrides threshold (10 MB is initial default not sole criterion) | exact policy decision/event fields; threshold/preference values exact; displayed fields complete | import/open referencing missing asset + response | fail silent large download, missing required confirmation info, or hardcoded-only-size decision |
| A-ASSET-07 | GC/quota/retention run over referenced/unreferenced/retention-held assets → referenced and retention-held assets never deleted; unreferenced eligible assets deleted with `creative.asset.gc_completed` counts/bytes/quota after; quota enforcement respects limits; provenance/license survives retained records | exact asset ID sets/byte counts/quota | GC run + post-query | fail referenced/retained deletion, missing GC event, or quota bypass |
| A-ORDER-05 | Raise concern/dispute on specific operation/object then resolve/dismiss → durable record author/reason/target/status/resolution/history/notification; visible to authorized participants; never silently discarded | exact IDs/state/history/timestamps | create→notify→resolve→reopen | fail discarded/unlinked concern or missing notification/history |
| A-ORDER-06 | Optional temporary advisory lock acquire/renew/release/expire/reject under TTL/permission/scope → events/state exact; expired/unauthorized lock never blocks accepted operations indefinitely or grants authority; stale-lock contention handled per policy | TTL exact per clock/ticks tolerance declared; state/events exact | lock lifecycle + concurrent edit attempt | fail expired/unauthorized lock blocks forever or silently overrides authorization |
| A-CANON-06 | Optional longer-term branch compare/merge/reconciliation: if implemented, compare reports exact object/property/revision differences, explicit merge preserves parent provenance/canon rules/conflicts/drafts without silent loss; if not implemented, owner-approved deferral is recorded and no merge is claimed | exact diff/merge/conflict IDs/hashes; explicit deferral record | compare/merge scenario or decision review | fail silent loss/parent mutation or unrecorded absence claimed complete |
| A-FX-05 | Effect roster coverage matrix for every prompt §29 effect (monochrome, invert, saturation, contrast, brightness, gamma, chromatic aberration, motion blur, depth of field, fisheye,FOV, resolution/stretch/crop/scale, transitions, image/text/GIF overlays, masks, adjustment layers, dynamic lighting, custom procedural) → each renders reference result or has explicit owner-approved unsupported/out-of-scope record with reason; adjustment layer affects below only; motion blur/DOF use declared temporal/depth inputs | reference pixel comparisons per effect tolerance A-REND-01; coverage list exact | effect matrix render run | fail missing effect without explicit decision or preview/export mismatch |
| A-KF-07 | Custom Lua-defined interpolation registered for a property type → validated/sandboxed/deterministic evaluation matches reference samples/derivative continuity per contract, serializes/reopens/replicates identically; unsupported/escaping/erroring callback rejected with reason/no state corruption | value 1e-6 relative or declared contract tolerance; exact rejection/hash | edit/eval/save/reopen/replicate/reject attempts | fail nondeterminism/sandbox escape or unsupported function accepted |
| A-PERM-05 | Spoofed principal/replayed operation/tampered peer packet/unauthorized sender attempts → authenticated principal required and rejection/audit event emitted, zero authoritative state change; untrusted peer cannot impersonate host/editor/AI principal | exact zero accepted spoof/replay; event IDs exact | each attack attempt | security blocker if identity/authorization bypassed |
| A-EXT-01 | External reuse table vs upstream evidence → each candidate exact repo/version/commit/files/symbols/license/algorithms/integration/notes/unknowns; no unverified claims stated as fact | exact citations/fields | document review | fail unsupported claim |
| A-EXT-02 | License/notices audit before/after dependency changes → third-party notices complete for bundled code/assets/binaries, no GPL-incompatible linking/copying; LGPL/MPL obligations recorded; unknown status explicit | exact file/link map; zero forbidden links | review/build link audit | fail violation/block |

---

## 16. Negative / prohibited event assertions

Prohibited behavior must be **independently observable** via dedicated events or
state checks (not merely "no error event"): a controlled mutation or fault must
make the named detector/assertion fail. Primary prohibited detection events are
the named failure/denial events + state assertions in §15. Key prohibited cases
(expanded from prompt §38):

1. Unauthorized operation accepted → `creative.operation.rejected` /
   `creative.capability.denied` required with principal/capability; absence of
   rejection on denied attempt is a failure (A-AUTH-01/02, A-PERM-01/03).
2. Duplicate/replayed operation applied → second `creative.operation.rejected`
   or detected duplicate_applied_ops count >0 (A-OP-02, A-ORDER-03).
3. Corrupted asset marked verified → `creative.asset.hash_rejected` expected;
   `transfer_completed/integrity_verified`/available forbidden (A-ASSET-03,
   A-EVT-02).
4. Asset accessed/transferred without permission → denial/no transfer events;
   state check no bytes/read (A-ASSET-04, A-AUTH-01).
5. Unexpected project divergence → `creative.project.diverged` / convergence
   mismatch counts (A-CANON-01/02, A-DUR-02/05).
6. Unexpected native crash → `process.crash` absent + process alive/exit
   clean check (A-PERM-04, A-LUA-03/05).
7. Invalid object reference → operation rejected invalid_target; state query
   proves no dangling ref (A-OP-01/A-REND-04/A-RWE-02).
8. Lost durable operation → acknowledged op missing after restart/reopen
   (`creative.operation.persisted`/state check) (A-OP-05, A-DUR-01).
9. Unexpected script execution → receipt/transfer produces no execution event
   (`creative.capability.called` absent, denial/authorization check) (A-PERM-03).
10. Unexpected source recording mutation → source replay SHA-256 changes or
    `creative.operation.applied` targets source recording (A-RWE-01, A-REC-05).
11. Unapproved destructive operation applied → no `creative.request.resolved`
    approval/revalidation, deletion state absent/tombstone not applied
    (A-AUTH-02/03, A-UNDO-02).
12. Stale host accepting authoritative operation → `creative.host.stale_rejected`
    expected; accepted/applied by stale epoch prohibited (A-DUR-04/05).
13. Render completion emitted for invalid/missing output → `creative.render.completed`/
    `video_editor.export.validated` forbidden when decode fails; `.failed`/
    `.invalid` required (A-EXP-02, A-VID-06, A-EVT-02).
14. Setup-only event satisfies experiment assertion / client journal substitutes
    for server journal → scoped assertion must fail on setup-only and reference
    resolved server path; prohibited in runner (A-TEST-01/02, A-EVT-01).
15. View/presence state applied as durable project mutation → canonical hash
    changes or durable op event appears; forbidden (A-CANON-03, A-PRES-02).
16. Conflict resolution deletes either draft / undo other author's op / history
    erased → draft/op presence and history assertions fail (A-ORDER-02,
    A-UNDO-01).
17. Partial sync claimed complete / unverified asset counted available → state/
    manifest distinctness assertion fails (A-ASSET-05, A-CANON-01).
18. Cross-project/private data revealed on public join → visibility/privacy
    assertion detects extra entry (A-NET-02/03, A-PRES-01/03).

19. Tampered/replayed/unauthenticated packet or spoofed principal accepted
    → auth/encryption denial/audit event + zero state change; claim of
    encryption without implementation/decision caught by A-NET-06/A-PERM-05.
20. Unauthorized transfer control/local control overrides server shared
    transfer or GC deletes referenced/retention-held asset →
    `creative.asset.transfer_controlled` denial/request + asset set assertions
    (A-NET-05, A-ASSET-07).
21. Large asset silently downloaded without policy/confirmation/display
    fields or preference/context decision → A-ASSET-06 fails.
22. Concern/dispute silently discarded, expired/unauthorized lock blocks
    accepted operation indefinitely → A-ORDER-05/06 fails.
23. Branch merge (when implemented) mutates parent/loses conflict/draft or
    absence is unrecorded/claimed implemented → A-CANON-06 fails.
24. Required effect missing from coverage matrix without explicit owner
    decision, or custom Lua interpolation nondeterministic/escaping →
    A-FX-05/A-KF-07 fail.

---

## 17. Regression tests (T-*)

Each test must record: stable test ID, requirement/capability IDs, initial state,
inputs, actions, expected events, prohibited events, expected state/assertions,
resource bounds, cleanup, reproducibility instructions (scenario file, pinned
build/generation/run/journal). Exact scenario JSONs are deliverables of C14/
child issues; this table specifies their required content. All tests are
**planned/not executed** in Stage 1–2 unless marked existing.

| Test ID | Initial state / inputs / actions | Expected events & state (assertions) | Prohibited events | Bounds / cleanup / reproducibility |
|---|---|---|---|---|
| T-OP-01 | Empty project; submit create/set/delete via console and Lua separately; compare canonical hashes/events | creative.operation.requested→validated→authorized→accepted→applied→persisted; state/hash equal (A-OP-01) | any mutation without applied; interface divergence | 1 scenario run per interface; reset temp project; scenario JSON + pinned gen/journal |
| T-OP-02 | Existing project op; duplicate submit same op ID; stale-base submit; invalid payload batch | duplicate/stale/invalid rejected; draft preserved; batch rollback exact (A-OP-02/03/04) | duplicate applied; partial batch state | temp project; cleanup; deterministic input ids |
| T-OP-03 | Acknowledged ops; restart/reopen process/project; undo/redo own op | persisted/restored/opened; state/hash/history exact; undo/redo events (A-OP-05/06) | lost durable op; history erased | restart test harness; isolated workspace; journal paths |
| T-OP-04 | Multi-op transaction with dependencies; failure mid-transaction | all-or-nothing state/hash; stable reason | partial applied | bounded small ops; deterministic; cleanup |
| T-REG-01 | Registry loaded with fixture entries/bindings; run validator; query list/describe | metadata exact; validator zero drift (A-REG-01/02) | undocumented/stale/missing event entry passes | offline unit/CLI; fixture temp registry; cleanup |
| T-REG-02 | Low/high permission principals query/call remote-safe/non-safe capabilities | allowed set/denial events exact (A-REG-03/04) | leak/non-safe execution | isolated local server; cleanup |
| T-LUA-01 | Lua project with editor app panel; input events edit object; save/reopen | panel state/persistent operation/domain events/visible render (A-LUA-01/02) | wrong widget edit; lost edit | pinned gen/run; scenario inputs; cleanup app |
| T-LUA-02 | Scripts across contexts attempt forbidden APIs/escape; invalid multi-script edit; hot reload state/job | denial events; per-script reject; last-good; job lease; no rebuild reload (A-LUA-03..06) | escape; callback after unload; whole batch reject; rebuild required | isolated; reset scripts; resource bounds configured |
| T-LUA-03 | Existing Lua gameplay scenarios regression (`luau_*`, live disaster) rerun with new sandbox defaults | existing PASS/verdict preserved; declared missing events fixed | regression failures/new denials breaking valid gameplay | pinned gen; suite manifest; cleanup |
| T-GUI-01 | GUI layout/window drag/resize/snap/selection/edit/reopen | stored layout/state/selection exact (A-GUI-01) | neighbor edit | UI automation input trace; cleanup layout file |
| T-GUI-02 | Drag-drop/file dialog valid/cancel/corrupt; UTF-8/clipboard/notifications | scoped files, no out-of-scope access; exact text/notification (A-GUI-02/03) | arbitrary path read; truncated text | temp files/dialog fixture; cleanup |
| T-REND-01 | Deterministic scene + effect stack/adjustment layer preview/export; render target/lighting checks | pixel/reference match; GPU no errors; resources freed (A-REND-01..03) | preview/export mismatch; GL error leak | fixed resolution/samples; GPU/workload named; cleanup targets |
| T-REND-02 | Scene query/mutation/readback; unsupported shader attempt | exact query; rejection bounded (A-REND-04, A-FX-04) | stale entity; hang/crash | bounded; cleanup |
| T-KF-01 | Create/evaluate keyframes across types/interp matrix/curve edit/copy/paste | exact key values/times/interp/eval/curve (A-KF-01..04) | unsupported pair accepted/coerced | fixed sample times; cleanup project |
| T-KF-02 | Undo/redo + save/reopen/replicate keyframes | exact state/hash/eval/history (A-KF-05/06) | lost/other-author undo | temp project; sync peers |
| T-TIME-01 | Synthetic source ticks mapped to 24/60/120/240 fps + reference case + catch-up + discrete events | exact rational/frame mapping/reference advance/events (A-TIME-01..05) | drift/misordered/duplicate events | deterministic synthetic; no GPU needed for math tests; report values |
| T-CAM-01 | Camera create/keyframes/fly/tracking offsets/coexist animation; source hash compare | exact IDs/eval/tracking/source unchanged (A-CAM-01..04) | recorded camera mutation/singularity | named range; cleanup project |
| T-REC-01 | Record 60–120s gameplay with all categories; replay sample ticks; corrupt source | coverage/stable IDs/reconstruction (A-REC-01..03/05) | silent missing category/source mutation | named workload/map/mode; disk/time bounds; cleanup own run |
| T-REC-02 | Long recording > ring; incremental read/index; scenario record roundtrip | bounded memory/complete ticks; existing scenario roundtrip preserved (A-REC-04) | unbounded memory/dropped ticks | disk quota/memory cap; cleanup artifacts |
| T-EXP-01 | Export settings matrix/formats/background concurrent editing/full decode/notification action | metadata/frame/audio/validation/action/perf assertions (A-EXP-01..04) | decoder errors hidden/UI block/wrong path | named hardware/workload; cleanup output |
| T-EXP-02 | Export with missing/corrupt media, encode failure, invalid output | explicit failed/invalid events; prior project intact (A-EXP-02/A-VID-02) | completed/validated on bad output | fault fixture; cleanup partial |
| T-EXP-03 | Portable package export + clean reimport (with/without embedded data) | reconstructed project/assets/versions equal/hash; explicit unsupported/version errors (A-EXP-05) | missing asset silent; unreconstructable marked success | temp profile/root; cleanup |
| T-VID-01 | Create→Video defaults/name/import/replay+music edit marker/trim/split/move/tracks/title/transition/effects/save/reopen | exact states/events/hash (A-VID-01..05) | lost edits/neighbor edits/silent media | scenario through GUI+commands; cleanup project/media |
| T-VID-02 | 10s example export 1080p60 two ranges beat-snapped FOV title music; full decode + open output | 600 frames/duration/audio/pixels/events (A-VID-06, A-EXP-01/02) | wrong frame count/AV drift/invalid marked valid | named workload; cleanup output; separate human review |
| T-VID-03 | Full reference workflow 60–120s Dust2 NPC match + song annotations/cameras/effects/world tracks/portable reopen | all workflow assertions/events/visible step coverage (A-VID-01..06, A-RWE-*, A-EXP-05) | any missing editor feature/silent loss | declared workload/hardware; journal/report persisted |
| T-AUD-01 | Import valid/corrupt format inventory; waveform/BPM/beat/lyric grid analysis/refinement | probed metadata/analysis tolerances (A-AUD-01/02) | corrupt accepted/extension-only success | fixture library; cleanup temp cache |
| T-AUD-02 | Reuse annotation cross-project; volume/fade/automation/speed/pitch/resample; WAV/MP3 export full decode | exact annotation/sample/time/hash/validated output (A-AUD-03..05) | misplaced beat/declared valid undecodable | fixture audio; cleanup exports |
| T-CANON-01 | Two clients sync baseline; compare convergence equations; change view state; reopen history notes | exact equality/zero counts; view excluded; history records (A-CANON-01/03/05) | divergence/view in hash/lost history | named cohort/topology; cleanup sessions |
| T-CANON-02 | Disconnect/restart client; reconnect; verify mirror replay/convergence | synchronized/reconnected events/convergence (A-CANON-02) | lost op/silent divergence | isolated test run; cleanup |
| T-CANON-03 | Fork project, edit both, verify parent unchanged/lineage | forked event/hash/provenance/independent history (A-CANON-04) | parent mutation | temp project; cleanup |
| T-CANON-04 | History compaction/archival on long history; query old op/note/asset provenance | records retained/searchable per policy (A-CANON-05) | lost meaningful history | bounded generated history; cleanup |
| T-ORDER-01 | Two clients concurrent independent + same property edits | server order/final canonical/both history (A-ORDER-01) | lost op/divergence | deterministic scripted timing; cleanup |
| T-ORDER-02 | Conflict creation + reapply/discard/fork/host resolution; stale/duplicate ops | conflict events/draft preservation/denials (A-ORDER-02..04) | draft deleted/duplicate applied | fault/delay harness needed; cleanup |
| T-PRES-01 | Presence/cursor sampling rates, dropped/reordered packets, hide/expiry/follow; privacy probe | events/interpolation/TTL/canon unchanged/privacy (A-PRES-01..03) | stale cursor/private leak/canon mutation | packet manipulation/fault shim; cleanup |
| T-AUTH-01 | Permission matrix across principals/ops/assets/scripts/render/fork/authority | exact allow/deny events/no state on deny (A-AUTH-01) | unauthorized acceptance | local multi-principal fixture; cleanup |
| T-AUTH-02 | Destructive request full lifecycle approve/reject/clarify/alternative/fork + stale/expired/deadlock + tombstone restore/delegation revocation | request events/status/revalidation/state (A-AUTH-02..04, A-REQ-01/04) | missing field/early apply/stale apply/deadlock | delay/reopen harness; cleanup |
| T-REQ-01 | Create request types, aggregated notifications, auto policy, expiry/revalidation | queue fields/aggregate/policy/expiry (A-REQ-01..04) | individual dialogs/forbidden autoapprove | cleanup queue state |
| T-UNDO-01 | Prompt 4-op Admin/Friend sequence + Ctrl+Z twice + conflict undo + reconnect/reopen/fork | exact op IDs/states/history/conflict/eligibility (A-UNDO-01..03) | other-author undo/lost work | multi-author fixture; cleanup |
| T-PERM-01 | Sandbox/path traversal/symlink/archive bomb/script receive-vs-execute/untrusted project fixtures | denial/no-effect/crash-free events (A-PERM-01..03) | escape/out-of-scope/auto-execute | adversarial fixtures bounded; cleanup |
| T-PERM-02 | Quota/rate/malformed resource stress | bounded rejection/limit events/degradation (A-PERM-04) | hang/leak/crash | declared resource caps/timeout; cleanup |
| T-ASSET-01 | Import duplicate/register/missing detect/dedupe/cache manifest | exact dedupe/hash/provenance (A-ASSET-01) | duplicate bytes/transfer | temp asset store; cleanup |
| T-ASSET-02 | Chunked transfer interrupt/resume across restart/peer fallback/corrupt bytes/quota/bandwidth | resume/hash events/limits/failure (A-ASSET-02..04) | corruption verified/limit exceeded | fault shim/resource caps; cleanup |
| T-NET-01 | Offline network disabled create/edit/save/reopen/export; private unauthorized/authorized; public policy isolation | local-first/deny/no leak events (A-NET-01..03) | network dependency/leak | isolated run modes; cleanup |
| T-NET-02 | Dashboard/queue query during active activity/transfer; controls local/server permission | exact fields/state/controls (A-NET-04) | stale/wrong/unauthorized control | live snapshot window; cleanup |
| T-DUR-01 | Kill process mid-save/op/asset write; restart; recovery | restored event/last-good hash/no lost ack (A-DUR-01, A-OP-05) | corruption/lost durable op | fault kill harness; isolated workspace; cleanup |
| T-DUR-02 | Host clean shutdown/crash → successor migration → old host rejoin | authority_changed/stale_rejected/monotonic epoch/convergence (A-DUR-03/04) | two authorities/stale accept | multi-process harness; cleanup |
| T-FAULT-01 | Extend/reuse existing badconn latency/loss/reorder/blackout presets plus minimal duplicate/bandwidth/crash/partition/migration orchestration for deterministic fault matrix | expected outcome per §19, convergence/bounds (A-TEST-04, A-DUR-05, A-ORDER-03) | divergence/unbounded stall/two authorities | injector bounds; cleanup; repeatable seeds |
| T-FAULT-02 | Interrupted transfer + reconnect/client crash/host crash combinations | resume/convergence/expected recovery (A-ASSET-02, A-DUR-02) | lost acknowledged op/corrupt verified | fault harness; cleanup |
| T-TEST-01 | Extend existing paired positive/negative fixtures for every scenario assertion operator including already-present ordered/causal/approx/where/scope/assertion_id/tolerance/matched refs | expected pass/fail with stored expected/actual/ID/tolerance/matched refs (A-TEST-01) | wrong verdict/undetected bad input | offline runner unit suite; cleanup |
| T-TEST-02 | Reuse rl-regression.py + new creative suite manifests via root dev-loop (`--suite --run --record/--compare`) — do not fork runner | per-scenario PASS/FAIL/INCONCLUSIVE/UNSTABLE/REGRESSION pinned journals/status JSON (A-TEST-02) | false pass/missing verdict | suite of existing+focused scenarios; resource/time declared |
| T-TEST-03 | Intentional mutation cycle for critical assertions: modify code/config/fixture as supported | expected assertion fails for intended reason, evidence recorded, restore passes (A-TEST-03) | unrelated crash-only counted | isolated or guarded mutation; restoration mandatory |
| T-EXT-01 | License/notice/reuse audit script/check (doc + link/dependency mapping) | table complete/notices/no forbidden linkage (A-EXT-01/02) | unverified claim/forbidden link | read-only repo doc/link audit; no runtime |
| T-NET-03 | Transport auth/encryption policy test: tampered/replayed/unauthenticated packets/peer join attempts; dashboard transfer controls local vs server pause/resume/cancel/prioritize/deprioritize/inspect/retry/unauthorized priority request | denial/audit events/zero state change; control scope/permission/request exact (A-NET-05/06, A-PERM-05) | plaintext/tamper/replay accepted; local control overrides server; unauthorized control applied |
| T-ASSET-03 | Missing asset auto-download under varied preferences/context: small auto threshold, large confirmation showing all required fields, preference overrides, denied/cancel, partial/proxy/placeholder | events/decision/display fields/policy exact (A-ASSET-06) | silent large download; missing confirmation info; only-size decision |
| T-ASSET-04 | GC/quota/retention run with referenced/unreferenced/retained assets and corrupted/peer assets; verify sets/bytes/quota/provenance | `creative.asset.gc_completed`; referenced/retained untouched; counts exact (A-ASSET-07) | referenced/retained deleted; quota bypass; provenance lost |
| T-ORDER-03 | Raise/resolve/dismiss concerns on op/object; acquire/renew/release/expire/reject advisory locks under TTL/permissions with concurrent edit attempt | events/state/history/notification/TTL exact; expired lock not blocking (A-ORDER-05/06) | concern silently lost; expired/unauthorized lock blocks indefinitely or grants authority |
| T-CANON-05 | Branch compare/diff/merge/reconciliation if owner approves implementation; otherwise record explicit deferral decision | exact diff/merge/conflict/provenance/no-silent-loss or deferral record (A-CANON-06) | parent mutation/draft loss or unrecorded absence |
| T-PERM-03 | Packet spoof/tamper/replay/peer identity impersonation attempts (host/editor/AI principals) | authenticated-principal rejection/audit event/zero state change (A-PERM-05, A-NET-06) | identity/authorization bypass |
| T-REND-03 | Effect roster matrix render/preview/export for all prompt §29 effects incl motion blur/DOF/fisheye/masks/dynamic lighting/Lua effect, adjustment layer below-only | reference pixels/coverage list exact or explicit unsupported decision (A-FX-05, A-FX-01/02) | missing effect undocumented; preview/export mismatch |
| T-KF-03 | Custom Lua interpolation registration/eval/determinism/serialize/reopen/replicate/rejection of invalid/escaping callback | reference eval 1e-6/declared + exact rejection/hash (A-KF-07) | nondeterminism/sandbox escape/unsupported accepted |
| T-GUI/others existing | Existing regression suites (`devscripts/quality/test_*.py`, scenario contract, perf-goal-gate --self-test, scenario roundtrip) remain passing after each change | no regressions in existing checks | newly failing existing tests | run through repo tools; record commands/results |

---

## 18. Mutation tests (M-*)

For every important assertion, intentionally break behavior (guarded build/config/
fixture/local code mutation approved in an isolated experiment when runtime is
involved), show the specific expected assertion rejects it for the intended
reason (not an unrelated crash), record actual result/evidence, restore the
original implementation and rerun to pass. **Actual results are PENDING—Stage 1–2
has not implemented features or executed mutations.** Every mutation record must
carry mutation ID, modified behavior/file, expected rejecting assertion, actual
test result, evidence path, restoration statement.

| Mutation ID | Modified behavior | Expected rejecting assertion | Actual result (Stage 1–2) |
|---|---|---|---|
| M-OP-01 | Apply accepted operation twice / skip idempotency check | A-OP-02/A-ORDER-03 duplicate rejected; count mismatch | not executed; planned |
| M-OP-02 | Drop acceptance persistence/journal write after ack | A-OP-05/A-DUR-01 persisted/restored check | not executed; planned |
| M-OP-03 | Change operation author/principal or bypass authorization check | A-OP-01/A-AUTH-01/A-UNDO-01 author/denial mismatch | not executed; planned |
| M-OP-04 | Allow stale base overwrite or partial transaction commit | A-OP-03/A-OP-04 conflict/rollback fail | not executed; planned |
| M-REG-01 | Remove/rename a binding or registry metadata entry | A-REG-01/A-REG-02 validator fail | not executed; planned |
| M-REG-02 | Expose non-remote-safe entry to restricted discovery | A-REG-03 fail/leak | not executed; planned |
| M-LUA-01 | Restore one unsafe library (os/debug/io) or bypass capability check | A-LUA-03/A-PERM-01 sandbox escape detected | not executed; planned |
| M-LUA-02 | Reject whole batch when one script invalid / fail to keep last-good | A-LUA-04 fail | not executed; planned |
| M-LUA-03 | Let job callback run after generation unload or lose panel state | A-LUA-05 fail | not executed; planned |
| M-GUI-01 | Route click to neighboring widget / lose layout persistence | A-GUI-01 fail | not executed; planned |
| M-GUI-02 | Drop UTF-8 codepoint/truncate notification or allow out-of-scope path | A-GUI-02/03 fail | not executed; planned |
| M-REND-01 | Change preview effect/shader parameter differing from export | A-REND-01/02/A-FX-03 mismatch | not executed; planned |
| M-REND-02 | Skip full decode/validation or emit completion on failure | A-EXP-02/A-REND fail | not executed; planned |
| M-KF-01 | Change keyframe stored time/value/interpolation mode | A-KF-01/A-KF-02 fail | not executed; planned |
| M-KF-02 | Drop keyframe on save/reopen/replicate or undo it for another author | A-KF-05/06/A-UNDO-01 fail | not executed; planned |
| M-TIME-01 | Substitute rounded float timeline or alter speed mapping by one tick | A-TIME-01..05/A-VID-06 drift/frame count fail | not executed; planned |
| M-CAM-01 | Apply tracking/override to recorded camera or break quaternion continuity | A-CAM-02/03/04/A-RWE-01 fail | not executed; planned |
| M-REC-01 | Omit one capture category or change recorded actor/effect ID | A-REC-01/02 fail | not executed; planned |
| M-REC-02 | Mutate source replay on edit or silently substitute changed source | A-RWE-01/A-REC-05 fail | not executed; planned |
| M-EXP-01 | Produce wrong output frame count/audio sync drift | A-VID-06/A-EXP-01 fail | not executed; planned |
| M-EXP-02 | Emit render completed/validated for missing/invalid output | A-EXP-02 fail | not executed; planned |
| M-VID-01 | Lose edits on reopen or change neighboring clip on rejected edit | A-VID-03/05 fail | not executed; planned |
| M-VID-02 | Skip music beat snap/annotation persistence | A-VID-04 fail | not executed; planned |
| M-VID-03 | Mutate source replay/project revision during video edit | A-RWE-01/A-VID-05 fail | not executed; planned |
| M-AUD-01 | Change BPM/beat/fade/sample timing by a small amount | A-AUD-02/05/A-VID-04 fail | not executed; planned |
| M-AUD-02 | Skip audio full-decode validation/hash | A-AUD-04/A-EXP-02 fail | not executed; planned |
| M-NET-01 | Allow offline flow to require registration or leak private project on public join | A-NET-01/03 fail | not executed; planned |
| M-ASSET-01 | Skip hash verification/corrupt asset marked verified | A-ASSET-03 fail + prohibited event detected | not executed; planned |
| M-ASSET-02 | Restart transfer from zero/lose progress or ignore quota/permission | A-ASSET-02/04 fail | not executed; planned |
| M-CANON-01 | Omit accepted op from mirror or include view state in canonical hash | A-CANON-01..03 fail | not executed; planned |
| M-CANON-02 | Fork mutates parent canon | A-CANON-04 fail | not executed; planned |
| M-CANON-03 | Delete a draft on conflict resolution / lose history note | A-ORDER-02/A-CANON-05 fail | not executed; planned |
| M-ORDER-01 | Use client wall-clock ordering or drop one concurrent op | A-ORDER-01/02 fail | not executed; planned |
| M-ORDER-02 | Reapply replayed duplicate operation | A-ORDER-03/A-OP-02 fail | not executed; planned |
| M-PRES-01 | Show stale cursor after expiry/leak private presence | A-PRES-01/02 fail | not executed; planned |
| M-AUTH-01 | Accept unauthorized operation or apply deletion without approval | A-AUTH-01/02 fail | not executed; planned |
| M-REQ-01 | Automatically approve forbidden request class / skip stale revalidation | A-REQ-03/04/A-AUTH-03 fail | not executed; planned |
| M-UNDO-01 | Undo another author's operation or erase history | A-UNDO-01/02 fail | not executed; planned |
| M-PERM-01 | Allow OS/filesystem access or auto-execute received script | A-PERM-01/03 fail | not executed; planned |
| M-PERM-02 | Remove path traversal/archive/quota validation | A-PERM-02/04 fail | not executed; planned |
| M-DUR-01 | Lose an acknowledged durable op on restart | A-DUR-01/A-OP-05 fail | not executed; planned |
| M-DUR-02 | Accept operation from stale host after authority epoch change | A-DUR-04 fail | not executed; planned |
| M-DUR-03 | Allow two hosts to accept canonical ops during partition | A-DUR-05 fail | not executed; planned |
| M-EVT-01 | Remove required event or change its ordering/field | A-EVT-01/03 fail; contract validation catches | not executed; planned |
| M-TEST-01 | Break an assertion evaluator operator (e.g. sequence order/tolerance) | A-TEST-01 paired fixture fails | not executed; planned |
| M-TEST-02 | Make test/crash hide real behavior error | A-TEST-03 fail; reject unrelated crash-only | not executed; planned |
| M-PERM-03 | Disable/pretend packet authentication/encryption or accept spoofed/replayed principal | A-PERM-05/A-NET-06 rejection/zero state fails | not executed; planned |
| M-NET-02 | Accept unauthorized transfer control or let local control override server-wide action | A-NET-05 fail | not executed; planned |
| M-ASSET-03 | Skip download policy/confirmation fields or delete referenced/retained asset / omit GC event | A-ASSET-06/A-ASSET-07 fail | not executed; planned |
| M-ORDER-03 | Ignore expired/unauthorized lock or discard concern without history | A-ORDER-05/A-ORDER-06 fail | not executed; planned |
| M-CANON-04 | Branch merge mutates parent/loses conflict/draft (if implemented) or unrecorded absence | A-CANON-06 fail | not executed; planned |
| M-REND-03 | Remove required effect from roster without decision or fake matrix pass | A-FX-05 fail | not executed; planned |
| M-KF-03 | Make custom Lua interpolation nondeterministic/unsandboxed or accept error callback | A-KF-07 fail | not executed; planned |
| M-EXT-01 | Change a license/version claim to unverified or link GPL library | A-EXT-01/02 audit fails | not executed; planned |

For any mutation whose runtime injection is unsafe/unavailable, C14 must
provide an isolated guarded fixture or document a proof exemption with reason
and owner approval; synthetic-only assertions cannot replace runtime Gate 1.

---

## 19. Network fault-injection tests

C14 must provide deterministic injectable transport/network hooks (e.g.
test-only loopback proxy/packet scheduler behind explicit config, no effect on
normal gameplay) and dev-loop orchestration for multi-instance fault runs. For
each mode define expected outcomes without impossible guarantees:

**Stage 3 reuse note:** latency/jitter/loss/reorder/blackout simulation already
exists in `src/network/badconn/*` with per-client presets loaded from
`config/networkingconfig.json` (`badconn list/<N>/0/reload`) and scenario
helpers; extend/reuse it for those rows. `tools/test-networking.py` and
`test-ice-multiplayer.py` parse `--packet-loss/--latency-ms/--jitter-ms` but
`test-networking.py:205` warns they are not wired yet. Duplicate/bandwidth-cap/
host-crash/partition/host-migration/dev-loop orchestration and creative-event
assertions remain missing and are C14/C13 deliverables. F-LOSS/F-DUP/F-LATENCY/
F-JITTER/F-REORDER/F-HOST-SHUTDOWN/F-HOST-CRASH/F-CLIENT-CRASH/F-PARTITION/
F-REJOIN-STALE/F-ASSET-CORRUPT scenarios must say which existing badconn preset
or minimal new hook is used; no parallel fault simulator.

| Fault ID / mode | Injection / action | Expected observable outcome (event/state assertions) | Must not happen |
|---|---|---|---|
| F-LOSS | Drop configured % of packets (state/presence/asset chunks) with seed | Reliable ops/asset chunks retransmit/resume; gameplay degrades per existing netcode; loss events/counters; convergence after loss stops (A-TEST-04/A-CANON-01/A-ASSET-02) | acknowledged durable op lost; unbounded stall; false completed transfer |
| F-DUP | Duplicate packets/operations/chunks | Duplicate IDs rejected/deduped, exact one apply/chunk offset (A-OP-02/A-ORDER-03/A-ASSET-02) | double state apply |
| F-REORDER | Reorder op/chunk/presence packets | Authoritative server sequence/ordering preserved; out-of-order presence interpolated/expired; asset chunks reassembled correctly (A-ORDER-01/A-PRES-02/A-ASSET-02) | client wall-clock divergence/misordered durable state |
| F-LATENCY | Add fixed/variable artificial delay | Optimistic local feedback when allowed; server ack eventually reconciles; UI responsive/perf bounds not regressed; queue/dashboard shows latency (A-ORDER-01/A-NET-04/A-PERF-04) | blocked input/ping timeout without state |
| F-JITTER | Random per-packet delay with seed | Interpolation/cursor expiry/stability; convergence within bound (A-PRES-02/A-CANON-01) | oscillation/duplicate apply |
| F-BANDWIDTH | Cap transfer/network bandwidth | Asset transfers respect rate/priority; interactive ops not starved; progress rate matches cap (A-ASSET-04/A-NET-04/A-PERF-04) | 60 Hz server/GUI stall |
| F-DISCONNECT | Interrupt client connection, edit/continue offline policy, reconnect | `creative.client.disconnected/reconnected`; missing ops replay/snapshot; convergence; offline allowed state or explicit fork (A-CANON-02/A-DUR-02) | lost acknowledged op/silent divergence |
| F-TRANSFER-INTERRUPT | Kill/reset connection or receiver mid-chunk transfer | `transfer_failed/queued/started` resume from verified offset; final hash verified (A-ASSET-02/03) | restart from zero where resumable required; corrupt verified |
| F-HOST-SHUTDOWN | Graceful host stop during idle/op | Durable canon/mirror persists; successor/restart resumes; authority epoch if migration; no corrupt revision (A-DUR-03/A-OP-05) | lost accepted ops/corrupt save |
| F-HOST-CRASH | Force-kill host mid-op/write/transfer | Last-good/recovery journal; acknowledged-op durability per stated guarantee; successor recovery; missing asset placeholder/repair (A-DUR-01/03) | corruption/silent data loss |
| F-CLIENT-CRASH | Force-kill client mid-edit/transfer | Restart recovers durable local mirror/drafts; reconnect reconciles; interrupted transfer resumes; unaccepted local edits handled per policy (A-DUR-01/02/A-ASSET-02) | lost durable state/corrupt project |
| F-PARTITION | Split client/host network or two-host partition | No two canonical authorities accept ops; writes restricted/explicit fork; events explain; after heal chosen authority/fork converges (A-DUR-05) | split-brain double accept/silent merge |
| F-REJOIN-STALE | Old host/session reconnects after migration | `creative.host.stale_rejected`; old authority relinquishes/syncs read-only mirror; no canon mutation (A-DUR-04) | stale op accepted |
| F-ASSET-CORRUPT | Flip bytes in transit/cache or wrong source content | hash_rejected/quarantined; not available; retry/source fallback; project placeholder state (A-ASSET-03/A-REC-05) | corrupted asset consumed/verified |

---

## 20. Convergence and performance verification

**Convergence equations (prompt §42).** For fully synchronized authorized
collaborators at same project revision, assert exactly:

```text
canonical_revision_A == canonical_revision_B
canonical_project_hash_A == canonical_project_hash_B
required_asset_manifest_A == required_asset_manifest_B
missing_required_operations_A == 0
missing_required_operations_B == 0
unverified_required_assets_A == 0
unverified_required_assets_B == 0
duplicate_applied_operations == 0
```

Canonical serialization is versioned, deterministic (fixed key ordering/number
formatting/rational time normalization), excludes all local view/presence state
and server-local connection metadata. Partial synchronization uses separate
criteria: project metadata/revision/hash and required-asset manifest may match
while explicitly listed missing/placeholder assets are permitted with
`project_state=partial`; a full-sync claim requires unverified/missing required
assets zero and placeholders zero. Events `creative.project.synchronized`
(full) and `creative.asset.placeholder_used`/partial state distinguish them.

**Performance verification plan (targets proposed, not measured results).**

| Perf ID | Metric / workload | Initial target / method |
|---|---|---|
| P-UI | Editor interaction loop with named layers/clips/effects/audio/transfer/export workload on named CPU/GPU/RAM/storage | 60 FPS minimum, 144 preferred, 240 target where applicable; input→visible feedback within 1 displayed frame; report p50/p95/p99/p99.99/max and dropped/late ticks, not averages only |
| P-SCRUB | Cached timeline scrub/seek over representative project | ≤16.7 ms where practical for cached frames; first-frame/decode misses measured separately; preview quality degradation allowed only for preview and never changes timing/final quality |
| P-EDIT | Ordinary marker/keyframe/text/clip-property operations | ≤16.7 ms where practical; separate UI echo vs persistence/commit latency |
| P-RELOAD | External save→detect→validate→activate/reject Lua app/script | ≤1 s where practical measured from observed change to first effect/rejection; record latency, hash, build id unchanged |
| P-BG | Background render/export/import/analysis/transfer/autosave concurrent with interactive gameplay/editing | No interactive blocking; progress/render throughput/memory/disk/network measured; GUI frame/tick budgets hold |
| P-INTEGRATED | Declared studio workload (e.g. 10s example editing/export plus gameplay) | Every client frame ≤4.167 ms (240 FPS), ≥99.99% authoritative server ticks ≤16.667 ms, zero hard snapshot timeouts, zero stalls >100 ms; emit `video_editor.performance.budget_exceeded`/owner budget event on violation with samples/fields |
| P-IDLE | Idle editor/game with no work | Low idle CPU/memory/GPU/disk; stable over extended session; record baselines and regression ratchet |
| P-STABILITY | Extended editing/transfer/export session | Stable memory/handles/GPU resources/disk growth within quota; leak checks |
| P-NET | Replication/operation/presence latency/bandwidth/queue backlog | Measured for named cohort/topology (gameplay 60 Hz unaffected); publish latency/bandwidth distributions and convergence time; no 1M-scale claim until measured |
| P-AUDIO | Audio playback/mix/analysis under workload | No underruns/glitches, measured CPU/memory, sample-accurate timing per assertions |

**Reuse note:** `src/video/video-settings.*`, `video-mode.h`, `frame-pacer.cpp`
and forced-off VSync constraints are existing display settings owners for
editor preview/export resolution/fps/workloads; do not add a second fps/VSync
path. P-INTEGRATED/P-UI must record project preview vs export fps, display
refresh/frame cap, workload/hardware and full distributions.

**Required method:** state falsifiable hypothesis, record real before/after
numbers with pinned run IDs, generation/SHA, units, sample size, workload/
hardware and journal/report paths using `devscripts/measure-events.py
--preset`; persist reports because journals can be pruned. Optimize only with an
identified measured bottleneck; do not trade away timing/visual correctness for
preview speed. Existing performance scenarios/gates can be reused; creative
workloads are new C14 deliverables.

---

## 21. Visible runtime scenarios, Gate 1 and Gate 2

Every visible scenario below must run **through the normal MiMITA application**
(user-facing UI/console/dialog), be recorded with pinned build/generation/run
identity and journals, and correlate every visible step with required events,
state assertions, `matched_event_refs`, prohibited-event checks and resource
bounds. A GUI recording without internal assertion evidence is insufficient;
internal API-only calls without exercising the visible workflow are also
insufficient. These scenarios are **not executed in Stage 1–2**.

### 21.1 Single-user / local-first visible scenarios (Gate 1 single-user pack)

| Scenario ID | Visible user steps | Correlated required evidence | State assertions / prohibited checks |
|---|---|---|---|
| V-SINGLE-01 | Open MiMITA client; start local/offline server without internet/account; **record a short gameplay session with record_start/record_stop (or recent clip) and show replay files/events**; navigate to Creative dashboard/My Creations/Create; open console; run `functions list`, `functions describe <capability>`, `help`; show server/queue/session status | `creative.operation.*` none for queries; `creative.capability.described`; `replay.record.started`/`replay.record.stopped` (+ path/hash/summary); existing `logger.started`/network local-ready; offline no external registration | A-REG-01/03, A-NET-01, A-REC-01/05; no remote dependency; private data absent |
| V-SINGLE-02 | Main Menu → Create → Video → New project: show ISO-8601 default name, edit/cut/select-all, resolution 1920×1080/60 defaults, press OK one-click; console/Lua equivalent operation | `creative.project.created`/`opened`; `video_editor.project.job.*`/`.saved` as applicable; `creative.capability.called` for Lua | A-VID-01, A-OP-01, A-REG-04; custom/default settings stored exactly |
| V-SINGLE-03 | In Video workspace import recent recorded Dust2/NPC gameplay replay; immediately scrub timeline (zoom), play/pause, jump to recorded ticks, press M to add marker in selected context | `video_editor.clip.added`/`creative.operation.applied`; `creative.timeline.seek_completed`; replay/playback events | A-VID-02/03, A-LUA-02 (input latency), P-SCRUB/P-UI; source replay hash unchanged |
| V-SINGLE-04 | Trim/split/move clips across multiple tracks; add media overlay, text title, transition, adjustment layer, camera/audio/world-object track; trigger a rejected invalid edit | `creative.operation.*` + domain edit events; `video_editor.edit.rejected` for invalid; `creative.keyframe.*` where animated | A-VID-03, A-OP-03/04, A-FX-01; rejected edit leaves neighbor/state untouched |
| V-SINGLE-05 | Import song; show waveform; set volume/fade; run BPM/analysis; tap/edit BPM/beat markers/lyrics; snap cut/FOV keyframe to beat; save annotations and reuse in second project | `audio_editor.media.imported`/`creative.asset.registered`; analysis/keyframe/edit events; annotation asset/version events | A-VID-04, A-AUD-01/02/03; audio/video timing aligned; annotation reuse identical positions |
| V-SINGLE-06 | Edit camera/FOV/speed/effect/text keyframes, open curve editor, move/change interpolation, copy/paste, undo/redo; show exact key values | `creative.keyframe.created/updated/deleted/evaluated`; `creative.operation.undone/redone`; camera/domain events | A-KF-01..06, A-TIME-03, A-CAM-01/02, A-UNDO-01; wrong selection never edited |
| V-SINGLE-07 | Create independent cameras/fly controls, track recorded rocket-jump/NPC player with offset; add monochrome/invert/FOV/chromatic aberration/DOF-effect stack/adjustment layer; modify recorded actor/effect/damage HUD, insert light/object; show before/after preview | `creative.operation.applied` for camera/keyframe/effect/override/insert; `creative.capability.called`; render/preview events | A-CAM-01..04, A-FX-01/03, A-RWE-01..04, A-REND-01/02; source replay unchanged |
| V-SINGLE-08 | Open in-game Lua code editor/app panel; edit a Lua-authored editor panel/effect/workflow, save externally (Ctrl+S) and inside game; show hot reload/last-good/invalid-error and no C++ rebuild (build id unchanged) | `luau.script.reloaded`/`code_editor.live_reload.applied/rejected`; `creative.capability.called/denied`; Lua panel/effect visible | A-LUA-01..06, A-FX-02, A-REG-04; no sandbox escape/rebuild |
| V-SINGLE-09 | Save project, close/reopen MiMITA/project; show identical edits/assets/markers/keyframes/music sync; break a media path then relink; export portable project and reimport cleanly | `creative.project.saved/opened/restored`; `video_editor.media.missing`; package import/export events; histories | A-VID-05, A-EXP-05, A-REC-05, A-OP-05/06; missing media explicit, prior edit intact |
| V-SINGLE-10 | Open Export tab, set in/out range, resolution/fps/codec/bitrate/output location (default/previous/custom), click Quick Export; return to game/editor while rendering; observe progress notification then success; click notification to open folder/file; fully decode and play exported MP4 | `creative.render.started/progressed/completed/validated`, `video_editor.export.validated`, `notification.shown`; decoded frame/audio/hash assertions | A-VID-06, A-EXP-01..04, A-PERF-04; invalid/missing output never completed; background non-blocking |
| V-SINGLE-11 | Import audio, open audio/DAW workspace from Create → Audio; create project template/defaults, place sample/pattern/note in playlist/piano roll, adjust volume/automation/effects, preview and export WAV/approved MP3; listen | `audio_editor.*` events + `creative.operation.applied`; decoded sample/format assertions | A-AUD-01..05, A-ASSET-01; no GPL audio lib; listening review separate |
| V-SINGLE-12 | Concurrency/performance visible run: export/transfer/analysis in background while editing/playing with effects/layers, show overlay/dashboard queue/performance counters; capture full distributions | Perf/budget events, render/transfer/status events, scenario assertions | P-UI/P-SCRUB/P-EDIT/P-BG/P-INTEGRATED, A-PERF-01..04; 60Hz/240 budgets hold or owner budget_exceeded with evidence |

### 21.2 Multiplayer visible scenarios (Gate 1 multiplayer pack)

| Scenario ID | Visible user steps (multiple running clients) | Correlated required evidence | State assertions / prohibited checks |
|---|---|---|---|
| V-MULTI-01 | Host starts local/private server; second client joins with room code/authorized flow; unauthorized third attempt/impersonation/tampered join denied; show server/client identity/project authority | `creative.client.joined`, `network.room.registered`, `creative.capability.denied`/join denial; `creative.host.*` | A-NET-01/02, A-AUTH-01; private project not listed/leaked |
| V-MULTI-02 | Public mode server with published project; discover/join from another client; verify only permitted projects/history visible, local private projects/files absent | discovery/join/project events; visibility assertions | A-NET-03, A-PERM-01/02; no unrelated data leak |
| V-MULTI-03 | Clients view shared projects/revisions/history/notes; show each client's editor presence (in video/audio/map/code/dashboard, since ticks) opt-in; follow another user's view then stop | `creative.project.opened/synchronized`; `collab.presence.changed`, cursor events, follow local view state | A-PRES-01..03, A-CANON-01/03; view/follow does not alter canon/private data |
| V-MULTI-04 | Client B opens project missing media; asset request/transfer queue visible; large asset shows policy/confirmation fields; inspect transfer fields; pause/resume/cancel/prioritize/deprioritize/inspect/retry within permission (local vs server controls); unauthorized priority change creates durable request/denial | `creative.asset.requested/transfer_*`, `creative.asset.transfer_controlled`, hash verified, queue/dashboard events; request/denial | A-ASSET-01..07, A-NET-04/05, A-ASSET-06; no corruption verify/no unauthorized control/silent large download |
| V-MULTI-05 | Clients independently navigate timelines/scrub/play (local views) while simultaneously editing independent props and same property FOV; observe authoritative final value/conflict UI with both drafts and choose reapply/discard/fork; raise/resolve a concern on an operation and acquire/let expire an advisory lock | `creative.operation.*` accepted/applied/replicated/ack/conflict; `collab.conflict.*`; `creative.concern.*`; `creative.lock.*`; convergence | A-ORDER-01..06, A-CANON-01, A-OP-01; both ops history/drafts preserved, no divergence, expired lock not blocking |
| V-MULTI-06 | Show shared operation/project history with author IDs/timestamps/ticks/notes/decisions/fork/asset provenance; query/filter and reopen after restart | history/notes events/queries; `creative.project.saved/opened/restored` | A-CANON-05, A-HIST-01 requirements; server activity separate |
| V-MULTI-07 | Friend creates music clip; another user requests deletion; creator receives aggregated notification ("3 new requests"/queue); approve/reject/clarify/alternative/fork each demonstrated; stale request revalidated; tombstone restore | `creative.request.created/resolved/revalidated/expired`, notification.shown/action, operation events | A-AUTH-02..04, A-REQ-01..04; no deletion without approval/no deadlock |
| V-MULTI-08 | Prompt undo example: Admin creates camera, Friend adds music, Admin changes FOV, Friend adds marker; Admin Ctrl+Z twice, Friend Ctrl+Z; show exact reversal/preservation | `creative.operation.undone/redone`, applied/state events, history entries | A-UNDO-01..03; other author's work never undone/lost |
| V-MULTI-09 | Disconnect a client during edits/transfers; reconnect; show missing ops replay/snapshot, convergence counters, recovered interrupted transfer; follow view optional | `creative.client.disconnected/reconnected`, `creative.project.synchronized`, asset transfer progress/complete events | A-DUR-02, A-CANON-02, A-ASSET-02, A-TEST-04; acknowledged durable ops not lost |
| V-MULTI-10 | Show placeholder/proxy partial-sync project usable, explicit partial indicator; corrupt asset rejected and recovered; quota/bandwidth visible; dashboard queue/ops/bandwidth/latency accurate | placeholder_used, hash_rejected, transfer events, dashboard query assertions | A-ASSET-03/05, A-DASH/A-NET-04; partial not claimed complete |
| V-MULTI-11 | Fork shared project, change it independently, verify shared canon unchanged; when implemented/approved demonstrate branch compare/merge or show explicit deferral decision; demonstrate host clean shutdown/crash migration, stale host rejoin rejection, partition read-only/fork behavior; tamper/replay/unauthenticated packet attempts rejected | `creative.project.forked`, `creative.host.authority_changed/stale_rejected`, compare/merge or decision record, auth denial/audit events, client reconnect/sync events | A-CANON-04/06, A-DUR-03/04/05, A-TEST-04, A-NET-06/A-PERM-05; no two authorities/parent mutation/tamper acceptance |

### 21.3 Gate 1 requirements

Gate 1 passes **only** when all required capabilities have automated assertions
(§15/§17/§18) AND the visible single-user + multiplayer demonstrations above are
exercised/observed in the normal application, with every step correlated to
structured journal events and state assertions. Required proof package per
claim: pinned commit/build_id/EXE+game generation, run_id/manifest/journal paths,
scenario definitions/assertions with expected/actual/tolerance/pass and
`matched_event_refs`, prohibited-event checks, regression/mutation results,
performance distributions for relevant budgets, visible demo recording/review
notes, and separate human visual/multiplayer notes (not substituted for
machine evidence). Build/compile success alone proves nothing about behavior;
no hard-coded "test passed" without live scenario observation. Missing optional
scope (e.g. host migration longer-term) must be explicitly marked unproven or
deferred by owner decision, not silently passed.

### 21.4 Gate 2 requirements (human acceptance; do not self-accept)

The owner must personally use MiMITA to create **actual video projects**
(montages) and record explicit acceptance; automated verification cannot
substitute. Follow the scientific method: observation (existing editors create
friction and lack replay-world editing/collaboration), hypothesis (MiMITA's
generalized replay-aware scriptable creative environment can replace the
owner's existing video-editing workflow), experiment (owner repeatedly creates
real montages in MiMITA; first exported montage is an intermediate milestone,
ultimate goal is replacing conventional editors). Measure/record: total creation
time, waiting time, failed operations, unexpected behaviors, external software
operations required, repetitive actions, repetitive actions that cannot be
automated, number of C++ rebuilds required, number of Lua hot reloads required,
lost edits, collaboration issues, export failures, missing creative
capabilities. Include owner subjective assessment of scrubbing/selection/
playback/editing clarity/audio-visual feel separately from machine evidence.
Do not declare Gate 2 passed without the owner's explicit verdict. First
exported montage does not prove the ultimate replacement goal.

---

## 22. Unresolved decisions and risks/mitigations

### Unresolved decisions (owner/Stage 3 must resolve before relevant implementation)

1. **Project format/packaging:** universal `.mproj` vs per-kind project envelope
   and file extension/package layout; reconciliation of existing video/world/
   replay stores; one kernel project ID with schema handlers vs migration.
2. **Visibility defaults & identity:** private-by-default vs public-default;
   account/guest/AI principal identity, decentralized identity target, offline
   identity and permission scope; how room codes/passwords/approvals map to
   accounts/AI tokens.
3. **Undo/semantics:** author-scoped inverse vs rollback pointer; transaction
   grouping/eligibility across sessions/branches/reconnect; approval-required
   undo; conflict resolution authority.
4. **Deleted data:** whether irreversible shared-project deletion exists at all;
   tombstone/restore retention/GC policy; abandoned-request escalation policy.
5. **Replication/canon:** server-ordered kernel + optional CRDT/merge vs CRDT
   primary; conflict strategy per operation class; subscription/fanout and
   topology for scale (1M open, not claimed); data encryption/transport security
   expectations; offline local edits queue vs fork policy.
6. **Partition/failover guarantees:** what acknowledged-operation durability and
   availability are achievable; automatic vs manual host migration scope/timing;
   eligible successor rules; authority epoch/fencing design.
7. **External libraries:** whether LGPL dynamic FFmpeg/MLT acceptable; GPL
   ffmpeg.exe redistribution/replacement plan; OTIO adoption/adapters; ImGui
   optional usage; CRDT FFI runtime; OpenFX native plugin trust; missing
   third-party notices file.
8. **Lua/editor security & capabilities:** default-deny migration for existing
   world scripts; editor context isolation/threading; hot reload state policy;
   which native bindings in first slice; custom shader/Lua effect sandbox.
9. **Video/audio/product defaults:** final panel/timeline UX, first slice vs
   full contract order, `.mproj`/export container/codec matrix, embedded editable
   project data feasibility, portable asset licensing, performance reference
   hardware/workload thresholds/preview degradation, BPM/beat algorithm and
   approved MP3 encoder, raw DAW flow reconciliation.
10. **Replay-world scope:** exact addressable recorded entities/properties,
    vertex/pose editing extent, override vs simulation replay, camera tracking
    solver/update mode, HUD/caption editing representation.
11. **Scale/performance targets:** "where practical" thresholds (scrub/keyframe/
    reload), idle CPU/memory baselines, sample sizes/percentiles for acceptance,
    1M participant topology open decision.
12. **Network packet security (Stage 3):** threat model and owner decision for
    authenticated/encrypted gameplay+creative packets/identity verification
    (AEAD/key exchange/replay protection via app layer vs ICE/transport/room
    policy), or explicit scope limitation; until implemented, do not claim
    private/public sessions are encrypted.
13. **Concerns/locks and branch merge:** whether locks advisory vs blocking and
    who may expire/override; whether concerns share request queue/history;
    whether branch compare/merge is in scope or explicitly deferred after
    fork/sync.
14. **Download policy/effects:** exact default thresholds/context/preferences
    and confirmation UX; owner-approved unsupported/out-of-scope decisions for
    any effect in the roster matrix; motion-blur/DOF temporal/depth inputs and
    cost budgets.

### Risks and mitigations

| Risk | Mitigation / owner |
|---|---|
| Per-editor stacks recreate networking/undo/history/assets | Enforce one kernel (§8/§9), cross-editor verification, no duplicate store/event owners; C01/C04/C11 reviews |
| Overdesign/unproven abstractions delay owner result | Shortest vertical slice (video 10s→90s) after foundations, demand concrete beneficiaries for each mechanism, independent Stage 3 audit |
| Source/spec claims mistaken for runtime functionality | Evidence classifications; exclude declarations/config/GUI/spec claims as proof; visible Gate 1 + journal assertions; Stage 3 verification audit |
| GPL/license contamination and missing notices | C15 license gate before integration; external GPL subprocess only with compliance decision; add missing third-party notices; no unverified license claims |
| Lua/script/asset/shader sandbox escapes & untrusted projects | Default-deny all contexts, fix luau_eval/editor context, path/zip/symlink/resource validation, quotas, negative/mutation security tests; C03/C12 |
| Destructive ops/privilege escalation/deadlock | Durable request/approval schema, revalidation, tombstones, delegation/revocation, abandonment escalation; C12 tests |
| Split-brain/lost edits during disconnect/crash/migration | Durable journal/mirror, authority epoch/fencing, conservative partition policy, fault/crash tests, honest guarantees; C13 |
| Performance regressions under editing/export/transfer/script load | Measure named workloads/hardware with percentiles, background jobs, resource scheduling, budget events/regression ratchets; C14/C03/C09/C10 |
| Header/packet/build contention across parallel agents; hot-reload state loss | Ownership boundaries/central schema coordination, header fanout checks, Lua-first cycles, build notes/trains/dev-loop only, per-script validation/state policy |
| Existing dirty work/concurrent agents overwritten | Read/preserve baseline, coordinate via agent-coord, edit only owned files, append-only issues/docs, no reverts of others' changes |
| Missing/wrong media decode/format promises | Explicit decoder inventory/probe/fixtures/corrupt tests; no universal compatibility promise; relink/missing events |
| Packet spoofing/tampering/plaintext or false encryption claims | Auth principal/encryption threat model decision, AEAD/identity tests, deny tamper/replay/spoof, explicit scope limitation; C10/C12 security |
| Building parallel suite/fault harness or ignoring existing capability | Stage 3 mandates reuse/generalization of rl-regression.py suites and badconn presets; code review rejects duplicate runner/simulator |
| Preview/export mismatch or invalid output marked valid | One compose/render path, full container+decode validation, output hash/streams/frame/audio assertions, mutation tests |
| Test suites pass while behavior broken | State assertions independent of success events, negative detectors, mutation rejection for intended reason, visible Gate 1 correlation, human Gate 2 |
| Historical evidence pruned (raw journals missing) | Persist reports via `measure-events.py`/issue evidence; cite raw path only when present; label VERIFIED caveats explicitly |

---

## 23. Cold-agent test evaluation (prompt §47)

An agent with no conversation knowledge can answer all required questions from
this package:

- **What the product must do / why?** §1 vision, §2 36 requirements with prompt
  sections and provenance, DRAFT architecture spec rules.
- **What already exists / which code to inspect?** §4 inventory, ledger 102
  capabilities with `source_locations`/symbols/exposure/evidence/repository_commit,
  exact `path:line` citations; §6 scope.
- **What to reuse / not duplicate?** §4 existing owners, §8 reuse map,
  §9 rejected alternatives, §12 ownership boundaries, §3.2 contradictions.
- **What to implement / dependencies?** §5 missing inventory, 15 child issues
  with scopes/dependencies/acceptance, §11 graph/order/vertical slice, §13
  milestones, ledger `implementation_dependencies`.
- **Which agents own components / how coordinate?** §12 ownership map, AGENTS
  gate rules (root dev-loop build authority, build notes/approval/trains, no
  worktrees/second loop, coordination tools, Lua-first cycles, header fanout).
- **Which events must appear / must not appear?** §14 exact proposed and
  existing event contracts + §16 prohibited list with independent detectors.
- **Which assertions/mutations/tests must pass/reject?** §15 134 positive
  assertions with observed/expected/comparison/tolerance/time/failure, §17 60
  regression test specifications, §18 54 mutation definitions (results marked
  pending), §19 14 fault modes, §20 convergence/performance.
- **Which runtime workflows visibly work / completion?** §21 12 single-user +
  11 multiplayer scenarios, Gate 1 and separate Gate 2 requirements, §24
  completion report and traceability, ledger validation, Stage 3 prompt.

Self-check result after Stage 3 corrections: **sufficient** for a cold agent
to start implementation of ready child issues without prior conversation,
subject to explicit unresolved decisions/pending proofs. Stage 3 review found
and corrected stale verification/harness claims, added missing capabilities/
assertions/events, and appended per-issue readiness pointers; see findings doc. Known weakness to audit: some
requirements' detailed numeric tolerances/workloads are proposed and need owner/
Stage 3 confirmation; existing dirty work/concurrent changes can alter cited
lines; ledger entries inherit family-level verification IDs so a capability's
specific witness scenario must be selected when implementing.

---

## 24. Completion report (prompt §49)

- **Repository commit investigated:** `53c5b2fbfb4019b790f942aeec583992dc4e3b4e`
  (branch `codex/creative-studio`; dirty/untracked baseline preserved, not
  cleaned or merged).
- **Specifications inspected:** listed in §3 (creative-tools/*, creators/*,
  live-collaboration/*, replay, world-projects, mods/luau-scripting, code-editor,
  hotreload, animations, effects, gui, networking, data-saving, music, camera,
  debug-logging, dev-loop/performance/accessibility/distribution references,
  plus related handoffs/investigations/issues).
- **Repository areas inspected:** `src/` (luau, gui, render, audio, replay,
  worldproject, network, auth, terminal/devtools, mapeditor, entities, effects,
  camera, persistence, debug, perf, notifications, host/job bridge, modules),
  `config/`, `shaders/`, `devscripts/` (dev-loop, scenarios, quality, perf,
  network trace), `docs/`, `external/`, `include/`, `tools/`, `replays/`,
  `logs/` (current run evidence), tests/fixtures; website/coordinator auth/API
  touch points; external upstream repos via web.
- **Capabilities identified:** **102** after Stage 3 corrections + Stage 4
  Agent 1 progress (ledger `summary.capability_count`).
  - **VERIFIED:** 2 (`CAP-VIDEO-PROJECT-STORE` historical pinned run report
    with raw journal absent now; `CAP-EVT-CANONICAL-JSONL` current journals).
  - **IMPLEMENTED (unverified):** 28 (Stage 4 promoted
    `CAP-VERIFY-CONVERGENCE-CHECK` and `CAP-EXT-BASELINE`).
  - **PARTIAL:** 32.
  - **NATIVE_ONLY:** 1.
  - **DUPLICATED:** 1.
  - **MISSING:** 38.
  - **UNKNOWN:** 0.
  - (Counts match ledger `summary.status_counts`; no counts invented. All 100
    non-VERIFIED capabilities are explicitly unverified/no runtime proof.
    Stage 3 added: CAP-NET-TRANSPORT-ENCRYPTION, CAP-REPLAY-FACTORY-BROWSER,
    CAP-CREATOR-PROJECT-BROWSER, CAP-VIDEO-DISPLAY-SETTINGS,
    CAP-ORDER-CONCERNS-LOCKS-MISSING, CAP-CANON-BRANCH-COMPARE-MERGE-OPTIONAL;
    reclassified CAP-VERIFY-SUITE-RUNNER and CAP-VERIFY-FAULT-PARTIAL as PARTIAL
    to match existing rl-regression.py/badconn evidence.)
- **Requirements:** 36; orphaned requirements = 0; unknown requirement refs = 0;
  capabilities without requirement/evidence/test refs = 0.
- **External projects investigated:** 16 candidates with pinned upstream
  versions/commits (Blender, OpenTimelineIO, FFmpeg, MLT, Kdenlive, OpenShot,
  Olive, Godot, Dear ImGui, miniaudio, aubio, OpenFX, Git, Syncthing, Yjs,
  Automerge) plus local vendored/header dependency inventory; unknowns explicitly
  recorded (license wording, module dependencies, FFI paths, etc.).
- **Existing tests found:** canonical scenario runner (current source already
  persists assertion_id/tolerance/experiment_boundary/matched_event_refs and
  supports ordered/causal/approx assertions) with **120 scenario JSONs + 4 suite
  manifests** under `devscripts/scenarios/suites/`, 42 `devscripts/quality/test_*.py`
  scripts, existing suite runner `devscripts/rl-regression.py`
  (`--suite/--run/--compare/--record`, unit tests
  `test_rl_regression_suite.py`/`test_rocketgpu_regressions.py`), existing
  network impairment simulator `badconn` (latency/loss/reorder/blackout presets),
  perf-goal-gate self-test (26 mutations), `check-json-contracts.py` runtimeTests,
  physics oracle fault tests, network trace tests/scripts, existing Lua/creator/
  map/animation/screenshot scenarios, replay JSONs/files, dev-loop multi-instance
  run infrastructure. No creative video/audio/collab suite/baseline or runtime
  proof exists; reuse existing tools rather than duplicating them.
- **Missing verification contracts:** all proposed `creative.*` event families
  (no emitter yet), emitted/validated `video_editor.*`/`audio_editor.*` gaps,
  `collab.*` events (spec only), replay lifecycle/export canonical events,
  `functions` discovery contracts, 100 non-verified capabilities lack runtime
  proof; creative scenarios/suites/fixtures, assertion-operator mutation coverage,
  duplicate/bandwidth/crash/partition/migration fault orchestration (existing
  badconn covers latency/loss/reorder/blackout), convergence verifier, creative
  performance harness, visible Gate 1 pack remain pending.
- **Highest-leverage implementation items:** C01 creative kernel, C02 capability
  registry/discovery, C05 recording completeness + stable IDs, C14 incremental
  verification extension (reusing existing runner/suite/badconn), C15 license/
  notices/codec decision; then C04 shared property/keyframe/rational-time/
  timeline model. C14/C15/C01/C02/C05 can execute simultaneously after Stage 3;
  see readiness matrix in findings doc.
- **Critical path:** Stage 3 audit (complete) → parallel C01/C02/C05 (+C14/C15
  concurrent) → C04/C03 → C06/C08/C09/C10 → C07 video slice/Gate 1 single-user
  and C11→C12/C13→multiplayer Gate 1/migration; Gate 2 owner acceptance after
  visible Gate 1. C14 is no longer a hard gate for C01/C02/C05/C09 (extended
  concurrently).
- **Stage 3 independent review:** **completed** by
  `opencode-creative-platform-stage3-review`; see
  `docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md`
  (verdict APPROVE_WITH_CORRECTIONS; findings S3-001.. and verification log;
  all corrections applied to docs/ledger/spec/issues/dependencies).
- **Remaining blockers:** dependency-blocked child issues (see readiness
  matrix: C03/C04 wait C01+C02; C06 waits C04+C05; C09 waits C04+C15; C08 waits
  C03+C04+C15; C10 waits C01+C02; C11 waits C10; C12 waits C11+C03; C13 waits
  C10+C11; C07 waits all listed prerequisites); §22 unresolved owner decisions
  (project format/visibility/undo/deletion/scale/topology/partition guarantees/
  LGPL choices/security defaults/UX/performance thresholds/**packet encryption
  threat model**, branch merge scope, lock/concern policy, download/effects
  decisions); missing third-party notices; no product implementation/build/
  runtime/Gate 1/Gate 2 evidence; build approvals required before any native
  change.
- **Created issue IDs:** parent `issue-7fa82d2dcce5`; children:
  C14 `issue-f672e2f8db63`, C15 `issue-9e9f2c635018`, C01 `issue-7c09f9f8bea1`,
  C02 `issue-0e45626f7eda`, C03 `issue-85403918c14e`, C04 `issue-bb26b5394484`,
  C05 `issue-09ac398deea2`, C06 `issue-55a96d192b8b`, C09 `issue-54de55cb8e5e`,
  C08 `issue-5bff685c4248`, C07 `issue-56cb9a62608a`, C10 `issue-e60d14559ef0`,
  C11 `issue-85aa7124fd13`, C12 `issue-caa9d07795b2`, C13 `issue-af4e159c96e5`.
  (Issue docs generated under `docs/issues/capability/`; dependency IDs stored in
  tracker and ledger `workstreams`.)
- **Created documentation paths:**
  - `docs/investigations/2026-12-15-creative-platform-investigation.md` (this file)
  - `docs/investigations/2026-12-15-creative-platform-capability-matrix.json`
  - `docs/investigations/2026-12-15-creative-platform-stage3-review-prompt.md`
  - `docs/specs/creator-tools/creative-platform-architecture.md` (DRAFT proposed)
  - `docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md`
    (Stage 3 independent review findings/corrections/readiness matrix)
  - final session changelogs under `docs/changelog/2026-12-15/` (Stage 1-2 and
    Stage 3; each validated with `devscripts/changelog.py --validate`, Decision
    record included).
- **Stage 3 review prompt/result location:**
  `docs/investigations/2026-12-15-creative-platform-stage3-review-prompt.md`
  (prepared prompt; executed by separate reviewer identity) and
  `docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md`
  (findings, evidence, corrections, verdict, readiness matrix).
- **Inaccessible/limited areas:** no runtime app/GUI/video/audio/collab testing
  or builds; raw old journals sometimes pruned; external repo some files/
  transitive licenses/interfaces unverified (recorded); concurrent uncommitted
  changes may alter line numbers after this report.
- **Explicit non-claims:** no product implementation; no build performed; no
  product executable/runtime tests/scenarios; no Gate 1; no Gate 2; no human
  acceptance; no claim that existing specs' targets are implemented. Stage 3
  was an independent document/specification review only (not implementation
  proof).

---

## 25. Traceability and ledger validation summary

- **Requirement → capability:** all 36 requirements map to ≥1 of 102 capability
  IDs (ledger `requirements[*].capability_ids`; 0 orphaned, 0 unknown refs).
- **Capability → implementation workstream/issue:** every ledger entry has
  `implementation_dependencies` (parent or child issue ID) and `workstream`;
  every child issue maps to non-empty capability IDs (see `workstreams`).
- **Capability → verification:** every entry has expected/prohibited events,
  assertion IDs, regression-test IDs, mutation IDs, visible scenario IDs and
  performance requirements (family contracts in §14–§21). 100/102 capabilities
  are explicitly unverified (`traceability.unverified_capabilities_count`), and
  none is hidden. Every entry also carries `repository_commit` and
  `existing_assertions` (empty list means none found/recorded for that capability).
- **Existing owner issue links (non-duplication):** parent/child evidence links
  existing issues `issue-5534074d9309` (long-horizon creator umbrella),
  `issue-495b31431059` (Lua-first architecture), `issue-565902eed8a7` (creator
  workflow), `issue-612ce59ed73d` (replay export/video editor repair),
  `issue-421c5be1669f` (map/world live collaboration/forks),
  `issue-2ecdfa48ec44` (decentralized world sharing/lineage),
  `issue-75220121d993` (nodes/connections ontology),
  `issue-1d6b66cb34b7` (creator-first priority evaluation),
  `issue-2fdc23e19756` (image editor), `issue-2d4032ac8044` (animation editor),
  `issue-f671d8d149fd` (RPG vertical/monster authoring),
  `issue-693dc91ad59b`/`issue-414b88065a16` (updates/live editing; duplicate
  pair noted), `issue-72fedaa9334b` (My Creations/Lua disaster),
  `issue-22e043046cd0` (normalized creator input). New child issues summarize
  how they extend/replace gaps rather than duplicating owner work.
- **Validation commands/results (Stage 1–2 + Stage 3):** ledger generator asserts
  unique CAP IDs/known workstreams/known requirements/orphans empty; JSON
  read-back parse; 16 issues created via `agent-issue.py`; Stage 3 checked all
  source/line/ID links, re-verified existing runner/suite/badconn/encryption/
  Lua proof-event/camera citation claims, patched docs/ledger/spec/tracker
  issues/dependencies, validated spec-lint (0 errors/0 warnings) and changelogs;
  no product build or runtime/test execution performed.

---

## Appendix A — Ledger field mapping (prompt §45)

Each capability in the JSON includes: `capability_id`, `requirement_ids`,
`repository_commit`, `description`, `status`, `source_locations`, `existing_symbols`,
`existing_callers`, `dependencies`, `native_exposure`, `lua_exposure`,
`console_exposure`, `network_exposure`, `existing_tests`, `existing_events`,
`existing_assertions`, `runtime_evidence`, `missing_behavior`, `external_reuse_candidates`,
`license_constraints`, `implementation_dependencies` (issue IDs), `workstream`,
`expected_events`, `prohibited_events`, `assertions`, `regression_tests`,
`mutation_tests`, `visible_runtime_scenarios`, `performance_requirements`,
`unresolved_questions`, `recommended_action`, plus optional `duplicate_of` and
`evidence_confidence`. Top-level includes `summary`, `requirements`,
`external_reuse` (full candidate matrix), `workstreams` (issue mapping),
`traceability`, `validation`, `classification_definitions`, `evidence_classes`,
`durable_documents`, `issue_mapping`, `stage3_review`.

## Appendix B — Investigation evidence log (representative; no build/run)

- Phase 0: `agent-coord.py begin --agent opencode-creative-platform-audit
  --task "Stages 1-2 creative platform capability investigation, ledger,
  parent+child issues, Stage 3 review prompt"`; `board` inventory; announced
  audit via `send` to `creator-studio-vision-specs`,
  `creator-studio-full-target`, `creator-studio-issue-structure`,
  `live-editing-spec-clarification` (appended to `issue-5534074d9309`
  discussion); `activity set` investigating; `sync`/context lookup found user
  contexts `ctx-e14f81b46c34` (original prompt message) and `ctx-d3f5386f8677`
  (proceed instruction); baseline `git status --porcelain=v1` (69 entries) and
  `git diff --stat` saved for preservation/changelog.
- Five read-only subagent investigations (spec audit; native C++; Lua/console
  registry; network/assets/replay/events; external reuse/license web research).
  Their prompts were automatically captured by the prompt plugin into user
  context entries and some issue docs (append-only repository behavior; recorded
  in changelog; no product source changed).
- Repo inspection commands: recursive `rg`/grep over `src`, `config`, `docs`,
  `shaders`, `devscripts`, `external`, `include`, `tools`, `logs`, `replays`;
  direct reads of `docs/specs/creator-tools/*`, `live-collaboration/*`,
  `world-projects/*`, `replay/replay.md`, `mods/luau-scripting.md`,
  `debug-logging/canonical-jsonl.md`, `dev-loop.py` assertion/evaluator sections,
  `src/luau/luau-script-host.*`, `src/replay/video-project-store.*`,
  `src/replay/replay-scene.h`, `src/worldproject/*`, `src/gui/*`,
  `src/render/post-fx.*`, `src/audio/*`, `src/network/*`, `src/devtools/terminal.*`,
  `config/luau/capabilities.json`, `config/debuglogger.json`,
  `docs/issues/*`, `docs/changelog/*`, license files, `tools/ffmpeg.exe` metadata.
- Notable verification checks: `src/live-code` absent; config capabilities
  count 69; `dev-loop.py` supports `event_sequence`/`event_fields_equal`/
  `event_causal_link`/`event_field_approx_equals` (older audit superseded);
  no `functions` discovery command; no in-game dashboard; no file-dialog API
  symbols; no video_editor events in current searched journals; historical
  video-project run report exists in changelog/issue but raw journal path not
  present; `docs/third-party-licenses.md` missing; README/LICENSE MIT.
- Issue creation: temp script invoking `devscripts/agent-issue.py` 16 times
  (parent + 15 children) with source `file`, quote from prompt, context
  `ctx-e14f81b46c34`, evidence JSON; outputs mapped in ledger `workstreams`.
  Retries handled SQLite lock; no failure remained.
- Validation/artifacts: ledger JSON dumped/read-back by generator assertions;
  investigation/spec/review prompt written; final changelog validated; no
  `build.py`/compiler/dev-loop build/EXE/game run invoked.
- Stage 3 independent verification (`opencode-creative-platform-stage3-review`):
  re-read prompt/docs/ledger/issue docs; ran recursive searches and direct source
  reads (`dev-loop.py` assertion/evaluator/journal code, `rl-regression.py`,
  `scenarios/suites/*.json`, `src/network/badconn/*`, `tools/test-networking.py`,
  `docs/specs/networking/networking.md` encryption TODOs, `src/luau` host/runtime/
  code editor, `external/luau` submodule commit release/748, camera/config files,
  `src/replay/replay-factory.h`/`replay-scene`/`video-project-store`, GUI My
  Creations/Create/media, notifications, Lua proof events, license files/README);
  found/corrected S3-001..S3-017; checked line/path references; added missing
  capabilities/fields/assertions/events/tests/mutations; removed unnecessary
  hard C14 dependencies for C01/C02/C05/C09 in tracker/ledger; appended
  corrections/readiness notes to affected issues; wrote findings/readiness doc
  and Stage 3 changelog. No product implementation/build/runtime/Gate claim.


---

## 26. Stage 4 coordinator progress (living; Agent 1)

**Coordinator:** `opencode-creative-platform-agent1` (Agent 1 of 4), claimed C14
`issue-f672e2f8db63` and C15 `issue-9e9f2c635018`; peers: C01
`creative-kernel-agent2`, C02 `creative-c02-agent3`, C05
`opencode-creative-platform-agent4`. Shared contract:
`docs/investigations/2026-12-15-creative-platform-stage4-integration-contract.md`.

### C14 verification foundation — implemented pure/self-test foundation

- Added `devscripts/creative-verify.py` (fixtures, mutations, convergence, perf,
  gate1-pack, fault-matrix, all) reusing existing `dev-loop.py` evaluator,
  `measure-events.py` parsing/percentiles, `rl-regression.py` suites, badconn
  presets and delegating 240 FPS/60 Hz gate to `perf-goal-gate.py`.
- Extended `devscripts/dev-loop.py`: duplicate explicit assertion ID validation;
  optional finite non-negative tolerance for `event_fields_equal` /
  `event_causal_link` numeric comparisons; preserves existing assertion_id/
  tolerance/experiment_boundary/matched_event_refs persistence.
- Generalized `devscripts/rl-regression.py` docstring/help for arbitrary suite
  manifests (existing RL/network/animation suites; no second suite runner).
- Added `docs/investigations/2026-12-15-creative-verification-gate1-pack.json`
  (23 visible scenarios, all 36 prompt-required steps, contract-only
  `gate1_claimed:false`), `...-fault-matrix.json` (14 F-* modes; 4 existing
  badconn reuse, 10 extension_needed; 10 presets cover latency/loss/reorder/
  blackout), and persisted report
  `docs/investigations/2026-12-15-creative-verification-report.json`.
- Added `devscripts/quality/test_creative_verification.py`: 17 tests passed;
  existing `test_dev_loop_scenario_contract.py` 20 tests and
  `test_rl_regression_suite.py` 15 tests passed. `creative-verify.py all`
  passed: 56 fixture cases + 9 validation, 10 mutations + guard, 10 convergence
  cases, 4 perf cases, 23 gate1 scenarios/36 steps, 14 fault modes.
- **Remaining C14 work (blocked on product features/peers):** live creative
  scenario JSONs/suite baselines/baseline files, live Gate 1 execution and
  pinned journals, duplicate/bandwidth-cap/crash/partition/migration fault hook
  implementation + live fault runs, creative live workload/hardware
  performance measurements. No Gate 1/Gate 2 claim.

### C15 external reuse/licensing — decision, notices, checker implemented

- Added `docs/third-party-licenses.md` (fixes missing README-linked notices;
  external submodules/headers/GLFW/zlib/miniaudio/nlohmann/tinygltf/cgltf/stb/
  qoi/nanosvg/micropather/ffmpeg.exe GPL external subprocess/RocketSim ref pin).
- Added `docs/investigations/2026-12-15-creative-platform-license-decisions.json`
  and `docs/specs/creator-tools/creative-platform-licensing.md` covering all 16
  candidates + local inventory + input/output codec/decoder owner matrix + owner
  gates; no new external library/codec integrated. Existing miniaudio retained;
  GPL candidates rejected for linking/copying; FFmpeg external subprocess only
  with redistribution owner gate; MLT/LGPL/OpenFX/OTIO/ImGui/Syncthing/Yjs/
  Automerge deferred/gated; aubio excluded.
- Added `devscripts/check-third-party-licenses.py` +
  `devscripts/quality/test_creative_third_party_licenses.py` (13 tests passed)
  and report `docs/investigations/2026-12-15-creative-platform-license-check.json`
  (16 candidates, 26 local components, 4 owner gates, only existing miniaudio
  approved).
- **Remaining C15 owner items:** `C15-GATE-FFMPEG-BINARY-REDISTRIBUTION`,
  `C15-GATE-LGPL-DYNAMIC`, `C15-GATE-OPENFX-TRUST`, exact MicroPather/GLAD/
  raylib notice verification, and any future new dependency decision. No product
  codec/library integration done by C15.

### Peer/Wave 0 state at this report

C01 (Agent2), C02 (Agent3), C05 (Agent4) are implementing concurrently under the
shared contract; no dependency completion has been validated yet, so no new
child issue is unlocked at this point. Agent 1 will validate peer evidence when
reported, update ledger/parent, and publish newly unlocked C03/C04/C10 (after
C01+C02), C06/C09/C08/C11/C12/C13/C07 as their prerequisites complete.
