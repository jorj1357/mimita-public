# Creative platform architecture (proposed, DRAFT)

**Purpose:** define the smallest general creative kernel that lets MiMITA host
Lua-authored, local-first, live-collaborative editors (video first) without
per-editor networking, history, undo, asset, keyframe or permission
implementations.
**Audience:** creative-tools, Lua/Luau, networking, persistence, replay,
rendering/audio, verification and build-coordination owners.
**Status:** DRAFT — proposed target contract; **Stage 3 independent review
completed and corrections applied** (see
`docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md`).
No implementation is authorized by this document alone; implementation is
tracked by the creative-platform parent issue `issue-7fa82d2dcce5` and its
dependency-linked child issues (see the ledger `workstreams` and investigation
§11/§13).**

**Stage 3 corrections applied here:** (1) authenticated packet encryption/
identity verification is explicitly required or must be recorded as an
owner-approved scope limitation — current `networking.md` lists it as future
work and no per-packet implementation was found; (2) concerns/disputes on
operations/objects and optional TTL-bounded advisory temporary locks are first
class; (3) branch compare/merge/reconciliation is tracked as optional longer-term
after canon/mirror/view/fork; (4) download confirmation policy, transfer controls
and asset GC/retention are explicit; (5) effect roster/motion-blur/DOF depth/
temporal inputs are explicit and verified by matrix; (6) verification reuses the
existing `dev-loop.py` scenario runner (already persisting assertion IDs/
tolerance/matched refs), `devscripts/rl-regression.py` suite runner and
`badconn` network impairment presets rather than building parallel harnesses.
**Does not:** authorize product code, require internet access for local
creation, permit unrestricted native filesystem/OS access from Lua, replace the
fixed 60 Hz simulation or make human acceptance claims.

**Provenance:** derived from the user prompt at
`C:\Users\guita\OneDrive\Desktop\porm.txt` (user contexts `ctx-e14f81b46c34`,
`ctx-d3f5386f8677`) and existing specs, especially
[`creative-everything.md`](creative-everything.md),
[`video-editor.md`](video-editor.md), [`mimita-daw.md`](mimita-daw.md),
[`creator-studio.md`](creator-studio.md), [`code-editor.md`](code-editor.md),
[`../../specs/mods/luau-scripting.md`](../mods/luau-scripting.md),
[`../live-collaboration/live-collaboration.md`](../live-collaboration/live-collaboration.md),
[`../live-collaboration/live-revision-protocol.md`](../live-collaboration/live-revision-protocol.md),
[`../replay/replay.md`](../replay/replay.md),
[`../world-projects/world-projects.md`](../world-projects/world-projects.md) and
[`../hotreload/live-editing-and-hot-reload-architecture.md`](../hotreload/live-editing-and-hot-reload-architecture.md).
The full capability audit is
[`../../investigations/2026-12-15-creative-platform-investigation.md`](../../investigations/2026-12-15-creative-platform-investigation.md)
with its machine-readable ledger
[`../../investigations/2026-12-15-creative-platform-capability-matrix.json`](../../investigations/2026-12-15-creative-platform-capability-matrix.json).

## Scope / does not

- C++ provides reusable native capabilities and performance-critical kernels.
- Lua/Luau defines application behavior, editor windows/GUI composition,
  workflows and creative effects wherever practical, over reviewed bindings.
- Every editor (video, audio/DAW, 2D/image, 3D/world, animation, code, and
  user-created editors) uses one operation/history/collaboration/asset/time
  foundation. No editor gets a private networking, undo, versioning or asset
  transfer implementation.
- Local editing is complete offline. Remote collaboration is additive.

## Spec as a magic wand

If this spec is implemented 1:1, every good event appears with its required
fields, no prohibited event appears outside the named failure path, and the
visible reference workflows work for the owner. Anything less means either the
implementation or this spec is wrong and must be corrected.

## Evidence contract (summary; exact rows in the investigation)

- **Common envelope:** every event uses the existing `StructuredLogger`
  canonical JSONL envelope (`run_id`, `instance_id`, `role`, `pid`, `launch_id`,
  `build_id` when available, `tick`, UTC `wall_time`). No second event log.
- **Good event families (proposed names unless marked existing):**
  - `creative.operation.{requested,validated,authorized,rejected,accepted,applied,persisted,replicated,acknowledged,conflict,undone,redone}`
  - `creative.project.{created,opened,saved,restored,forked,synchronized,diverged}`
  - `creative.capability.{described,called,denied}`
  - `creative.keyframe.{created,updated,deleted,evaluated}`, `creative.timeline.seek_completed`
  - `creative.asset.{registered,requested,transfer_queued,transfer_started,transfer_progressed,transfer_completed,transfer_failed,hash_verified,hash_rejected,placeholder_used}`
  - `creative.client.{joined,disconnected,reconnected}`, `creative.host.{authority_changed,stale_rejected}`
  - `creative.request.{created,resolved,expired,revalidated}`
  - `creative.render.{started,progressed,completed,failed,validated}`
  - Existing owner events remain authoritative for their domains and must not
    be renamed: `video_editor.*`, `audio_editor.*` (specified), `luau.*`,
    `code_editor.*`, `collab.*` (specified), `scenario.*`, `agent.command.*`,
    `input.normalized`.
- **Bad events:** unauthorized/duplicate/replayed operation accepted, stale
  base silently applied, asset marked verified without matching hash,
  unapproved destructive op applied, stale host accepts authority, second
  authoritative host, render validated without full decode, source replay
  mutated, Lua capability/path escape, lost durable operation, unexpected
  divergence, crash.
- **Numbers:** rational clocks for source tick/timeline/audio/frame; tolerance
  rules in the investigation (audio alignment within one output frame and one
  audio buffer quantum over the export unless a tighter owner contract applies;
  exact frame counts at rational rates; zero tolerance for hash/identity
  mismatches).

## Current state (facts at investigated commit `53c5b2fbf`)

- The repository already has strong native islands: replay recorder/player/
  editor/exporter, `VideoProjectStore` (create/add-replays/open queue jobs),
  `WorldProjectStore` (immutable versions, SHA-256 content, fork, drafts,
  package import/export), Luau 0.748 host/runtime (69 documented capabilities),
  custom GUI layout/widget system, map editor/gizmos, PostFX shader/FBO pass,
  host worker/job bridge, notification/tips system, terminal command registry,
  canonical JSONL logging, scenario runner and dev-loop multi-instance runs.
- These islands use separate stores, IDs, undo/history models and metadata.
  `src/live-code/*` referenced by `live-collaboration.md` is **not present** in
  the current tree; `config/luau/capabilities.json` is documentation only (no
  runtime loader) and several declared proof events are not emitted anywhere.
  Lua currently has no window/GUI/render-target/file-dialog/background-job/
  networking/file access beyond the fixed gameplay API. The video editor spec
  and playable slice are specification-only; no `video_editor.*` event appears
  in the inspected journals.
- See the investigation §7 for exact `path:symbol:line` evidence and §5 for the
  missing-capability inventory.

## Terms

- **Operation:** one validated durable creative mutation with stable ID, author,
  target, base revision, idempotency identity and server sequence.
- **View state:** ephemeral per-participant presentation/interface state
  (camera, playhead, playback, selection, cursor, zoom, layout, active tool)
  that is never a durable mutation or project hash input.
- **Canon:** authoritative accepted project/branch state owned by the current
  server authority.
- **Mirror:** durable local copy of authorized canon, operations and assets.
- **Fork:** independent project/branch with own history and parent provenance.
- **Recorded entity ID:** stable identity for a replay actor/object/effect/
  projectile/particle/HUD element across source ticks.

## Rules (draft; each becomes active only after issue acceptance)

### R-CREATIVE-OP-01 — One operation pipeline

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | All creative editors/clients | creative operation owner (`OperationService`, proposed) | - | 2026-12-15 |

GUI, console, Lua/Luau, AI agents and authorized remote clients submit the same
operation envelope to one validator/authority/applier/history/replicator.
Read-only queries and view state are not durable operations. No interface may
apply a creative mutation by bypassing the operation pipeline.

Numbers: proposed `config/creative/operations.json` (schema version, limits,
with matching `operation_id`/`project_id`/`revision`. Bad events: state change
without an operation event; duplicate application; unauthorized acceptance;
GUI-only mutation with no equivalent operation. Falsifier: two interfaces
performing the same visible edit produce different state/event/history results.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-REG-01 — Discoverable capability registry

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Console, Lua, remote discovery | capability registry extending `ConsoleCommand` + `config/luau/capabilities.json`; `src/luau/luau-script-host.cpp` | - | 2026-12-15 |

One registry describes every safe callable capability: name, namespace, source
location, description, argument/return types, defaults, permission/capability,
side effects, reversibility, persistent-state effect, emitted events, example,
contexts and remote-safe flag. Console `functions list [filter]` and
`functions describe <name>` and Lua inspection read the same registry; the
binding is validated against it at startup/test. Remote discovery filters by
caller permission and never exposes private filesystem/OS/native internals.

Numbers: proposed registry schema version and max result page. Good events:
undocumented bound callable; registry entry with no binding; remote discovery
of non-remote-safe capability. Falsifier: documented capability works
differently from metadata, or a bound native function is absent from
`functions list`.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-LUAAPP-01 — Lua-authored editors over reviewed native primitives

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Editor apps and interfaces | `src/luau`, `src/gui/gui-layout.*`, `ui-system`, host window/worker bridges, task child issue | - | 2026-12-15 |

Application windows/widgets, layout, drawing, text, input/hover/focus/drag/drop/
scroll shortcuts, clipping, render targets, shader/effect composition, audio,
video, project-scoped file dialogs/access, clipboard, notifications, background
jobs, networking operations and scene queries are available to Lua through
reviewed, bounded, permission-checked bindings routed to existing native owners.
A Lua GUI/app fix must not require a C++ rebuild unless the needed native
primitive is absent. Hot reload validates off-tick, keeps last-good, reports
file/line errors, and preserves or explicitly migrates app state.

Numbers: proposed per-script memory/safepoint/phase budgets and reload latency
plus `creative.capability.called/denied`. Bad events: script escapes sandbox,
callbacks after unload, whole-batch rejection hiding one invalid script,
empty capability list granting everything. Falsifier: a standard editor panel
change requires compiling C++, or a script accesses unrestricted OS/files.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-PROP-01 — Shared property, timeline and keyframe model

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | All editors | shared creative model (proposed) reused by replay/animation/replay editor owners | - | 2026-12-15 |

One property/keyframe/interpolation system serves camera, transform, audio,
video, effects, image, 3D and code-editor values. Supported types: scalar,
vector2/3/4, color, position, rotation/quaternion, scale, boolean, enum, string
with explicit per-type interpolation capabilities. Constant, linear, cubic
Bézier, quaternion nlerp/slerp and validated custom Lua interpolation are
supported where the type allows. Operations exist for keyframe insert/delete/
move/select/copy/paste/undo/redo/serialize/replicate; property inspector,
curve editor, selection and gizmo widgets are shared.

Numbers: proposed tolerance `1e-6` relative for linear interpolation, exact
`creative.keyframe.*`. Bad events: wrong property target/time/value/mode;
evaluation discontinuity at exact key; keyframe mutation not persisted/undone.
Falsifier: creating a camera keyframe at time t with value v/interp m does not
evaluate to v at t and obey m between keys after save/reopen/replicate.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-TIME-01 — Separate rational clocks

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Replay, video, audio, animation, render | shared timebase (proposed) + replay tick owner | - | 2026-12-15 |

Real-world UTC, server tick, simulation tick, source recording tick, timeline
time, presentation/sample time, audio sample index, output frame index and
animation time are distinct explicit domains with exact conversion. No
accumulated rounded durations. A 60 Hz source renders at 24/60/120/240/other
rational frame rates by sampling source time; continuous properties interpolate
and discrete events fire once at their exact recorded boundary. Speed ramps,
freeze, reverse, source-time remapping, ripple, catch-up (configurable
acceleration or source-time reposition) and anchoring are explicit data.

Reference case (must pass): clip at 100% until timeline 4.0 s; speed linearly
decreases to 0% at 4.5 s; during that interval playback advances exactly 0.25 s
of source footage; resynchronization restores source/timeline alignment without
dropping committed source footage (rendered output may sample fewer frames than
source ticks at lower output fps).

Good events: `creative.timeline.seek_completed`, `creative.render.*` with
source/timeline/frame positions. Bad events: drift > rational tolerance, beat
shift when output frame rate changes, event fired at wrong source tick.
Falsifier: changing output fps changes source/time mapping or event order.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-REPLAY-01 — Complete, non-destructive recording

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Gameplay/replay capture, creative source media | `src/replay/replay-recorder*`, `replay-player*`, scenario/creative capture child issue | - | 2026-12-15 |

A recording is an append-only compact lossless description of faithful observed
client/server gameplay and presentation: actor/object stable IDs, transforms,
velocities, cameras, weapons, projectiles, hitscan tracers, damage numbers/
effects, particles, decals, dynamic lights, materials, skeletal poses/
animations, audio events, GUI/HUD state, creation/destruction, map/asset
identities, RNG seeds and tick/event ordering. Testing and creative recordings
share one capture format; creative edits never mutate the source recording.
Long recordings write/read incrementally and verify source SHA-256.

Good events: existing replay event family plus proposed per-capability capture
coverage events (see investigation §14). Bad events: missing source element at
replay time, source hash mismatch, source replay mutated, silent substitution.
Falsifier: any recorded visible effect/state listed above is unavailable for
editing/reconstruction and no explicit unsupported classification explains it.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-VIDEO-01 — Reference video workflow

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Create → Video, editing, music sync, export, reopen | video editor/music/replay/export owners + child issue | - | 2026-12-15 |

The reference workflow in prompt §22–§23 works offline: Create → Video → new
project (UTC ISO-8601 default name, editable, 1920×1080/60 defaults, one-click
accept), import a recorded replay and music, immediate recorded-state
navigation, timeline zoom/scrub/playback/markers (M creates marker in selected
context)/trim/split/move/multi-track/media overlays/text/transitions/
adjustment layers/effects/camera tracks/world-object tracks/audio tracks,
waveform/volume/fades/BPM/beat/lyric annotations reusable across projects,
camera angles/effects, save/reopen/portable package/export real video with
background progress notification and open-output-folder action. Existing
`video_editor.*` events are the domain events; generalized `creative.operation.*`
events record the generic lifecycle.

Good events: `video_editor.project.saved/opened/clip.added/edit.rejected/media.missing/export.validated/export.failed` where implemented plus required new owner events. Bad events: edits vanish on reopen; preview differs from output; export reported valid before full decode; missing media silently substituted; source replay modified. Falsifier: acceptance session cannot be completed without external editor or losing edit.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-FX-01 — Extensible effects and compositing

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Preview/export/editor effects | `src/render/post-fx.*`, replay export target, shaders, future compositor + Lua effect child issue | - | 2026-12-15 |

Per-layer keyframed effect stacks and adjustment layers (affecting layers below
where applicable) can express monochrome, inversion, saturation, contrast,
brightness, gamma, chromatic aberration, motion blur, depth of field, fisheye/
FOV/vignette, crop/scale/stretch/resolution, transitions, image/text/GIF
overlays, masks, dynamic lighting and Lua-defined procedural shader effects,
without a dedicated C++ feature per new effect. Existing `PostFXData`/`PostFX`
primitives and shaders are reused; new effect definitions require validated,
bounded registry entries. Preview and export use the same composition path.
Stage 3 requires an effect roster coverage matrix (A-FX-05): every required
effect renders its reference result or has an explicit owner-approved
unsupported/out-of-scope decision; motion blur/DOF declare temporal/depth/
velocity inputs and cost budgets; adjustment layers affect only applicable
layers below.

Good events: effect/transition operations and render validation with effect
instance IDs/params; bad events: unbounded shader, preview/export mismatch,
unauthorized effect code execution. Falsifier: a registered simple visual
effect cannot be added to a timeline layer without recompiling C++.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-AUDIO-01 — Shared audio and reusable musical annotations

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Video audio, DAW, reusable music metadata | `src/audio/*`, `src/audio/music-manager.cpp`, future analysis/mixer child issue | - | 2026-12-15 |

Import/decode (probed, not extension-only), waveform generation, playback,
seek, mixing, volume automation, fades, independent speed/pitch, resampling,
BPM/beat detection, beat/lyric markers and audio-video sync are shared
capabilities usable in the video editor without switching apps. Song
annotations are a versioned reusable asset keyed independently of the original
audio where appropriate; audio export is full-decode validated. GPL-incompatible
libraries (e.g. aubio) are not linked; independent algorithms or approved
licenses only.

Good events: existing `audio_editor.*` (owner spec) + creative operation/keyframe
events. Bad events: decoded format silently wrong, BPM/beat clock drift,
missing media substituted, annotation lost on reopen. Falsifier: the same
annotation imported into another project resolves to different beat/sample
positions or cannot be edited/reused.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-EXPORT-01 — Validated export and portable projects

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Render/export/portable package | replay exporter + `HostWorker` + future compositor child issue | - | 2026-12-15 |

Export supports MP4 (existing FFmpeg/Media Foundation path) and justified
MKV/MOV/AVI container mappings, with resolution/frame rate/codec/bitrate/
scaling/output location (previous/custom) settings; rendering runs in the
background through bounded host jobs with lease safety, progress/completion
notifications whose success click reveals the output file/folder. Validation
inspects container and fully decodes every stream before success. Three export
categories: playable video; complete editable project package; playable video
with embedded/accompanying editable data where the container is proven to
support it (otherwise accompanying sidecar, explicit). Portable project
preserves required assets, state, effects and schema versions; receiving user
can reconstruct editable project subject to asset permissions/supported
versions.

Good events: `creative.render.*`, `video_editor.export.validated`; bad events:
wrong frame count/audio drift, partial file reported valid, missing asset not
reported. Falsifier: reported valid export cannot be fully decoded or reopened
project cannot reproduce the same edits/timing.


Every editor supports taking authored work out of MiMITA. Audio, video, maps,
code, and mixed projects have documented, versioned, ordinary file layouts
that can be inspected, copied, edited with external tools, and opened offline.
Project packages contain a manifest, editable source data, scripts and
referenced assets with stable IDs and relative paths. A package may be
transported as an archive; its contents remain independently accessible.
Export does not require a MiMITA account or server once authorized content
has been obtained. Preserve ownership and license metadata and report any
assets that cannot legally or technically be included.

Converters map editable project data to documented formats used by other
platforms and import supported external files back into the shared project
model. Reuse the shared project and asset owners. Audio exports preserve
available tracks, timing, notes and automation in editable interchange where
supported, alongside rendered audio. Video exports preserve media references,
cuts, timing, text and effects where supported, alongside playable output.
Map exports preserve geometry, transforms, materials and authored behavior
where supported. Code exports include plain source files and their dependency
manifest. Platform-specific behavior or effects that cannot be represented
must be identified before export, with a selectable baked representation where
available. Never silently discard unsupported data or claim a lossless
conversion without verifying it.

Good events for interchange must identify source generation, target format,
written files, preserved elements and any declared losses. Verify exported
files can be reopened by the target reader and compare supported editable
fields against the source. Bad events include unreported losses, missing
dependencies, inaccessible proprietary-only project data, and success before
validation. A converter fails this contract if an independently opened export
loses supported edits or requires MiMITA to read its documented files.

Pending: issue-7fa82d2dcce5.

### R-CREATIVE-NET-01 — Offline, private and public server modes

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Local/remote authority and transport | existing server/network/auth owners + creative server-mode child issue | - | 2026-12-15 |

Offline mode runs the authority locally (in-process or loopback), skips external
registration, requires no internet, and keeps editing/autosave/history fully
functional. Private mode exposes authorized remote clients through room code/
password/approval/permissions; projects remain private unless intentionally
shared. Public mode discovers/joins per configured access policy and exposes
only permitted projects/history, never unrelated local projects/personal files.
All modes use the same project/operation path; existing UDP/ICE/libjuice room
transport and auth are reused where applicable, with explicit NAT/relay/direct
analysis.

Good events: `creative.client.*`, project/canon sync events, secure mode
indicator; bad events: offline needs network/registration, public join exposes
unrelated projects/files, unauthorized join. Falsifier: local project cannot be
created/edited/saved with network disabled, or public server leaks non-published
local data.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-CANON-01 — Canon, mirror, view, fork (optional longer-term compare/merge)

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Shared and local state | operation/collaboration child issues | - | 2026-12-15 |

For each project/branch the server canon is authoritative; every participant's
authorized state is durably mirrored locally (ops/journal/snapshots/assets) and
survives disconnect/restart; per-participant view state is local-only and never
part of canon/hash; forks create independent project/branch history with parent
revision/provenance and never silently mutate shared canon. Branches compare
and optional merge/conflict resolution are specified; initial milestone need
fork and sync, merge may be staged with explicit issue ordering.

Good events: `creative.project.forked/synchronized`, canon hashes equal across
fully synced participants; bad events: fork mutates parent canon, view state in
canonical hash, disconnected mirror lost. Falsifier: two fully synced clients at
the same revision disagree on canonical project hash or asset manifest.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-ORDER-01 — Authoritative ordering and justified conflicts

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Concurrent editing | server operation authority + child issue | - | 2026-12-15 |

Server acceptance sequence + tick + UTC acceptance time determine canonical
order; client wall clocks never sole order. Ordinary independent property edits
merge; same-property edits are ordered and both retained in history (last
accepted value wins canonically unless owner spec says conflict, e.g.
live-revision-protocol surfaces both drafts). Keyframes/clips merge per target
with revision preconditions; object create/delete use tombstones; script/asset
replacement are immutable content revisions; project deletion/permission
changes use request/approval. Optimistic local feedback reconciles against
accepted/rejected operations; optional temporary locks are advisory, TTL-bounded,
permission-scoped and expire without blocking accepted operations indefinitely.
Concerns/disputes may be attached to specific operations/objects with durable
author/reason/status/resolution history and notification; they are never
silently discarded. Longer-term optional branch compare/merge/reconciliation
must preserve parent provenance/conflicts/drafts or be explicitly deferred by
owner decision; initial gate remains canon/mirror/view/fork.

Good events: `creative.operation.accepted/applied/replicated`, `creative.operation.conflict`, `creative.concern.created/resolved`, `creative.lock.acquired/released/expired/rejected`, `collab.conflict.opened/resolved`. Bad events: duplicate applied, stale base silently overwriting another draft, conflict resolution deleting a draft, wall-clock order divergence. Falsifier: two concurrent accepted FOV edits do not converge to the server-ordered value on all mirrors while preserving both in history.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-AUTH-01 — Ownership, permissions, requests and destructive ops

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Object/project/asset operations | permissions + governance child issue | - | 2026-12-15 |

Operations carry authenticated principal and are authorized against granular
capabilities (read project, observe presence, view history, download/upload
assets, create object, edit properties, delete, approve requests, edit/execute
scripts, render, fork, manage permissions, manage server authority). Ordinary
property edits do not need repeated human approval; destructive actions obey
ownership policy and create a durable request with request/user/project/target/
creator/creation time/request time/revision/dependencies/reason; responses
approve/reject/clarify/discuss/alternative/fork. Requests expire or become
stale and are revalidated against current state when accepted; abandoned
requests cannot block maintenance forever; deletion is recoverable/tombstoned;
irreversible shared deletion is restricted and needs explicit decision.
Aggregated notifications open a request queue; legacy/authorized classes may
auto-approve by policy.

Good events: `creative.request.created/resolved/expired/revalidated`, `creative.operation.rejected` with reason/capability. Bad events: destructive op applied without approval, unauthorized op accepted, stale request applied without revalidation, creator-unavailable deadlock. Falsifier: approval of an object deletion applies against a revision where the object was already replaced/removed without a revalidation event.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-UNDO-01 — Author-scoped collaborative undo/redo

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Editing history | operation kernel + governance child issue | - | 2026-12-15 |

Ctrl+Z reverses the requesting author's most recent eligible operation (or
transaction), never another participant's operations. Undo/redo are new
observable inverse operations with preconditions/dependency checks; conflict or
approval requirement produces a conflict/request instead of silently destroying
subsequent work. Accepted shared history is never erased. Undo eligibility and
conflict behavior across disconnect/reconnect/autosave/reopen/fork are defined
and tested.

Good events: `creative.operation.undone/redone` plus applied state; bad events: undo of another author's op, later work silently lost, history erased. Falsifier: the prompt's four-operation example (Admin camera, Friend music, Admin FOV, Friend marker; Admin Ctrl+Z twice) undoes operations 1 and 3 only and preserves 2 and 4.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-ASSET-01 — Content-addressed assets and sync policy

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Project media/assets/transfers | content-addressed asset service reusing worldproject SHA-256/blob concepts + child issue | - | 2026-12-15 |

Assets are identified by SHA-256 content hash with manifests/size/type/version/
provenance/permissions; lifecycle: import → hash → register → project reference
→ missing detection → eligible source discovery → queued transfer → chunked/
resumable transfer → integrity verification → available → events. Identical
content is deduplicated/cached; corruption recovery/quarantine, quotas,
bandwidth limits, background sync, permission validation, garbage collection
with retention and peer-assisted distribution from authorized verified holders
are defined. Content hash proves bytes only, not safety/identity. Auto-download
policy uses configurable defaults (initial small threshold 10 MB) plus
preferences/space/connection/bandwidth/data limits/importance/cache/security,
asks confirmation with file identity/size/destination/source/expected storage/
project/alternatives for larger transfers, supports partial sync/placeholder/
proxy metadata and explicitly distinguishes full vs partial synchronization.

Good events: `creative.asset.*` including transfer fields (ID, asset, filename,
type, hash, project, source/destination user/client, request/start/completion
timestamps, total/transferred bytes, progress, rate, priority, status, retry,
integrity, failure), `creative.asset.transfer_controlled` for permitted local/
server pause/resume/cancel/prioritize/deprioritize/inspect/retry controls and
`creative.asset.gc_completed` for retention-safe garbage collection. Bad events:
corrupted asset verified, transfer without permission, partial project claimed
complete, referenced/retained asset deleted by GC, unauthorized control applied.
Falsifier: interrupted large transfer loses progress, a corrupt byte is marked
verified, large asset downloads silently outside policy, or GC deletes a
referenced/retained asset.


Pending: issue-7fa82d2dcce5.

**Stage 4 C10 first-slice implementation contract (owner Agent 1):**

- Reuse the single SHA-256 owner `MimitaWorldProject::sha256Hex/sha256File`
  (`src/worldproject/world-project-sha256.{h,cpp}`); do not add a second hash
  implementation. Objects live under a local asset root:
  `objects/<sha256>` (immutable bytes), `meta/<sha256>.json` (canonical JSON
  metadata: asset_id, filename, media_type, byte_size, registered_at_utc,
  source_principal, provenance, license, project references), and
  `quarantine/<sha256>.json` markers. Byte content is identified only by the
  lowercase SHA-256 hex; paths/filenames are metadata, never identity.
- Import path: read bounded bytes/file → hash → validate media type/size/sha256
  → dedupe existing verified object (emit `creative.asset.registered` with
  deduplicated=true and reuse bytes, no second write) or atomically write
  object+metadata (`creative.asset.registered`). Existing object mismatch is
  rejected/quarantined (`creative.asset.hash_rejected`), never overwritten.
- Verification path: recompute SHA-256; match emits
  `creative.asset.hash_verified`; mismatch emits `creative.asset.hash_rejected`,
  writes quarantine marker, marks asset unavailable and never emits verified/
  available/completed.
- Download policy path: a pure decision function over asset identity/size/type,
  requester preferences (auto-download enabled, threshold bytes default 10 MiB,
  data-saver/connection/storage/project importance/cache/security context,
  storage free space) returns `auto_download`, `confirm`, or `deny` with the
  full confirmation fields (file identity, size, destination storage, source,
  expected storage consumption, project, alternatives) for confirm/deny; only
  `auto_download` may enqueue without confirmation, never solely by size.
- Transfer queue path: immutable transfer_id; states queued → started →
  progressed → completed|failed/cancelled/paused; progress bounded ≤1/s and
  monotonic unless resume offset reset; `transfer_completed` only after
  receiver-side SHA-256 verification; persistent partial file + verified offset
  supports resume across restart; failure emits `transfer_failed` with
  retryable/partial path. Controls (pause/resume/cancel/prioritize/deprioritize/
  inspect/retry) emit `creative.asset.transfer_controlled`; permission/scope is
  enforced (local-only control never overrides server-wide authority; unauthorized
  server priority changes become durable request/denial, not applied).
- GC path: collect referenced asset ids from projects/transfers, protect
  retention-held ids and quota; delete only unreferenced eligible objects, emit
  one `creative.asset.gc_completed` with scanned/deleted/retained counts, bytes
  and quota_after; never delete referenced/retained/provenance records.
- Offline/local mode: reuse existing server local-only/loopback authority;
  asset registry and policy/transfer/GC must work with zero coordinator/auth
  network calls. No new network protocol is added by this slice; packet
  authentication/encryption (`CAP-NET-TRANSPORT-ENCRYPTION`, A-NET-06/A-PERM-05)
  remains an explicit owner decision/limitation until approved and must not be
  claimed implemented.
- Events use the canonical StructuredLogger JSONL envelope and the ledger
  `creative.asset.*` names/fields; regression/mutation/visible scenarios must
  assert positive events, prohibited events (corrupt marked verified, referenced
  deleted, unauthorized control applied, silent large download) and state.
- Acceptance for this slice: focused C++/Python tests prove hash/dedupe/verify/
  quarantine/policy/control/GC state and mutations; build through root dev-loop
  with build note; runtime visible scenario shows offline project + asset
  registration/transfer control/GC events in pinned journal. Full C10 remains
  open for network modes/remote transfers/encryption/dashboard until delivered.

Pending: issue-7fa82d2dcce5.

### R-CREATIVE-DASH-01 — Inspectable dashboard, queue and presence

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | GUI/console observability | existing GUI/notification/dashboard + child issue | - | 2026-12-15 |

An authorized GUI dashboard and discoverable console command expose clients/
user/client IDs, projects, server identity/authority, revisions, sync status,
active ops/history, request queues, uploads/downloads/availability/failures/
bandwidth/latency, transfer fields above, work queue event backlog/behind
timestamps/Hz, and local-vs-server controls (pause/resume/cancel/prioritize/
inspect/retry within permissions; priority change may require request).
Presence exposes opt-in editor/project/branch/camera/cursor/selection/timeline
state; following another user's view is reversible and never changes canon;
privacy hides unrelated desktop/private data. Large asset transfers/work queue
must not block 60 Hz gameplay or interactive edits; durable ops, presence and
bulk data scheduling/channels are separated.

Good events: dashboard state queries/transfer events/transfer_controlled/presence events; bad events: unrelated private data exposed, dashboard stale/incorrect, bulk transfer starves simulation, local control overrides server authority without permission, unauthorized priority change applied instead of request/denial. Falsifier: dashboard values disagree with authoritative journals, interactive editing stalls during a large transfer/export, or controls exceed permission/scope.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-DUR-01 — Durable local mirror and authority migration

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Durability/recovery/canon authority | persistence/network/operation child issues | - | 2026-12-15 |

Accepted ops and assets are durably journaled/recoverable; crash/interrupted
write leaves last-good recoverable; reconnect replays missing ops/snapshots and
converges; host shutdown/crash supports durable mirror; automatic host migration
uses explicit eligible successor selection, project authority/permissions,
authority epoch/fencing, durability of accepted ops, missing-asset recovery and
stale-host rejection; previous host reconnecting relinquishes authority.
Partitions never allow two conflicting canonical authorities: writes restrict/
fork explicitly until agreement returns. Newest timestamp is never authority.
Guarantees during partition are stated/tested (no impossible CAP claims).

Good events: `creative.host.authority_changed/stale_rejected`, `creative.client.reconnected`, `creative.project.*`; bad events: accepted op lost, stale host accepts op, two canon authorities. Falsifier: kill host mid-op, reconnect old host, and observe two accepted canonical histories or a lost acknowledged op.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-PERM-01 — Security and untrusted content

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | All remote/script/project/effect boundaries | auth/permissions/sandbox child issues | - | 2026-12-15 |

Every remote operation/asset request identifies an authenticated principal and
permission; AI agents are explicit principals with scoped permissions; receiving
a Lua file does not authorize execution (separate transfer/inspect/edit/
authorize/execute-local/operate-on-server/replicate stages). Lua has no raw
filesystem/OS/network access; path traversal/symlink/untrusted project loading
are validated; scripts/shaders have resource quotas and rate limits; malformed
inputs fail closed. **Stage 3 security gap:** no per-packet authenticated
encryption/peer identity verification above transport was found; `networking.md`
lists packet authentication/encryption/AEAD datagrams as TODO (lines 4011,
4261-4268). Before claiming private/public session confidentiality/integrity,
the owner must decide and the implementation must provide authenticated
encryption/identity/replay protection tests (A-PERM-05/A-NET-06) or explicitly
record the limitation; room codes are not a complete auth model.

Good events: capability/authorization audit events including denial reason; bad events: sandbox escape, unauthorized asset access, path traversal, automatic script execution on receipt. Falsifier: a malicious project/script/asset cannot read files outside project scope, execute OS commands, or consume unbounded CPU/memory.


Pending: issue-7fa82d2dcce5.

### R-CREATIVE-EVT-01 — Verification contracts, tests, mutations and gates

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | Every capability | verification child issue reusing `devscripts/dev-loop.py` scenario runner, `perf-goal-gate`, network trace tests, canonical JSONL | - | 2026-12-15 |

Verification reuses/extend existing `devscripts/dev-loop.py` scenario runner
(which already persists caller/generated assertion IDs, tolerance,
experiment_boundary, matched_event_refs, ordered/causal/approx assertions and
terminal verdict), `devscripts/rl-regression.py` + `scenarios/suites/`
manifest suite runner (4 existing suites incl non-RL network/animation),
`src/network/badconn` latency/loss/reorder/blackout presets for network
impairment, `perf-goal-gate.py`/check-json-contracts self-tests,
`measure-events.py`, and network trace tests. Do not create parallel suite or
fault simulators. Remaining gaps are creative scenarios/suites/baselines,
proof-grade/fixture/mutation coverage, duplicate/bandwidth-cap/crash/partition/
migration orchestration, convergence verifier, creative performance workloads
and visible Gate 1 correlation.

Every capability has: stable ID, requirement mapping, event contract (exact
name/emitter/required+optional fields/correlation/order/multiplicity/time
bounds/must-appear/must-not-appear), positive state assertions (observed,
expected, comparison, tolerance+justification, time window, failure behavior),
independently observable prohibited events, reproducible regression scenarios,
mutation tests that fail for the intended reason and restore the implementation,
fault-injection tests, performance bounds with percentiles/workload/hardware,
visible Gate 1 runtime demonstrations correlated to structured events, and
separate Gate 2 human acceptance. Build/compile success never substitutes for
runtime/proof claims.

Falsifier: a required assertion still passes after its intentional mutation or a
capability lacks a reproducible visible scenario. Review corpus: 7 capability
classifications/evidence fields; 28 issue contents; 30 event categories; 12
negative examples; 15 mutation examples; 14 fault modes; convergence equations
and Gate 1/2 lists in the investigation.


Pending: issue-7fa82d2dcce5.

## Design

1. **Creative kernel (single owner):** `CreativeProject`, `CreativeBranch`,
   `CreativeRevision`, `CreativeOperation`, `CreativeTransaction`,
   `CreativeAssetRef`, `OperationService` with validation/authorization/apply/
   commit/journal/replicate pipeline. Wrap existing owners by registering
   operation handlers for `worldproject`, `video_project`, map editor, replay
   editor, DAW, code scripts, assets and generic objects; do not build parallel
   stores unless an existing owner cannot satisfy the contract. Reuse
   `VideoProjectStore` JSON/hash/job pattern and `WorldProjectStore`
   versions/blobs/fork/drafts.
2. **Lua application layer:** add a real `editor` context to the existing Luau
   script host (one sandbox per script; default-deny capabilities), backed by
   existing native owners (GuiLayoutManager/ui-system, host window/clipboard,
   NotificationSystem, HostWorker, audio, replay/export, PostFX, scene). Expose
   `creative.*` operation/query APIs and `functions.*` metadata. Keep
   server/client/editor contexts explicit; no server capability leaks into
   editor/client.
3. **Shared model:** property bag, typed interpolation/keyframes, rational
   timebases, timeline/track/clip/marker/camera/effect objects as generic
   serializable creative objects with registered schemas. Implement core
   operations once (set/add/remove/move/keyframe/attach asset/render/fork);
   editor-specific logic lives in registered operation/type handlers and Lua.
4. **Video vertical slice:** wire Create → Video → `VideoProjectStore`
   operations to the same kernel; reuse replay recorder/player/editor/exporter,
   `ReplayEditor` keyframes/camera/music, PostFX and host jobs. Implement the
   playable replay-to-music slice first, then generalized timeline/compositing/
   audio/world editing.
5. **Replay-world:** add stable recorded-entity addressing, capture gaps and
   `WorldOverride` objects/ops; link selection/gizmo/inspector to map-editor
   controls; independent cameras with tracking reuse camera/replay keyframe
   owners.
6. **Effects/export/audio:** compositor uses existing PostFX primitives and
   FBO/offscreen target; effect definitions registered/validated; extend host
   jobs for background render/analysis/encode; FFmpeg subprocess/Media
   Foundation decode/encode with license-approved inventory; portable project
   package manifest+assets+state.
7. **Network/collab:** reuse existing authoritative server/session/snapshot
   transport and auth for identity; add creative operation multiplexing,
   presence, chunked asset transfer, request/approval, dashboard on top of the
   same operation/revision core. Local/offline mode uses the same service with
   a loopback/in-process authority.
8. **Verification:** extend existing scenario runner/evaluator and journals
   (ordered chain, cross-event identity, causal parent, stable assertion ID,
   scoped experiment windows, tolerance, suite runner), using the mutation and
   fault infrastructure hooks already present; do not add a second log or test
   framework.

### Architecture alternatives considered (details in investigation §9)

- **Per-editor stacks (rejected):** video/audio/code each own networking,
   undo, history, assets. Rejected because prompt and existing
   `creative-everything.md` require one platform; duplicates conflict with
   `WorldProjectStore`/`VideoProjectStore` and the network/asset requirements.
- **Universal rewrite before any slice (rejected):** rewriting the engine into
   a generic ECS/CRDT platform first delays the owner-visible video workflow and
   risks unproven abstractions. Chosen: incremental kernel wrapping existing
   native owners + thin vertical slice, preserving the long-term architecture.
- **CRDT as sole authority (rejected for initial canon):** Yjs/Automerge are
   MIT but require JS/Rust bridge and conflict semantics that differ from
   server-authoritative revision protocol and destructive-approval policy.
   Chosen: server-ordered operation log with per-op conflict strategies and
   explicit fork/merge; external CRDT architectures remain reference candidates
   for optional merge/large-scale later.
- **External editor/MLT/Blender integration (rejected as product core):**
   GPL licenses forbid source mixing; external process/portable format
   interchange (OTIO/EDL/XML) is allowed for import/export. Chosen: in-game
   engine-native editor with optional external import/export adapters.
- **New Lua-only store/GUI toolkit (rejected):** existing Luau host, GUI layout,
   host job/window bridges and notification/terminal owners are sufficient
   foundations to extend; building a parallel system violates one-owner rule.
- **Immediate distributed consensus/host migration (deferred, not rejected):**
   local-first mirror/journal and manual/fenced authority are initial; automated
   migration and partition policy require explicit issue ordering and tests.

## Ordering / authority / ownership

Execution order and file ownership are defined in the investigation §10–§13 and
ledger `workstreams`. Every capability names a single native/Lua owner and child
issue; shared headers/registries/packet schemas require coordination per
`AGENTS.md` and the dev-loop build-approval rules. Lua-only cycles are preferred
where bindings exist. No build is requested by this DRAFT spec itself.

## Failure modes

Missing/corrupt media; interrupted save/transfer/render; invalid script/hot
reload rollback; stale base/conflict/duplicate/replay/unauthorized operation;
disconnect/reconnect; host crash/migration/partition; unsupported codec;
budget/performance overrun; sandbox escape attempts; permission revocation;
concurrent overlapping edits. Each has explicit bad events, recovery/last-good
behavior and tests in the investigation.

## Performance budgets and evidence

Proposed initial targets (measure before claiming): 60 FPS interaction minimum
(144 preferred, 240 target during editor workloads); input feedback within one
displayed frame; cached scrub ≤16.7 ms; ordinary marker/keyframe ops ≤16.7 ms;
Lua hot reload ≤1 s; background render/export/transfers never block GUI;
autosave non-interrupting; low idle CPU/memory and stable extended-session use.
Integrated studio target from existing owner specs: every client frame
≤4.167 ms, ≥99.99% server ticks ≤16.667 ms, zero hard snapshot timeouts or
stalls >100 ms in the named workload, on named hardware with full distributions;
otherwise `video_editor.performance.budget_exceeded`/equivalent owner event.
No optimization without a measured bottleneck.

## Acceptance

The exact Gate 1 visible demonstrations, event/assertion/mutation/fault/
convergence checks and separate Gate 2 human acceptance protocol are in the
investigation §17–§20. Passing automated tests is not Gate 2; the owner must
personally create real video projects and explicitly accept the experience.

## Open decisions

Visibility defaults (creative-everything private vs world-projects public);
universal `.mproj` versus per-kind project envelope; undo model reconciliation;
Lua language naming (Luau) and editor-context authority; exact server topology/
NAT/relay/scale targets; whether irreversible shared deletion exists; container
support for embedded editable project data; timing/tolerance for motion blur/
effects and audio alignment beyond the stated minimum; host migration scope and
partition write policy; choice of optional external libraries (see
investigation §11 and §21).

## Decision log

### 2027-01-01 — Portable files and platform converters

Decision: every creative editor exports documented, independently usable files
and supports converters to and from external platforms where formats permit.
The project package retains editable source and dependencies; rendered outputs
remain available for playback. Report conversion losses explicitly. User
context `ctx-2c7a48e8c732` asks for a general tool without lock-in. Keeping
projects only in an application database would prevent independent reuse.
A rendered-only export would lose the editable work. Verify by opening the
export in an independent reader and comparing supported fields and assets.

### 2026-12-15 — Adopt one creative kernel layered on existing owners

Decision: proceed with a single operation/property/time/asset/permission kernel
that wraps existing native owners, plus a Lua-authored application layer and a
video replay-to-music vertical slice first. Record the user prompt's full
platform requirements as target; do not activate implementation from this
document without Stage 3 audit and child-issue acceptance. Evidence/context:
`ctx-e14f81b46c34`, `ctx-d3f5386f8677`, prompt file
`C:\Users\guita\OneDrive\Desktop\porm.txt`; existing decisions in
`creative-everything.md`, `video-editor.md`, `mimita-daw.md`,
`creator-studio.md` remain valid unless the investigation identifies a
conflict requiring owner resolution.

### 2026-12-15 — Stage 3 independent review corrections

Decision: retain the single-kernel architecture and video-first vertical slice,
apply Stage 3 corrections without adding parallel systems: reuse existing
scenario runner persistence/assertions, `rl-regression.py` suite runner and
`badconn` network impairment presets; record missing authenticated packet
encryption/identity verification as a security capability/owner decision
(`CAP-NET-TRANSPORT-ENCRYPTION`); add concerns/disputes + optional TTL advisory
locks, longer-term optional branch compare/merge, download confirmation policy/
transfer controls/GC, effect roster matrix, custom Lua interpolation,
request schema/aging fields, and remove unnecessary hard C14 dependencies from
C01/C02/C05/C09. Rationale/evidence: Stage 3 findings S3-001..S3-017 in
`docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md`
verified against repository source/specs. Falsifier: a future audit finds a
duplicate runner/simulator, an unrecorded encryption claim, missing required
effect/assertion contract, or dependency cycle/unnecessary block. Status:
DRAFT pending owner activation; no product code/build/runtime/Gate claim.

### 2026-12-15 — C01 creative kernel Stage 4 implementation choices

Decision: implement the single offline-capable `CreativeKernel` in
`src/creative/` with project/branch/revision canonical state, one operation
envelope/pipeline, append-only per-branch JSONL journal + atomic snapshots,
schema-version migration (snapshot and operation envelopes), author-scoped
touched-object undo/redo, and console `creative` + Luau global `creative`
entry points. Canonical content hash covers kind + canonical normalized state
(objects/assets/renders), excludes project ids/timestamps/view state, and
normalizes numeric values so console and Lua produce identical hashes.
Existing owners are wrapped through synchronous bridges (`VideoProjectStore`
validation/content hash/revision files and `WorldEditSession` typed
validation/undo ownership), and the legacy `video_project`/`worldedit`
covered paths route through the kernel. Render operations produce a validated
deterministic project-manifest job in C01; actual media decode/export
validation remains C09 scope. Rationale/evidence: issue `issue-7c09f9f8bea1`,
Stage 4 integration contract. Falsifiable check: runtime `creative selftest`
(operation lifecycle, duplicate/stale/unauthorized rejection, transaction
rollback, restart/torn-tail recovery, undo/redo ownership, view exclusion,
fork parent immutability, migration round-trip, guarded mutations) and
console/Lua parity scenarios pass with required events present and prohibited
events absent.

### 2026-12-16 — C04 shared property/keyframe/time/timeline foundations

Decision: implement C04's shared model as new, dependency-light owners under
`src/creative/` (no edits to frozen C01/C02/C05 or vehicle files):
`creative-property.{h,cpp}` owns typed property values, the explicit
interpolation capability matrix, cubic Bezier easing, quaternion
nlerp/slerp, keyframe validation/round-trip/canonical SHA-256 hashing
(reusing `MimitaWorldProject::sha256Hex`), deterministic insert/update/delete/
move/copy/paste primitives, and a sandboxed deterministic custom-Lua
interpolation callback hook. Type matrix: continuous scalar/vector/color/
position/scale allow constant, linear, cubic_bezier, custom_lua; rotation
allows constant, linear, cubic_bezier, quaternion_nlerp, quaternion_slerp,
custom_lua; boolean/enum/string allow constant only. Keyframes carry
microsecond timeline/source times for parity with the C01 operation envelope;
`creative-time.{h,cpp}` owns normalized exact rational arithmetic, explicit
clock domains and 60 Hz source conversion identities, piecewise time remapping
with linear speed ramps/freeze/reverse/catch-up/resync, and discrete-event
sampling at exact source boundaries. `creative-timeline.{h,cpp}` owns
tracks/clips/markers/ripple edits plus a separate `TimelineViewState` that is
excluded from canonical hash; tracks embed shared `PropertyTrack`s for camera/
clip/audio automation reuse. Operations without undo/event ownership here are
model primitives for the single C01 pipeline; console/Lua bindings and
existing replay/animation/map editor widget migration remain next-train work.
Rationale/evidence: issue `issue-bb26b5394484`, rules `R-CREATIVE-PROP-01`
and `R-CREATIVE-TIME-01`; offline verification
`devscripts/module_verify.py creative_c04` (206 checks, 5 mutants) and
`creative_c04_timeline` (52 checks, 3 mutants), both passing. Falsifiable
check: reference ramp 4.0-4.5 s advances source exactly 1/4 s to 17/4 s,
discrete events preserve source tick/time and order at 24/60/120/240 fps,
round-trip/replicate hashes match and local view changes do not change hash;
next combined build must compile new TUs and runtime scenario contract
`docs/evidence/creative-c04/c04-scenario-contract.md` must pass before any
runtime/Gate claim.

### 2026-12-16 — C03 Lua application layer over reviewed native primitives

Decision: implement `R-CREATIVE-LUAAPP-01` by extending the existing Luau host
with an explicit `editor` runtime/context (kind `editor_automation`) and a
bounded immediate-mode app UI host in `src/luau/luau-app-ui.{h,cpp}` that
renders through `uiDrawRect/uiDrawText/uiButton/uiCheckbox/uiSlider/
uiTextInputRender/uiBeginScrollArea` and hit-tests pointer/key/drop/scroll/
focus/resize against those shared widgets. Bindings are registry-declared
`mimita.gui.*` (window/panel/label/button/checkbox/slider/text_input/draw_rect/
draw_text/scroll/clip/drop_target/set_focus/on_drop/screen_size), `app.*`
(register/navigate/current/list/time/now_ms), `state.*` (table preserved across
hot reload with `@state_schema` + `migrateState`), `input.*`, `window.info`/
`set_cursor_mode`, `clipboard.*`, `notification.show`, project-scoped
`project.file_*` and `file_dialog.*` (native open/save dialog confined to the
project working directory; explicit path accepted for deterministic proof),
generation-leased `job.*`, read/queue `video.*`, `render.postfx` parameter
updates through the existing PostFX owner, and `creative.*` wrappers calling the
C01 `CreativeKernel` operation pipeline (same envelope/events as console/Lua/AI).
Empty manifests default-deny in server/client/editor/luau_eval/scratchpad;
unsafe standard libraries and C01 creative bindings are gated/stripped in the
standalone runtime. Hot reload exchanges VM state safely (state transfer before
old VM close; candidate compiled per script; invalid script emits per-script
rejection and last-good stays active; job leases cancelled on reload/unload so no
callback runs after generation unload). Rationale/evidence: issue
`issue-85403918c14e`, user context `ctx-59a8f7e88486`; visible demo command
`luau_app_demo` creates project `luau-editor-demo` with an `editor-panel` script
that registers/navigates apps, renders a draggable/resizable window with native
widgets, edits a real C01 project object through a button action, handles
focus/typing/drop/scroll/resize/PostFX/notification/clipboard/file/job/video/
sound, and survives Lua hot reload of layout/style/behavior with no C++ rebuild.
Alternatives rejected: a parallel Lua GUI toolkit (duplicates ui-system),
native per-editor panels (violates Lua-authoring goal), empty-manifest allow-all
or whole-batch reload rejection (sandbox/proof blockers), and direct
thread-to-Lua callbacks (generation-lifetime hazard). Falsifiable check:
runtime scenario `devscripts/scenarios/lua_app_layer_v1.json` (A-LUA-01..06)
and offline `devscripts/quality/test_lua_app_layer.py` (156 registry entries,
5 mutations); runtime PASS evidence is recorded on the C03 issue; C01-blocked
items remain tracked explicitly (see issue discussion).

### 2026-12-16 — C04 console/Lua/C02 integration and C01 persistence

Decision: route every C04 property/keyframe/timeline mutation through the
existing C01 `CreativeKernel::submit` pipeline as new durable operation types
(`property.define`, `property.keyframe`, `timeline.create`, `timeline.track`,
`timeline.clip`, `timeline.marker`, `timeline.remap`) stored in canonical
state sections `properties` and `timelines` (included in canonical hash,
journal, snapshots and before/after touched undo-redo diffs). Console
`creative` subcommands and Lua `creative.*` convenience functions only build
that same operation envelope; read-only evaluation/seek lives in a shared
`creative-service` used by console, `luau_eval`, C02 native capability handlers
and (via Agent3 wrappers) C03 editor applications. Custom Lua interpolation
receives plain from/to/t/id values inside the existing stripped Luau sandbox,
is invoked twice with identical inputs and must return identical valid
type-checked output; console/default evaluation permits only host-validated
deterministic names (`ease_quad`, `ease_smoothstep`, `ease_cubic_in_out`) and
rejects unknown ids with no code evaluation. C02 discovers C04 operations via
`registerNativeCapability`; existing C03 config lua entries are preserved via
skip-if-exists and Agent3 uses non-colliding wrapper names. Rational remap
segments are persisted as normalized `{num,den}` values keyed by clip id.
Rationale/evidence: issue `issue-bb26b5394484`, rules `R-CREATIVE-PROP-01`,
`R-CREATIVE-TIME-01`, `R-CREATIVE-REG-01`; offline module tests 211 checks/5
mutants and 52 checks/3 mutants pass; source-only until next combined build and
serialized runtime scenarios `creative_c04_demo_v1`, `creative_c04_reload_v1`,
`creative_c04_lua_v1` pass. Falsifiable check: running application scenario
creates timeline/track/clips/markers/keyframes, switches linear/cubic
Bezier/quaternion slerp-nlerp/custom interpolation modes, evaluates exact
values (linear midpoint 10, cubic midpoint 6.307136, slerp y 0.195090, nlerp y
0.187365), seeks reference ramp/freeze/reverse/catch-up (source 17/4 s,
17/4 s, 19/2 s, 6/1 s), undo/redo and separate-process reload preserve values,
Lua and console canonical hash/revision parity hold, and custom Lua
nondeterminism/sandbox escape are rejected.

### 2026-12-16 — Stage 4 Priority 1/2 reliability fixes and first-slice unlocks

Decision (command queue): poll the precreated queue file on the worker thread
through one persistent `std::ifstream` handle opened once at startup and read
appended bytes from the logical offset; emit `dev-loop.command.reader-opened`
(open_ms) and rate-limited `reader-stalled` phase diagnostics; dev-loop
precreates the isolated queue file and waits for `reader-opened` (legacy/
fallback generations skip). Options rejected: `getline`/`tellg` fixes alone
(standalone harness passed but gen1309/1312 still lost/delayed commands),
per-poll reopen with byte reads (gen1312 run 20261216_024309 stopped making
progress in CreateFile/ifstream open after file creation), and main-thread
open (documented gen1158 frame freezes). Evidence: gen1316 all eight runs
log reader-opened 0.09-0.37ms, zero reader-stalled, observed==delivered.
Falsifiable check: module_verify slow-open fault injection passes only for
preopened persistent reader and rejects reopening.

Decision (C05 verification): dispatch replay verify/inspect file I/O through
worker jobs (off the frame thread) and persist bounded checkpoint events in a
`<recording>.checkpoints.jsonl` sidecar copied with mutation fixtures;
`loadCheckpoints` checks the current journal then the recording sidecar.
Options rejected: synchronous verify on the frame thread (gen1314 vehicle run
20261216_034821 blocked >17.5s in NtCreateFile/CreateFileA; hash_flip 10.7s),
and relying only on the current run journal (prepared actor_id_change fixture
verified with checkpoints_checked=0). Evidence: gen1316 completeness 40/40,
vehicle 29/29, mutations 6/6; commands completed 0-1ms on frame thread while
workers verified 3 checkpoints/9 checkpoints and rejected 4 mutations with
zero stall-watchdog during worker windows. Falsifiable check: semantics of
async verify fail four fixtures for the expected reason strings; checkpoint
sidecar is required for actor_id_change rejection in a later run.

Decision (C14 verification and evaluator): event assertions resolve payload
fields under `fields` before colliding top-level journal metadata
(reason/result/event...), falling back to top-level when absent; regression
test covers replay.verify.failed `reason`. Falsifiable check: 18 unit tests and
creative-verify all pass; mutation mutation assertions report source_hash_mismatch
and source_missing.

Decision (first slice unlocks): after pinned gen1316 C01/C02/C05 runtime PASS,
unlock C06 (C01+C04+C05), C08 (C01+C03+C04+C15 first-slice decisions: WAV
first, MP3 deferred, no new GPL/copied dependencies, existing FFmpeg local dev
only with redistribution compliance unresolved), C09 (C01+C04+C15), and a
minimal C07 replay-to-WAV-music-to-export video slice; full C07 acceptance
still waits C06/C08/C09 and C03/C04 own runtime scenarios remain tracked.
Rationale: user first-slice decisions and shortest path to the 10-second
record/import/scrub/edit/add-music/export milestone; no Gate 1/Gate 2 claims.
Issue: `issue-7fa82d2dcce5`.

### 2026-12-16 — C04 runtime verification and published interface

Decision: accept the C04 console/Lua/C02 integration as runtime-verified on
generation 1321 after serialized isolated proofs: `creative_c04_demo_v1` run
`20261216_044404` PASS 41/41, `creative_c04_reload_v1` run `20261216_044436`
PASS 6/6, `creative_c04_lua_v1` run `20261216_044453` PASS 23/23 (70/70
assertions; DLL sha256
`57b60c72c684dd85b16f33ee12fd7708ee5e496f32df6515fea253df9a0a063e`).
Published shared interfaces for C06/C08/C09 reuse are in
`docs/evidence/creative-c04/c04-interface-publication.md`: C01 durable ops
`property.define`, `property.keyframe`, `timeline.{create,track,clip,marker,
remap}` with canonical state/journal/undo; console `creative` subcommands;
Lua `creative.*` convenience bindings; C02 native capability descriptors;
shared `evaluateProperty`/`seekTimeline` service. Evidence includes exact
numeric values (linear 10, cubic-bezier 6.307136, slerp y 0.195090, nlerp y
0.187365), remap seeks (17/4 ramp/freeze, 6/1 catch-up, 19/2 reverse),
separate-process reload exact state, Lua deterministic custom interpolation
value 25 with nondeterminism and sandbox rejection, hash/revision parity and
C02 validate_ok/describe/list/call. Falsifiable check for downstream owners:
C06/C08/C09 consume these interfaces without creating another keyframe,
timeline or time-remap owner; any new event/field must extend the shared
registry/spec and pass the same C01/C04 operation/journal/hash proofs.


### 2026-12-16 — C09 first usable composed export implementation contract

Decision: implement C09 (`issue-54de55cb8e5e`) first usable video path as a
deterministic offscreen software compositor shared by preview and background
export (`src/creative/creative-video.{h,cpp}`), reusing C01 project state and
operations, C04 `Rational`/`TimeRemap`/`PropertyTrack` evaluation, C03 Luau
`creative.submit` effect definitions, C05 scene schema fields, the existing
audio decode owner and external-process FFmpeg convention. Per-layer effect
stacks include brightness/contrast/saturation/monochrome/invert/motion
blur/chromatic aberration/vignette/lens distortion/posterize/pixelate/blur/
grain; adjustment layers apply only to accumulated layers below; bounded
declarative Lua/registry effect definitions (`color_matrix`, `pipeline`) render
without C++ changes. Background job emits bounded progress, validates container,
full decode, exact frame count, audio stream/samples/sync, SHA-256 and
preview/encoder/decoded frame alignment before `creative.render.validated` /
`video_editor.export.validated`; completion notification opens the output.
Portable single-file JSON package embeds hashed assets and restores an
independent project. Supported export containers are MP4 and MOV; MKV/AVI are
explicitly rejected (`container-unsupported`) because the current local FFmpeg
build has no matroska/avi muxer and no new dependency is authorized. Full
GPU/PostFX shader composition, imported video-file decode, C06 reconstructed
3D replay frame provider and multi-frame temporal motion blur remain explicit
follow-ups; no Gate 1/Gate 2 or redistribution compliance claim. Spec:
`docs/specs/creator-tools/creative-video-compositor-export.md`.

### 2026-12-16 — C08 WAV-first shared audio slice for C07 playable editor

Decision: implement the C07-required shared audio slice in new
`src/creative/creative-audio-core.{h,cpp}` (pure deterministic WAV RIFF/PCM16
validation, waveform buckets, float volume/fade/C04-automation mix, PCM16 WAV
writer, exact Rational BPM/beat/lyric annotations with reusable content hash
and A/V sample-frame mapping) and `src/creative/creative-audio.{h,cpp}`
(runtime WAV import/decode and transport through the existing miniaudio owner
`decodeAudioToPCM`/`playReplayMusicPreview`/`seekReplayMusicPreview`, waveform/
mix/sync/export services). Persistent edits use single C01 operations
`audio.import`, `audio.clip`, `audio.annotation` stored in canonical
`state.audio.{assets,clips,annotations}` plus mirrored C04 timeline clips;
volume automation reuses C04 `PropertyTrack`/`property.keyframe`; C01 render
auto-writes and full-decode-validates `renders/<job>.wav` when audio clips
exist without changing audio-free render records. Console `creative audio ...`,
Lua `creative.audio_*` and C02 native audio capabilities reuse the same
operations/service; WAV first, MP3/advanced DAW/human listening deferred and
tracked in `issue-5bff685c4248`. Also added permissive C01 object types
`c09_composition`, `c09_export_settings`, `effect_definition`, `media_asset`
for C07/C09 composition persistence. Evidence: offline `creative_c08` 66
checks/2 mutations PASS; contract `docs/evidence/creative-c08/c08-contract.md`;
runtime scenario `creative_c08_demo_v1` run 20261216_072713 PASS 56/56 and
`creative_c08_reload_v1` run 20261216_072815 PASS 13/13 on generation 1332
(DLL sha256 a3df3c7f2a3de7f0ae2336d1b39de55734ab5f6240cd2ca6fa083db70d4eb344);
proof records `evidence-d4d922244fe2` and `evidence-01619f126f7e` are proven.
Falsifiable check: valid/corrupt WAV imports, exact waveform peaks,
mix/fade/automation/trim/sync numeric values, tempo 10000 rejection,
reusable annotation equal hash (72d4c6f0...), miniaudio transport, separate
process reopen, and WAV export full decode with equal export/render SHA
(a5eccde6...) pass with prohibited events absent.

### 2026-12-16 — C08 human-facing audio controls in the Lua video editor
- Context: user context `ctx-05bdd05c89b0`, issue `issue-5bff685c4248`,
  coordinated with C07 `issue-56cb9a62608a`.
- Decision: expose C08 audio operations in the existing Lua-authored
  `scripts/apps/video-editor.luau` via reusable timeline hit-testing/snapping
  helpers, visible controls, `video.editor audio_waveform/audio_ui/audio_sync`
  bindings, `video.preview seek audition=true`, and atomic `audio.clip split`
  plus shared `timeline.clip trim` operations. Keep WAV-first; document
  existing miniaudio/FFmpeg format owners without adding dependencies.
- Rejected: native hard-coded audio timeline (duplicates C03 Lua widget owner
  and closes hot reload); client-side waveform/state (breaks C04/C08 single
  source of truth); new decoder dependency (unapproved and not needed for
  first-slice WAV proof).
- Falsifier/evidence: visible `video_editor_audio_controls_v1` scenario with
  measured waveform/sync/interaction fields and canonical C01/C04/C08 events,
  `test_creative_c08_ui.py` 14 mutations, C07 slice regression preserved.
