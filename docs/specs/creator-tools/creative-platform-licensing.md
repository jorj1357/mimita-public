# Creative platform external reuse and licensing decision

**Status:** RECORDED 2026-12-15 by C15 (`issue-9e9f2c635018`, Agent 1);
no new external library was integrated. This records the architecture/licensing
decision required before media/codec/compositor/collaboration integrations.
**Machine-readable decisions:** `docs/investigations/2026-12-15-creative-platform-license-decisions.json`
**Notices inventory:** `docs/third-party-licenses.md`
**Checker/tests:** `devscripts/check-third-party-licenses.py`,
`devscripts/quality/test_creative_third_party_licenses.py`
**Related:** `docs/specs/creator-tools/creative-platform-architecture.md`,
`docs/investigations/2026-12-15-creative-platform-investigation.md` §10/§11,
ledger `external_reuse` and CAP-EXT-BASELINE/CAP-EXT-CANDIDATES.

## Purpose and scope

- Establish what MiMITA already bundles (local dependency and notice inventory),
  which external projects are suitable for reuse under which class/license
  obligations, and which are rejected for linking/copying.
- Ensure no new external dependency is integrated without recorded license
  compatibility/obligation review and updated notices.
- This decision does **not** link/integrate new libraries, does not assert legal
  compliance of the existing GPL-enabled `tools/ffmpeg.exe`, and is not legal
  advice. Owner decisions listed in `owner_gates` remain required.

## Policy rules (draft/recorded decision)

### R-CREATIVE-LICENSE-01 — Notice and dependency gate

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | All creative platform external code/processes/assets | C15 licensing owner + integration coordinator | - | 2026-12-15 |

MiMITA is MIT (`LICENSE`, README). Before integrating any new library, header,
plugin, daemon, codec or external binary: record exact upstream repo, pinned
version/commit, inspected files/symbols, license + transitive obligations,
integration/toolchain/performance/maintenance/security notes, and reuse class in
`docs/investigations/2026-12-15-creative-platform-license-decisions.json` and
`docs/third-party-licenses.md`; update notices and pass
`devscripts/check-third-party-licenses.py`. GPL/GPLv3/GPLv2-only code is not
copied/linked into the MIT codebase without explicit owner-approved compatible
license obligations; LGPL dynamic libraries require owner gate C15-GATE-LGPL-DYNAMIC;
external processes must carry their own source/notice obligations; content hash
never implies license permission.

Numbers/none: checker policy constants in `devscripts/check-third-party-licenses.py`
and decision JSON. Good events/checks: checker PASS, decision record/notice
updated, no forbidden approval. Bad events/checks: missing notice entry,
unverified candidate, GPL link approval, unrecorded dependency. Falsifier: a new
dependency/process appears in build/bundle without decision+notice checker pass.
Pending: issue-9e9f2c635018.

## Candidate decisions (summary; authoritative JSON has full fields)

| Candidate | Upstream license | Decision | Integration approved now? | Owner gate / obligations |
|---|---|---|---|---|
| Blender | GPL-2.0-or-later | rejected incompatible; architectural reference only | no | no copy/link; VSE/F-curve/depsgraph/undo reference |
| OpenTimelineIO | Apache-2.0 | deferred optional compatible | no | notice/change markers; optional interchange after new decision |
| FFmpeg | LGPL default; local `tools/ffmpeg.exe` GPL build | existing external subprocess only; LGPL dynamic deferred | no | GPL redistribution/source/notice or replacement; LGPL dynamic owner gate; never link GPL build |
| MLT | LGPL-2.1+ (module audit pending) | deferred optional LGPL dynamic | no | owner gate LGPL/relink/notices/module audit |
| Kdenlive | GPL-3.0 | rejected incompatible; reference only | no | Qt/KF6/QML heavy |
| OpenShot | GPL-3.0+ app / libopenshot LGPL-3.0 | rejected incompatible; reference only | no | Python/Qt/FFmpeg |
| Olive | GPL-3.0 | rejected incompatible; reference only | no | unstable/Qt/FFmpeg |
| Godot | MIT | conditional reference/source reuse (notice) | no (no engine integration) | selective keyframe/bezier concepts; budgets |
| Dear ImGui | MIT | deferred optional UI dependency | no | not integrated (only RecastDemo contrib copy); MIT notice/input coexistence |
| miniaudio | Unlicense OR MIT-0 | existing dependency reuse | yes (existing) | retain notice; local 0.11.23 |
| aubio | GPL-3.0+ | rejected incompatible; reference only | no | independent algorithms/external approved tool |
| OpenFX | BSD-3-Clause | deferred plugin host | no | owner gate plugin trust/sandbox + plugin licenses |
| Git | GPL-2.0-only | rejected incompatible; external/reference only | no | not linkable/copyable; core op log independent |
| Syncthing | MPL-2.0 | deferred external daemon | no | MPL file-level notices/source; separate process; Go deps audit |
| Yjs | MIT | deferred optional CRDT merge later | no | needs JS runtime/FFI/port; no v14 RC production |
| Automerge | MIT | deferred optional CRDT merge later | no | Rust/C FFI or WASM runtime not in current build |

**Immediate decision:** retain existing local dependencies and recorded notices;
no new external library adopted by C15; keep FFmpeg as separate external
subprocess subject to the redistribution owner gate or replacement; implement
audio beat/onset detection independently (not aubio); defer optional
OTIO/Godot-adaptation/ImGui/OpenFX/Syncthing/Yjs/Automerge/MLT/LGPL-FFmpeg to
explicit later decisions; never copy/link Blender/Kdenlive/OpenShot/Olive/Git/aubio
or GPL FFmpeg build into the MIT binary.

## Local inventory and notice gaps

- Added missing `docs/third-party-licenses.md` (README linked it; file was
  absent) covering verified external submodules/trees, bundled headers, GLFW/zlib,
  `tools/ffmpeg.exe` external subprocess GPL obligations, RocketSim external
  reference pin (outside shared checkout), and outstanding verification list
  (MicroPather/GLAD/raylib exact notices, ffmpeg source/notice compliance,
  transitive notices).
- `tools/ffmpeg.exe` observed local build is GPL-enabled (n9.0, `--enable-gpl
  --enable-libx264 --enable-static`); bundling/redistribution requires
  `C15-GATE-FFMPEG-BINARY-REDISTRIBUTION` owner/legal resolution or replacement.
- Luau submodule pinned at commit `3d91c9d5c280c95bfc4be63aac46012cf861d394`
  (`release/748`); miniaudio v0.11.23; Dear ImGui not integrated.

## Input/output format, decoder and encoder owner matrix (C15 inventory)

| Format/category | Current decoder/importer or encoder owner | Current status / license gate |
|---|---|---|
| MiMITA replay JSON/binary + `.mclip.json` highlights | native `src/replay/replay-io.cpp`, `replay-player*`, `ReplayFactory/Browser` | existing native; C05 extends presentation capture/stable IDs |
| Audio MP3/WAV/FLAC | miniaudio (`include/miniaudio.h` v0.11.23, Unlicense/MIT-0) | existing decode/preview; content probe/export validation owned C08 |
| Audio OGG/Opus/AAC/M4A/AIF/AIFF/CAF/WMA/MP2/AC3/EAC3/MKA/MP4/APE extensions | FFmpeg background predecode cache (`src/audio/music-manager.cpp`) using external subprocess | extension inventory in `mimita-daw.md` is candidate input list, not proven all decoders; FFmpeg binary/redistribution gate C15-GATE-FFMPEG-BINARY-REDISTRIBUTION; no new audio library approved |
| Images PNG/JPG/GIF and simple UI media | existing `stb_image`/stb_image_write/stb_image_resize2 (Unlicense/MIT) and GUI media cache (`src/gui/gui-media.h` supports PNG/JPG/GIF; MP4 stub) | existing; general still/GIF import/export pipeline still C09 |
| 3D glTF/GLB | tinygltf/cgltf (MIT) plus existing `src/world/world-gltf-loader.*` | imported authored/player models; full skeleton/skinning/animation import missing C05/C09 |
| Audio export WAV | native/miniaudio existing PCM path | C08 validates full decode |
| Audio export MP3 128 kbps CBR | encoder not selected/approved | owner/legal gate via C15; requires approved reproducible encoder/license before implementation (no aubio/GPL copy) |
| Replay video export MP4 | existing `src/replay/replay-export-ffmpeg.cpp` subprocess (default) / `replay-export-mf.cpp` Media Foundation fallback | existing code path; full-decode validation/events pending C07/C09; GPL ffmpeg.exe redistribution gate above |
| Video import (MP4/MKV/MOV/AVI etc.) and external video compositing | no general decoder/preview implemented; MP4 is stub | candidate FFmpeg external process (gate) or approved LGPL-only shared libs (owner gate) or Media Foundation; C09 must publish supported codec/importer matrix before claiming support |
| Container exports MKV/MOV/AVI etc. | FFmpeg external subprocess capability candidate | support depends on C15 gate + C09 encoder validation; no universal compatibility claim |
| Project interchange (optional) | OpenTimelineIO Apache-2.0 deferred optional | no integration now; notice/change markers if approved later |
| Lua/Luau scripts/projects | Luau MIT host (release/748) + WorldProjectStore JSON | existing; script execution authorization separate (C03/C12); receiving script is not execution permission |

No new decoder/encoder library is approved/integrated by C15; C08/C09 must update
this matrix, notices and decision JSON before adding a codec/library.

## First-slice owner decisions (2026-12-16)

- Use WAV initially for the first replay-to-music editor slice; defer approved
  MP3 encoding if necessary. MP3 remains a tracked requirement, not silently
  dropped.
- Permit explicitly documented unsupported replay categories for the first
  slice (full skeletal rig beyond existing 6-part rig, continuous voice-chat,
  caption/layout geometry, full ragdoll joint physics), but retain each as a
  tracked requirement with explicit summary entries and reconstruction plan.
- Do not introduce new GPL-linked or copied dependencies.
- Existing FFmpeg may be used for local development where appropriate.
  Redistribution compliance remains an unresolved separate owner requirement
  (`C15-GATE-FFMPEG-BINARY-REDISTRIBUTION`); no redistribution-compliance claim.
- Defer optional external dependencies (OTIO, ImGui, OpenFX, MLT, Syncthing,
  Yjs, Automerge, etc.) unless they demonstrably shorten the critical path.
- Context: direct user instruction for Stage 4 continuation, 2026-12-16;
  capability/issue/contract pointers updated by Agent1.

## Decision log

### 2026-12-15 — Retain existing dependencies, gate new reuse, add notices/checker

Decision: record the candidate matrix and owner gates in the machine-readable
decision file; add the missing third-party notices inventory; adopt no new
external library; keep FFmpeg as external subprocess subject to GPL
redistribution gate/replacement; reject GPL-incompatible linking/copying.
Rationale: audited evidence shows MIT project + MIT/Apache/MPL/zlib/BSD/public-
domain existing components, a bundled GPL ffmpeg.exe with unresolved
redistribution compliance, missing notices file, and several candidates needing
owner trust/LGPL/FFI decisions; prompt demands proven compatible reuse and no
GPL copying. Evidence: `docs/investigations/2026-12-15-creative-platform-investigation.md`
§10, `external_reuse` ledger, local license/header reads, C15 checker tests.
Falsifier: checker detects unrecorded dependency, missing notice, or a
GPL-incompatible approved integration; then decision/notices must be corrected.
