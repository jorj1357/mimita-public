# Creator Studio world script storage

Date: 2026-12-04
Branch: `codex/creative-studio`
Goal issue: `issue-5534074d9309`

## Change

Added schema-3 script-bearing world-project revisions while preserving legacy
map-only schema-2 identities. Project scripts now have bounded metadata and
content-addressed UTF-8 source blobs. Working copies, version checkout, forks,
package import/export, and recovery drafts preserve script documents. The
`worldproject script-save` and `script-open` commands provide an in-game
persistence path, with the specified persisted and rejected events.

The durable contract and decision rationale are recorded in
`docs/specs/world-projects/world-projects.md`. The feature remains Phase 1
persistence: Luau execution, editor UI integration, syntax validation, and
recovery without an EXE restart remain unproven.

## Evidence state

- Source edits are present on the shared branch.
- A build note was queued before compiler-input edits: `2f06b7d0acec`.
- Approved build request `build-request-79381e8b4083` published DLL generation
  1039 at source generation 33 with no compile/link errors. Timing/postmortem:
  `.dev/build-timings/game-dll-20261204T213828980294Z-82f7da.json` (32.516 s;
  map-editor.cpp 21.257 s; host CPU peak 95%; minimum available RAM 1479.5 MB).
- Pinned run `20261204_214054` used EXE build
  `2026-12-03T23:03:43.407242Z:7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f`
  and DLL generation 1039. `worldproject create` succeeded; script save rejected
  valid `main.luau` because the suffix validator used a six-byte boundary for
  the five-byte suffix. Journal is
  `logs/2026-12-04/20261204_214054/client-01/events.jsonl`.
- Corrected the suffix boundary. Build request `build-request-8250f7917a91`
  published DLL generation 1040 with no errors (14.156 s total; zero queue
  wait; `world-project-store.cpp` 7.557 s; peak host CPU 63.2%; minimum free
  RAM 5147 MB). Postmortem:
  `.dev/build-timings/game-dll-20261204T214236804069Z-1431d0.json`.
- Pinned run `20261204_214332` used the same EXE build with DLL generation 1040.
  `code_editor.script.document.persisted` records revision
  `0d3af76296e7409a1e97e5d7f2fb3d803e9c4018fdd5b15b145b14f1b0ddaea6` and
  source hash `e115c9b995f74018636bff111f65edb17dc88607987af947e055b0736097ff6e`.
  Version reopen, script-open, export, import, and script-open on the imported
  project completed. Both schema-3 heads verify the blob bytes `return 42`.
  The package includes the hash-addressed script blob. Evidence journal:
  `logs/2026-12-04/20261204_214332/client-01/events.jsonl`.
- In the controlled post-startup window after 21:43:47Z, 1,035/84,603 client
  frames (1.223%) exceeded 4.167 ms; p95 frame-window p95 was 4.037 ms and max
  frame was 18.584 ms. 0/12,452 server ticks exceeded 16.667 ms or 100 ms; max
  tick was 12.792 ms. This storage-focused workload fails the strict client
  frame gate. Persisted reports are
  `logs/2026-12-04/20261204_214332/creator-studio-frame-steady-measurement.json`
  and `logs/2026-12-04/20261204_214332/creator-studio-tick-steady-measurement.json`.
- The first invalid-path save had `code_editor.script.save_rejected` but no
  source hash. That defect was fixed, along with read-time API/capability
  manifest bounds; changes are queued in approved request
  `build-request-0ec500d20452` after build notes `6ee1b68888c3` and
  `a8f398009f03`. A new run must verify both positive and negative events.
- The root dev-loop shared server was preserved. Package/import works; draft
  recovery, Luau execution, editor UI integration, live source repair without
  EXE restart, and integrated Creator Studio performance acceptance remain open.

## Changed files

- `src/worldproject/world-project-types.h`
- `src/worldproject/world-project-store.h`
- `src/worldproject/world-project-store.cpp`
- `src/mapeditor/map-editor-projects.cpp`
- `docs/specs/world-projects/world-projects.md`


## Final pinned event proof for this slice

- Build request `build-request-0ec500d20452` published game DLL generation
  1041 from source generation 36 with no compile/link errors. Postmortem:
  `.dev/build-timings/game-dll-20261204T215053395288Z-355f56.json` (13.687 s;
  zero queue wait; `world-project-store.cpp` 7.255 s; peak host CPU 57.5%;
  minimum available RAM 4796 MB). The postmortem found no dominant phase.
- Pinned run `20261204_215219` used EXE build
  `2026-12-03T23:03:43.407242Z:7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f`
  with DLL generation 1041. A `../bad.luau` save emitted
  `code_editor.script.save_rejected` with source hash
  `30945f342ad5ab6c0823be6d0a24400b85ecf17eecbe678f5780b426b1815170`;
  the existing version head remained unchanged. A valid `return 42` save emitted
  `code_editor.script.document.persisted` with source hash
  `e115c9b995f74018636bff1116f65edb17dc88607987af947e055b0736097ff6e` and
  version `0d3af76296e7409a1e97e5d7f2fb3d803e9c4018fdd5b15b145b14f1b0ddaea6`.
  Explicit revision open, script-open, package export/import, and imported
  script-open completed. The imported and source project use the same schema-3
  revision and a SHA-256-verified blob containing exactly `return 42`.
- Evidence is in `logs/2026-12-04/20261204_215219/client-01/events.jsonl` and
  `server-01/events.jsonl`; proof record `evidence-42f8299e5c6c` and task
  `task-proof-8ffcf2c1eaef` verify the persisted event.
- Controlled window after 21:52:39Z: 350/38,716 frames (0.904%) exceeded
  4.167 ms; maximum frame was 12.066 ms and median one-second FPS was 418.25.
  0/5,677 server ticks exceeded 16.667 ms or 100 ms; maximum tick was
  6.755 ms. The zero-NPC persistence workload fails the strict client frame
  gate and does not establish the integrated editor/gameplay performance goal.
  Reports: `logs/2026-12-04/20261204_215219/creator-studio-frame-steady-measurement.json`
  and `logs/2026-12-04/20261204_215219/creator-studio-tick-steady-measurement.json`.


## Build resource handoff

The first approved build's resource capture crossed the host pressure indicators.
A full evidence issue, `issue-97eab3566b98`, records UTC sample times, 12 logical
CPUs, normalized process CPU, build compile phase, live server journal mode and
workload, top competing processes, unavailable client/compiler identity data,
and artifact paths. It is cross-linked to the existing build-observability
issue `issue-136d4553ff92`. Follow-up remains unowned pending repeated samples.
