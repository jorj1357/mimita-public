# Human playtesting regression investigation — 2026-12-17

**Scope:** owner human testing of video editing after `ec586222a` (global live UI scale).
**Gate 2 status:** **NOT ACCEPTED.** Automated scenarios and implementation evidence do not substitute for owner acceptance.
**Progress/recovery doc:** `docs/investigations/2026-12-17-human-usability-implementation-progress.md`

## 1. Human observations (verbatim, preserved)

- The video editor crashed during normal usage.
- Text throughout MiMITA is too small and difficult to read.
- Increasing UI scale makes buttons larger and pushes interface elements off-screen.
- Text appears to remain disproportionately small despite increased UI scale.
- Scaling appears anchored to the top-left corner rather than adapting the layout to the available screen.
- Previously created video projects cannot be found in My Creations.
- Previously created map projects cannot be found reliably.
- The creations browser sometimes reports `list failed: No such file or directory`.
- My Creations should distinguish the user's own creations from other people's creations.
- Changing fullscreen or audio settings in one executable affects other running executables.
- During hot reload, the application temporarily becomes unresponsive.
- The music player popup covers navigation arrows.
- The music player popup needs an enable/disable preference.
- Creating a new video project named `ASD ASD` caused the application to become unresponsive.
- The cursor continued moving, but text and interface updates stopped.
- Windows reported that MiMITA was not responding.
- The owner wants to edit global typography and GUI configuration live through JSON or Lua without recompiling C++.

## 2. Root-cause findings

| Observation | Confirmed evidence | Root cause / status | Issue |
|---|---|---|---|
| Video editor crash | Run `20261217_202652_01`, client-01 PID `21704`, host build `2026-12-17T19:21:56.702508Z`, active generation `1366`, script `scripts/apps/video-editor.luau` hash `b1ca9712…`, project `video-videoasdasdadd`. Crash `2026-12-17T20:55:53.341Z`, dump `.dev/crashes/20261217_202652_01/crash-2026-12-17_15-55-53-21704.dmp`: `ACCESS_VIOLATION` read `0x1dd71bcd4fc` at `mimita.exe+0x103b24`. Disassembly: GLFW Win32 poll modifier-key sync (`GetActiveWindow` → `GetPropW(..., L"GLFW")` → `GetKeyState` → window key array). Caller chain host poll `+0xa1ad3` ← `+0x344c6` ← `game-g1366.dll+0x737ed2`. | Fault site confirmed as host GLFW polling reached from game DLL. Why the window pointer was invalid is **unverified**; build emits no PDB/map. A second client PID `7588` wrote the same client-01 journal while loading generation 1364; concurrency contamination is possible. | `issue-85df829f545c` |
| Create `ASD ASD` unresponsive / cursor moves | Click `20:54:55.255Z`; project created `.275`, saved `.276`, editor launched `.838`; **587.9 ms Menus frame hitch**; repeated Lua tick overruns 5–13 ms plus **96 ms** (`20:55:39`) and **138 ms** (`20:55:43`); crash at `20:55:53`. | Confirmed synchronous project/runtime open work and Lua frame overruns. The 5.7 s/3.6 s Windows-unresponsive threshold stalls were earlier hot reloads, not the ASD click itself. Cursor moves because Windows draws it independently of the stalled frame thread. | `issue-fba85362fc92` |
| Hot reload unresponsive | Swaps `1364→1365` at `20:35:13.921Z` (stall to `20:35:20.160Z`, ~5.7 s) and `1365→1366` at `20:42:49.444Z` (stall to `20:42:53.836Z`, ~3.6 s). Watchdog stacks show `WriteFile → std::filesystem::copy_file`. | `src/host/host-runtime.cpp` copied the ~325 MB previous DLL to `.dev/hotswap-rollback/...` synchronously on the main thread before quiesce. | `issue-82a323a8ad1d` |
| Video projects absent from My Creations | `refreshMyCreations()` (`src/gui/gui-main.cpp`) called only `WorldProjectStore::listProjects`. Video projects exist in `<CWD>/creative-projects` (C01) and legacy `<CWD>/replays/video-projects` (e.g. `video-video` in both). | My Creations is a map/world-only browser. Split storage, duplicate IDs across stores, CWD-relative roots. | `issue-a4f235f4261b`, `issue-0bba6cbed7c2` |
| Map projects unreliable / list failed ENOENT | `%LOCALAPPDATA%/Mimita/WorldProjects` held 31 projects, all `owner_account_id=local`, `visibility=public`, including automated probes (`creator_*`, `envproof-*`, `devloop_*`, `video-editor-runtime`). `listProjects` checked `is_directory` then constructed `directory_iterator(directory, ec)` and called `entry.is_directory()` without an error_code. | Data exists; discovery races and mixed human/test roots cause unreliable lists. Empty collection vs filesystem failure was not distinct. | `issue-a4f235f4261b` |
| Ownership not distinguished | All manifests observed use local/public; no remote/collaborator identity in the browser path. | Browser showed all projects as local with no ownership/type filter. | `issue-0bba6cbed7c2` |
| Tiny text / UI zoom off-screen | Geometry = design `1920×1080 × framebuffer/1920×1080 × ui_scale`; text = `48 px atlas × font_size × ui_scale`, with no framebuffer/design or DPI factor. Video editor labels used `0.14`–`0.34`: line box `0.14` = **6.72 px** at 100%, 8.4 px at 125%, 10.08 px at 150%, 13.44 px at 200%, 20.16 px at 300%; actual glyphs smaller. At 1024×768, 150% UI scale leaves only 1280×720 design area; 300% leaves 640×360. Fixed atlas `noto-serif-cjk-tc-mimita-v1.fnt`, 48 px, 256×256 ×2 pages, 140 chars, nearest filtering. | Tiny fractional pixel sizes, no independent text scale, no minimum readable size, fixed nearest-filtered atlas, top-left zoom with no viewport accommodation. | `issue-93bcd7ab37b4`, `issue-5ed6d01cc2c8`, `issue-896f2a96a6c1` |
| Settings shared between executables | `config/video-settings.json`, `config/accounts/default.json`, `config/audio/music-settings.json`, `config/gui/ui-settings.json` were CWD-relative shared files; saves were direct or remove+rename without cross-process lock/profile identity. | No runtime profile scope; any executable overwrote settings used by others. | `issue-e64a38cd6ccf` |
| Music popup covers navigation | `MusicManager::drawAllOverlay` runs last and drew fixed bottom-right coordinates with `NOTIF_RESERVE=380`; no popup preference in music settings. | Overlay not integrated with safe areas/layout/input ownership; no visibility policy. | `issue-5ca912cd5921` |
| Live JSON/Lua customization | Native JSON layouts hot reload with last-good; Lua hot reload preserves state and rejects compile errors. Fonts/typography hardcoded in C++; video editor presentation constants hardcoded in 184 KB Lua (`font_size`, colors, positions, dimensions). | No shared typography/theme tokens for Lua/native; ordinary typography changes need native rebuild. | `issue-d1ce4cd6f183`, `issue-93bcd7ab37b4` |
| Verification gap | `ui_scale_v1` asserted scale events and scaled clicks only; C07 scenarios asserted events/export. No rendered pixel size, clipping, viewport containment, restart discoverability, settings isolation, overlay obstruction or frame-thread stage budget. | Existing assertions proved event emission, not human usability. | `issue-ddc439be608c`, `issue-f672e2f8db63` |

## 3. Storage inventory observed

| Data | Existing owner / root | Notes |
|---|---|---|
| C01 creative projects | `<CWD>/creative-projects` or `MIMITA_CREATIVE_ROOT` (`CreativeKernel::defaultRoot`) | Video projects `video-video`, `video-sickedit`, `video-videoasdasdadd`, `c09_perf_real3d`. CWD-dependent. |
| Legacy video projects | `<CWD>/replays/video-projects` (`VideoProjectStore`) | Revisions for `video-video`, `video-sickedit` and test ids; duplicates C01 ids. |
| Map/world projects | `%LOCALAPPDATA%/Mimita/WorldProjects` or `MIMITA_WORLD_PROJECTS` | 31 entries; automated probes mixed with human projects. |
| Gameplay recordings | `<CWD>/replays/recordings` | 52 files observed; CWD-dependent. |
| Exports / previews | `<CWD>/replays/exports` | CWD-dependent; includes temp/preview outputs. |
| User/account settings | `<CWD>/config/accounts/<account>.json` | Shared across processes; audio/player settings. |
| Video settings | `<CWD>/config/video-settings.json` | Shared; direct overwrite. |
| Music settings | `<CWD>/config/audio/music-settings.json` | Shared; direct overwrite. |
| UI scale / typography | `config/gui/ui-settings.json`, default `config/gui/typography.json` | Now loaded through profile overrides; legacy values migrated on read. |
| Runtime logs/crashes | `logs/<date>/<run>/<instance>/events.jsonl`, `.dev/crashes/<run>/` | Two clients could share a journal in the human session. |

## 4. Architectural decisions for this wave

1. One path/profile owner (`MimitaPaths`) with stable profile id from named env override or executable path, per-profile settings, atomic replace. Shared project roots are profile-independent.
2. One project catalog (`MimitaProjectCatalog`) reading authoritative stores; no second storage system, no deletion/overwrite. Automated patterns isolated from the default human view.
3. One typography owner (`UiTypography`) with independent `text_scale`, role sizes, minimum readable size, DPI factor and live JSON reload/last-good. Geometry fit guard keeps fixed canvases on-screen while typography grows text without moving geometry.
4. Shared overlay placement helper used by music popup.
5. Async video-editor session preparation with correlated stage timings and atomic session file replacement.
6. Rollback snapshot uses an O(1) hard link instead of a synchronous 325 MB copy; fallback loads the immutable original generation if linking fails.
7. Client journals are single-writer; a second live client gets a PID-qualified journal.
8. Verification must measure rendered pixels, containment, persistence, settings isolation, frame budgets and overlay collision — not only events/clicks.

## 5. Required follow-ups recorded as issues

P0: `issue-85df829f545c`, `issue-82a323a8ad1d`, `issue-fba85362fc92`, `issue-e64a38cd6ccf`, `issue-a4f235f4261b`, `issue-ddc439be608c`.
P1: `issue-93bcd7ab37b4`, `issue-5ed6d01cc2c8`, `issue-0bba6cbed7c2`, `issue-d1ce4cd6f183`.
P2: `issue-5ca912cd5921`.

Existing issues updated: `issue-896f2a96a6c1` (UI scale is not typography), `issue-56cb9a62608a` (video editor), `issue-7c09f9f8bea1` (C01 catalog), `issue-4192009048e0` (dev-loop/hot-swap), `issue-07977478c8fc` (creative stalls), `issue-f672e2f8db63` (C14 verification).
