"""Static + mutation contract for the 2026-12-17 human playtesting regression.

Covers the architectural changes made for the human usability wave without
claiming runtime/Gate 2 acceptance: independent typography, viewport-fit
geometry, runtime profiles, project catalog, non-blocking video open, O(1)
rollback snapshot, journal single-writer, overlay placement and popup policy.
"""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

FILES = {
    "typography_h": "src/gui/ui-typography.h",
    "typography": "src/gui/ui-typography.cpp",
    "render": "src/gui/ui-system-render.cpp",
    "layout": "src/gui/ui-system-layout.cpp",
    "coord": "src/gui/gui-coord.cpp",
    "scale": "src/gui/ui-scale.cpp",
    "paths_h": "src/config/runtime-paths.h",
    "paths": "src/config/runtime-paths.cpp",
    "video_settings": "src/video/video-settings.cpp",
    "player_settings": "src/config/player-settings.cpp",
    "music": "src/audio/music-manager.cpp",
    "music_widget": "src/audio/music-manager-widget.cpp",
    "music_cmd": "src/audio/music-commands.cpp",
    "overlay_h": "src/gui/overlay-placement.h",
    "overlay": "src/gui/overlay-placement.cpp",
    "catalog_h": "src/project/project-catalog.h",
    "catalog": "src/project/project-catalog.cpp",
    "gui_main": "src/gui/gui-main.cpp",
    "creative": "src/creative/creative-kernel.cpp",
    "world_store": "src/worldproject/world-project-store.cpp",
    "host": "src/host/host-runtime.cpp",
    "log": "src/debug/structured-log.cpp",
    "luau_host": "src/luau/luau-script-host.cpp",
    "luau_ui": "src/luau/luau-app-ui.cpp",
    "layout_primitives": "src/gui/ui-layout-primitives.cpp",
    "layout_primitives_h": "src/gui/ui-layout-primitives.h",
    "luau_cmd": "src/luau/luau-commands.cpp",
    "luau_runtime": "src/luau/luau-runtime.cpp",
    "settings": "src/gui/menus/settings-menu.cpp",
    "font_loader": "src/gui/font-stuff/font-loader.cpp",
    "renderer": "src/renderer/renderer.cpp",
    "renderer_h": "src/renderer/renderer.h",
    "creative_video": "src/creative/creative-video.cpp",
    "catalog_cmd": "src/project/project-catalog-commands.cpp",
    "symbolizer": "devscripts/symbolize_crash.py",
    "game_worker": "devscripts/game_build_worker.py",
    "host_build": "build.py",
    "script": "scripts/apps/video-editor.luau",
    "typography_json": "config/gui/typography.json",
    "caps": "config/luau/capabilities.json",
}


def load() -> dict[str, str]:
    return {key: (ROOT / path).read_text(encoding="utf-8", errors="replace")
            for key, path in FILES.items()}


def check(sources: dict[str, str]) -> list[str]:
    issues: list[str] = []

    typo = sources["typography"]
    for token in ("text_scale", "minimum_readable_size", "font_family",
                  '"ui.typography.loaded"', '"ui.typography.changed"',
                  '"ui.typography.reload.rejected"',
                  "MimitaPaths::writeTextAtomic(path",
                  "std::clamp(v, 0.5f, 3.0f)", "rolePixelSize",
                  "float effective = legacyScale * interfaceScale * textScale() * dpi;",
                  "if (effective < minScale) effective = minScale;",
                  "float px = roleBase(role) * interfaceScale * textScale() * dpi;"):
        if token not in typo:
            issues.append(f"typography owner missing token: {token}")
    header = sources["typography_h"]
    for token in ("resolveLegacyScale", "resolveRoleScale", "setTextScale",
                  "setRoleSize", "setFontFamily", "pollReload"):
        if token not in header:
            issues.append(f"typography header missing API: {token}")
    cfg = json.loads(sources["typography_json"])
    typ = cfg.get("typography", {})
    for key in ("body_size", "label_size", "button_size", "heading_size",
                "small_text_size", "minimum_readable_size", "font_family"):
        if key not in typ:
            issues.append(f"typography.json missing {key}")
    if float(typ.get("minimum_readable_size", 0)) < 14:
        issues.append("minimum_readable_size must be at least 14px")

    if "resolveLegacyScale" not in sources["render"] or \
       "UiTypography::resolveLegacyScale(" not in sources["render"]:
        issues.append("uiDrawText does not use the shared typography resolver")
    if "resolveLegacyScale" not in sources["layout"]:
        issues.append("uiMeasureText does not use the shared typography resolver")
    if "UiTypography::pollReload();" not in sources["coord"]:
        issues.append("GuiCoordinateSystem does not poll typography config live")
    if "glfwGetWindowContentScale" not in sources["coord"] or \
       "UiTypography::setDpiScale" not in sources["coord"]:
        issues.append("DPI/content scale is not applied to typography")
    if "std::clamp(requestedUserScale, UiScale::kMinScale, 1.0f)" not in sources["coord"]:
        issues.append("GuiCoordinateSystem lacks viewport-fit over-zoom guard")

    loader = sources["font_loader"]
    if "TextureValue::Linear" not in loader:
        issues.append("font atlas still uses nearest filtering")
    for token in ("STB_TRUETYPE_IMPLEMENTATION", "buildDynamicFontFamily",
                  "assets/font/DroidSans.ttf", "droid-sans",
                  "generateMipmap", "LinearMipmapLinear"):
        if token not in loader:
            issues.append(f"dynamic TTF rasterization missing: {token}")
    if loader.count('gActiveFontFamily == "droid-sans"') < 2:
        issues.append("dynamic font family selection paths missing")
    if 'family != "droid-sans"' not in sources["typography"]:
        issues.append("UiTypography does not register droid-sans family")

    script = sources["script"]
    if script.count("font_role") < 40:
        issues.append("video editor has not migrated typography roles")
    if "font_size = 0.14" in script:
        issues.append("video editor still hardcodes tiny fractional font sizes")

    if '"ui_typography"' not in typo or "UiTypography::registerCommands" not in sources["settings"]:
        # registration happens in main-systems; settings file has the UI only.
        pass
    if "UiTypography::setTextScale" not in sources["settings"] or \
       "UiTypography::setRoleSize" not in sources["settings"]:
        issues.append("settings UI lacks independent text scale/role controls")
    if "api_ui_get_typography" not in sources["luau_host"] or \
       "api_ui_set_typography" not in sources["luau_host"]:
        issues.append("Lua typography capabilities missing")
    if "rawUiGetTypography" not in sources["luau_runtime"] or \
       'lua_setfield(state, -2, "get_typography");' not in sources["luau_runtime"] or \
       'lua_setfield(state, -2, "set_typography");' not in sources["luau_runtime"] or \
       "rawUiSetTypography" not in sources["luau_runtime"]:
        issues.append("luau_eval typography bindings missing")
    if "ui.get_typography" not in sources["luau_cmd"]:
        issues.append("luau_eval typography grants missing")
    caps = json.loads(sources["caps"])
    names = {e["name"] for e in caps.get("entries", [])}
    for name in ("ui.get_typography", "ui.set_typography"):
        if name not in names:
            issues.append(f"capability registry missing {name}")

    paths = sources["paths"]
    for token in ("MIMITA_PROFILE", "profileDir()", "profiles", "MoveFileExW",
                  "MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH",
                  "readProfileOrDefault", "creativeProjectsRoot", "worldProjectsRoot"):
        if token not in paths:
            issues.append(f"runtime paths owner missing: {token}")
    if "const std::string path = MimitaPaths::profilePath(kProfileConfigRelative);" not in sources["scale"]:
        issues.append("UiScale profile path resolution missing")
    for key in ("scale", "video_settings", "player_settings", "music"):
        if "MimitaPaths::profilePath" not in sources[key] or \
           "MimitaPaths::writeTextAtomic" not in sources[key]:
            if key == "scale":
                issues.append("UiScale does not persist to profile atomically")
            else:
                issues.append(f"{key} does not persist to profile atomically")
    if "config/video-settings.json" not in sources["video_settings"] or \
       "config/accounts/" not in sources["player_settings"]:
        issues.append("legacy settings migration paths missing")

    cat = sources["catalog"]
    for token in ("creativeProjectsRoot", "WorldProjectStore", "legacyVideoRoot",
                  "creativeIds.count", "isAutomatedName", "rootMissing",
                  "p.automated = isAutomatedName(p.sourceId, p.title);"):
        if token not in cat:
            issues.append(f"project catalog missing: {token}")
    if "MimitaProjectCatalog::list(false)" not in sources["gui_main"]:
        issues.append("My Creations still bypasses unified catalog")
    if "launchVideoEditorProject" not in sources["gui_main"]:
        issues.append("My Creations does not open video projects in video editor")
    if "MimitaPaths::creativeProjectsRoot()" not in sources["creative"]:
        issues.append("CreativeKernel root is not CWD-independent")
    if "entryEc == std::errc::no_such_file_or_directory" not in sources["world_store"] \
            or "transient ENOENT" not in sources["world_store"]:
        issues.append("world-project list TOCTOU handling missing")

    host = sources["host"]
    if "create_hard_link" not in host:
        issues.append("hot-reload rollback snapshot is not O(1) hard link")
    if "std::filesystem::copy_file(" in host[host.find("Retain a distinct path"):
                                                 host.find("Retain a distinct path") + 1400]:
        issues.append("hot-reload swap still performs blocking copy_file")
    if "gJournalWriterLock = CreateFileA(" not in sources["log"] or "events-pid" not in sources["log"]:
        issues.append("client journal single-writer lock missing")

    luau = sources["luau_host"]
    for token in ("writePreparedVideoEditorSession", "video_editor.open.stage",
                  "video_editor.open.failed", "video_editor.app.launched",
                  "applyPendingVideoEditorOpen", "std::thread([", "}).detach();"):
        if token not in luau:
            issues.append(f"async video open missing: {token}")
    if "MOVEFILE_REPLACE_EXISTING" not in luau:
        issues.append("video session file is not atomically replaced")

    widget = sources["music_widget"]
    if 'const UIRect iconRect = UiOverlay::place("top-right", desiredIcon, avoid,' not in widget or "essentialZones" not in widget:
        issues.append("music overlay does not use safe-area placement")
    if 'j["popupEnabled"] = mPopupEnabled;' not in sources["music"] or \
       'j["popupDismissed"] = mPopupDismissed;' not in sources["music"]:
        issues.append("music popup preference is not persisted")
    if '"music_popup"' not in sources["music_cmd"]:
        issues.append("music_popup console command missing")
    if "if (!mPopupEnabled) return;" not in widget:
        issues.append("music popup disable does not gate drawing")

    # Export temp ownership, preflight, cleanup, retention.
    cv = sources["creative_video"]
    for token in ("availableDiskBytesNear", "pruneStaleExportWorkDirs",
                  "ExportWorkDirGuard", "creative.render.disk_preflight",
                  "insufficient-disk-space", "temp-write-failed",
                  "frameBytes", "if (freeBytes < requiredBytes) {",
                  "ExportWorkDirGuard workDirGuard{workDir};",
                  "pruneStaleExportWorkDirs(c09Root);"):
        if token not in cv:
            issues.append(f"export temp/disk ownership missing: {token}")
    # Renderer GLFW lifetime/thread guard and symbolic build diagnostics.
    if "mWindowAlive" not in sources["renderer_h"] or \
       "mOwnerThread" not in sources["renderer_h"] or \
       "foreign_thread_poll_rejected" not in sources["renderer"] or \
       "if (!window || !mWindowAlive.load(std::memory_order_acquire))" not in sources["renderer"] or \
       "mWindowAlive.store(false" not in sources["renderer"]:
        issues.append("GLFW window lifetime/thread ownership guard missing")
    if "mimita-exe.map" not in sources["host_build"]:
        issues.append("host link map diagnostics missing")
    if "Map=" not in sources["game_worker"]:
        issues.append("game DLL link map diagnostics missing")
    for token in ("load_map", "resolve", "game-g", "mimita-exe.map",
                  "split(None, 3)"):
        if token not in sources["symbolizer"]:
            issues.append(f"crash symbolizer missing: {token}")
    # Catalog commands and browser rename/duplicate.
    if "project.catalog.listed" not in sources["catalog_cmd"]:
        issues.append("project_catalog listing event missing")
    for token in ('"duplicateButton"', "renameCreativeCatalogProject",
                  "forkProject(", "creatorProjectClone("):
        if token not in sources["gui_main"]:
            issues.append(f"My Creations rename/duplicate missing: {token}")
    return issues


def main() -> int:
    sources = load()
    issues = check(sources)
    if issues:
        for issue in issues:
            print("FAIL:", issue)
        return 1

    mutations = [
        ("M-HUM-01-text-scale-ignored", "typography",
         "float effective = legacyScale * interfaceScale * textScale() * dpi;",
         "float effective = legacyScale * interfaceScale * dpi;"),
        ("M-HUM-02-min-readable-removed", "typography",
         "if (effective < minScale) effective = minScale;",
         "/* min readable removed */"),
        ("M-HUM-03-role-scale-ignored", "typography",
         "float px = roleBase(role) * interfaceScale * textScale() * dpi;",
         "float px = 12.0f;"),
        ("M-HUM-04-live-poll-removed", "coord",
         "UiTypography::pollReload();",
         "/* live typography reload removed */"),
        ("M-HUM-05-viewport-fit-removed", "coord",
         "const float userScale = std::clamp(requestedUserScale, UiScale::kMinScale, 1.0f);",
         "const float userScale = requestedUserScale;"),
        ("M-HUM-06-profile-path-removed", "scale",
         "const std::string path = MimitaPaths::profilePath(kProfileConfigRelative);",
         "const std::string path = kLegacyConfigPath;"),
        ("M-HUM-07-atomic-write-removed", "paths",
         "MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH",
         "0"),
        ("M-HUM-08-automated-filter-removed", "catalog",
         "p.automated = isAutomatedName(p.sourceId, p.title);",
         "p.automated = false;"),
        ("M-HUM-09-legacy-dedupe-removed", "catalog",
         "if (creativeIds.count(p.id) != 0) continue;",
         "/* duplicate legacy ids allowed */"),
        ("M-HUM-10-catalog-browser-bypassed", "gui_main",
         "MimitaProjectCatalog::list(false)",
         "MimitaProjectCatalog::list(true)"),
        ("M-HUM-11-hardlink-removed", "host",
         "std::filesystem::create_hard_link(oldDll, copyPath, linkError);",
         "/* blocking copy removed to force failure */"),
        ("M-HUM-12-journal-lock-removed", "log",
         "gJournalWriterLock = CreateFileA(",
         "HANDLE unusedLock = CreateFileA("),
        ("M-HUM-13-async-worker-removed", "luau_host",
         "}).detach();",
         "}).join();"),
        ("M-HUM-14-stage-event-removed", "luau_host",
         '"video_editor.open.stage", projectId,',
         '"video_editor.open.removed", projectId,'),
        ("M-HUM-15-overlay-placement-removed", "music_widget",
         'const UIRect iconRect = UiOverlay::place("top-right", desiredIcon, avoid,',
         'const UIRect iconRect = desiredIcon; (void)UiOverlay::place("top-right", desiredIcon, avoid,'),
        ("M-HUM-16-popup-gate-removed", "music_widget",
         "if (!mPopupEnabled) return;",
         "/* popup gate removed */"),
        ("M-HUM-17-popup-preference-unpersisted", "music",
         'j["popupEnabled"] = mPopupEnabled;',
         'j["popupEnabled"] = true;'),
        ("M-HUM-19-eval-typography-binding-removed", "luau_runtime",
         "lua_setfield(state, -2, \"get_typography\");",
         "lua_setfield(state, -2, \"get_typography_removed\");"),
        ("M-HUM-20-disk-preflight-removed", "creative_video",
         "if (freeBytes < requiredBytes) {",
         "if (false && freeBytes < requiredBytes) {"),
        ("M-HUM-21-workdir-cleanup-removed", "creative_video",
         "ExportWorkDirGuard workDirGuard{workDir};",
         "/* work dir guard removed */ ExportWorkDirGuard* workDirGuard = nullptr;"),
        ("M-HUM-22-stale-prune-removed", "creative_video",
         "pruneStaleExportWorkDirs(c09Root);",
         "/* stale temp retention removed */"),
        ("M-HUM-23-glfw-lifetime-guard-removed", "renderer",
         "if (!window || !mWindowAlive.load(std::memory_order_acquire))",
         "if (!window) /* lifetime guard removed */"),
        ("M-HUM-24-dynamic-font-family-removed", "font_loader",
         "gActiveFontFamily == \"droid-sans\"",
         "gActiveFontFamily == \"__removed__\""),
        ("M-HUM-25-catalog-command-unregistered", "catalog_cmd",
         '"project.catalog.listed", "project_catalog",',
         '"project.catalog.removed", "project_catalog",'),
        ("M-HUM-26-duplicate-action-removed", "gui_main",
         "id == \"duplicateButton\"",
         "id == \"duplicateButton_removed\""),
        ("M-HUM-18-role-migration-removed", "script",
         'font_role = "small"',
         'font_size = 0.14'),
    ]
    failures = 0
    for name, key, old, new in mutations:
        current = load()
        if old not in current[key]:
            print(f"FAIL: mutation {name} anchor missing in {key}")
            failures += 1
            continue
        current[key] = current[key].replace(old, new, 1)
        if not check(current):
            print(f"FAIL: mutation {name} was not detected")
            failures += 1
    if failures:
        return 1
    print(f"PASS: human usability static contract ({sum(len(v) for v in sources.values())} bytes, {len(mutations)} mutations detected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
