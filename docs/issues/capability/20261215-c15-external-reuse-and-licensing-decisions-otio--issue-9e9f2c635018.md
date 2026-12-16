# issue-9e9f2c635018: C15 External reuse and licensing decisions: OTIO/FFmpeg/MLT/Godot/miniaudio/ImGui/Yjs/Automerge/GPL exclusions and third-party notices gap

## Human report (verbatim, immutable)

> Do not assume open source means unrestricted reuse.


## Agent suggestion

### 2026-12-15T23:36:50.215Z — opencode-creative-platform-stage3-review

Stage 3 independent review update (verdict APPROVE_WITH_CORRECTIONS; see docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md and updated investigation/ledger/spec).
Readiness: READY_NOW (parent prerequisite only; execute in parallel). Corrected dependencies: issue-7fa82d2dcce5.
Workstream capability IDs (2): CAP-EXT-BASELINE, CAP-EXT-CANDIDATES.
Effort/risk/reuse: S (0.5-1 agent-day decision + notices inventory; external legal/owner decision may gate); risk: low-medium: blocks codec/library choices; license uncertainty; reuse: existing external/ headers/licenses; FFmpeg subprocess pattern.
Key events: n/a (documentation/license decision; upstream and build/link checks)
Key assertions: A-EXT-01, A-EXT-02
Regression tests: T-EXT-01
Mutation tests: M-EXT-01
Visible scenarios: n/a (review/build audit; no runtime feature)
Stage 3 corrections: Stage 3 correction S3-007/017: local external inventory verified (external/license files, Luau submodule release/748, miniaudio 0.11.23, ffmpeg.exe GPL build external only, ImGui not integrated—only RecastDemo contrib copy, docs/third-party-licenses.md missing). No new dependency approved. Ready now as decision task; owner input may be required for LGPL dynamic FFmpeg/MLT and ffmpeg.exe redistribution. Blocks external library integration in C08/C09 only.

## Assignment

### 2026-12-15T23:44:09.923Z — opencode-creative-platform-agent1

Owner: opencode-creative-platform-agent1

## Agent suggestion

### 2026-12-16T00:07:24.047Z — opencode-creative-platform-agent1

Stage 4 Agent1 C15 implementation/verification update (no new library integrated; owner gates remain; no product build/runtime claim):

Delivered:
- docs/third-party-licenses.md (fixes missing README-linked notices; existing deps/headers/GLFW/zlib/miniaudio/nlohmann/tinygltf/cgltf/stb/qoi/nanosvg/micropather + GPL-enabled tools/ffmpeg.exe external subprocess obligations + RocketSim external ref pin + outstanding verification).
- docs/investigations/2026-12-15-creative-platform-license-decisions.json (policy, 26 local components, 16 candidate decisions covering ledger external_reuse, 4 owner gates).
- docs/specs/creator-tools/creative-platform-licensing.md (rules, candidate summary, input/output format decoder-encoder owner matrix, decision log).
- devscripts/check-third-party-licenses.py + devscripts/quality/test_creative_third_party_licenses.py (13 tests).
- docs/investigations/2026-12-15-creative-platform-license-check.json persisted report.
- Evidence doc: docs/investigations/2026-12-15-creative-platform-stage4-agent1-evidence.md

Verification:
- check-third-party-licenses.py PASS (16 candidates, 26 local components, only existing miniaudio approved, 4 owner gates, 0 failures).
- test_creative_third_party_licenses.py 13 tests passed incl mutations rejecting missing notice/candidate/GPL approval/owner gate/local path/ledger mismatch.
- Decision: retain existing dependencies; no new library/codec integrated. GPL-incompatible linking/copying rejected (Blender/Kdenlive/OpenShot/Olive/aubio/Git/GPL FFmpeg build never linked). FFmpeg stays external subprocess subject to C15-GATE-FFMPEG-BINARY-REDISTRIBUTION (source/notice compliance or replace); LGPL dynamic (FFmpeg/MLT) owner gate C15-GATE-LGPL-DYNAMIC; OpenFX trust owner gate C15-GATE-OPENFX-TRUST; new libraries/codecs gate C15-GATE-NEW-LIBRARY-NOTICE. Optional OTIO/Godot-adaptation/ImGui/Syncthing/Yjs/Automerge deferred; MP3 encoder/external video decoder-encoder matrix recorded with no approval.

Remaining C15 owner/legal items: FFmpeg binary redistribution/source compliance or replacement; LGPL dynamic/OpenFX trust decisions if desired; exact MicroPather/GLAD/raylib notice verification; future new dependency decisions. Not claiming legal compliance of existing GPL ffmpeg.exe; no new artifact integrated.

Ledger updated (CAP-EXT-BASELINE promoted IMPLEMENTED; CAP-EXT-CANDIDATES decision/evidence updated; stage4 section).
