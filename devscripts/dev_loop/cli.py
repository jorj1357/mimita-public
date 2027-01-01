"""Stable command-line contract for the MiMITA development loop."""

from __future__ import annotations

import argparse


def create_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="MiMITA incremental development loop")
    parser.add_argument("--profile", default="npc-navigation")
    parser.add_argument("--auto-restart", action="store_true")
    parser.add_argument("--launch-mode", help="numeric dev launch mode from devscripts/dev-launch-modes.json")
    visibility = parser.add_mutually_exclusive_group()
    visibility.add_argument("--headless", dest="launch_visibility", action="store_const",
                            const="headless", help="hide the game window while keeping the process and journal running")
    visibility.add_argument("--visible", dest="launch_visibility", action="store_const",
                            const="visible", help="show the game window without leaving it focused")
    parser.add_argument("--hot-client", action="store_true",
                        help="launch the full client with MIMITA_GAME_HOT_CLIENT=1")
    parser.add_argument("--status", action="store_true", help="read the current dev-loop status and exit")
    parser.add_argument("--list-instances", action="store_true",
                        help="print the current run's server/client instances and exit")
    parser.add_argument("--start-server", action="store_true",
                        help="start a server instance through the dev loop")
    parser.add_argument("--start-client", action="store_true",
                        help="start an additional client instance through the dev loop")
    parser.add_argument("--stop-instance", metavar="INSTANCE_ID",
                        help="stop one server/client instance")
    parser.add_argument("--restart-instance", metavar="INSTANCE_ID",
                        help="restart one server/client instance")
    parser.add_argument("--server", default="",
                        help="server instance id for --start-client")
    parser.add_argument("--inspect", metavar="PID_OR_INSTANCE_ID",
                        help="inspect one MiMITA process without changing it")
    parser.add_argument("--name", default="",
                        help="display name for --start-client")
    parser.add_argument("--badconn-preset", default="",
                        help="bad-connection preset for --start-client")
    parser.add_argument("--client", default="",
                        help="client instance id for --command (default: primary client)")
    parser.add_argument("--expected-run-id", default="",
                        help="require this active run ID for --command; required with --client")
    parser.add_argument("--json", action="store_true", help="print control/status responses as JSON")
    parser.add_argument("--command", "--cmd", dest="command",
                        help="send one terminal command to the running daemon, wait for the result, and exit")
    parser.add_argument("--scenario-file", help="queue a repository-local Markdown/JSON scenario in the running client")
    parser.add_argument("--scenario-explain", action="store_true",
                        help="print the scenario purpose, steps, launch config, and assertions without running it")
    parser.add_argument("--ai-match", action="store_true",
                        help="run an unattended TDM match with the local player under AI control")
    parser.add_argument("--start-test-run", action="store_true",
                        help="start an isolated server/client run using the root dev-loop's current published build")
    parser.add_argument("--test-headless", action="store_true",
                        help="hide isolated test windows (default: visible, so a human can watch and interact)")
    parser.add_argument("--test-retain-until-stopped", action="store_true",
                        help="keep an isolated run after its owning work session ends")
    parser.add_argument("--test-profile", default="tdm-validation",
                        help="profile used by --start-test-run (default: tdm-validation)")
    parser.add_argument("--test-launch-mode", default="41",
                        help="launch mode used by --start-test-run (default: 41 = TDM)")
    parser.add_argument("--test-map", default="",
                        help="optional map override for --start-test-run")
    parser.add_argument("--test-build-id", default="",
                        help="pin --start-test-run to a published build/artifact ID")
    parser.add_argument("--test-game-generation", type=int, default=0,
                        help="pin --start-test-run to a game DLL generation")
    parser.add_argument("--start-test-client", action="store_true",
                        help="add a second client to an online isolated test run for PvP")
    parser.add_argument("--test-client-name", default="",
                        help="display name for the second isolated test client")
    parser.add_argument("--list-test-runs", action="store_true",
                        help="list isolated test runs and their pinned build/journal paths")
    parser.add_argument("--run-id", default="",
                        help="isolated test run ID for --command or --stop-test-run")
    parser.add_argument("--stop-test-run", metavar="RUN_ID",
                        help="stop only the verified server/client processes owned by this isolated run")
    parser.add_argument("--stop-test-run-session", default="",
                        help="require this owner session and reject retained runs")
    parser.add_argument("--ai-seconds", type=float, default=90.0, help="bounded duration for --ai-match")
    parser.add_argument("--ai-map", default="dust2cyberiav4", help="map for --ai-match")
    parser.add_argument("--ai-profile", default="tdm-validation", help="dev profile for --ai-match")
    parser.add_argument("--ai-launch-mode", default="41", help="dev launch mode for --ai-match (default 41 = TDM networking)")
    parser.add_argument("--ai-weapon", default="",
                        choices=("", "mace", "chainsaw", "swordsword"),
                        help="force one melee weapon and enable the melee validation path")
    parser.add_argument("--ai-health", type=int, default=999999,
                        help="self-only health override for the AI player (0 disables)")
    parser.add_argument("--runtime", default="", help="runtime id for runtime actions or --command targeting")
    parser.add_argument("--runtime-launch-mode", default="",
                        help="launch mode for --request start-runtime")
    parser.add_argument("--runtime-profile", default="npc-navigation")
    parser.add_argument("--runtime-map", default="")
    parser.add_argument("--no-runtime-client", action="store_true",
                        help="start the runtime server without a local client")
    parser.add_argument("--job-owner", default="",
                        help="owner recorded on a dev-loop-owned script job")
    parser.add_argument("--job-label", default="",
                        help="short label for a dev-loop-owned script job")
    parser.add_argument("--job-cwd", default="",
                        help="working directory inside the repository for a script job")
    parser.add_argument("--job-bg", action="store_true",
                        help="return after starting --job-run instead of waiting for completion")
    parser.add_argument("--job-run", nargs=argparse.REMAINDER, default=None,
                        metavar="COMMAND",
                        help="run a dev-loop-owned hidden script job; place COMMAND last, optionally after --")
    parser.add_argument("--job-list", action="store_true",
                        help="list recent dev-loop-owned script jobs")
    parser.add_argument("--job-status", metavar="JOB_ID", default="",
                        help="show one dev-loop-owned script job")
    parser.add_argument("--job-stop", metavar="JOB_ID", default="",
                        help="stop one dev-loop-owned script job and its process tree")
    parser.add_argument("--job-log", metavar="JOB_ID", default="",
                        help="print the saved output log for one script job")
    parser.add_argument("--request", choices=("launch", "build", "game-dll", "batch-build", "train-build", "agent-build", "release-build", "launcher-build", "cold-link-trial", "stop-client", "stop-server", "stop", "start-runtime", "stop-runtime", "reload-runtime", "list-runtimes"),
                        help="send a command to the running dev-loop; Mode 3 is default, so save changes then request batch-build when all editing owners are ready")
    parser.add_argument("--build-request", default="",
                        help="approved coordination build request ID for --request agent-build or release-build")
    parser.add_argument("--release-commit", default="",
                        help="exact pushed commit SHA for --request release-build")
    parser.add_argument("--release-job", default="",
                        help="claimed webhook job JSON path for --request release-build")
    parser.add_argument("--train", default="",
                        help="sealed train ID for --request train-build")
    parser.add_argument("--wait-for-build", action="store_true",
                        help="wait for the requested build to finish; allowed for agent requests")
    parser.add_argument("--build-mode", choices=("debug", "release"), default="debug",
                        help="configuration for --request build or batch-build")
    parser.add_argument("--game-dll-linker", choices=("auto", "gnu", "lld"), default="auto",
                        help="candidate DLL linker for --request game-dll; auto prefers LLD and falls back to GNU when LLD is absent")
    parser.add_argument("--build-timeout", type=float, default=36000.0,
                        help="maximum seconds to wait with --wait-for-build")
    parser.add_argument("--ensure-running", action="store_true", help="ensure the watchdog, daemon, and required dashboard exist and exit")
    parser.add_argument("--restart-watcher", action="store_true",
                        help="restart only the verified checkout watcher")
    parser.add_argument("--ensure-dashboard", action="store_true",
                        help="ensure exactly one visible coordinator dashboard exists")
    parser.add_argument("--dashboard-policy", choices=("on", "off", "status"),
                        default="",
                        help="persist whether the coordinator dashboard should be kept open")
    parser.add_argument("--no-dashboard", action="store_true",
                        help="ensure or control the dev loop without opening a dashboard")
    parser.add_argument("--daemon", action="store_true", help="run the dev-loop daemon in this process (used by the watchdog/entry point)")
    parser.add_argument("--dashboard", action="store_true", help="open the visible dashboard view attached to the daemon")
    parser.add_argument("--dev-loop-role", default="", choices=("", "watchdog", "daemon", "dashboard"),
                        help="stable role marker recorded in the process command line")
    parser.add_argument("--start-minimized", action="store_true",
                        help="start the dashboard minimized without activating it")
    parser.add_argument("--no-terminal-relaunch", action="store_true",
                        help="do not prefer Windows Terminal; render in the current console")
    parser.add_argument("--relaunch-terminal", action="store_true",
                        help="explicitly relaunch the dashboard inside Windows Terminal")
    parser.add_argument("--no-tk", action="store_true", help="use the terminal dashboard even when Tkinter is available")
    parser.add_argument("--dashboard-frames", type=int, default=0,
                        help="render this many dashboard frames then exit (0 = run until quit)")
    parser.add_argument("--command-timeout", type=float, default=15.0,
                        help="seconds to wait for a command result from the client")
    parser.add_argument("--launch-report", metavar="LAUNCH_ID", default="",
                        help="show one launch timeline report and exit")
    parser.add_argument("--last-launch-report", action="store_true",
                        help="show the latest launch timeline report and exit")
    parser.add_argument("--launch-doctor", metavar="LAUNCH_ID", default="",
                        help="show bounded launch failure probes and exit")
    parser.add_argument("--coord-status", action="store_true",
                        help="show the shared agent coordination summary and exit")
    parser.add_argument("--coord-inbox", action="store_true",
                        help="show unread agent coordination messages and exit")
    parser.add_argument("--coord-message", metavar="MESSAGE_ID",
                        help="show one agent coordination message and exit")
    parser.add_argument("--coord-agent", default="",
                        help="agent name for coordination status (default: MIMITA_AGENT_ID)")
    parser.add_argument("--no-coord", action="store_true",
                        help="suppress the coordination summary in status output")
    return parser


def command_target_run_error(args, current: dict) -> str | None:
    """Return a fail-closed command routing error for an unpinned client/run."""
    if not getattr(args, "command", ""):
        return None
    expected = str(getattr(args, "expected_run_id", "") or "").strip()
    if getattr(args, "client", "") and not expected:
        return "--expected-run-id is required when --client is used with --command"
    if not expected:
        return None

    target_run_id = str(current.get("run_id") or "")
    runtime_id = str(getattr(args, "runtime", "") or "").strip()
    if runtime_id:
        runtime = next((row for row in (current.get("runtimes") or [])
                        if str(row.get("runtime_id") or "") == runtime_id), None)
        if runtime is None:
            return f"runtime {runtime_id} is not present in the current run registry"
        target_run_id = str(runtime.get("run_id") or "")

    if expected != target_run_id:
        target_label = target_run_id or "(none)"
        return (f"refused command: expected run {expected}, "
                f"active target run is {target_label}")
    return None
