#!/usr/bin/env python3
"""C09/C07 stability static + mutation checks.

Covers two runtime regressions found by recovery run 20261217_004646:
1. Provider/export child logging during static destruction produced
   ACCESS_VIOLATION (log-capture ThreadNameGuard after process-static mutex
   maps died).
2. Interactive preview retained completed requests in a capped map and emitted
   preview-busy failures; the replacement is a bounded latest-request-wins
   scheduler with its own worker, cancellation, stale-publication guard and
   metrics, independent of export's shared host job queue.
"""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MAIN = "src/main.cpp"
LOG_MANAGER = "src/debug/log-manager.cpp"
STRUCTURED_LOG = "src/debug/structured-log.cpp"
CREATIVE = "src/creative/creative-video.cpp"
CREATIVE_H = "src/creative/creative-video.h"
HOST = "src/luau/luau-script-host.cpp"
LUA = "scripts/apps/video-editor.luau"
SCENARIO = ROOT / "devscripts/scenarios/video_editor_preview_stability_v1.json"
FILES = (MAIN, LOG_MANAGER, STRUCTURED_LOG, CREATIVE, CREATIVE_H, HOST, LUA)


def load_sources() -> dict[str, str]:
    return {path: (ROOT / path).read_text(encoding="utf-8") for path in FILES}


def check_contract(sources: dict[str, str]) -> list[str]:
    issues: list[str] = []
    main = sources[MAIN]
    logmgr = sources[LOG_MANAGER]
    slog = sources[STRUCTURED_LOG]
    cv = sources[CREATIVE]
    cvh = sources[CREATIVE_H]
    host = sources[HOST]
    lua = sources[LUA]

    # 1. Process-exit logging teardown (crash root cause).
    if "struct ProcessLogTeardown" not in main or "} processLogTeardown;" not in main:
        issues.append("main lacks explicit ProcessLogTeardown guard after LogManager init")
    teardown_block = main.split("struct ProcessLogTeardown", 1)[-1].split("};", 1)[0]
    if "LogManager::instance().shutdown();" not in teardown_block:
        issues.append("ProcessLogTeardown must stop LogManager capture thread before exit")
    if "StructuredLogger::instance().shutdown();" not in teardown_block:
        issues.append("ProcessLogTeardown must close StructuredLogger after capture thread joins")
    init_pos = main.find("LogManager::instance().init();")
    guard_pos = main.find("struct ProcessLogTeardown")
    export_pos = main.find("if (gExportSubprocessMode) {\n        if (gExportClipPath.empty())")
    if not (0 <= init_pos < guard_pos < export_pos):
        issues.append("ProcessLogTeardown must be constructed after LogManager init and before export/client exits")
    if "static std::mutex handlesMutex;" in slog or "static std::unordered_map<std::string, HANDLE> handles;" in slog:
        issues.append("logging mutex/handle maps are still process-static values that can destruct under live threads")
    if slog.count("static std::mutex* handlesMutex = new std::mutex();") < 2:
        issues.append("logQuotaMutex and eventsFileMutex must use process-lifetime mutex storage")
    if slog.count("static std::unordered_map<std::string, HANDLE>* handles =") < 2:
        issues.append("logQuotaMutex and eventsFileMutex must use process-lifetime handle map storage")
    if "static bool sFinished = false;" not in logmgr or "if (sFinished) return;" not in logmgr:
        issues.append("LogManager::shutdown must be idempotent for explicit teardown plus destructor")

    # 2. Preview scheduler: bounded latest-request-wins, separate from export.
    for token in (
        "class PreviewScheduler",
        "std::thread worker;",
        "std::condition_variable cv;",
        "static constexpr double kCoalesceMs",
        "std::atomic<std::uint64_t> latestAtomic",
        "latestAtomic.store(requestId, std::memory_order_release);",
        "const bool stale = done.superseded || latestRequestId != id ||",
        '"superseded", true',
        'emitC09("creative.preview.discarded"',
        'emitC09("creative.preview.metrics"',
        '"discarded_superseded_total"',
        '"max_queue_depth"',
        '"main_thread_request_max_ms"',
        '"main_thread_poll_max_ms"',
        '"working_set_mb"',
        '"peak_working_set_mb"',
        "previewProcessMemoryMb()",
        "kMaxPreviewSnapshots",
        "size() >= kMaxPreviewSnapshots",
    ):
        if token not in cv:
            issues.append(f"missing preview scheduler token: {token}")
    if "preview-busy" in cv:
        issues.append("preview-busy failure path must be removed (bounded latest-request-wins queue instead)")
    if "gAsyncPreviewRequests" in cv or "gLastAsyncPreviewRequestId" in cv:
        issues.append("legacy capped gAsyncPreviewRequests map must be replaced")
    if cv.count("mimita::game::runDetached([input]() {") != 1:
        issues.append("export must remain the only runDetached consumer in C09 (preview uses its own worker)")
    if "mimita::game::runDetached" in cv.split("class PreviewScheduler", 1)[1].split("PreviewScheduler& previewScheduler()", 1)[0]:
        issues.append("interactive PreviewScheduler must not submit to the shared export job queue")
    if "outMeta, errorCode, error, cancelled);" not in cv:
        issues.append("provider cancellation callback is not forwarded through runReplayProviderLayer")
    if "renderVideoPreviewInternal(" not in cv or "[this, id]() { return isCancelled(id); }" not in cv:
        issues.append("interactive preview worker does not pass cancellation callback into preview render")
    if "bool previewSchedulerStatus" not in cvh and "nlohmann::json previewSchedulerStatus" not in cvh:
        issues.append("creative-video.h lacks previewSchedulerStatus declaration")
    if "nlohmann::json previewSchedulerStatus()" not in cv:
        issues.append("creative-video.cpp lacks previewSchedulerStatus implementation")
    if 'if (action == "status")' not in host or "MimitaCreative::previewSchedulerStatus()" not in host:
        issues.append("video.preview status action missing from native host")
    if "if (samePending)" not in host or "forceNew = true;" not in host:
        issues.append("host action=frame must supersede a pending request with different timeline/size")
    if "gVideoPreviewFrame.requestTimelineUs == timelineUs" not in host:
        issues.append("samePending must include requested timeline so a scrub supersedes the old request")
    if "gVideoPreviewFrame.requestEditEpoch == editEpoch" not in host or "edit_epoch" not in lua:
        issues.append("preview requests must carry an edit epoch so same-time camera/composition edits supersede")
    if "superseded_request_id" not in host:
        issues.append("host frame_requested lacks superseded_request_id")
    if "and not playing" not in lua:
        issues.append("Lua editor must not submit/fight preview requests on every playback tick")
    if "previewCompositionMaxUs()" not in lua or "math.max(0, math.floor(totalDurationUs) - 16667)" in lua:
        issues.append("Lua preview clamp must use video composition duration (not audio/longer totalDurationUs)")
    if "c07.previewFrameDirty = true" not in lua:
        issues.append("Lua editor must mark preview dirty on pause/scrub")

    # Export keeps every required output frame: full frame loop + provider for all frames.
    for token in (
        "for (int i = 0; i < totalFrames; ++i)",
        "requests.push_back(fr);",
        "const bool providerOk = runReplayProviderLayer(",
        "entry.ordinalByOutput.assign(totalFrames, -1)",
        "if (ordinal < 0) {",
    ):
        if token not in cv:
            issues.append(f"export all-frames contract token missing: {token}")

    # Scenario contract.
    scenario = json.loads(SCENARIO.read_text(encoding="utf-8"))
    events = {a.get("event") for a in scenario.get("assertions", [])}
    for event in ("process.crash", "video_editor.preview.frame_failed",
                  "creative.preview.queue_failed", "creative.preview.discarded",
                  "creative.preview.metrics", "video_editor.export.validated"):
        if event not in events and not (
                event in ("process.crash", "video_editor.preview.frame_failed",
                          "creative.preview.queue_failed") and
                any(a.get("event") == event and a.get("type") == "event_absent"
                    for a in scenario.get("assertions", []))):
            issues.append(f"stability scenario lacks assertion for {event}")
    commands = [s.get("command") for s in scenario.get("steps", [])]
    for cmd in ("video_preview_status", "video_export_preview_async"):
        if cmd not in commands:
            issues.append(f"stability scenario lacks command step: {cmd}")
    step_ids = [s.get("id") for s in scenario.get("steps", [])]
    if len(step_ids) != len(set(step_ids)):
        issues.append("stability scenario has duplicate step ids")
    return issues


def run(sources: dict[str, str] | None = None) -> list[str]:
    return check_contract(sources if sources is not None else load_sources())


def main() -> int:
    sources = load_sources()
    issues = run(sources)
    if issues:
        for issue in issues:
            print("FAIL:", issue)
        return 1
    mutations = [
        ("M-STAB-01-export-teardown-removed", MAIN,
         "LogManager::instance().shutdown();\n            StructuredLogger::instance().shutdown();",
         "/* teardown removed */"),
        ("M-STAB-02-logger-shutdown-not-idempotent", LOG_MANAGER,
         "static bool sFinished = false;\n    if (sFinished) return;",
         "static bool sFinished = true;"),
        ("M-STAB-03-logging-map-static-dtor", STRUCTURED_LOG,
         "static std::mutex* handlesMutex = new std::mutex();",
         "static std::mutex handlesMutex;"),
        ("M-PREV-01-preview-busy-regression", CREATIVE,
         "const std::uint64_t requestId = ++sequence;",
         'error = "preview-busy: too many outstanding replay preview requests"; return false; const std::uint64_t requestId = ++sequence;'),
        ("M-PREV-02-provider-cancel-dropped", CREATIVE,
         "outMeta, errorCode, error, cancelled);",
         "outMeta, errorCode, error);"),
        ("M-PREV-03-stale-frame-publish", CREATIVE,
         "const bool stale = done.superseded || latestRequestId != id ||\n                                   stopping;",
         "const bool stale = false;"),
        ("M-PREV-04-preview-uses-export-queue", CREATIVE,
         "worker = std::thread([this]() { workerLoop(); });",
         "mimita::game::runDetached([this]() { workerLoop(); }, \"preview\");"),
        ("M-PREV-05-metrics-event-removed", CREATIVE,
         '"creative.preview.metrics"',
         '"creative.preview.metrics_removed"'),
        ("M-PREV-06-cancel-atomic-unused", CREATIVE,
         "latestAtomic.store(requestId, std::memory_order_release);",
         "/* latest not updated */"),
        ("M-PREV-07-preview-cache-unbounded", CREATIVE,
         "size() >= kMaxPreviewSnapshots",
         "size() >= 1000000000"),
        ("M-PREV-08-lua-playback-preview-storm", LUA,
         "and not playing",
         ""),
        ("M-PREV-09-host-status-removed", HOST,
         'if (action == "status")',
         'if (action == "status_removed")'),
        ("M-PREV-10-host-stale-timeline-poll", HOST,
         "gVideoPreviewFrame.requestTimelineUs == timelineUs",
         "true"),
        ("M-PREV-11-host-stale-edit-epoch", HOST,
         "gVideoPreviewFrame.requestEditEpoch == editEpoch",
         "true"),
        ("M-PREV-12-lua-preview-clamp-total-duration", LUA,
         "previewTimelineUs = math.min(math.floor(playheadUs),\n        previewCompositionMaxUs())",
         "previewTimelineUs = math.min(math.floor(playheadUs),\n        math.max(0, math.floor(totalDurationUs) - 16667))"),
    ]
    failures = 0
    for name, path, old, new in mutations:
        current = load_sources()
        if old not in current[path]:
            print(f"FAIL: mutation {name} anchor missing in {path}")
            failures += 1
            continue
        current[path] = current[path].replace(old, new)
        if not run(current):
            print(f"FAIL: mutation {name} was not detected")
            failures += 1
    if failures:
        return 1
    print(f"PASS: C09/C07 stability static contract ({sum(len(v) for v in sources.values())} bytes, {len(mutations)} mutations detected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
